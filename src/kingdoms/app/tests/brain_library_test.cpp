// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The calls that only Kingdoms has for its brains. A running battle's records
// say what each call has to answer. A brain written for the test compares
// every answer, and what the writing calls did is read back from the records.
#include "brain_library.hpp"
#include "match_setup.hpp"
#include "menu_play.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_reach.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/brain_picker/model.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::app::MenuPlay;
using oa::kingdoms::app::match_calls::Setup;
namespace app = oa::kingdoms::app;
namespace orders = oa::kingdoms::sim::orders;

constexpr const char* coast = "Athri Cay";
constexpr uint8_t computer = 1;
constexpr int played_ticks = 1500;
constexpr int32_t squad_values = 8;

/// A folder that goes with the test.
struct TempFolder {
    std::filesystem::path path;

    TempFolder()
        : path(
              std::filesystem::temp_directory_path() /
              ("oa-kingdoms-brain-library-" + std::to_string(std::random_device{}()))
          ) {
        std::filesystem::create_directories(path);
    }

    ~TempFolder() { std::filesystem::remove_all(path); }

    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
    TempFolder(TempFolder&&) = delete;
    TempFolder& operator=(TempFolder&&) = delete;
};

std::string whole(int64_t value) {
    return std::to_string(value);
}

std::string number(double value) {
    std::array<char, 40> text{};
    std::snprintf(text.data(), text.size(), "%.17g", value);
    std::string made = text.data();
    // Lua writes a whole float with a point, and tells it from a whole number.
    if (made.find_first_of(".en") == std::string::npos)
        made += ".0";
    return made;
}

std::string truth(bool value) {
    return value ? "true" : "false";
}

std::string lua_text(std::string_view text) {
    std::string made = "\"";
    for (const char letter : text) {
        std::array<char, 8> code{};
        std::snprintf(
            code.data(), code.size(), "\\%03u", static_cast<unsigned>(static_cast<uint8_t>(letter))
        );
        made += code.data();
    }
    return made + "\"";
}

template <class List>
std::string list(const List& values) {
    std::string made = "{";
    for (const auto value : values)
        made += whole(static_cast<int64_t>(value)) + ",";
    return made + "}";
}

/// The script of the test's brain, and the calls it makes.
struct Script {
    std::ostringstream lines{};
    std::set<std::string> called{};

    /// The answers of a call must be these.
    void expect(const std::string& call, const std::string& given, const std::string& answers) {
        called.insert(call);
        lines << "same('" << call << "', pack(kingdoms." << call << '(' << given << ")), pack("
              << answers << "))\n";
    }

    /// The call must be refused with a sentence that holds this text.
    void refuse(const std::string& call, const std::string& given, const std::string& reason) {
        lines << "refused('" << call << "', '" << reason << "', kingdoms." << call
              << (given.empty() ? "" : ", " + given) << ")\n";
    }

    /// Makes a call that writes.
    void write(const std::string& call, const std::string& given) {
        called.insert(call);
        lines << "kingdoms." << call << '(' << given << ")\n";
    }
};

constexpr const char* script_head = R"(brain.interface(2)
local pack = table.pack
local function show(values)
    local text = {}
    for at = 1, values.n do
        local value = values[at]
        text[at] = type(value) == "table" and "{" .. table.concat(value, " ") .. "}"
            or tostring(value)
    end
    return table.concat(text, ", ")
end
local function same(name, got, want)
    if show(got) ~= show(want) then
        error(name .. " gave " .. show(got) .. " instead of " .. show(want), 2)
    end
end
local function refused(name, reason, call, ...)
    local ok, message = pcall(call, ...)
    if ok or not string.find(tostring(message), reason, 1, true) then
        error(name .. " was not refused with '" .. reason .. "': " .. tostring(message), 2)
    end
end
local hooks = {}
function hooks.onTick()
)";
constexpr const char* script_tail = "end\nreturn hooks\n";

/// Opens the script in the running battle.
std::string open_script(
    Setup& match,
    const TempFolder& folder,
    const char* id,
    const Script& script,
    bool aware,
    uint8_t player
) {
    const auto at = folder.path / id;
    std::filesystem::create_directories(at);
    std::ofstream(at / "oabrain.yaml")
        << "oabrain: 1\nid: " << id
        << "\nname: \"Library Test\"\nversion: \"1.0\"\n"
           "author:\n  name: \"Ridge Testers\"\n"
           "description: \"Asks every call.\"\n"
           "tags: [\"teaching\"]\nworks-with: [\"*\"]\n"
           "levels:\n  - id: one\n    name: \"One\"\n"
           "    difficulty: hard\n"
        << (aware ? "fullAwareness: true\n" : "") << "entry: brain.lua\n";
    std::ofstream(at / "brain.lua") << script_head << script.lines.str() << script_tail;
    std::array<oa::ui::brain_picker::Choice, OA_KINGDOMS_PLAYER_COUNT> seats{};
    seats[player].brain = at.string();
    auto sources = app::match_calls::brain_sources(match);
    sources.ticks = 1;
    sources.network = seats;
    std::ostringstream told;
    std::string error;
    match.brain_match = app::open_brain_match(sources, told, error);
    OA_CHECK(match.brain_match != nullptr);
    if (!match.brain_match)
        return "not seated: " + error + told.str();
    return {};
}

/// Plays one turn and returns why the script stopped, or nothing.
std::string play_script(
    Setup& match, const TempFolder& folder, const char* id, const Script& script, bool aware
) {
    const auto error = open_script(match, folder, id, script, aware, computer);
    if (!error.empty())
        return error;
    app::brain_match_play(match.brain_match.get(), computer);
    const auto stop = app::brain_match_stopped(match.brain_match.get(), computer);
    match.brain_match.reset();
    return stop.stopped ? stop.reason : std::string();
}

/// The number of a unit in the unit list, as a call gives it.
std::string slot_text(const Setup& match, const KingdomsUnit* unit) {
    return unit == nullptr ? "nil" : whole(unit - match.env.units);
}

/// Every call about units, for some units of every seat.
void ask_units(Setup& match, Script& script) {
    const auto& viewer = match.game.players[computer];
    auto& hooks = match.ai_hooks[computer].orders;
    const auto& sites = hooks.sites;
    for (int32_t slot = 0; slot < match.env.unit_count; ++slot) {
        auto& unit = match.slots[static_cast<std::size_t>(slot)];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 && slot % 50 != 0)
            continue;
        const auto at = whole(slot);
        const auto* motion = unit.motion == 0 ? nullptr : &match.motions.at(unit.motion - 1);
        script.expect("unit.flags", at, whole(unit.flags));
        script.expect("unit.type", at, whole(unit.type_index));
        script.expect("unit.seat", at, whole(unit.seat_byte));
        script.expect("unit.activity", at, whole(unit.activity));
        script.expect("unit.x", at, whole(unit.pos_x));
        script.expect("unit.y", at, whole(unit.pos_y));
        script.expect("unit.z", at, whole(unit.pos_z));
        script.expect("unit.heading", at, whole(unit.heading));
        script.expect("unit.health", at, whole(unit.health));
        script.expect("unit.mana", at, number(static_cast<double>(unit.mana_current)));
        script.expect("unit.max_mana", at, number(static_cast<double>(unit.mana_max)));
        script.expect("unit.finished", at, truth(unit.build_remaining == 0.0F));
        script.expect("unit.building", at, truth(unit.build_remaining > 0.0F));
        script.expect("unit.follows", at, truth(unit.occupy_follow != 0));
        script.expect("unit.carrier", at, unit.carrier == 0 ? "nil" : "false");
        script.expect("unit.mobile", at, truth(motion != nullptr));
        script.expect(
            "unit.has_class", at, truth(motion != nullptr && motion->movement_class != 0)
        );
        script.expect("unit.motion_marks", at, whole(motion == nullptr ? 0 : motion->flags));
        script.expect("unit.speed", at, whole(motion == nullptr ? 0 : motion->speed));
        script.expect("unit.squad", at, whole(static_cast<int32_t>(unit.squad_index)));
        script.expect(
            "unit.seen", at, truth(app::match_calls::unit_in_sight(&match, viewer, unit) != 0)
        );
        script.expect("unit.cell", at, whole(unit.cell[0]) + "," + whole(unit.cell[1]));
        script.expect(
            "unit.footprint", at, whole(unit.footprint_x) + "," + whole(unit.footprint_z)
        );
        const auto* order =
            unit.node_list == 0 ? nullptr : sites.order_at(sites.context, unit.node_list);
        int32_t behind = 0;
        for (; order != nullptr; ++behind) {
            const auto* target = order->target == 0
                                     ? nullptr
                                     : sites.links.unit_at(sites.links.context, order->target);
            script.expect(
                "unit.order",
                at + "," + whole(behind),
                whole(order->kind) + "," + whole(order->marks) + "," + slot_text(match, target) +
                    "," + whole(order->pos_x) + "," + whole(order->pos_z) + "," +
                    whole(order->count)
            );
            order = order->next == 0 ? nullptr : sites.order_at(sites.context, order->next);
        }
        script.expect("unit.order", at + "," + whole(behind), "nil");
        for (int32_t weapon = 0; weapon < 3; ++weapon) {
            const auto& held = unit.weapons[weapon];
            const auto which = at + "," + whole(weapon);
            script.expect("unit.weapon", which, held.weapon == 0 ? "nil" : whole(held.weapon));
            script.expect(
                "unit.attached", which, truth((held.flags & OA_KINGDOMS_SLOT_ATTACHED) != 0)
            );
            script.expect(
                "unit.target", which, slot_text(match, hooks.current_target(&match, unit, weapon))
            );
        }
    }
    script.refuse("unit.x", "-1", "is not a unit of this match");
    script.refuse("unit.x", whole(match.env.unit_count), "is not a unit of this match");
    script.refuse("unit.x", "", "unit.x");
    script.refuse("unit.weapon", "1, 3", "is out of range");
}

/// The first live unit of the person's seat.
uint32_t enemy_of(const Setup& match) {
    uint32_t slot = match.game.players[0].units_begin;
    while (slot < match.game.players[0].units_end &&
           (match.slots[slot].flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        ++slot;
    return slot;
}

/// Every call about unit types and weapons.
void ask_types(Setup& match, Script& script) {
    for (int32_t index = 1; index < match.game.unit_def_count; index += 3) {
        const auto& def = match.env.defs[index];
        const auto at = whole(index);
        const std::string_view name(def.unitname);
        script.expect("type.name", at, lua_text(name));
        script.expect("type.side", at, lua_text(match.types.units.at(def.id).assets.side));
        script.expect("type.traits", at, whole(def.trait_flags));
        script.expect("type.capabilities", at, whole(def.capability_flags));
        script.expect("type.specials", at, whole(def.special_flags));
        script.expect("type.footprint", at, whole(def.footprint_x) + "," + whole(def.footprint_z));
        script.expect("type.max_damage", at, whole(def.max_damage));
        script.expect("type.sight", at, whole(def.sight_distance));
        script.expect("type.cost", at, number(static_cast<double>(def.build_cost)));
        script.expect("type.build_distance", at, whole(def.build_distance));
        script.expect("type.shallowest", at, whole(def.min_water_depth));
        script.expect("type.structure", at, truth(def.bmcode == 0));
        script.expect("type.choices", at, whole(static_cast<int32_t>(def.build_list_a)));
        script.expect("type.has_menu", at, truth(def.build_list_b != 0));
        script.expect("type.turn_rate", at, whole(def.turn_rate));
        script.expect("type.road_scale", at, whole(def.road_multiplier));
        script.expect("type.water_scale", at, whole(def.water_multiplier));
        const auto& yard = match.types.units.at(def.id).assets.yard;
        script.expect(
            "type.on_sacred_site",
            at,
            truth(!yard.empty() && (yard.front() & oa::kingdoms::sim::map::yard_sacred_site) != 0)
        );
        std::vector<int32_t> menu;
        for (int32_t entry = 0; entry < static_cast<int32_t>(def.build_list_a); ++entry)
            menu.push_back(
                app::match_calls::build_menu(&match, def)[static_cast<std::size_t>(entry)]
            );
        script.expect("type.menu", at, list(menu));
        for (int32_t weapon = 0; weapon < 3; ++weapon) {
            const auto held = std::array{
                def.weapon_1, def.weapon_2, def.weapon_3
            }[static_cast<std::size_t>(weapon)];
            script.expect("type.weapon", at + "," + whole(weapon), held == 0 ? "nil" : whole(held));
        }
        script.expect("type.find", lua_text(name), at);
        script.expect(
            "type.downloadable", at, truth((def.trait_flags & OA_KINGDOMS_TRAIT_DOWNLOADABLE) != 0)
        );
        script.expect("type.profile", at, lua_text(def.ai_weight));
    }
    script.expect("type.find", "'nobody at all'", "nil");
    script.expect("type.in_category", "'nobody at all'", "{}");
    // A category holds the types that a list of targets to avoid names.
    script.expect("type.avoids", "1, 3, 1", "kingdoms.type.avoids(1, 3, 1)");
    script.refuse("type.name", "0", "is out of range");
    script.refuse("type.avoids", "1, 4, 1", "is out of range");
    for (std::size_t index = 1; index < match.weapons.size(); index += 5) {
        const auto& weapon = match.weapons[index];
        const auto at = whole(static_cast<int64_t>(index));
        script.expect("weapon.flags", at, whole(weapon.flags));
        script.expect("weapon.range", at, whole(weapon.range));
        script.expect("weapon.area", at, whole(weapon.area_of_effect));
        script.expect("weapon.damage", at, whole(weapon.damage_default));
        script.expect("weapon.reload", at, whole(weapon.reload_time));
        script.expect(
            "weapon.melee", at, truth(app::match_calls::melee_query(&match, weapon) != 0)
        );
        script.expect(
            "weapon.stones", at, truth(app::match_calls::stone_query(&match, weapon) != 0)
        );
        script.expect(
            "weapon.freezes", at, truth(app::match_calls::freeze_query(&match, weapon) != 0)
        );
        script.expect(
            "weapon.captures", at, truth(app::match_calls::mind_query(&match, weapon) != 0)
        );
        const auto slot = enemy_of(match);
        const auto& unit = match.slots[slot];
        const auto both = at + "," + whole(slot);
        script.expect(
            "weapon.damage_to", both, whole(app::match_calls::spell_damage(&match, weapon, unit))
        );
        script.expect(
            "weapon.shot_cost",
            both,
            number(
                static_cast<double>(match.ai_hooks[computer].orders.mana_cost(&match, weapon, unit))
            )
        );
    }
}

/// Every call that reads the seat, the match, the squads and the tables.
void ask_seat(Setup& match, Script& script) {
    const auto& player = match.game.players[computer];
    const auto& pool = match.pools[computer];
    const auto& table = match.order_tables[computer];
    const auto& rows = match.picture_storage[computer];
    script.expect("seat.index", "", whole(computer));
    script.expect("seat.first_unit", "", whole(player.units_begin));
    script.expect("seat.last_unit", "", whole(player.units_end));
    script.expect("seat.unit_count", "", whole(player.unit_limit));
    for (int32_t other = 0; other < OA_KINGDOMS_PLAYER_COUNT; ++other) {
        const auto& row = match.game.players[other];
        script.expect(
            "seat.allied",
            whole(other),
            truth(seat_counts_ally(player, static_cast<uint32_t>(other)))
        );
        script.expect(
            "seat.player",
            whole(other),
            truth(row.occupied != 0) + "," + whole(row.status) + "," + whole(row.index) + "," +
                whole(row.unit_limit) + "," + whole(row.units_begin) + "," + whole(row.units_end)
        );
    }
    namespace economy = oa::kingdoms::sim::economy::pool;
    script.expect("seat.pace", "", number(static_cast<double>(pool.ratio)));
    script.expect(
        "seat.mana",
        "",
        number(economy::sim_sum_sample_column_1(pool)) + "," +
            number(economy::sim_sum_sample_column_2(pool)) + "," +
            number(static_cast<double>(pool.level)) + "," + number(static_cast<double>(pool.cap))
    );
    const auto& opening = match.brain_seats[computer].opening_mana;
    script.expect(
        "seat.setup_mana",
        "",
        number(opening[0]) + "," + number(opening[1]) + "," + number(opening[2]) + "," +
            number(opening[3])
    );
    script.expect("seat.start_site", "", whole(player.roster_flag));
    script.expect("seat.gathering_tick", "", whole(match.ai_hooks[computer].formation_ready_tick));
    script.expect("match.tick", "", whole(match.game.sim_tick));
    script.expect("match.last_unit", "", whole(match.env.map.units_end - match.env.units));
    script.expect("match.type_count", "", whole(match.game.unit_def_count));
    script.expect(
        "match.units_per_player", "", whole(static_cast<uint16_t>(match.game.units_per_player))
    );
    script.expect("match.unit_modulus", "", whole(match.ai_hooks[computer].units_per_player));
    script.expect("match.kind", "", whole(match.ai_hooks[computer].mission_kind));
    script.expect("match.computer_seats", "", "1");
    int32_t size = 0;
    const char* profile = match.load.profile.load_file(&match, "ai\\default.txt", size);
    OA_CHECK(profile != nullptr);
    if (profile != nullptr)
        script.expect("match.profile", "", lua_text({profile, static_cast<std::size_t>(size)}));
    match.profile_file.reset();
    script.expect("match.restored", "", "false");
    const auto& links = match.ai_hooks[computer].orders.sites.links;
    for (int32_t number_of = 0; number_of < 99; ++number_of) {
        const auto at = whole(number_of);
        const auto& squad = match.squads[computer][static_cast<std::size_t>(number_of)];
        std::vector<int64_t> members;
        for (uint32_t slot = player.units_begin; slot <= player.units_end; ++slot)
            if ((match.slots[slot].flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                match.slots[slot].squad_index == static_cast<uint32_t>(number_of) && number_of != 0)
                members.push_back(slot);
        if (number_of != 0)
            script.expect("squad.size", at, whole(static_cast<int64_t>(members.size())));
        for (int32_t value = 0; value < squad_values; ++value)
            script.expect("squad.value", at + "," + whole(value), whole(squad.values[value]));
        const auto helper = table.squads[number_of];
        script.expect(
            "squad.wake",
            at,
            helper == 0 ? "nil" : whole(links.squad_at(links.context, helper)->wake_tick)
        );
        if (number_of == 0 || members.empty())
            continue;
        // The list has its own order, so the test sorts it.
        script.called.insert("squad.members");
        script.lines << "do local held = kingdoms.squad.members(" << at
                     << ") same('squad.member', pack(kingdoms.squad.member(" << at
                     << ", 1)), pack(held[1])) table.sort(held) same('squad.members', pack(held), "
                     << "pack(" << list(members) << ")) end\n";
        script.expect("squad.member", at + ", 1000", "nil");
    }
    script.refuse("squad.size", "100", "is out of range");
    script.refuse("squad.value", "1, 8", "is out of range");
    script.expect("schedule.countdown", "", whole(static_cast<int32_t>(table.order_countdown)));
    script.expect("schedule.opened", "", truth(table.opening_done != 0));
    script.expect("schedule.ready_tick", "", whole(table.ready_tick));
    script.expect(
        "schedule.cursor",
        "",
        whole((table.cursor - match.game.unit_array_begin) / sizeof(KingdomsUnit))
    );
    script.expect("schedule.works_gates", "", "true");
    for (int32_t index = 0; index < match.game.unit_def_count; index += 3) {
        const auto row = static_cast<std::size_t>(index);
        const auto at = whole(index);
        script.expect(
            "tables.percent",
            at,
            whole(rows.weight_percent[row]) + "," + truth(rows.weight_locked[row] == 1)
        );
        script.expect(
            "tables.limit",
            at,
            whole(static_cast<int32_t>(rows.limits[row])) + "," + truth(rows.limit_locked[row] == 1)
        );
        script.expect("tables.priority", at, whole(static_cast<int8_t>(rows.priorities[row])));
        script.expect("tables.pull", at, whole(static_cast<int8_t>(rows.base_weights[row])));
        script.expect("tables.counts", at, whole(rows.live[row]) + "," + whole(rows.finished[row]));
    }
    script.expect("tables.total", "", whole(rows.search.pending));
    for (const bool water : {false, true}) {
        const auto& grid = water ? rows.search.water_grid : rows.search.land_grid;
        script.expect(
            "grid.read",
            truth(water),
            whole(grid.step_x) + "," + whole(grid.step_z) + "," + whole(grid.phase_x) + "," +
                whole(grid.phase_z) + "," + whole(grid.margin)
        );
    }
    const auto& picture = rows.picture;
    const auto seen = [&](const orders::NearbyUnitList& units) {
        std::vector<int64_t> slots;
        for (int32_t index = 0; index < units.count; ++index)
            slots.push_back(units.units[index] - match.env.units);
        return list(slots);
    };
    OA_CHECK(picture.third.count > 0);
    script.expect("picture.drawn_at", "", whole(static_cast<uint32_t>(rows.search.before_patrol)));
    script.expect("picture.enemies", "", seen(picture.primary));
    script.expect("picture.marked", "", seen(picture.second));
    script.expect("picture.allies", "", seen(picture.third));
    script.expect("picture.targeting", "", truth(picture.second_list_flag != 0));
    script.expect(
        "picture.middle",
        "",
        whole(picture.anchor.x) + "," + whole(picture.anchor.y) + "," + whole(picture.anchor.z)
    );
}

/// Every call about the ground and the sites on it.
void ask_map(Setup& match, Script& script, uint32_t monarch) {
    const auto& game = match.game;
    const auto& unit = match.slots[monarch];
    const auto at = whole(monarch);
    const auto cell = whole(unit.cell[0]) + "," + whole(unit.cell[1]);
    script.expect("map.size", "", whole(game.map_pixels_x) + "," + whole(game.map_pixels_y));
    for (int32_t tile = 0; tile < 40; ++tile) {
        const int32_t x = tile * game.map_tiles_x / 40, z = tile * game.map_tiles_y / 40;
        const auto& plot = match.plots[static_cast<std::size_t>(z * game.map_tiles_x + x)];
        const auto where = whole(x) + "," + whole(z);
        script.expect("map.marks", where, whole(plot.marks));
        script.expect(
            "map.unit_at", where, plot.ground_unit == 0 ? "nil" : whole(plot.ground_unit)
        );
        script.expect(
            "map.on_sacred_site",
            where + ", 1, 1",
            truth(oa::kingdoms::sim::map::map_cell_is_sacred(match.env.map, x, z))
        );
    }
    script.refuse("map.on_sacred_site", "0, 0, 256, 1", "is out of range");
    script.expect("map.unit_at", cell, at);
    script.expect("map.marks", "-1, -1", "0");
    // A unit fits where it stands itself, and another one does not.
    script.expect("map.fits", whole(unit.type_index) + "," + at + "," + cell + ", true", "true");
    script.expect("map.fits", whole(unit.type_index) + ", 0, " + cell + ", true", "false");
    script.expect("map.reaches", at + "," + cell + ", 1, 1, " + cell + ", 1, 1, false", "true");
    script.expect("map.distance", "3, 4", whole(oa::base::game_math::distance(3, 4)));
    script.expect("map.heading", "0, 0, 0, 65536", "kingdoms.map.heading(0, 0, 0, 131072)");
    script.expect("map.heading", "5, 5, 5, 5", "kingdoms.map.heading(9, 9, 9, 9)");
    const auto tables = match.builder_sites();
    for (const bool sacred : {false, true}) {
        const auto& sites = sacred ? tables.alternate : tables.primary;
        const auto count = sites.end - sites.begin;
        OA_CHECK(count > 0);
        script.expect("site.count", truth(sacred), whole(count));
        for (std::ptrdiff_t index = 0; index < count; ++index)
            script.expect(
                "site.cell",
                truth(sacred) + "," + whole(index),
                sites.begin[index].live == 0 ? "nil"
                                             : whole(sites.begin[index].tile.column) + "," +
                                                   whole(sites.begin[index].tile.row)
            );
        script.expect("site.cell", truth(sacred) + "," + whole(count), "nil");
        const auto* groups = match.builders[computer].motion_site_lists(&match, unit);
        OA_CHECK(groups != nullptr);
        if (groups == nullptr)
            continue;
        const auto rows = sacred ? groups->alternate : groups->primary;
        for (std::size_t index = 0; index < rows.size(); ++index)
            script.expect(
                "site.group",
                at + "," + truth(sacred) + "," + whole(static_cast<int64_t>(index)),
                whole(rows[index].centre)
            );
        script.refuse(
            "site.group",
            at + "," + truth(sacred) + "," + whole(static_cast<int64_t>(rows.size())),
            "is not a site of this map"
        );
    }
    script.expect("site.grouped", at, "true");
    script.expect("order.reach", "3, 4", whole(orders::sim_order_axis_reach(3, 4)));
    script.expect("order.kind", "'BuildingBuild'", whole(match.labels.find("BuildingBuild")));
    script.expect("order.kind", "'NoSuchOrder'", "0");
    const auto kind = match.labels.find("Move_Ground");
    script.expect("order.code", whole(kind), whole(match.labels.script_at(kind)->code));
    script.refuse("order.code", "255", "is not an order of this game");
    script.expect(
        "aim.range",
        at + ", 0",
        whole(match.ai_hooks[computer].orders.nearby.weapon_range(&match, unit, 0))
    );
    script.expect("aim.in_range", at + "," + at + ", 0", "true");
    script.called.insert("aim.too_close");
    script.lines << "same('aim.too_close', pack(type(kingdoms.aim.too_close(" << at << "," << at
                 << ", 0))), pack('boolean'))\n";
}

/// The calls that change the seat, and what the records hold afterwards.
void write_seat(Setup& match, const TempFolder& folder, uint32_t monarch) {
    constexpr int32_t squad = 7, wake = 123456, type = 5;
    constexpr int32_t move_command = 2;
    auto& unit = match.slots[monarch];
    const auto at = whole(monarch);
    const auto east = whole(unit.pos_x + (200 << 16)) + ", 0, " + whole(unit.pos_z);
    Script script;
    script.write("squad.assign", at + "," + whole(squad));
    script.expect("unit.squad", at, whole(squad));
    script.expect("squad.members", whole(squad), list(std::array{monarch}));
    script.write("squad.set_value", whole(squad) + ", 3, -4");
    script.write("squad.set_wake", whole(squad) + "," + whole(wake));
    script.refuse("squad.set_wake", "0, 5", "is a squad that is never woken");
    script.write("squad.set_engaged", whole(squad) + ", 1");
    script.write("schedule.set_countdown", "-9");
    script.write("schedule.set_opened", "false");
    script.write("schedule.set_ready_tick", "77");
    script.write("schedule.set_cursor", at);
    script.write("tables.set_percent", whole(type) + ", 42, true");
    script.write("tables.set_limit", whole(type) + ", 6, true");
    script.write("tables.set_priority", whole(type) + ", -7, 9");
    script.refuse("tables.set_percent", "1, 256", "is out of range");
    script.write("grid.set", "true, 21, 22, -3, 4, 9");
    script.refuse("grid.set", "true, 0, 22, -3, 4, 9", "steps must be positive");
    // An order replaces the queue, a second one waits behind it, and all go.
    script.write("order.drop", at);
    script.lines << "local go = kingdoms.order.choose(" << move_command << "," << at << "," << east
                 << ")\nif go == 0 then error('no order to move') end\n"
                 << "kingdoms.order.issue(go, false, " << at << "," << east << ", 0, -1)\n"
                 << "same('order.issue', pack((kingdoms.unit.order(" << at << "))), pack(go))\n"
                 << "kingdoms.order.issue(go, true, " << at << "," << east << ", 0, -1)\n"
                 << "same('order.issue behind', pack((kingdoms.unit.order(" << at
                 << ", 1))), pack(go))\nkingdoms.order.drop(" << at
                 << ")\nsame('order.drop', pack(kingdoms.unit.order(" << at << ")), pack(nil))\n";
    script.write("order.squad", whole(squad) + "," + whole(move_command) + "," + east + ", 0, -1");
    script.lines << "same('order.squad', pack((kingdoms.unit.order(" << at << "))), pack(go))\n";
    script.refuse(
        "order.issue", "255, false, " + at + ",0,0,0,0,0", "is not an order of this game"
    );
    script.refuse("order.perform", "'NoSuchOrder', " + at, "is not an order of this game");
    // The seat's orders reach its own units only.
    script.refuse(
        "order.drop", whole(match.game.players[0].units_begin), "not a unit of this seat"
    );
    script.refuse("aim.clear", whole(match.game.players[0].units_begin) + ", 0", "of this seat");
    const auto enemy = whole(enemy_of(match));
    script.write("aim.set", at + "," + enemy + ", 0");
    script.expect("unit.target", at + ", 0", enemy);
    script.write("aim.clear", at + ", 0");
    script.expect("unit.target", at + ", 0", "nil");
    script.write("aim.stance", at + ", 1");
    script.refuse("duty.take", "'cooking'", "must be ");
    script.write("duty.take", "'retarget'");
    const auto stopped = play_script(match, folder, "library-writer", script, true);
    if (!stopped.empty())
        std::fprintf(stderr, "%s\n", stopped.c_str());
    OA_CHECK(stopped.empty());
    OA_CHECK(unit.squad_index == static_cast<uint32_t>(squad));
    const auto& state = match.squads[computer][squad];
    OA_CHECK(state.values[3] == -4);
    OA_CHECK(state.formation == 1);
    const auto& table = match.order_tables[computer];
    const auto& links = match.ai_hooks[computer].orders.sites.links;
    OA_CHECK(links.squad_at(links.context, table.squads[squad])->wake_tick == wake);
    OA_CHECK(static_cast<int32_t>(table.order_countdown) == -9);
    OA_CHECK(table.opening_done == 0 && table.ready_tick == 77);
    OA_CHECK((table.cursor - match.game.unit_array_begin) / sizeof(KingdomsUnit) == monarch);
    const auto& rows = match.picture_storage[computer];
    OA_CHECK(rows.weight_percent[type] == 42 && rows.weight_locked[type] == 1);
    OA_CHECK(rows.limits[type] == 6 && rows.limit_locked[type] == 1);
    OA_CHECK(static_cast<int8_t>(rows.priorities[type]) == -7 && rows.scores[type] == 9);
    const auto& grid = rows.search.water_grid;
    OA_CHECK(grid.step_x == 21 && grid.step_z == 22 && grid.phase_x == -3);
    OA_CHECK(grid.phase_z == 4 && grid.margin == 9);
    // Defensive: it stands still, fires at will and keeps its place.
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == 0);
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0x80000U);
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_UNIT_ORDER) == 0x100000U);
    OA_CHECK(match.brain_seats[computer].duties == static_cast<uint8_t>(app::BrainDuty::retarget));
}

/// Places a finished unit of the computer's seat, of the first type that
/// serves, so many pixels from the middle of the map.
template <class Serves>
KingdomsUnit& place_unit(Setup& match, int32_t east, int32_t south, const Serves& serves) {
    constexpr int32_t world_pixel = 65536;
    constexpr uint32_t on_ground = 1;
    int32_t type = 1;
    while (type < match.game.unit_def_count - 1 &&
           ((match.env.defs[type].trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) == 0 ||
            !serves(match.env.defs[type])))
        ++type;
    auto* placed = oa::kingdoms::sim::core::units::sim_place_unit(
        match.env,
        computer,
        static_cast<uint32_t>(type),
        (match.game.map_pixels_x / 2 + east) * world_pixel,
        0,
        (match.game.map_pixels_y / 2 + south) * world_pixel,
        1,
        on_ground,
        0,
        0,
        0
    );
    OA_CHECK(placed != nullptr);
    return placed == nullptr ? match.slots[0] : *placed;
}

/// A call with its arguments, and which of them is the slot asked about.
struct SlotCall {
    const char* name = "";
    std::string before{};
    std::string after{};
    int argument = 1;
};

/// Every one of these calls must refuse the slot for this reason.
void refuse_slot(
    Script& script, const std::vector<SlotCall>& calls, int64_t slot, const std::string& reason
) {
    for (const auto& call : calls)
        script.refuse(
            call.name,
            call.before + whole(slot) + call.after,
            "argument " + whole(call.argument) + " " + reason
        );
}

/// Every call that takes a slot, a type, a squad, a weapon or a place, with
/// ones that do not serve. Each is an error the brain can catch. None ends the
/// game or writes to the record of a unit that is gone.
void refuse_what_does_not_serve(MenuPlay& play, const TempFolder& folder, uint32_t monarch) {
    constexpr int32_t squad = 60, attack_command = 3, build_command = 14, ticks_after = 300;
    auto& match = *play.run.battle->state;
    const auto walks = [](const auto& def) {
        return def.bmcode != 0 && def.build_list_b == 0 && def.weapon_1 != 0 && def.weapon_3 == 0 &&
               (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0;
    };
    const auto trains = [](const auto& def) {
        return def.bmcode == 0 && def.build_list_b != 0 && def.build_list_a != 0;
    };
    auto& walker = place_unit(match, 200, 200, walks);
    auto& dying = place_unit(match, 250, -100, walks);
    auto& gone = place_unit(match, 100, -200, walks);
    auto& killed = place_unit(match, 250, -200, walks);
    auto& factory = place_unit(match, 0, 0, trains);
    auto& unfinished = place_unit(match, -200, -200, trains);
    play.steps(3);
    unfinished.build_remaining = 0.5F;
    dying.health = 0;
    dying.flags |= OA_KINGDOMS_UNIT_DYING;
    oa::kingdoms::sim::core::units::sim_remove_unit(match.env, gone);
    match.env.calls.send_unit_death(&match, killed, 0);
    auto& unused = match.slots[match.game.players[computer].units_end];
    const auto& foe = match.game.players[0];
    const auto enemy = enemy_of(match);
    OA_CHECK((dying.flags & OA_KINGDOMS_UNIT_ALIVE) != 0);
    OA_CHECK((match.slots[foe.units_end].flags & OA_KINGDOMS_UNIT_ALIVE) == 0);

    const auto slot_of = [&](const KingdomsUnit& unit) { return whole(&unit - match.env.units); };
    const auto unit_type = match.slots[monarch].type_index;
    const auto own = whole(monarch), foot = slot_of(walker), works = slot_of(factory);
    const auto cell = whole(walker.cell[0]) + "," + whole(walker.cell[1]);
    const auto there = whole(walker.pos_x + (60 << 16)) + ", 0, " + whole(walker.pos_z);
    const auto move = whole(match.labels.find("Move_Ground"));
    const auto trained =
        whole(app::match_calls::build_menu(&match, match.env.defs[factory.type_index])[0]);
    const std::vector<SlotCall> own_calls{
        {"squad.assign", "", ", 7", 1},
        {"map.reaches", "", "," + cell + ", 1, 1, " + cell + ", 1, 1, false", 1},
        {"site.grouped", "", "", 1},
        {"site.group", "", ", false, 0", 1},
        {"order.choose", "2, ", "," + there, 2},
        {"order.issue", move + ", false, ", "," + there + ", 0, -1", 3},
        {"order.train", "", "," + trained, 1},
        {"order.perform", "'Activate', ", "", 2},
        {"order.drop", "", "", 1},
        {"aim.set", "", "," + whole(enemy) + ", 0", 1},
        {"aim.clear", "", ", 0", 1},
        {"aim.switch", "", ", 0", 1},
        {"aim.stance", "", ", 1", 1},
        {"aim.range", "", ", 0", 1},
        {"aim.in_range", "", "," + whole(enemy) + ", 0", 1},
        {"aim.too_close", "", "," + whole(enemy) + ", 0", 1},
    };
    const std::vector<SlotCall> target_calls{
        {"weapon.damage_to", "1, ", "", 2},
        {"weapon.shot_cost", "1, ", "", 2},
        {"aim.set", foot + ",", ", 0", 2},
        {"aim.in_range", foot + ",", ", 0", 2},
        {"aim.too_close", foot + ",", ", 0", 2},
    };

    Script script;
    const std::array empty{&gone, &killed, &unused};
    std::array<KingdomsUnit, empty.size()> left{};
    for (std::size_t index = 0; index < empty.size(); ++index) {
        OA_CHECK((empty[index]->flags & OA_KINGDOMS_UNIT_ALIVE) == 0);
        left[index] = *empty[index];
        const auto slot = empty[index] - match.env.units;
        refuse_slot(script, own_calls, slot, "is not a live unit");
        refuse_slot(script, target_calls, slot, "is not a live unit");
        // The walk over units passes empty slots, and nobody is in the way.
        script.write("schedule.set_cursor", whole(slot));
        script.write("map.fits", whole(walker.type_index) + "," + whole(slot) + "," + cell);
    }
    for (const int64_t slot : {int64_t{0}, int64_t{enemy}, int64_t{foe.units_end}})
        refuse_slot(script, own_calls, slot, "is not a unit of this seat");
    for (const int64_t slot : {int64_t{-1}, int64_t{match.env.unit_count}}) {
        refuse_slot(script, own_calls, slot, "is not a unit of this match");
        refuse_slot(script, target_calls, slot, "is not a unit of this match");
        script.refuse("schedule.set_cursor", whole(slot), "is not a unit of this match");
        script.refuse("map.fits", "1," + whole(slot) + "," + cell, "argument 2 is out of range");
    }
    script.refuse("schedule.set_cursor", whole(enemy), "is not a unit of this seat");

    // A unit that is dying holds its slot, and takes orders until it is gone.
    const auto last = slot_of(dying);
    script.write("squad.assign", last + "," + whole(squad));
    script.write("order.issue", move + ", false, " + last + "," + there + ", 0, -1");
    script.write("aim.set", last + "," + whole(enemy) + ", 0");
    script.write("aim.clear", last + ", 0");
    script.write("aim.switch", last + ", 0");

    // Types, squads, weapons and commands out of their range.
    const auto types = whole(match.game.unit_def_count);
    for (const std::string& type : {std::string("0"), std::string("-1"), types}) {
        script.refuse("order.train", works + "," + type, "argument 2 is out of range");
        script.refuse("map.fits", type + ", 0," + cell, "argument 1 is out of range");
    }
    script.refuse("squad.assign", foot + ", 100", "argument 2 is out of range");
    script.refuse("squad.assign", foot + ", -2", "argument 2 is out of range");
    script.refuse("order.squad", "100, 2," + there + ", 0, -1", "argument 1 is out of range");
    script.refuse("order.squad", "1, -1," + there + ", 0, -1", "argument 2 is out of range");
    for (const char* weapon : {", 3", ", -1"}) {
        for (const char* call : {"aim.clear", "aim.switch", "aim.range"})
            script.refuse(call, foot + weapon, "argument 2 is out of range");
        for (const char* call : {"aim.set", "aim.in_range", "aim.too_close"})
            script.refuse(call, foot + "," + whole(enemy) + weapon, "argument 3 is out of range");
    }
    script.expect("aim.range", foot + ", 2", "0");

    // Places beyond the map.
    const auto& game = match.game;
    const bool corner = oa::kingdoms::sim::map::map_cell_is_sacred(match.env.map, 0, 0);
    script.expect("map.on_sacred_site", "-1, -1, 2, 2", truth(corner));
    script.expect("map.on_sacred_site", "-1, 0, 1, 1", "false");
    script.expect(
        "map.on_sacred_site",
        whole(game.map_tiles_x) + "," + whole(game.map_tiles_y) + ", 255, 255",
        "false"
    );
    script.refuse("map.on_sacred_site", "32768, 0, 1, 1", "argument 1 is out of range");
    script.refuse(
        "map.reaches", foot + "," + cell + ", 256, 1, 0, 0, 1, 1", "argument 4 is out of range"
    );
    script.refuse(
        "map.reaches", foot + ", 32768, 0, 1, 1, 0, 0, 1, 1", "argument 2 is out of range"
    );
    script.refuse(
        "map.reaches", works + ", 0, 0, 1, 1, 0, 0, 1, 1", "is a unit that does not move"
    );
    script.refuse(
        "map.fits",
        whole(factory.type_index) + "," + works + "," + cell + ", true",
        "argument 1 is a building, which has to fit by its yard map"
    );

    // Only a finished building trains, and only what is on its menu.
    script.refuse("order.train", foot + "," + trained, "is not a finished building");
    script.refuse("order.train", slot_of(unfinished) + "," + trained, "is not a finished building");
    script.refuse(
        "order.train",
        works + "," + whole(factory.type_index),
        "argument 2 is not on the build menu of this building"
    );
    script.write("order.train", works + "," + trained);

    // An order has to be one the game gives this unit at this place, with a
    // weapon or a type the unit has.
    for (const char* name : {"Suppress", "AttackSpecial", "Attack_Chase", "MobileBuild"}) {
        OA_CHECK(match.labels.find(name) != 0);
        script.refuse(
            "order.issue",
            whole(match.labels.find(name)) + ", false, " + works + "," + there + ", 0, -1",
            "argument 1 is not an order for this unit at this place"
        );
        script.refuse(
            "order.perform",
            "'" + std::string(name) + "', " + foot,
            "argument 1 is an order that needs more than a unit"
        );
    }
    script.lines << "local hit = kingdoms.order.choose(" << attack_command << "," << foot << ","
                 << there << ")\nlocal raise = kingdoms.order.choose(" << build_command << ","
                 << own << "," << there << ")\n"
                 << "if hit == 0 or raise == 0 then error('no order to attack or to build') end\n";
    const char* const unfit = "argument 7 is not a weapon or a type this unit has";
    for (const char* weapon : {", 2, -1", ", 3, -1", ", -1, -1"})
        script.refuse("order.issue", "hit, false, " + foot + "," + there + weapon, unfit);
    for (const std::string& type : {std::string("0"), std::string("-1"), types, whole(unit_type)})
        script.refuse(
            "order.issue", "raise, false, " + own + "," + there + "," + type + ", -1", unfit
        );
    script.write("order.issue", "hit, false, " + foot + "," + there + ", 0, -1");
    script.write("squad.assign", foot + "," + whole(squad));
    const auto attack = whole(squad) + "," + whole(attack_command) + "," + there;
    script.refuse(
        "order.squad", attack + ", 2, -1", "argument 6 is not a weapon or a type every unit has"
    );
    script.write("order.squad", attack + ", 0, -1");
    const auto stopped = play_script(match, folder, "library-refuses", script, true);
    if (!stopped.empty())
        std::fprintf(stderr, "%s\n", stopped.c_str());
    OA_CHECK(stopped.empty());
    for (std::size_t index = 0; index < empty.size(); ++index)
        OA_CHECK(std::memcmp(&left[index], empty[index], sizeof(KingdomsUnit)) == 0);

    // A brain that does not see the other seat cannot tell its empty slots.
    Script unaware;
    for (const auto slot : {enemy, foe.units_end}) {
        refuse_slot(unaware, own_calls, slot, "is not a unit of this seat");
        refuse_slot(unaware, target_calls, slot, "names a unit this seat does not see");
    }
    OA_CHECK(play_script(match, folder, "library-unseen", unaware, false).empty());

    // The orders that were taken do no harm later.
    play.steps(ticks_after);
}

/// The calls of the library that no script has made, apart from those that
/// need a building or a second weapon.
void check_every_call_is_asked(const std::set<std::string>& called) {
    const std::set<std::string> elsewhere{
        // Written in the scripts by hand.
        "order.choose",
        "order.issue",
        // Classic Kingdoms trains, works gates and switches weapons with these
        // (classic_kingdoms_test.cpp).
        "order.train",
        "order.perform",
        "aim.switch",
    };
    for (const auto& call : app::kingdoms_brain_calls()) {
        const auto name = std::string(call.group) + "." + call.name;
        if (called.contains(name) || elsewhere.contains(name))
            continue;
        std::fprintf(stderr, "%s is not tested\n", name.c_str());
        OA_CHECK(false);
    }
}

} // namespace

int main() {
    MenuPlay play;
    const bool opened = play.open_room(2, coast) && play.begin();
    OA_CHECK(opened);
    if (!opened)
        return oa::test::check_exit_status();
    play.steps(played_ticks);
    auto& match = *play.run.battle->state;
    const TempFolder folder;
    uint32_t monarch = match.game.players[computer].units_begin;
    while (monarch < match.game.players[computer].units_end &&
           ((match.slots[monarch].flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
            (match.env.defs[match.slots[monarch].type_index].capability_flags &
             OA_KINGDOMS_CAP_COMMANDER) == 0))
        ++monarch;
    OA_CHECK((match.slots[monarch].flags & OA_KINGDOMS_UNIT_ALIVE) != 0);

    std::set<std::string> called;
    const auto ask = [&](const char* id, const auto& write) {
        Script script;
        write(script);
        const auto stopped = play_script(match, folder, id, script, true);
        if (!stopped.empty())
            std::fprintf(stderr, "%s: %s\n", id, stopped.c_str());
        OA_CHECK(stopped.empty());
        called.merge(script.called);
    };
    ask("library-units", [&](Script& script) { ask_units(match, script); });
    ask("library-types", [&](Script& script) { ask_types(match, script); });
    ask("library-seat", [&](Script& script) { ask_seat(match, script); });
    ask("library-map", [&](Script& script) { ask_map(match, script, monarch); });

    // Without full awareness, a unit out of sight is refused.
    const uint32_t enemy = enemy_of(match);
    OA_CHECK(
        app::match_calls::unit_in_sight(&match, match.game.players[computer], match.slots[enemy]) ==
        0
    );
    Script unaware;
    unaware.expect("unit.seen", whole(enemy), "false");
    unaware.refuse("unit.x", whole(enemy), "needs fullAwareness");
    unaware.expect("unit.x", whole(monarch), whole(match.slots[monarch].pos_x));
    OA_CHECK(play_script(match, folder, "library-unaware", unaware, false).empty());

    // The comparison itself can fail.
    Script wrong;
    wrong.expect("match.tick", "", whole(match.game.sim_tick + 1));
    OA_CHECK(
        play_script(match, folder, "library-wrong", wrong, true).find("match.tick gave") !=
        std::string::npos
    );

    write_seat(match, folder, monarch);
    refuse_what_does_not_serve(play, folder, monarch);

    // No installed unit has a special attack. Give a ground builder that ability
    // as a mod can, and put a reclaimable feature in sight in the first cell.
    auto& builder = place_unit(match, -250, 100, [](const auto& def) {
        return (def.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) != 0 &&
               (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0;
    });
    match.definitions[builder.type_index].capability_flags |= OA_KINGDOMS_CAP_CAN_DGUN;
    const auto scenery =
        match.features.definitions.first(static_cast<std::size_t>(match.game.feature_def_count));
    const auto tree = std::ranges::find_if(scenery, [](const auto& def) {
        return (def.flags & OA_KINGDOMS_FEATURE_RECLAIMABLE) != 0;
    });
    OA_CHECK(tree != scenery.end());
    if (tree != scenery.end()) {
        match.plots.front() = {};
        match.plots.front().feature = static_cast<uint16_t>(tree - scenery.begin());
        match.sight_words.front() = UINT16_MAX;
        const auto slot = slot_text(match, &builder);
        const auto issue = [&](const char* id, int command, const char* name, int count) {
            const auto kind = match.labels.find(name);
            const auto point = slot + ", 524288, 0, 524288";
            ask(id, [&](Script& script) {
                script.expect("order.choose", whole(command) + ", " + point, whole(kind));
                script.write(
                    "order.issue", whole(kind) + ", false, " + point + ", " + whole(count) + ", -1"
                );
            });
            const auto& sites = match.ai_hooks[computer].orders.sites;
            const auto* order =
                builder.node_list == 0 ? nullptr : sites.order_at(sites.context, builder.node_list);
            OA_CHECK(order && order->kind == kind && order->count == count);
            OA_CHECK(order && order->pos_x == 524288 && order->pos_z == 524288);
        };
        issue("library-special", 4, "AttackSpecial", 64);
        // The builder has no weapon for it. The order ends, and the match goes on.
        const auto special = match.labels.find("AttackSpecial");
        play.steps(2);
        const auto& given = match.ai_hooks[computer].orders.sites;
        const auto* left =
            builder.node_list == 0 ? nullptr : given.order_at(given.context, builder.node_list);
        OA_CHECK(left == nullptr || left->kind != special);
        issue("library-reclaim", 12, "Reclaim", 0);
    }

    // A flying unit without the weapon makes its ordinary attack instead.
    auto& flyer = place_unit(match, -250, -100, [](const auto& def) {
        return (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0 &&
               (def.trait_flags & OA_KINGDOMS_TRAIT_HOVER_ATTACK) != 0 && def.weapon_1 != 0 &&
               def.weapon_3 == 0;
    });
    OA_CHECK((flyer.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) == OA_KINGDOMS_UNIT_WEAPON_SELECT);
    OA_CHECK(flyer.weapons[2].weapon == 0);
    orders::order_issue_built(
        match.labels.find("AttackSpecial"),
        0,
        flyer,
        nullptr,
        nullptr,
        0,
        0,
        1,
        0,
        nullptr,
        nullptr,
        match.order_queue
    );
    play.steps(1);
    const auto* flight = orders::order_from_slot(match.order_queue, flyer.node_list);
    OA_CHECK(flight != nullptr && flight->kind == match.labels.find("AirToGroundHover"));

    for (const char* name :
         {"squad.assign",
          "squad.set_value",
          "squad.set_wake",
          "squad.set_engaged",
          "schedule.set_countdown",
          "schedule.set_opened",
          "schedule.set_ready_tick",
          "schedule.set_cursor",
          "tables.set_percent",
          "tables.set_limit",
          "tables.set_priority",
          "grid.set",
          "order.drop",
          "order.squad",
          "aim.set",
          "aim.clear",
          "aim.stance",
          "duty.take"})
        called.insert(name);
    check_every_call_is_asked(called);

    // A script can play the local seat too. Its first failure tells the
    // player once. The next turn advances the built-in squad schedule.
    const uint8_t local = match.game.local_seat;
    Script failing;
    failing.lines << "error('cannot finish my turn')\n";
    OA_CHECK(open_script(match, folder, "broken-turn", failing, true, local).empty());
    if (match.brain_match) {
        OA_CHECK(app::brain_match_playing(match.brain_match.get(), local));
        auto& roster = match.order_tables[local];
        roster.order_countdown = 8;
        play.steps(1);
        OA_CHECK(app::brain_match_stopped(match.brain_match.get(), local).stopped);
        OA_CHECK(roster.order_countdown == 8);
        play.steps(1);
        OA_CHECK(roster.order_countdown == 7);
        int notices = 0;
        for (int32_t i = match.game.ring_read; i != match.game.ring_write;
             i = (i + 1) % OA_KINGDOMS_MESSAGE_COUNT) {
            const std::string_view text = match.game.messages[i].text;
            if (text.find("stopped") != std::string_view::npos &&
                text.find("the engine plays this seat on") != std::string_view::npos)
                ++notices;
        }
        OA_CHECK(notices == 1);
    }
    return oa::test::check_exit_status();
}
