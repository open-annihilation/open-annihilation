// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/// @file The base each player may have built around the monarch as a network battle begins.

#include "prebuilt_base.hpp"

#include <array>
#include <cstdlib>
#include <optional>
#include <string>

#include "lan.hpp"
#include "match_setup.hpp"
#include "oa/base/text.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/netgame/recorder_commands.hpp"

namespace oa::kingdoms::app {

using oa::netgame::RecorderCommand;

namespace {

constexpr std::size_t base_buildings = 5;
constexpr std::size_t base_sides = 5;
constexpr int32_t cell_shift = 4;   ///< a map cell is 16 pixels across
constexpr int32_t world_shift = 16; ///< world positions are 16.16 pixels
constexpr int32_t nearest_ring = 5; ///< cells kept free around the monarch
constexpr int32_t farthest_ring = 24;

constexpr std::size_t side_letters = 3; ///< a unit's name begins with its side's

struct SideBase {
    const char* commander_side{}; ///< the letters the names of the side's units begin with
    std::array<const char*, base_buildings> buildings{};
};

/// Two mana sources, the side's first workshop or, for a side that summons, its fire, and two
/// towers.
constexpr std::array<SideBase, base_sides> bases{{
    {"ARA", {"ARALODE", "ARALODE", "ARAKEEP", "ARAAT", "ARAAT"}},
    {"TAR", {"TARLODE", "TARLODE", "TARCASTL", "TARCAGE", "TARCAGE"}},
    {"VER", {"VERLODE", "VERLODE", "VERKEEP", "VERAT", "VERAT"}},
    {"ZON", {"ZONLODE", "ZONLODE", "ZONFIRE", "ZONGLYPH", "ZONGLYPH"}},
    {"CRE", {"CRELODE", "CRELODE", "CRESMIT", "CREGATL", "CREGATL"}},
}};

bool available(const Setup& state) {
    const auto& rule = state.mod_rules.setup.recorder_prebuilt_base;
    return rule.enabled && rule.available && state.room != nullptr;
}

const KingdomsUnit* monarch_of(const Setup& state, const KingdomsPlayer& player) {
    for (uint32_t slot = player.units_begin; slot != 0 && slot <= player.units_end; ++slot) {
        const auto& unit = state.env.units[slot];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
            (state.definitions.at(unit.def).capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
            return &unit;
    }
    return nullptr;
}

const SideBase* base_for(const Setup& state, const KingdomsUnit& monarch) {
    const std::string_view name(state.definitions.at(monarch.def).unitname);
    for (const auto& side : bases)
        if (oa::base::text::iequals(name.substr(0, side_letters), side.commander_side))
            return &side;
    return nullptr;
}

/// Puts a finished building on the free, seen site nearest the monarch.
///
/// @return whether a site was found within `farthest_ring` cells
bool place_near(
    Setup& state, KingdomsPlayer& player, const KingdomsUnitDef& def, int32_t cell_x, int32_t cell_z
) {
    const auto& yard = state.types.units.at(def.id).assets.yard;
    const auto test = [&](int32_t x, int32_t z) -> std::optional<int32_t> {
        if (x < 0 || z < 0)
            return std::nullopt;
        const uint32_t packed = (static_cast<uint32_t>(static_cast<uint16_t>(z)) << world_shift) |
                                static_cast<uint16_t>(x);
        int32_t height = 0;
        if (sim::map::map_test_yard_cells(
                def,
                yard.data(),
                packed,
                0,
                &player,
                state.los.at(player.index).data(),
                state.rules.los_on != 0,
                0,
                height,
                state.env.map,
                state.env.footprint
            ) == 0)
            return std::nullopt;
        return height;
    };
    for (int32_t ring = nearest_ring; ring <= farthest_ring; ++ring)
        for (int32_t dz = -ring; dz <= ring; ++dz)
            for (int32_t dx = -ring; dx <= ring; ++dx) {
                if (std::abs(dx) != ring && std::abs(dz) != ring)
                    continue;
                const int32_t x = cell_x + dx - def.footprint_x / 2;
                const int32_t z = cell_z + dz - def.footprint_z / 2;
                const auto height = test(x, z);
                if (!height)
                    continue;
                const auto centre = [](int32_t cell, int32_t span) {
                    return ((cell << cell_shift) + (span << (cell_shift - 1))) << world_shift;
                };
                return sim::core::units::sim_place_unit(
                           state.env,
                           player.index,
                           def.id,
                           centre(x, def.footprint_x),
                           *height << world_shift,
                           centre(z, def.footprint_z),
                           1,
                           1,
                           0,
                           1,
                           0
                       ) != nullptr;
            }
    return false;
}

} // namespace

void BaseOffer::hear_host(std::string_view text) {
    const auto command = oa::netgame::parse_recorder_command(std::string(text).c_str()).command;
    if (command == RecorderCommand::base_file) {
        offered = !withdrawn;
    } else if (command == RecorderCommand::base_off) {
        offered = false;
        withdrawn = true;
    }
}

bool say_base_command(Setup& state, std::string_view text) {
    if (!available(state))
        return true;
    auto& offer = state.base_offer;
    if (state.room->host_seat() == state.game.local_seat)
        offer.hear_host(text);
    const auto command = oa::netgame::parse_recorder_command(std::string(text).c_str()).command;
    if (command != RecorderCommand::do_base)
        return true;
    const auto refuse = [&](const char* line) {
        ui::console::console_notice(state.commands.state, line);
        return false;
    };
    if (!offer.offered)
        return refuse("The host offers no base.");
    if (offer.built)
        return refuse("You have had your base.");
    auto& player = state.game.players[state.game.local_seat];
    const auto* monarch = monarch_of(state, player);
    const auto* base = monarch != nullptr ? base_for(state, *monarch) : nullptr;
    if (base == nullptr)
        return refuse("There is no base for your side.");
    offer.built = true;
    const int32_t cell_x = monarch->pos_x >> (world_shift + cell_shift);
    const int32_t cell_z = monarch->pos_z >> (world_shift + cell_shift);
    int32_t placed = 0;
    for (const char* building : base->buildings)
        if (const auto* unit = data::defs_units::find_by_unitname(&state.types, building))
            placed += place_near(state, player, unit->def, cell_x, cell_z) ? 1 : 0;
    *state.report << "Base of " << placed << " buildings for seat " << +player.index << " at tick "
                  << state.game.sim_tick << ".\n";
    return true;
}

void announce_base(Setup& state) {
    auto& offer = state.base_offer;
    if (offer.announced || !available(state))
        return;
    offer.announced = true;
    if (offer.offered && !offer.built)
        ui::console::console_notice(
            state.commands.state, "The host offers a base. Say .dobase to have yours built."
        );
}

} // namespace oa::kingdoms::app
