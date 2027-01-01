// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The calls of the `kingdoms` library. Every order and every record goes
// through the functions the built-in player uses, so a brain and the built-in
// player act on a match in the same way.
#include "brain_library.hpp"

#include "classic_kingdoms.hpp"
#include "match_setup.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/core/unit/motion.hpp"
#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/orders/build_queue.hpp"
#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/builder_tick.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_reach.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

namespace oa::kingdoms::app {
namespace {

using match_calls::Setup;
using oa::sim::brains::GameCall;
using oa::sim::brains::GameCallFrame;
namespace orders = sim::orders;

/// How many weapons a unit and a type have room for.
constexpr int32_t weapon_slots = 3;
/// The list of types a unit avoids with every weapon, after its three weapons.
constexpr int32_t avoid_always = 3;
/// The mission text that names the map's profile for computer players.
constexpr int32_t profile_text = 6;
constexpr const char* default_profile = "ai\\default.txt";

/// The commands that need more than a place: an attack counts the weapon to
/// use, and a build counts the type to make.
constexpr int32_t first_command = 1, attack_command = 3, build_command = 14;
/// The marks of an order kind that acts on a unit, at a place, on a feature,
/// or with a count.
constexpr uint32_t order_needs_more = 0xF00;

constexpr const char* no_unit = "is not a unit of this match";
constexpr const char* gone_unit = "is not a live unit";
constexpr const char* hidden_unit =
    "names a unit this seat does not see, which needs fullAwareness in the manifest";

/// The seat a call answers for, with what most calls read.
struct Caller {
    BrainSeat& seat;
    Setup& match;
    GameCallFrame& frame;

    Caller(void* context, GameCallFrame& passed)
        : seat(*static_cast<BrainSeat*>(context)), match(*seat.match), frame(passed) {}

    [[nodiscard]] KingdomsPlayer& player() const { return match.game.players[seat.seat]; }

    [[nodiscard]] sim::ai::knowledge::SeatHooks& hooks() const {
        return match.ai_hooks.at(seat.seat);
    }

    [[nodiscard]] orders::BuildSquadTable& table() const {
        return match.order_tables.at(seat.seat);
    }

    /// Reads a whole number inside a range.
    [[nodiscard]] bool within(int index, int64_t least, int64_t most, int32_t& value) const {
        int64_t whole = 0;
        if (!frame.integer(index, whole))
            return false;
        if (whole < least || whole > most)
            return frame.refuse_argument(index, "is out of range");
        value = static_cast<int32_t>(whole);
        return true;
    }

    /// Reads a unit slot, seen by the seat or not.
    [[nodiscard]] KingdomsUnit* any_unit(int index) const {
        int64_t slot = 0;
        if (!frame.integer(index, slot))
            return nullptr;
        if (slot < 0 || slot >= match.env.unit_count) {
            static_cast<void>(frame.refuse_argument(index, no_unit));
            return nullptr;
        }
        return &match.env.units[slot];
    }

    /// Whether the seat may read a unit: its own, one it sees, or any.
    [[nodiscard]] bool may_read(const KingdomsUnit& unit) const {
        return seat.full_awareness || unit.seat_byte == seat.seat ||
               match_calls::unit_in_sight(&match, player(), unit) != 0;
    }

    /// Reads a unit slot the seat may read.
    [[nodiscard]] KingdomsUnit* unit(int index) const {
        auto* found = any_unit(index);
        if (found == nullptr || may_read(*found))
            return found;
        static_cast<void>(frame.refuse_argument(index, hidden_unit));
        return nullptr;
    }

    /// Refuses a slot that holds no live unit. A unit that is dying holds its
    /// slot until the game takes it away.
    [[nodiscard]] KingdomsUnit* alive(int index, KingdomsUnit* found) const {
        if (found == nullptr || (found->flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
            return found;
        static_cast<void>(frame.refuse_argument(index, gone_unit));
        return nullptr;
    }

    /// Reads the slot of a live unit the seat may read.
    [[nodiscard]] KingdomsUnit* live_unit(int index) const { return alive(index, unit(index)); }

    /// Reads the slot of one of the seat's own live units.
    [[nodiscard]] KingdomsUnit* own_unit(int index) const { return alive(index, own_slot(index)); }

    /// Reads a slot the seat's units fill, whether or not one is there.
    [[nodiscard]] KingdomsUnit* own_slot(int index) const {
        auto* found = any_unit(index);
        if (found == nullptr)
            return nullptr;
        const auto slot = static_cast<uint32_t>(found - match.env.units);
        if (slot < player().units_begin || slot > player().units_end) {
            static_cast<void>(frame.refuse_argument(index, "is not a unit of this seat"));
            return nullptr;
        }
        return found;
    }

    /// Reads the number of a unit type. Type 0 is unused and refused.
    [[nodiscard]] const KingdomsUnitDef* type(int index) const {
        int32_t number = 0;
        if (!within(index, 1, static_cast<int64_t>(match.game.unit_def_count) - 1, number))
            return nullptr;
        return &match.env.defs[number];
    }

    /// Reads the number of a weapon. Weapon 0 is unused and refused.
    [[nodiscard]] const KingdomsWeapon* weapon(int index) const {
        int32_t number = 0;
        if (!within(index, 1, static_cast<int64_t>(match.weapons.size()) - 1, number))
            return nullptr;
        return &match.weapons[static_cast<std::size_t>(number)];
    }

    /// Reads a point, three coordinates in 16.16.
    [[nodiscard]] bool point(int index, sim::map::CellPoint& value) const {
        int32_t x = 0, y = 0, z = 0;
        if (!frame.word(index, x) || !frame.word(index + 1, y) || !frame.word(index + 2, z))
            return false;
        value = {x, y, z};
        return true;
    }

    /// Reads the number of one of the seat's squads.
    [[nodiscard]] orders::SquadState* squad(int index) const {
        int32_t number = 0;
        auto& rows = match.squads.at(seat.seat);
        if (!within(index, 0, static_cast<int64_t>(rows.size()) - 1, number))
            return nullptr;
        return &rows[static_cast<std::size_t>(number)];
    }

    /// The helper that holds a squad's wake tick, or null for a squad without one.
    [[nodiscard]] orders::BuildSquad* helper(const orders::SquadState& state) const {
        const auto& links = hooks().orders.sites.links;
        const auto number = static_cast<std::size_t>(&state - match.squads.at(seat.seat).data());
        const auto ref = table().squads[number];
        return ref == 0 ? nullptr : links.squad_at(links.context, ref);
    }

    /// Reads the number of a unit type in the seat's tables.
    [[nodiscard]] bool row(int index, std::size_t& value) const {
        int32_t number = 0;
        if (!within(index, 0, static_cast<int64_t>(match.game.unit_def_count) - 1, number))
            return false;
        value = static_cast<std::size_t>(number);
        return true;
    }

    /// The seat's tables, one row for every unit type.
    [[nodiscard]] SeatPictureStorage& rows() const { return match.picture_storage.at(seat.seat); }

    void give_unit(const KingdomsUnit* unit) const {
        if (unit == nullptr)
            frame.give_nothing();
        else
            frame.give(unit - match.env.units);
    }

    void give_reference(oa_ref32 reference) const {
        if (reference == 0)
            frame.give_nothing();
        else
            frame.give(reference);
    }
};

/// Zero, or a number no comparison holds for, counts as finished.
bool finished_build(const KingdomsUnit& unit) {
    const float left = unit.build_remaining;
    return !(left < 0.0F) && !(left > 0.0F);
}

/// The length of a text that fills its field when it has no end mark.
template <std::size_t Size>
std::size_t text_length(const char (&text)[Size]) {
    return static_cast<std::size_t>(std::find(text, text + Size, '\0') - text);
}

int32_t pack_cells(int32_t x, int32_t z) {
    return static_cast<int32_t>(
        (static_cast<uint32_t>(z) << 16) | (static_cast<uint32_t>(x) & 0xFFFFU)
    );
}

enum class UnitCall : int32_t {
    flags,
    type,
    seat,
    activity,
    x,
    y,
    z,
    heading,
    health,
    mana,
    max_mana,
    finished,
    building,
    follows,
    carrier,
    mobile,
    has_class,
    motion_marks,
    speed,
    squad,
    seen,
    cell,
    footprint,
    order,
    weapon,
    attached,
    target,
};

/// Answers one question about one unit.
bool ask_unit(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    if (static_cast<UnitCall>(code) == UnitCall::seen) {
        const auto* unit = caller.any_unit(1);
        if (unit == nullptr)
            return false;
        frame.give_flag(match_calls::unit_in_sight(&match, caller.player(), *unit) != 0);
        return true;
    }
    auto* unit = caller.unit(1);
    if (unit == nullptr)
        return false;
    const auto motion = [&]() -> const sim::movement::Motion* {
        return unit->motion == 0 ? nullptr : &match.motions.at(unit->motion - 1);
    };
    switch (static_cast<UnitCall>(code)) {
    case UnitCall::flags:
        frame.give(unit->flags);
        return true;
    case UnitCall::type:
        frame.give(unit->type_index);
        return true;
    case UnitCall::seat:
        frame.give(unit->seat_byte);
        return true;
    case UnitCall::activity:
        frame.give(unit->activity);
        return true;
    case UnitCall::x:
        frame.give(unit->pos_x);
        return true;
    case UnitCall::y:
        frame.give(unit->pos_y);
        return true;
    case UnitCall::z:
        frame.give(unit->pos_z);
        return true;
    case UnitCall::heading:
        frame.give(unit->heading);
        return true;
    case UnitCall::health:
        frame.give(unit->health);
        return true;
    case UnitCall::mana:
        frame.give_number(static_cast<double>(unit->mana_current));
        return true;
    case UnitCall::max_mana:
        frame.give_number(static_cast<double>(unit->mana_max));
        return true;
    case UnitCall::finished:
        frame.give_flag(finished_build(*unit));
        return true;
    case UnitCall::building:
        frame.give_flag(unit->build_remaining > 0.0F);
        return true;
    case UnitCall::follows:
        frame.give_flag(unit->occupy_follow != 0);
        return true;
    case UnitCall::carrier:
        caller.give_unit(
            unit->carrier == 0 ? nullptr : match.pieces.hooks.unit_for_ref(&match, unit->carrier)
        );
        return true;
    case UnitCall::mobile:
        frame.give_flag(unit->motion != 0);
        return true;
    case UnitCall::has_class:
        frame.give_flag(motion() != nullptr && motion()->movement_class != 0);
        return true;
    case UnitCall::motion_marks:
        frame.give(motion() != nullptr ? motion()->flags : 0);
        return true;
    case UnitCall::speed:
        frame.give(motion() != nullptr ? motion()->speed : 0);
        return true;
    case UnitCall::squad:
        frame.give(static_cast<int32_t>(unit->squad_index));
        return true;
    case UnitCall::cell:
        frame.give(unit->cell[0]);
        frame.give(unit->cell[1]);
        return true;
    case UnitCall::footprint:
        frame.give(unit->footprint_x);
        frame.give(unit->footprint_z);
        return true;
    case UnitCall::order: {
        int32_t behind = 0;
        if (!frame.absent(2) && !caller.within(2, 0, INT32_MAX, behind))
            return false;
        const auto& sites = caller.hooks().orders.sites;
        const orders::KingdomsOrder* order =
            unit->node_list == 0 ? nullptr : sites.order_at(sites.context, unit->node_list);
        while (order != nullptr && behind > 0) {
            order = order->next == 0 ? nullptr : sites.order_at(sites.context, order->next);
            --behind;
        }
        if (order == nullptr) {
            frame.give_nothing();
            return true;
        }
        frame.give(order->kind);
        frame.give(order->marks);
        caller.give_unit(
            order->target == 0 ? nullptr : sites.links.unit_at(sites.links.context, order->target)
        );
        frame.give(order->pos_x);
        frame.give(order->pos_z);
        frame.give(order->count);
        return true;
    }
    case UnitCall::weapon:
    case UnitCall::attached:
    case UnitCall::target: {
        int32_t slot = 0;
        if (!caller.within(2, 0, weapon_slots - 1, slot))
            return false;
        const auto& held = unit->weapons[slot];
        if (static_cast<UnitCall>(code) == UnitCall::weapon)
            caller.give_reference(held.weapon);
        else if (static_cast<UnitCall>(code) == UnitCall::attached)
            frame.give_flag((held.flags & OA_KINGDOMS_SLOT_ATTACHED) != 0);
        else
            caller.give_unit(caller.hooks().orders.current_target(&match, *unit, slot));
        return true;
    }
    case UnitCall::seen:
        break;
    }
    return frame.refuse("this build has no such call");
}

enum class TypeCall : int32_t {
    name,
    side,
    traits,
    capabilities,
    specials,
    footprint,
    max_damage,
    sight,
    cost,
    build_distance,
    shallowest,
    structure,
    choices,
    has_menu,
    turn_rate,
    road_scale,
    water_scale,
    on_sacred_site,
    menu,
    weapon,
    avoids,
    find,
    in_category,
    downloadable,
    profile,
};

/// Finds the unit types a profile line names.
bool find_types(const Caller& caller, TypeCall code) {
    auto& frame = caller.frame;
    auto& match = caller.match;
    std::string_view text;
    if (!frame.text(1, text))
        return false;
    const std::string name(text);
    ui::console::UnitMask mask{};
    const bool single = data::defs_units::defs_or_name_into_bitset(
        mask.word, name.c_str(), match.types, match.active_types.categories
    );
    const auto count = static_cast<uint32_t>(match.game.unit_def_count);
    if (code == TypeCall::find) {
        if (single) {
            for (uint32_t index = 0; index < count; ++index) {
                if (match_calls::profile_member(mask, index)) {
                    frame.give(index);
                    return true;
                }
            }
        }
        frame.give_nothing();
        return true;
    }
    frame.give_list(0);
    for (uint32_t index = 0; !single && index < count; ++index)
        if (match_calls::profile_member(mask, index))
            frame.add(index);
    return true;
}

/// Answers one question about one unit type.
bool ask_type(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    const auto call = static_cast<TypeCall>(code);
    if (call == TypeCall::find || call == TypeCall::in_category)
        return find_types(caller, call);
    const auto* def = caller.type(1);
    if (def == nullptr)
        return false;
    const auto& assets = match.types.units.at(def->id).assets;
    switch (call) {
    case TypeCall::name:
        frame.give_text({def->unitname, text_length(def->unitname)});
        return true;
    case TypeCall::side:
        frame.give_text(assets.side.c_str());
        return true;
    case TypeCall::traits:
        frame.give(def->trait_flags);
        return true;
    case TypeCall::capabilities:
        frame.give(def->capability_flags);
        return true;
    case TypeCall::specials:
        frame.give(def->special_flags);
        return true;
    case TypeCall::footprint:
        frame.give(def->footprint_x);
        frame.give(def->footprint_z);
        return true;
    case TypeCall::max_damage:
        frame.give(def->max_damage);
        return true;
    case TypeCall::sight:
        frame.give(def->sight_distance);
        return true;
    case TypeCall::cost:
        frame.give_number(static_cast<double>(def->build_cost));
        return true;
    case TypeCall::build_distance:
        frame.give(def->build_distance);
        return true;
    case TypeCall::shallowest:
        frame.give(def->min_water_depth);
        return true;
    case TypeCall::structure:
        frame.give_flag(def->bmcode == 0);
        return true;
    case TypeCall::choices:
        frame.give(static_cast<int32_t>(def->build_list_a));
        return true;
    case TypeCall::has_menu:
        frame.give_flag(def->build_list_b != 0);
        return true;
    case TypeCall::turn_rate:
        frame.give(def->turn_rate);
        return true;
    case TypeCall::road_scale:
        frame.give(def->road_multiplier);
        return true;
    case TypeCall::water_scale:
        frame.give(def->water_multiplier);
        return true;
    case TypeCall::on_sacred_site:
        frame.give_flag(
            !assets.yard.empty() && (assets.yard.front() & sim::map::yard_sacred_site) != 0
        );
        return true;
    case TypeCall::menu: {
        const auto entries = static_cast<int32_t>(def->build_list_a);
        frame.give_list(entries);
        if (entries > 0) {
            const auto menu = match_calls::build_menu(&match, *def);
            for (int32_t at = 0; at < entries; ++at)
                frame.add(menu.data()[at]);
        }
        return true;
    }
    case TypeCall::weapon: {
        int32_t slot = 0;
        if (!caller.within(2, 0, weapon_slots - 1, slot))
            return false;
        caller.give_reference(sim::combat::slot_reference(*def, static_cast<uint8_t>(slot)));
        return true;
    }
    case TypeCall::avoids: {
        int32_t list = 0;
        if (!caller.within(2, 0, avoid_always, list))
            return false;
        const auto* other = caller.type(3);
        if (other == nullptr)
            return false;
        const auto link = list == avoid_always
                              ? def->no_target
                              : orders::bad_target_table(*def, static_cast<uint32_t>(list));
        const auto& words = match.active_types.categories.masks.at(link - 1);
        frame.give_flag(
            orders::category_contains(
                {words.data(), static_cast<uint32_t>(words.size())},
                static_cast<uint16_t>(other - match.env.defs)
            )
        );
        return true;
    }
    case TypeCall::downloadable:
        frame.give_flag((def->trait_flags & OA_KINGDOMS_TRAIT_DOWNLOADABLE) != 0);
        return true;
    case TypeCall::profile:
        frame.give_text({def->ai_weight, text_length(def->ai_weight)});
        return true;
    case TypeCall::find:
    case TypeCall::in_category:
        break;
    }
    return frame.refuse("this build has no such call");
}

enum class WeaponCall : int32_t {
    flags,
    range,
    area,
    damage,
    reload,
    melee,
    stones,
    freezes,
    captures,
    damage_to,
    shot_cost,
};

/// Answers one question about one weapon.
bool ask_weapon(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    const auto* weapon = caller.weapon(1);
    if (weapon == nullptr)
        return false;
    switch (static_cast<WeaponCall>(code)) {
    case WeaponCall::flags:
        frame.give(weapon->flags);
        return true;
    case WeaponCall::range:
        frame.give(weapon->range);
        return true;
    case WeaponCall::area:
        frame.give(weapon->area_of_effect);
        return true;
    case WeaponCall::damage:
        frame.give(weapon->damage_default);
        return true;
    case WeaponCall::reload:
        frame.give(weapon->reload_time);
        return true;
    case WeaponCall::melee:
        frame.give_flag(match_calls::melee_query(&match, *weapon) != 0);
        return true;
    case WeaponCall::stones:
        frame.give_flag(match_calls::stone_query(&match, *weapon) != 0);
        return true;
    case WeaponCall::freezes:
        frame.give_flag(match_calls::freeze_query(&match, *weapon) != 0);
        return true;
    case WeaponCall::captures:
        frame.give_flag(match_calls::mind_query(&match, *weapon) != 0);
        return true;
    case WeaponCall::damage_to: {
        const auto* target = caller.live_unit(2);
        if (target == nullptr)
            return false;
        frame.give(match_calls::spell_damage(&match, *weapon, *target));
        return true;
    }
    case WeaponCall::shot_cost: {
        const auto* unit = caller.live_unit(2);
        if (unit == nullptr)
            return false;
        frame.give_number(
            static_cast<double>(caller.hooks().orders.mana_cost(&match, *weapon, *unit))
        );
        return true;
    }
    }
    return frame.refuse("this build has no such call");
}

enum class SeatCall : int32_t {
    index,
    first_unit,
    last_unit,
    unit_count,
    allied,
    player,
    pace,
    mana,
    setup_mana,
    start_site,
    gathering_tick,
};

/// The seat's mana: produced and requested each second, held, and the most.
std::array<double, 4> mana_of(const Setup& match, uint8_t seat) {
    const auto& pool = match.pools.at(seat);
    return {
        sim::economy::pool::sim_sum_sample_column_1(pool),
        sim::economy::pool::sim_sum_sample_column_2(pool),
        static_cast<double>(pool.level),
        static_cast<double>(pool.cap)
    };
}

/// Answers one question about the seat, or about a player's place in the match.
bool ask_seat(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    const auto& player = caller.player();
    switch (static_cast<SeatCall>(code)) {
    case SeatCall::index:
        frame.give(player.index);
        return true;
    case SeatCall::first_unit:
        frame.give(player.units_begin);
        return true;
    case SeatCall::last_unit:
        frame.give(player.units_end);
        return true;
    case SeatCall::unit_count:
        // The record's word counts the player's units, not what it may have.
        frame.give(player.unit_limit);
        return true;
    case SeatCall::allied: {
        int32_t other = 0;
        if (!caller.within(1, 0, OA_KINGDOMS_PLAYER_RECORD_COUNT - 1, other))
            return false;
        frame.give_flag(seat_counts_ally(player, static_cast<uint32_t>(other)));
        return true;
    }
    case SeatCall::player: {
        int32_t other = 0;
        if (!caller.within(1, 0, OA_KINGDOMS_PLAYER_COUNT - 1, other))
            return false;
        const auto& row = match.game.players[other];
        frame.give_flag(row.occupied != 0);
        frame.give(row.status);
        frame.give(row.index);
        frame.give(row.unit_limit);
        frame.give(row.units_begin);
        frame.give(row.units_end);
        return true;
    }
    case SeatCall::pace:
        frame.give_number(static_cast<double>(match.pools.at(caller.seat.seat).ratio));
        return true;
    case SeatCall::mana:
        for (const double value : mana_of(match, caller.seat.seat))
            frame.give_number(value);
        return true;
    case SeatCall::setup_mana:
        for (const double value : caller.seat.opening_mana)
            frame.give_number(value);
        return true;
    case SeatCall::start_site:
        frame.give(player.roster_flag);
        return true;
    case SeatCall::gathering_tick:
        frame.give(caller.hooks().formation_ready_tick);
        return true;
    }
    return frame.refuse("this build has no such call");
}

enum class MatchCall : int32_t {
    tick,
    last_unit,
    type_count,
    units_per_player,
    unit_modulus,
    kind,
    computer_seats,
    profile,
    restored,
};

/// Answers one question about the match.
bool ask_match(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    auto& game = match.game;
    switch (static_cast<MatchCall>(code)) {
    case MatchCall::tick:
        frame.give(game.sim_tick);
        return true;
    case MatchCall::last_unit:
        frame.give(match.env.map.units_end - match.env.units);
        return true;
    case MatchCall::type_count:
        frame.give(game.unit_def_count);
        return true;
    case MatchCall::units_per_player:
        frame.give(static_cast<uint16_t>(game.units_per_player));
        return true;
    case MatchCall::unit_modulus:
        frame.give(caller.hooks().units_per_player);
        return true;
    case MatchCall::kind:
        frame.give(caller.hooks().mission_kind);
        return true;
    case MatchCall::computer_seats: {
        int32_t seats = 0;
        for (int index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index)
            if (game.players[index].occupied != 0 &&
                game.players[index].status == sim::core::tick::seat_mode_remote)
                ++seats;
        frame.give(seats);
        return true;
    }
    case MatchCall::profile: {
        auto& hooks = match.load.profile;
        int32_t size = 0;
        const char* text = hooks.load_file(
            hooks.context, hooks.mission_string(hooks.context, game.mission, profile_text), size
        );
        if (text == nullptr)
            text = hooks.load_file(hooks.context, default_profile, size);
        if (text == nullptr)
            frame.give_text({});
        else
            frame.give_text({text, static_cast<std::size_t>(size)});
        match.profile_file.reset();
        return true;
    }
    case MatchCall::restored:
        frame.give_flag(match.resume_loaded);
        return true;
    }
    return frame.refuse("this build has no such call");
}

enum class SquadCall : int32_t {
    size,
    member,
    members,
    value,
    set_value,
    wake,
    set_wake,
    assign,
    set_engaged,
};

/// Reads and moves the seat's squads.
bool ask_squad(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    const auto call = static_cast<SquadCall>(code);
    if (call == SquadCall::assign) {
        auto* unit = caller.own_unit(1);
        int32_t number = 0;
        const auto last = static_cast<int64_t>(match.squads.at(caller.seat.seat).size()) - 1;
        if (unit == nullptr || !caller.within(2, -1, last, number))
            return false;
        caller.hooks().orders.assign_squad(&match, *unit, number);
        return true;
    }
    auto* squad = caller.squad(1);
    if (squad == nullptr)
        return false;
    const auto member = [&](int32_t index) -> const KingdomsUnit* {
        const auto& links = caller.hooks().orders.sites.links;
        const auto entry = squad->units_begin +
                           static_cast<uint32_t>(index) * static_cast<uint32_t>(sizeof(oa_ref32));
        return links.unit_at(links.context, links.list_entry(links.context, entry));
    };
    const int32_t size = orders::squad_list_count(*squad);
    switch (call) {
    case SquadCall::size:
        frame.give(size);
        return true;
    case SquadCall::member: {
        int32_t index = 0;
        if (!caller.within(2, 1, INT32_MAX, index))
            return false;
        caller.give_unit(index > size ? nullptr : member(index - 1));
        return true;
    }
    case SquadCall::members:
        frame.give_list(size);
        for (int32_t index = 0; index < size; ++index)
            frame.add(member(index) - match.env.units);
        return true;
    case SquadCall::value:
    case SquadCall::set_value: {
        int32_t index = 0;
        if (!caller.within(2, 0, orders::squad_value_count - 1, index))
            return false;
        if (call == SquadCall::value) {
            frame.give(squad->values[index]);
            return true;
        }
        int32_t value = 0;
        if (!frame.word(3, value))
            return false;
        squad->values[index] = value;
        return true;
    }
    case SquadCall::wake:
        if (const auto* helper = caller.helper(*squad); helper != nullptr)
            frame.give(helper->wake_tick);
        else
            frame.give_nothing();
        return true;
    case SquadCall::set_wake: {
        int32_t tick = 0;
        if (!frame.word(2, tick))
            return false;
        auto* helper = caller.helper(*squad);
        if (helper == nullptr)
            return frame.refuse_argument(1, "is a squad that is never woken");
        helper->wake_tick = static_cast<uint32_t>(tick);
        return true;
    }
    case SquadCall::set_engaged: {
        int32_t value = 0;
        if (!caller.within(2, 0, 1, value))
            return false;
        match_calls::set_squad_formation(&match, &caller.player(), squad->number, value);
        return true;
    }
    case SquadCall::assign:
        break;
    }
    return frame.refuse("this build has no such call");
}

enum class ScheduleCall : int32_t {
    countdown,
    set_countdown,
    opened,
    set_opened,
    ready_tick,
    set_ready_tick,
    cursor,
    set_cursor,
    works_gates,
};

/// Reads and writes the seat's countdowns and the place of its walk.
bool ask_schedule(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& table = caller.table();
    const auto pool = caller.match.game.unit_array_begin;
    int32_t value = 0;
    switch (static_cast<ScheduleCall>(code)) {
    case ScheduleCall::countdown:
        frame.give(static_cast<int32_t>(table.order_countdown));
        return true;
    case ScheduleCall::set_countdown:
        if (!frame.word(1, value))
            return false;
        table.order_countdown = static_cast<uint32_t>(value);
        return true;
    case ScheduleCall::opened:
        frame.give_flag(table.opening_done != 0);
        return true;
    case ScheduleCall::set_opened:
        table.opening_done = frame.flag(1) ? 1 : 0;
        return true;
    case ScheduleCall::ready_tick:
        frame.give(table.ready_tick);
        return true;
    case ScheduleCall::set_ready_tick:
        if (!frame.word(1, value))
            return false;
        table.ready_tick = static_cast<uint32_t>(value);
        return true;
    case ScheduleCall::cursor:
        frame.give((table.cursor - pool) / sizeof(KingdomsUnit));
        return true;
    case ScheduleCall::set_cursor:
        if (caller.own_slot(1) == nullptr || !frame.word(1, value))
            return false;
        table.cursor =
            pool + static_cast<oa_ref32>(value) * static_cast<oa_ref32>(sizeof(KingdomsUnit));
        return true;
    case ScheduleCall::works_gates:
        frame.give_flag(
            orders::sim_activate_gate(
                table, caller.hooks().readiness, caller.hooks().orders.sites.links
            ) != 0
        );
        return true;
    }
    return frame.refuse("this build has no such call");
}

enum class TableCall : int32_t {
    percent,
    set_percent,
    limit,
    set_limit,
    priority,
    set_priority,
    pull,
    counts,
    total,
};

/// Reads and writes the seat's tables, which have a row for every unit type.
bool ask_table(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& rows = caller.rows();
    const auto call = static_cast<TableCall>(code);
    if (call == TableCall::total) {
        frame.give(rows.search.pending);
        return true;
    }
    std::size_t row = 0;
    if (!caller.row(1, row))
        return false;
    int32_t value = 0;
    switch (call) {
    case TableCall::percent:
        frame.give(rows.weight_percent[row]);
        frame.give_flag(rows.weight_locked[row] == 1);
        return true;
    case TableCall::set_percent:
        if (!caller.within(2, 0, UINT8_MAX, value))
            return false;
        rows.weight_percent[row] = static_cast<uint8_t>(value);
        rows.weight_locked[row] = frame.flag(3) ? 1 : 0;
        return true;
    case TableCall::limit:
        frame.give(static_cast<int32_t>(rows.limits[row]));
        frame.give_flag(rows.limit_locked[row] == 1);
        return true;
    case TableCall::set_limit:
        if (!frame.word(2, value))
            return false;
        rows.limits[row] = static_cast<uint32_t>(value);
        rows.limit_locked[row] = frame.flag(3) ? 1 : 0;
        return true;
    case TableCall::priority:
        frame.give(static_cast<int8_t>(rows.priorities[row]));
        return true;
    case TableCall::set_priority: {
        int32_t score = 0;
        if (!caller.within(2, INT8_MIN, INT8_MAX, value) ||
            !caller.within(3, INT8_MIN, INT8_MAX, score))
            return false;
        rows.priorities[row] = static_cast<uint8_t>(value);
        rows.scores[row] = static_cast<uint8_t>(score);
        return true;
    }
    case TableCall::pull:
        frame.give(static_cast<int8_t>(rows.base_weights[row]));
        return true;
    case TableCall::counts:
        frame.give(static_cast<int16_t>(rows.live[row]));
        frame.give(static_cast<int16_t>(rows.finished[row]));
        return true;
    case TableCall::total:
        break;
    }
    return frame.refuse("this build has no such call");
}

enum class GridCall : int32_t { read, set };

/// Reads and writes the grids the seat lays its buildings out on.
bool ask_grid(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& search = caller.rows().search;
    auto& grid = frame.flag(1) ? search.water_grid : search.land_grid;
    if (static_cast<GridCall>(code) == GridCall::read) {
        frame.give(grid.step_x);
        frame.give(grid.step_z);
        frame.give(grid.phase_x);
        frame.give(grid.phase_z);
        frame.give(grid.margin);
        return true;
    }
    std::array<int32_t, 5> values{};
    for (std::size_t index = 0; index < values.size(); ++index)
        if (!caller.within(static_cast<int>(index) + 2, INT16_MIN, INT16_MAX, values[index]))
            return false;
    if (values[0] < 1 || values[1] < 1)
        return frame.refuse("a grid's steps must be positive");
    grid.step_x = static_cast<int16_t>(values[0]);
    grid.step_z = static_cast<int16_t>(values[1]);
    grid.phase_x = static_cast<int16_t>(values[2]);
    grid.phase_z = static_cast<int16_t>(values[3]);
    grid.margin = values[4];
    return true;
}

enum class PictureCall : int32_t { drawn_at, enemies, marked, allies, targeting, middle };

/// Reads the picture of the map the seat's record holds.
bool ask_picture(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    const auto& rows = caller.rows();
    const auto* picture = caller.match.build_pictures.at(caller.seat.seat);
    if (picture == nullptr)
        return frame.refuse("the seat has no picture yet");
    const auto give = [&](const orders::NearbyUnitList& list) {
        frame.give_list(list.count);
        for (int32_t index = 0; index < list.count; ++index)
            frame.add(list.units[index] - caller.match.env.units);
        return true;
    };
    switch (static_cast<PictureCall>(code)) {
    case PictureCall::drawn_at:
        frame.give(static_cast<uint32_t>(rows.search.before_patrol));
        return true;
    case PictureCall::enemies:
        return give(picture->primary);
    case PictureCall::marked:
        return give(picture->second);
    case PictureCall::allies:
        return give(picture->third);
    case PictureCall::targeting:
        frame.give_flag(picture->second_list_flag != 0);
        return true;
    case PictureCall::middle:
        frame.give(picture->anchor.x);
        frame.give(picture->anchor.y);
        frame.give(picture->anchor.z);
        return true;
    }
    return frame.refuse("this build has no such call");
}

enum class MapCall : int32_t {
    size,
    fits,
    on_sacred_site,
    reaches,
    distance,
    heading,
    marks,
    unit_at,
};

/// Answers one question about the ground.
bool ask_map(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    const auto& game = match.game;
    const auto call = static_cast<MapCall>(code);
    const auto cell = [&](int index, int32_t& x, int32_t& z) {
        return caller.within(index, INT16_MIN, INT16_MAX, x) &&
               caller.within(index + 1, INT16_MIN, INT16_MAX, z);
    };
    switch (call) {
    case MapCall::size:
        frame.give(game.map_pixels_x);
        frame.give(game.map_pixels_y);
        return true;
    case MapCall::fits: {
        const auto* def = caller.type(1);
        int32_t slot = 0, x = 0, z = 0;
        if (def == nullptr || !caller.within(2, 0, match.env.unit_count - 1, slot) ||
            !cell(3, x, z))
            return false;
        const auto& yard = match.types.units.at(def->id).assets.yard;
        const uint8_t* cells = frame.flag(5) || yard.empty() ? nullptr : yard.data();
        if (def->bmcode == 0 && cells == nullptr)
            return frame.refuse_argument(1, "is a building, which has to fit by its yard map");
        int32_t height = 0;
        frame.give_flag(
            sim::map::map_test_move_cells(
                *def,
                cells,
                static_cast<uint16_t>(slot),
                static_cast<uint32_t>(pack_cells(x, z)),
                1,
                0,
                height,
                match.env.map,
                match.env.footprint
            ) != 0
        );
        return true;
    }
    case MapCall::on_sacred_site: {
        int32_t x = 0, z = 0, across = 0, down = 0;
        if (!cell(1, x, z) || !caller.within(3, 0, UINT8_MAX, across) ||
            !caller.within(4, 0, UINT8_MAX, down))
            return false;
        // Only the cells of the map are asked: none beyond its edge is sacred.
        const int32_t right = std::min(x + across, static_cast<int32_t>(game.map_tiles_x));
        const int32_t bottom = std::min(z + down, static_cast<int32_t>(game.map_tiles_y));
        bool found = false;
        for (int32_t row = std::max(z, 0); row < bottom && !found; ++row)
            for (int32_t column = std::max(x, 0); column < right && !found; ++column)
                found = sim::map::map_cell_is_sacred(match.env.map, column, row);
        frame.give_flag(found);
        return true;
    }
    case MapCall::reaches: {
        const auto* unit = caller.own_unit(1);
        std::array<int32_t, 8> at{};
        if (unit == nullptr)
            return false;
        for (std::size_t index = 0; index < at.size(); ++index) {
            // The cells of the first rectangle are walked one by one.
            const bool walked = index == 2 || index == 3;
            if (!caller.within(
                    static_cast<int>(index) + 2,
                    walked ? 0 : INT16_MIN,
                    walked ? UINT8_MAX : INT16_MAX,
                    at[index]
                ))
                return false;
        }
        if (unit->motion == 0)
            return frame.refuse_argument(1, "is a unit that does not move");
        if (match.motions.at(unit->motion - 1).movement_class == 0) {
            frame.give_flag(true);
            return true;
        }
        constexpr int32_t test_marks = 1;
        frame.give_flag(
            caller.hooks().orders.probe_placement(
                &match,
                *unit,
                pack_cells(at[0], at[1]),
                pack_cells(at[2], at[3]),
                pack_cells(at[4], at[5]),
                pack_cells(at[6], at[7]),
                test_marks,
                frame.flag(10) ? 1 : 0
            ) != 0
        );
        return true;
    }
    case MapCall::distance: {
        int32_t x = 0, z = 0;
        if (!frame.word(1, x) || !frame.word(2, z))
            return false;
        frame.give(static_cast<int32_t>(oa::base::game_math::distance(x, z)));
        return true;
    }
    case MapCall::heading: {
        std::array<int32_t, 4> at{};
        for (std::size_t index = 0; index < at.size(); ++index)
            if (!frame.word(static_cast<int>(index) + 1, at[index]))
                return false;
        frame.give(sim::movement::sim_heading_between_points({at[0], 0, at[1]}, {at[2], 0, at[3]}));
        return true;
    }
    case MapCall::marks:
    case MapCall::unit_at: {
        int32_t x = 0, z = 0;
        if (!cell(1, x, z))
            return false;
        const auto count =
            static_cast<std::size_t>(game.map_tiles_x) * static_cast<std::size_t>(game.map_tiles_y);
        const auto* plot = sim::map::map_plot_cell(game, {match.env.map.plots, count}, x, z);
        if (call == MapCall::marks) {
            frame.give(plot == nullptr ? 0 : plot->marks);
            return true;
        }
        const uint16_t slot = plot == nullptr ? 0 : plot->ground_unit;
        if (slot == 0 || slot >= match.env.unit_count || !caller.may_read(match.env.units[slot])) {
            frame.give_nothing();
            return true;
        }
        frame.give(slot);
        return true;
    }
    }
    return frame.refuse("this build has no such call");
}

enum class PlaceCall : int32_t { count, cell, grouped, group };

/// Answers one question about the start sites and the sacred sites.
bool ask_site(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    const auto call = static_cast<PlaceCall>(code);
    const auto tables = match.builder_sites();
    const auto lists = [&](const KingdomsUnit& unit) {
        return unit.motion == 0
                   ? nullptr
                   : match.builders.at(caller.seat.seat).motion_site_lists(&match, unit);
    };
    if (call == PlaceCall::grouped || call == PlaceCall::group) {
        const auto* unit = caller.own_unit(1);
        if (unit == nullptr)
            return false;
        const auto* groups = lists(*unit);
        if (call == PlaceCall::grouped) {
            frame.give_flag(groups != nullptr);
            return true;
        }
        int32_t index = 0;
        if (!caller.within(3, INT32_MIN, INT32_MAX, index))
            return false;
        if (groups == nullptr) {
            frame.give_nothing();
            return true;
        }
        const auto rows = frame.flag(2) ? groups->alternate : groups->primary;
        if (index < 0 || static_cast<std::size_t>(index) >= rows.size())
            return frame.refuse_argument(3, "is not a site of this map");
        frame.give(rows[static_cast<std::size_t>(index)].centre);
        return true;
    }
    const auto& sites = frame.flag(1) ? tables.alternate : tables.primary;
    const auto count = sites.begin == nullptr ? 0 : sites.end - sites.begin;
    if (call == PlaceCall::count) {
        frame.give(count);
        return true;
    }
    int32_t index = 0;
    if (!caller.within(2, INT32_MIN, INT32_MAX, index))
        return false;
    if (index < 0 || index >= count || sites.begin[index].live == 0) {
        frame.give_nothing();
        return true;
    }
    const auto tile = sites.begin[index].tile;
    frame.give(tile.column);
    frame.give(tile.row);
    return true;
}

enum class OrderCall : int32_t {
    choose,
    issue,
    drop,
    train,
    squad,
    perform,
    kind,
    code,
    reach,
};

/// The kind of order the game gives a unit for a command at a place, or 0.
uint8_t chosen_kind(
    const Caller& caller, uint32_t command, KingdomsUnit& unit, const sim::map::CellPoint& point
) {
    const auto& sites = caller.hooks().orders.sites;
    return orders::sim_choose_order_script(
        *sites.choice,
        caller.match.game,
        sites.choice_view,
        sites.assist,
        command,
        unit,
        nullptr,
        &point,
        0
    );
}

/// Whether a type is on a unit's build menu.
bool on_menu(const Caller& caller, const KingdomsUnit& unit, int32_t type) {
    const auto menu =
        match_calls::build_menu(&caller.match, caller.match.env.defs[unit.type_index]);
    return std::ranges::find(menu, type) != menu.end();
}

/// Whether a unit can carry out a command with this count: an attack needs a
/// weapon the unit holds, and a build a type on its menu.
bool count_serves(const Caller& caller, uint32_t command, const KingdomsUnit& unit, int32_t count) {
    // The game reads the low byte of a command.
    switch (command & UINT8_MAX) {
    case attack_command:
        return count >= 0 && count < weapon_slots && unit.weapons[count].weapon != 0;
    case build_command:
        return on_menu(caller, unit, count);
    default:
        return true;
    }
}

/// Chooses, gives and drops the orders of the seat's own units.
bool ask_order(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    const auto call = static_cast<OrderCall>(code);
    switch (call) {
    case OrderCall::choose: {
        int32_t command = 0;
        if (!caller.within(1, 0, INT32_MAX, command))
            return false;
        auto* unit = caller.own_unit(2);
        sim::map::CellPoint point{};
        if (unit == nullptr || !caller.point(3, point))
            return false;
        frame.give(chosen_kind(caller, static_cast<uint32_t>(command), *unit, point));
        return true;
    }
    case OrderCall::issue: {
        int32_t script = 0, count = 0, extra = 0;
        if (!caller.within(1, 1, UINT8_MAX, script))
            return false;
        if (match.labels.script_at(static_cast<uint8_t>(script)) == nullptr)
            return frame.refuse_argument(1, "is not an order of this game");
        auto* unit = caller.own_unit(3);
        sim::map::CellPoint point{};
        if (unit == nullptr || !caller.point(4, point) || !frame.word(7, count) ||
            !frame.word(8, extra))
            return false;
        bool given = false;
        for (uint32_t command = first_command; command <= build_command; ++command) {
            if (chosen_kind(caller, command, *unit, point) != script)
                continue;
            if (!count_serves(caller, command, *unit, count))
                return frame.refuse_argument(7, "is not a weapon or a type this unit has");
            given = true;
        }
        if (!given)
            return frame.refuse_argument(1, "is not an order for this unit at this place");
        match_calls::issue_match_order(
            &match,
            static_cast<uint8_t>(script),
            frame.flag(2) ? 1 : 0,
            *unit,
            nullptr,
            &point,
            count,
            extra,
            0,
            0,
            nullptr,
            nullptr
        );
        return true;
    }
    case OrderCall::drop: {
        auto* unit = caller.own_unit(1);
        if (unit == nullptr)
            return false;
        orders::sim_drop_order_pieces(*unit, 0, match.pieces);
        return true;
    }
    case OrderCall::train: {
        auto* unit = caller.own_unit(1);
        const auto* def = unit == nullptr ? nullptr : caller.type(2);
        if (def == nullptr)
            return false;
        if (unit->motion != 0 || !finished_build(*unit))
            return frame.refuse_argument(1, "is not a finished building");
        if (!on_menu(caller, *unit, static_cast<int32_t>(def - match.env.defs)))
            return frame.refuse_argument(2, "is not on the build menu of this building");
        orders::sim_issue_build_by_name(
            def->unitname, *unit, 1, match.game, match.pieces, match.named_build
        );
        return true;
    }
    case OrderCall::squad: {
        const auto* squad = caller.squad(1);
        int32_t command = 0, count = 0, extra = 0;
        sim::map::CellPoint point{};
        if (squad == nullptr || !caller.within(2, 0, INT32_MAX, command) ||
            !caller.point(3, point) || !frame.word(6, count) || !frame.word(7, extra))
            return false;
        const auto& player = caller.player();
        for (uint32_t slot = player.units_begin; slot <= player.units_end; ++slot) {
            auto& unit = match.env.units[slot];
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                unit.squad_index == static_cast<uint32_t>(squad->number) &&
                chosen_kind(caller, static_cast<uint32_t>(command), unit, point) != 0 &&
                !count_serves(caller, static_cast<uint32_t>(command), unit, count))
                return frame.refuse_argument(6, "is not a weapon or a type every unit has");
        }
        const int32_t at[3]{point.x, point.y, point.z};
        caller.hooks().orders.issue_matching(
            &match, &caller.player(), squad->number, command, 0, 0, at, count, extra
        );
        return true;
    }
    case OrderCall::perform: {
        std::string_view text;
        if (!frame.text(1, text))
            return false;
        const std::string name(text);
        auto* unit = caller.own_unit(2);
        if (unit == nullptr)
            return false;
        const uint8_t kind = match.labels.find(name.c_str());
        if (kind == 0)
            return frame.refuse_argument(1, "is not an order of this game");
        if ((match.labels.script_at(kind)->marks & order_needs_more) != 0)
            return frame.refuse_argument(1, "is an order that needs more than a unit");
        static_cast<void>(orders::sim_issue_pickup(
            kind, 1, 1, *unit, nullptr, nullptr, 0, 0, 1, 0, match.order_queue
        ));
        return true;
    }
    case OrderCall::kind: {
        std::string_view text;
        if (!frame.text(1, text))
            return false;
        const std::string name(text);
        frame.give(match.labels.find(name.c_str()));
        return true;
    }
    case OrderCall::code: {
        int32_t kind = 0;
        if (!caller.within(1, 0, UINT8_MAX, kind))
            return false;
        const auto* script = match.labels.script_at(static_cast<uint8_t>(kind));
        if (script == nullptr)
            return frame.refuse_argument(1, "is not an order of this game");
        frame.give(script->code);
        return true;
    }
    case OrderCall::reach: {
        int32_t x = 0, z = 0;
        if (!frame.word(1, x) || !frame.word(2, z))
            return false;
        frame.give(orders::sim_order_axis_reach(x, z));
        return true;
    }
    }
    return frame.refuse("this build has no such call");
}

enum class AimCall : int32_t {
    set,
    clear,
    select,
    stance,
    in_range,
    too_close,
    range,
};

/// Aims the weapons of the seat's own units.
bool ask_aim(void* context, int32_t code, GameCallFrame& frame) {
    const Caller caller(context, frame);
    auto& match = caller.match;
    auto& hooks = caller.hooks().orders;
    const auto call = static_cast<AimCall>(code);
    auto* unit = caller.own_unit(1);
    if (unit == nullptr)
        return false;
    int32_t slot = 0;
    if (call == AimCall::stance) {
        constexpr int32_t offensive_stance = 2;
        if (!caller.within(2, 0, offensive_stance, slot))
            return false;
        orders::set_standing_fire_order(unit, slot);
        return true;
    }
    if (call == AimCall::clear || call == AimCall::select || call == AimCall::range) {
        if (!caller.within(2, 0, weapon_slots - 1, slot))
            return false;
        if (call == AimCall::clear)
            hooks.clear_target(&match, *unit, slot);
        else if (call == AimCall::select)
            hooks.switch_weapon(&match, *unit, slot);
        else if (unit->weapons[slot].weapon == 0)
            frame.give(0);
        else
            frame.give(hooks.nearby.weapon_range(&match, *unit, static_cast<uint32_t>(slot)));
        return true;
    }
    auto* target = caller.live_unit(2);
    if (target == nullptr || !caller.within(3, 0, weapon_slots - 1, slot))
        return false;
    if (call == AimCall::set)
        hooks.store_target(&match, *unit, *target, slot);
    else if (call == AimCall::in_range)
        frame.give_flag(
            hooks.nearby.weapon_damage(&match, *unit, *target, static_cast<uint32_t>(slot)) != 0
        );
    else
        frame.give_flag(
            hooks.nearby.weapon_min_range(&match, *unit, *target, static_cast<uint32_t>(slot)) != 0
        );
    return true;
}

/// Takes over a part of the built-in player's tick.
bool take_duty(void* context, int32_t, GameCallFrame& frame) {
    auto& seat = *static_cast<BrainSeat*>(context);
    std::string_view name;
    if (!frame.text(1, name))
        return false;
    if (name == "retarget")
        seat.duties |= static_cast<uint8_t>(BrainDuty::retarget);
    else if (name == "priorities")
        seat.duties |= static_cast<uint8_t>(BrainDuty::priorities);
    else
        return frame.refuse_argument(1, "must be \"retarget\" or \"priorities\"");
    return true;
}

template <typename Call>
constexpr GameCall
entry(const char* group, const char* name, Call code, bool (*run)(void*, int32_t, GameCallFrame&)) {
    return {group, name, static_cast<int32_t>(code), run};
}

constexpr auto calls = std::to_array<GameCall>({
    entry("unit", "flags", UnitCall::flags, ask_unit),
    entry("unit", "type", UnitCall::type, ask_unit),
    entry("unit", "seat", UnitCall::seat, ask_unit),
    entry("unit", "activity", UnitCall::activity, ask_unit),
    entry("unit", "x", UnitCall::x, ask_unit),
    entry("unit", "y", UnitCall::y, ask_unit),
    entry("unit", "z", UnitCall::z, ask_unit),
    entry("unit", "heading", UnitCall::heading, ask_unit),
    entry("unit", "health", UnitCall::health, ask_unit),
    entry("unit", "mana", UnitCall::mana, ask_unit),
    entry("unit", "max_mana", UnitCall::max_mana, ask_unit),
    entry("unit", "finished", UnitCall::finished, ask_unit),
    entry("unit", "building", UnitCall::building, ask_unit),
    entry("unit", "follows", UnitCall::follows, ask_unit),
    entry("unit", "carrier", UnitCall::carrier, ask_unit),
    entry("unit", "mobile", UnitCall::mobile, ask_unit),
    entry("unit", "has_class", UnitCall::has_class, ask_unit),
    entry("unit", "motion_marks", UnitCall::motion_marks, ask_unit),
    entry("unit", "speed", UnitCall::speed, ask_unit),
    entry("unit", "squad", UnitCall::squad, ask_unit),
    entry("unit", "seen", UnitCall::seen, ask_unit),
    entry("unit", "cell", UnitCall::cell, ask_unit),
    entry("unit", "footprint", UnitCall::footprint, ask_unit),
    entry("unit", "order", UnitCall::order, ask_unit),
    entry("unit", "weapon", UnitCall::weapon, ask_unit),
    entry("unit", "attached", UnitCall::attached, ask_unit),
    entry("unit", "target", UnitCall::target, ask_unit),
    entry("type", "name", TypeCall::name, ask_type),
    entry("type", "side", TypeCall::side, ask_type),
    entry("type", "traits", TypeCall::traits, ask_type),
    entry("type", "capabilities", TypeCall::capabilities, ask_type),
    entry("type", "specials", TypeCall::specials, ask_type),
    entry("type", "footprint", TypeCall::footprint, ask_type),
    entry("type", "max_damage", TypeCall::max_damage, ask_type),
    entry("type", "sight", TypeCall::sight, ask_type),
    entry("type", "cost", TypeCall::cost, ask_type),
    entry("type", "build_distance", TypeCall::build_distance, ask_type),
    entry("type", "shallowest", TypeCall::shallowest, ask_type),
    entry("type", "structure", TypeCall::structure, ask_type),
    entry("type", "choices", TypeCall::choices, ask_type),
    entry("type", "has_menu", TypeCall::has_menu, ask_type),
    entry("type", "turn_rate", TypeCall::turn_rate, ask_type),
    entry("type", "road_scale", TypeCall::road_scale, ask_type),
    entry("type", "water_scale", TypeCall::water_scale, ask_type),
    entry("type", "on_sacred_site", TypeCall::on_sacred_site, ask_type),
    entry("type", "menu", TypeCall::menu, ask_type),
    entry("type", "weapon", TypeCall::weapon, ask_type),
    entry("type", "avoids", TypeCall::avoids, ask_type),
    entry("type", "find", TypeCall::find, ask_type),
    entry("type", "in_category", TypeCall::in_category, ask_type),
    entry("type", "downloadable", TypeCall::downloadable, ask_type),
    entry("type", "profile", TypeCall::profile, ask_type),
    entry("weapon", "flags", WeaponCall::flags, ask_weapon),
    entry("weapon", "range", WeaponCall::range, ask_weapon),
    entry("weapon", "area", WeaponCall::area, ask_weapon),
    entry("weapon", "damage", WeaponCall::damage, ask_weapon),
    entry("weapon", "reload", WeaponCall::reload, ask_weapon),
    entry("weapon", "melee", WeaponCall::melee, ask_weapon),
    entry("weapon", "stones", WeaponCall::stones, ask_weapon),
    entry("weapon", "freezes", WeaponCall::freezes, ask_weapon),
    entry("weapon", "captures", WeaponCall::captures, ask_weapon),
    entry("weapon", "damage_to", WeaponCall::damage_to, ask_weapon),
    entry("weapon", "shot_cost", WeaponCall::shot_cost, ask_weapon),
    entry("seat", "index", SeatCall::index, ask_seat),
    entry("seat", "first_unit", SeatCall::first_unit, ask_seat),
    entry("seat", "last_unit", SeatCall::last_unit, ask_seat),
    entry("seat", "unit_count", SeatCall::unit_count, ask_seat),
    entry("seat", "allied", SeatCall::allied, ask_seat),
    entry("seat", "player", SeatCall::player, ask_seat),
    entry("seat", "pace", SeatCall::pace, ask_seat),
    entry("seat", "mana", SeatCall::mana, ask_seat),
    entry("seat", "setup_mana", SeatCall::setup_mana, ask_seat),
    entry("seat", "start_site", SeatCall::start_site, ask_seat),
    entry("seat", "gathering_tick", SeatCall::gathering_tick, ask_seat),
    entry("match", "tick", MatchCall::tick, ask_match),
    entry("match", "last_unit", MatchCall::last_unit, ask_match),
    entry("match", "type_count", MatchCall::type_count, ask_match),
    entry("match", "units_per_player", MatchCall::units_per_player, ask_match),
    entry("match", "unit_modulus", MatchCall::unit_modulus, ask_match),
    entry("match", "kind", MatchCall::kind, ask_match),
    entry("match", "computer_seats", MatchCall::computer_seats, ask_match),
    entry("match", "profile", MatchCall::profile, ask_match),
    entry("match", "restored", MatchCall::restored, ask_match),
    entry("squad", "size", SquadCall::size, ask_squad),
    entry("squad", "member", SquadCall::member, ask_squad),
    entry("squad", "members", SquadCall::members, ask_squad),
    entry("squad", "value", SquadCall::value, ask_squad),
    entry("squad", "set_value", SquadCall::set_value, ask_squad),
    entry("squad", "wake", SquadCall::wake, ask_squad),
    entry("squad", "set_wake", SquadCall::set_wake, ask_squad),
    entry("squad", "assign", SquadCall::assign, ask_squad),
    entry("squad", "set_engaged", SquadCall::set_engaged, ask_squad),
    entry("schedule", "countdown", ScheduleCall::countdown, ask_schedule),
    entry("schedule", "set_countdown", ScheduleCall::set_countdown, ask_schedule),
    entry("schedule", "opened", ScheduleCall::opened, ask_schedule),
    entry("schedule", "set_opened", ScheduleCall::set_opened, ask_schedule),
    entry("schedule", "ready_tick", ScheduleCall::ready_tick, ask_schedule),
    entry("schedule", "set_ready_tick", ScheduleCall::set_ready_tick, ask_schedule),
    entry("schedule", "cursor", ScheduleCall::cursor, ask_schedule),
    entry("schedule", "set_cursor", ScheduleCall::set_cursor, ask_schedule),
    entry("schedule", "works_gates", ScheduleCall::works_gates, ask_schedule),
    entry("tables", "percent", TableCall::percent, ask_table),
    entry("tables", "set_percent", TableCall::set_percent, ask_table),
    entry("tables", "limit", TableCall::limit, ask_table),
    entry("tables", "set_limit", TableCall::set_limit, ask_table),
    entry("tables", "priority", TableCall::priority, ask_table),
    entry("tables", "set_priority", TableCall::set_priority, ask_table),
    entry("tables", "pull", TableCall::pull, ask_table),
    entry("tables", "counts", TableCall::counts, ask_table),
    entry("tables", "total", TableCall::total, ask_table),
    entry("grid", "read", GridCall::read, ask_grid),
    entry("grid", "set", GridCall::set, ask_grid),
    entry("picture", "drawn_at", PictureCall::drawn_at, ask_picture),
    entry("picture", "enemies", PictureCall::enemies, ask_picture),
    entry("picture", "marked", PictureCall::marked, ask_picture),
    entry("picture", "allies", PictureCall::allies, ask_picture),
    entry("picture", "targeting", PictureCall::targeting, ask_picture),
    entry("picture", "middle", PictureCall::middle, ask_picture),
    entry("map", "size", MapCall::size, ask_map),
    entry("map", "fits", MapCall::fits, ask_map),
    entry("map", "on_sacred_site", MapCall::on_sacred_site, ask_map),
    entry("map", "reaches", MapCall::reaches, ask_map),
    entry("map", "distance", MapCall::distance, ask_map),
    entry("map", "heading", MapCall::heading, ask_map),
    entry("map", "marks", MapCall::marks, ask_map),
    entry("map", "unit_at", MapCall::unit_at, ask_map),
    entry("site", "count", PlaceCall::count, ask_site),
    entry("site", "cell", PlaceCall::cell, ask_site),
    entry("site", "grouped", PlaceCall::grouped, ask_site),
    entry("site", "group", PlaceCall::group, ask_site),
    entry("order", "choose", OrderCall::choose, ask_order),
    entry("order", "issue", OrderCall::issue, ask_order),
    entry("order", "drop", OrderCall::drop, ask_order),
    entry("order", "train", OrderCall::train, ask_order),
    entry("order", "squad", OrderCall::squad, ask_order),
    entry("order", "perform", OrderCall::perform, ask_order),
    entry("order", "kind", OrderCall::kind, ask_order),
    entry("order", "code", OrderCall::code, ask_order),
    entry("order", "reach", OrderCall::reach, ask_order),
    entry("aim", "set", AimCall::set, ask_aim),
    entry("aim", "clear", AimCall::clear, ask_aim),
    entry("aim", "switch", AimCall::select, ask_aim),
    entry("aim", "stance", AimCall::stance, ask_aim),
    entry("aim", "in_range", AimCall::in_range, ask_aim),
    entry("aim", "too_close", AimCall::too_close, ask_aim),
    entry("aim", "range", AimCall::range, ask_aim),
    entry("duty", "take", 0, take_duty),
});

} // namespace

std::span<const GameCall> kingdoms_brain_calls() noexcept {
    return calls;
}

void bind_brain_extras(void* context, uint8_t seat, bool full_awareness, BrainSeatExtras& extras) {
    auto& match = match_calls::match(context);
    auto& kept = match.brain_seats.at(seat);
    kept.match = &match;
    kept.seat = seat;
    kept.duties = 0;
    kept.full_awareness = full_awareness;
    extras.library = {"kingdoms", kingdoms_brain_calls(), &kept, classic_kingdoms_print()};
    extras.opening_stream = kept.opening_stream;
    if (match.brain_shadow)
        extras.section = [](void* owner, const char* name) {
            shadow_section(match_calls::match(owner), name);
        };
    extras.draw = [](void* owner, uint32_t bound) {
        return oa::base::game_math::random_bounded(
            match_calls::match(owner).clock.generator, bound
        );
    };
}

void note_brain_opening(match_calls::Setup& match, uint8_t seat) {
    auto& kept = match.brain_seats.at(seat);
    kept.opening_stream = match.clock.generator;
    kept.opening_mana = mana_of(match, seat);
}

uint8_t brain_duties(const match_calls::Setup& match, uint8_t seat) {
    if (seat >= match.brain_seats.size() || !brain_match_playing(match.brain_match.get(), seat))
        return 0;
    return match.brain_seats[seat].duties;
}

} // namespace oa::kingdoms::app
