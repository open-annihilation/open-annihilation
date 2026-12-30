// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The terrain calls of game.map: the sight rule, the heights true sight
// reads, the cells a unit of a type would see from a point, and how far its
// weapons reach. Each answer is held to what the match itself does: a unit
// of the type standing there, its own `reaches`, and the match's digest.

#include "match_fixture.hpp"

#include "oa/sim/match_brains/detail/match_internal.hpp"

#include "oa/base/game_loop.hpp"
#include "oa/core/unit.h"
#include "oa/core/weapon_def.h"
#include "oa/core/world.h"
#include "oa/data/script_host/f32.hpp"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/state_hash.hpp"
#include "oa/sim/visibility_state.hpp"

#include "lua.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

namespace brains = oa::sim::brains;
namespace host = oa::data::script_host;
namespace visibility = oa::sim::visibility_state;

constexpr int key_room = 32;
constexpr int text_room = 200;
constexpr int value_room = 64;
constexpr uint32_t digest_ticks = 300;
// The fixture's sight grid, 32 cells a side, and the row of the ridge across it.
constexpr int32_t sight_cells = 32;
constexpr int32_t ridge_row = 16;
constexpr int16_t ray_reach = 6;
// A shell of about 400 world units on level ground at the default gravity.
constexpr int32_t shell_velocity = 462'365;
constexpr int32_t shell_range = 1000;
constexpr float shell_lowest_angle = -0.2F;
constexpr uint16_t circular_sight = visibility::update_sight_grid;
constexpr uint16_t true_sight =
    static_cast<uint16_t>(visibility::update_sight_grid | visibility::altitude_sight_algorithm);
constexpr uint16_t mapping_only = visibility::terrain_mapping;

struct Value {
    enum Kind : uint8_t { kind_absent, kind_flag, kind_whole, kind_words };

    Kind kind{kind_absent};
    bool on{};
    lua_Integer whole{};
    char words[text_room]{};
};

struct Bag {
    char keys[value_room][key_room]{};
    Value values[value_room]{};
    int count{};
};

struct Probe {
    const char* source{};
};

/// Flat ground at height 10, a ridge across row 16, and one ray table of
/// eight straight rays: enough for true sight to hide what is behind the ridge.
struct AltitudeTables {
    std::vector<visibility::AltitudeCell> cells;
    std::vector<visibility::AltitudeSightPattern> patterns;
    visibility::AltitudeSightData data;

    AltitudeTables()
        : cells(
              static_cast<std::size_t>(sight_cells * sight_cells), visibility::AltitudeCell{10, 10}
          ),
          patterns(2) {
        for (int32_t x = 0; x < sight_cells; ++x)
            cells[static_cast<std::size_t>(ridge_row * sight_cells + x)] =
                visibility::AltitudeCell{90, 80};
        constexpr std::array<std::array<int16_t, 2>, 8> directions{
            {{{1, 0}}, {{1, 1}}, {{0, 1}}, {{-1, 1}}, {{-1, 0}}, {{-1, -1}}, {{0, -1}}, {{1, -1}}}
        };
        for (const auto& direction : directions) {
            visibility::SightRay ray;
            for (int16_t step = 1; step <= ray_reach; ++step)
                ray.offsets.push_back(
                    {static_cast<int16_t>(direction[0] * step),
                     static_cast<int16_t>(direction[1] * step)}
                );
            patterns[0].rays.push_back(ray);
        }
        data = visibility::AltitudeSightData{sight_cells, sight_cells, cells, patterns};
    }

    AltitudeTables(const AltitudeTables&) = delete;
    AltitudeTables& operator=(const AltitudeTables&) = delete;
};

const Value& find(const Bag& bag, const char* key) {
    for (int index = 0; index < bag.count; ++index) {
        if (std::strcmp(bag.keys[index], key) == 0)
            return bag.values[index];
    }
    static const Value missing;
    return missing;
}

void expect_int(const Bag& bag, const char* key, lua_Integer want) {
    const Value& got = find(bag, key);
    if (got.kind == Value::kind_whole && got.whole == want)
        return;
    throw std::runtime_error(
        std::string(key) + " got " + std::to_string(static_cast<long long>(got.whole)) + " want " +
        std::to_string(static_cast<long long>(want))
    );
}

lua_Integer whole_of(const Bag& bag, const char* key) {
    const Value& got = find(bag, key);
    if (got.kind != Value::kind_whole)
        throw std::runtime_error(std::string(key) + " is not a whole number");
    return got.whole;
}

void expect_flag(const Bag& bag, const char* key, bool want) {
    const Value& got = find(bag, key);
    if (got.kind == Value::kind_flag && got.on == want)
        return;
    throw std::runtime_error(
        std::string(key) +
        (got.kind == Value::kind_flag ? (got.on ? " was true" : " was false") : " was not a flag")
    );
}

void expect_text(const Bag& bag, const char* key, const char* part) {
    const Value& got = find(bag, key);
    if (got.kind == Value::kind_words && part != nullptr && std::strstr(got.words, part) != nullptr)
        return;
    throw std::runtime_error(
        std::string(key) + " got '" + got.words + "' want '" + (part == nullptr ? "" : part) + "'"
    );
}

void store_value(Bag& bag, lua_State* lua, const char* key, std::size_t length) {
    CHECK(bag.count < value_room);
    std::size_t used = length;
    if (used >= static_cast<std::size_t>(key_room))
        used = static_cast<std::size_t>(key_room - 1);
    std::memcpy(bag.keys[bag.count], key, used);
    bag.keys[bag.count][used] = '\0';
    Value& value = bag.values[bag.count];
    ++bag.count;
    if (lua_isboolean(lua, -1) != 0) {
        value.kind = Value::kind_flag;
        value.on = lua_toboolean(lua, -1) != 0;
        return;
    }
    if (lua_isinteger(lua, -1) != 0) {
        value.kind = Value::kind_whole;
        value.whole = lua_tointeger(lua, -1);
        return;
    }
    if (lua_type(lua, -1) == LUA_TSTRING) {
        std::size_t size = 0;
        const char* text = lua_tolstring(lua, -1, &size);
        value.kind = Value::kind_words;
        if (size >= static_cast<std::size_t>(text_room))
            size = static_cast<std::size_t>(text_room - 1);
        if (text != nullptr)
            std::memcpy(value.words, text, size);
        value.words[size] = '\0';
    }
}

void read_got(void* context, lua_State* lua) {
    auto* bag = static_cast<Bag*>(context);
    bag->count = 0;
    lua_getglobal(lua, "got");
    if (!lua_istable(lua, -1)) {
        lua_pop(lua, 1);
        return;
    }
    const int table = lua_gettop(lua);
    lua_pushnil(lua);
    while (lua_next(lua, table) != 0) {
        std::size_t length = 0;
        if (lua_type(lua, -2) == LUA_TSTRING) {
            const char* key = lua_tolstring(lua, -2, &length);
            store_value(*bag, lua, key, length);
        }
        lua_pop(lua, 1);
    }
    lua_pop(lua, 1);
}

int push_chunk(void* context, lua_State* lua) {
    const auto* probe = static_cast<const Probe*>(context);
    if (probe == nullptr || probe->source == nullptr)
        return luaL_error(lua, "missing probe");
    if (luaL_loadstring(lua, probe->source) != 0) {
        const char* message = lua_tostring(lua, -1);
        return luaL_error(lua, "%s", message == nullptr ? "probe failed to load" : message);
    }
    return 1;
}

void run_chunk(host::Sandbox& sandbox, const char* source) {
    Probe probe{source};
    host::CallHooks hooks;
    hooks.context = &probe;
    hooks.push = push_chunk;
    host::ScriptError error;
    if (!sandbox.call("probe", hooks, error))
        throw std::runtime_error(error.message.empty() ? "probe failed" : error.message);
}

Bag probe(host::Sandbox& sandbox, const char* source) {
    run_chunk(sandbox, source);
    Bag bag;
    host::ScriptError error;
    if (!sandbox.run_host("read", &bag, read_got, error))
        throw std::runtime_error(error.message.empty() ? "read failed" : error.message);
    return bag;
}

uint64_t spent(host::Sandbox& sandbox, const char* source) {
    run_chunk(sandbox, source);
    return sandbox.instructions_used();
}

struct PushRequest {
    brains::UnitRef ref{};
    brains::Seat* seat{};
    const char* global_name{};
};

void push_named(void* context, lua_State* lua) {
    auto* request = static_cast<PushRequest*>(context);
    brains::push_unit(lua, *request->seat, request->ref);
    lua_setglobal(lua, request->global_name);
}

void push_global(
    host::Sandbox& sandbox, Fixture& fixture, const sim::unit_spawn::Slot& slot, const char* name
) {
    const auto& held = fixture.match->seat_state();
    CHECK(static_cast<bool>(held));
    auto* seated = static_cast<brains::Brains*>(held.get());
    CHECK(seated != nullptr && seated->seats[computer] != nullptr);
    PushRequest request{
        brains::unit_ref(*fixture.match, slot.unit_index), seated->seats[computer].get(), name
    };
    host::ScriptError error;
    if (!sandbox.run_host("push-unit", &request, push_named, error))
        throw std::runtime_error(error.message.empty() ? "push unit failed" : error.message);
}

host::Sandbox& seat_reader(Fixture& fixture, const char* script) {
    const std::string text = script;
    const auto bytes =
        std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(text.data()), text.size()};
    brains::PackageFile file{"brain.lua", bytes};
    brains::SeatSpec spec;
    spec.player = computer;
    spec.id = "terrain-reader";
    spec.name = "Terrain Reader";
    spec.version = "1";
    spec.entry = "brain.lua";
    spec.level = "steady";
    spec.difficulty = OA_DIFFICULTY_MEDIUM;
    spec.files = std::span<const brains::PackageFile>{&file, 1};
    const brains::SeatOutcome outcome = brains::seat_brain(*fixture.match, spec);
    if (outcome.result != brains::SeatResult::seated)
        throw std::runtime_error(
            std::string("seat failed: ") + outcome.reason.data() + " " + outcome.error.message
        );
    host::Sandbox* sandbox = brains::seat_sandbox(*fixture.match, computer);
    CHECK(sandbox != nullptr);
    return *sandbox;
}

constexpr const char* idle_brain = R"(
local hooks = {}
function hooks.fits()
    return true
end
return hooks
)";

// Every terrain call, every turn, from the seat's own units and from points.
constexpr const char* asking_brain = R"(
local hooks = {}
function hooks.fits()
    return true
end
function hooks.onTick(tick)
    local map = game.map
    local list = me:units()
    turns = (turns or 0) + 1
    asked_units = #list
    local point = {x = 300 + tick % 200, z = 420}
    for _, unit in ipairs(list) do
        map:sight(unit, unit.type)
        map:sees(unit, point, unit.type)
        map:reaches(unit.type, unit, point)
        map:reach(unit.type, 10 + tick % 50, 0)
    end
    map:sight(point, 1)
    map:sight_heights(tick % 40, 3)
    local rule = map.sight_rule
end
return hooks
)";

// A unit of the vehicle's type standing where `viewer` stands sees exactly the
// cells the seat's coverage holds, with `viewer` its only unit.
constexpr const char* sight_source = R"(
local map = game.map
local cells = map:sight(viewer, units[1])
local seen = {}
local sorted = true
for i, n in ipairs(cells) do
    seen[n] = true
    if i > 1 and cells[i - 1] >= n then sorted = false end
end
local w, h = me.sight.width, me.sight.height
local differ = 0
local shown = 0
for cz = 0, h - 1 do
    for cx = 0, w - 1 do
        local a = me.sight:at(cx, cz)
        if a then shown = shown + 1 end
        if a ~= (seen[cz * w + cx] == true) then differ = differ + 1 end
    end
end
local first = cells[1]
local inside = {x = (first % w) * 32 + 16, z = (first // w) * 32 + 16, y = 0}
local ground = map:ground(viewer.x, viewer.z)
local stand = map:sight({x = viewer.x, z = viewer.z}, 1)
local given = map:sight({x = viewer.x, z = viewer.z, y = ground}, 1)
local same_stand = #stand == #given
for i = 1, #stand do
    if stand[i] ~= given[i] then same_stand = false end
end
local beyond = 0
for _, n in ipairs(cells) do
    if n // w > 16 then beyond = beyond + 1 end
end
got = {
    rule = map.sight_rule,
    count = #cells,
    shown = shown,
    differ = differ,
    sorted = sorted,
    same_stand = same_stand,
    beyond = beyond,
    sees_inside = map:sees(viewer, inside, units[1]),
    sees_far = map:sees(viewer, {x = 1000, z = 1000, y = 0}, units[1]),
    sees_off = map:sees(viewer, {x = -40, z = 10, y = 0}, units[1]),
    hidden_nil = map:sight(stranger, units[1]) == nil,
    hidden_sees = map:sees(viewer, stranger, units[1]) == nil,
}
)";

constexpr const char* heights_source = R"(
local map = game.map
local low, high = map:sight_heights(5, 16)
local flat_low, flat_high = map:sight_heights(5, 3)
got = {
    low = low,
    high = high,
    flat_low = flat_low,
    flat_high = flat_high,
    off_nil = map:sight_heights(-1, 0) == nil,
    past_nil = map:sight_heights(32, 0) == nil,
}
)";

constexpr const char* errors_source = R"(
local map = game.map
local function text_of(fn)
    local ok, err = pcall(fn)
    if ok then return "no error" end
    return tostring(err)
end
got = {
    name_type = text_of(function() return map:sight({x = 1, z = 1}, "ARMCV") end),
    no_type = text_of(function() return map:sight({x = 1, z = 1}, 999) end),
    no_point = text_of(function() return map:sight(7, 1) end),
    bad_cell = text_of(function() return map:sight_heights(1.5, 2) end),
    bad_slot = text_of(function() return map:reach(units[4], 0, 0, 4) end),
    bad_height = text_of(function() return map:reach(units[4], "high", 0) end),
    far_height = text_of(function() return map:reach(units[4], 40000, 0) end),
    not_map = text_of(function() return map.sight({}, {x = 1, z = 1}, 1) end),
}
)";

// The silo's own `reaches` against the same test from its type at its place.
constexpr const char* reach_source = R"(
local map = game.map
local agree, asked = 0, 0
for _, dx in ipairs({0, 100, 300, 390, 399, 400, 401, 420, 600, 999, 1001}) do
    for _, dy in ipairs({-60, 0, 40}) do
        local point = {x = silo.x + dx, z = silo.z, y = dy}
        asked = asked + 1
        if silo:reaches(point) == map:reaches(units[4], silo, point) then
            agree = agree + 1
        end
    end
end
local level = map:reach(units[4], 100, 100)
local down = map:reach(units[4], 200, 50)
local up = map:reach(units[4], 50, 100)
-- A shell that peaks 100 units over its gun cannot climb 150 below a quarter turn.
local cliff = map:reach(units[4], 50, 200)
local from = {x = 100, z = 100, y = 200}
got = {
    agree = agree,
    asked = asked,
    level = level,
    down = down,
    up = up,
    cliff_nil = cliff == nil,
    edge_in = map:reaches(units[4], from, {x = 100 + down, z = 100, y = 50}),
    edge_out = map:reaches(units[4], from, {x = 100 + down + 1, z = 100, y = 50}),
    fixed_same = map:reach(units[4], fixed(100), 100) == level,
    empty_slot = map:reach(units[4], 0, 0, 2) == nil,
    unarmed = map:reaches(units[2], from, from) == nil,
    by_index = map:reach(4, 100, 100) == level,
}
)";

Fixture& armed(Fixture& fixture) {
    // The silo's weapon becomes a slow shell, so height changes its reach.
    const oa::WeaponDef* record = fixture.match->type_weapon_record(silo, 0);
    CHECK(record != nullptr);
    auto* shell = const_cast<oa::WeaponDef*>(record);
    shell->flags |= OA_WEAPON_FLAG_BALLISTIC;
    shell->range = shell_range;
    shell->weapon_velocity = shell_velocity;
    shell->min_barrel_angle = shell_lowest_angle;
    CHECK(fixture.match->type_weapon_record(silo, 1) == nullptr);
    CHECK(fixture.match->type_weapon_record(collector, 0) == nullptr);
    return fixture;
}

void read_sight(uint16_t rules, const AltitudeTables& tables, const char* rule_word) {
    Fixture fixture(0, true, {}, 0, 1, {}, rules, false, 40, 0, 0, &tables.data);
    host::Sandbox& sandbox = seat_reader(fixture, idle_brain);
    // Plot row 24 is sight row 12, six cells north of the ridge.
    auto& viewer = fixture.spawn(computer, vehicle, 30, 24);
    // Far outside the vehicle's sight, and not the seat's.
    auto& stranger = fixture.spawn(0, vehicle, 60, 2);
    CHECK(!fixture.match->unit_visible(computer, stranger.unit_index));
    push_global(sandbox, fixture, viewer, "viewer");
    push_global(sandbox, fixture, stranger, "stranger");
    const Bag got = probe(sandbox, sight_source);
    expect_text(got, "rule", rule_word);
    expect_int(got, "differ", 0);
    const lua_Integer count = whole_of(got, "count");
    CHECK(count > 0);
    expect_int(got, "shown", count);
    expect_flag(got, "sorted", true);
    expect_flag(got, "same_stand", true);
    expect_flag(got, "sees_inside", true);
    expect_flag(got, "sees_far", false);
    expect_flag(got, "sees_off", false);
    expect_flag(got, "hidden_nil", true);
    expect_flag(got, "hidden_sees", true);
    if (rules == true_sight) {
        // The ridge hides the rows behind it.
        expect_int(got, "beyond", 0);
    } else {
        CHECK(whole_of(got, "beyond") > 0);
    }
    // One cell of the sight per charge unit, twice over for the walk and once
    // for the list, plus the call's own 16. The circular mask counts each of
    // its cells once.
    if (rules == circular_sight) {
        const uint64_t idle = spent(sandbox, "local cells = nil");
        const uint64_t used = spent(sandbox, "local cells = game.map:sight(viewer, units[1])");
        const auto least = static_cast<uint64_t>(16 + 3 * count);
        if (used - idle < least || used - idle > least + 40)
            throw std::runtime_error(
                "sight charged " + std::to_string(used - idle) + " for " + std::to_string(count) +
                " cells"
            );
    }
}

void read_heights(const AltitudeTables& tables) {
    Fixture fixture(0, true, {}, 0, 1, {}, true_sight, false, 40, 0, 0, &tables.data);
    host::Sandbox& sandbox = seat_reader(fixture, idle_brain);
    const Bag got = probe(sandbox, heights_source);
    expect_int(got, "low", 80);
    expect_int(got, "high", 90);
    expect_int(got, "flat_low", 10);
    expect_int(got, "flat_high", 10);
    expect_flag(got, "off_nil", true);
    expect_flag(got, "past_nil", true);
    // A match with no altitude heights has none to read.
    Fixture plain(0, true, {}, 0, 1, {}, circular_sight);
    host::Sandbox& plain_sandbox = seat_reader(plain, idle_brain);
    const Bag none = probe(plain_sandbox, "got = { none = game.map:sight_heights(5, 16) == nil }");
    expect_flag(none, "none", true);
}

void read_errors(const AltitudeTables& tables) {
    Fixture fixture(0, true, {}, 0, 1, {}, circular_sight, false, 40, 0, 0, &tables.data);
    host::Sandbox& sandbox = seat_reader(fixture, idle_brain);
    const Bag got = probe(sandbox, errors_source);
    expect_text(got, "name_type", "map:sight expects a unit type: a record or an index");
    expect_text(got, "no_type", "map:sight: unknown unit type 999");
    expect_text(got, "no_point", "map:sight expects a position or a unit");
    expect_text(got, "bad_cell", "map:sight_heights: a cell must be an integer");
    expect_text(got, "bad_slot", "map:reach expects a weapon from 1 to 3");
    expect_text(got, "bad_height", "map:reach: a height must be a whole number or a fixed value");
    expect_text(got, "far_height", "map:reach: a height is outside -32768 to 32767");
    expect_text(got, "not_map", "map:sight expects the map");
}

void read_reach(const AltitudeTables& tables) {
    Fixture fixture(0, true, {}, 0, 1, {}, circular_sight, false, 40, 0, 0, &tables.data);
    armed(fixture);
    host::Sandbox& sandbox = seat_reader(fixture, idle_brain);
    auto& silo_slot = fixture.spawn(computer, silo, 20, 20);
    push_global(sandbox, fixture, silo_slot, "silo");
    const Bag got = probe(sandbox, reach_source);
    expect_int(got, "agree", whole_of(got, "asked"));
    const lua_Integer level = whole_of(got, "level");
    CHECK(level > 300 && level < 500);
    CHECK(whole_of(got, "down") > level);
    CHECK(whole_of(got, "up") < level);
    expect_flag(got, "cliff_nil", true);
    expect_flag(got, "edge_in", true);
    expect_flag(got, "edge_out", false);
    expect_flag(got, "fixed_same", true);
    expect_flag(got, "empty_slot", true);
    expect_flag(got, "unarmed", true);
    expect_flag(got, "by_index", true);
}

void read_rules(const AltitudeTables& tables) {
    Fixture permanent(0, true, {}, 0, 1, {}, mapping_only, false, 40, 0, 0, &tables.data);
    host::Sandbox& sandbox = seat_reader(permanent, idle_brain);
    const Bag got = probe(sandbox, "got = { rule = game.map.sight_rule }");
    expect_text(got, "rule", "permanent");
}

// A brain asking every terrain question every turn plays the same match as
// one that asks nothing: the same digest, sight and mapped cells.
void same_match(const AltitudeTables& tables) {
    for (const uint16_t rules : {circular_sight, true_sight}) {
        Fixture idle(0, true, {}, 0, 3, {}, rules, false, 40, 0, 0, &tables.data);
        Fixture asking(0, true, {}, 0, 3, {}, rules, false, 40, 0, 0, &tables.data);
        armed(idle);
        armed(asking);
        seat_reader(idle, idle_brain);
        host::Sandbox& sandbox = seat_reader(asking, asking_brain);
        for (Fixture* fixture : {&idle, &asking}) {
            fixture->spawn(computer, vehicle, 30, 24);
            fixture->spawn(computer, silo, 20, 20);
            fixture->spawn(0, vehicle, 40, 30);
        }
        for (uint32_t step = 0; step < digest_ticks; ++step) {
            for (Fixture* fixture : {&idle, &asking}) {
                ++fixture->match->state().game.tick;
                fixture->match->tick();
            }
        }
        CHECK(!sandbox.failed());
        const Bag turns = probe(sandbox, "got = { turns = turns, units = asked_units }");
        CHECK(whole_of(turns, "turns") >= static_cast<lua_Integer>(digest_ticks / 2));
        expect_int(turns, "units", 2);
        const oa::base::game_loop::Timing timing{};
        CHECK(
            oa::sim::trace::match_state_hash(*idle.match, timing, 0, 0, nullptr) ==
            oa::sim::trace::match_state_hash(*asking.match, timing, 0, 0, nullptr)
        );
        CHECK(idle.match->random_state() == asking.match->random_state());
        for (uint8_t player = 0; player < 2; ++player) {
            const auto left = idle.match->seat_coverage(player);
            const auto right = asking.match->seat_coverage(player);
            CHECK(std::equal(left.begin(), left.end(), right.begin(), right.end()));
        }
        const auto& left_bits = idle.match->sight().player_bits;
        const auto& right_bits = asking.match->sight().player_bits;
        CHECK(left_bits == right_bits);
    }
}

} // namespace

int main() {
    try {
        const AltitudeTables tables;
        read_sight(circular_sight, tables, "circular");
        read_sight(true_sight, tables, "true");
        read_heights(tables);
        read_errors(tables);
        read_reach(tables);
        read_rules(tables);
        same_match(tables);
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "sim-brains-terrain: %s\n", error.what());
        return 1;
    }
}
