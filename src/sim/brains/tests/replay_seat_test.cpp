// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Replay seats during playback: a read-only brain beside a recorded, mirrored
// player. Its orders are refused and counted, it changes nothing in the
// match, and it reads the match as a computer seat in that slot would, its
// building sites included, under standard and true sight. The made-up brain
// is steady-commander. The fixture map is the computer-build map.

#include "match_fixture.hpp"

#include "oa/base/game_loop.hpp"
#include "oa/core/player.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/brain_facts.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/unit_spawn/spawn.hpp"
#include "oa/sim/state_hash.hpp"
#include "oa/sim/visibility_state.hpp"

#include "lua.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace brains = oa::sim::brains;
namespace host = oa::data::script_host;

constexpr uint8_t ally_player = 2;
constexpr int32_t radar_reach = 400;
constexpr int32_t one_unit = static_cast<int32_t>(1u << 16);
constexpr uint16_t mapping_and_line_of_sight = static_cast<uint16_t>(
    sim::visibility_state::terrain_mapping | sim::visibility_state::update_sight_grid
);
// True sight without mapping, the rules most recorded games were played under.
constexpr uint16_t true_sight = static_cast<uint16_t>(
    sim::visibility_state::update_sight_grid | sim::visibility_state::altitude_sight_algorithm
);
// The fixture's sight grid, 32 cells of 32 world units each way, and the
// sight cells a ray of the altitude test's table reaches.
constexpr int32_t sight_cells = 32;
constexpr int16_t ray_reach = 6;
// Building sites the site tests ask about: one beside player 1's unit and
// one far from it.
constexpr int32_t near_site = 8;
constexpr int32_t far_site = 40;
// Every order method a unit handle offers, each given once a turn.
constexpr uint32_t order_methods = 22;
constexpr const char* idle_script = "return { fits = function() return true end }\n";

// Each turn the brain gives every order to its first unit, assigns it a
// squad, says a line and draws its own stream, and keeps what came back.
constexpr const char* ordering_script = R"(local hooks = {}
function hooks.onTick(tick)
  local units = me:units()
  local a, b = units[1], units[2]
  if a == nil or b == nil then return end
  local p = {x = 200, z = 200}
  local results = {
    a:move(p), a:patrol(p), a:attack(b), a:attack_ground(p), a:attack_point(p), a:dgun(p),
    a:guard(b), a:repair(b), a:help(b), a:reclaim(b), a:capture(b),
    a:build("ARMSOLAR", p), a:queue("ARMSOLAR"), a:requeue("ARMSOLAR", 1), a:load(b),
    a:unload(p), a:stop(), a:on(false), a:cloak(true), a:stockpile(), a:self_destruct(),
    a:stance({move = "hold", fire = "hold"}),
  }
  asked = #results
  given = 0
  for i = 1, #results do
    if results[i] then given = given + 1 end
  end
  assigned = me:assign(a, 3) and 1 or 0
  local said, why = brain.say("hello")
  said_text = (said and "sent" or "refused") .. " " .. tostring(why)
  drawn = brain.random(100)
  local counts = brain.order_counts()
  local totals = brain.order_counts("match")
  turn_replay = counts.replay
  turn_given = counts.given
  turn_other = counts.not_own + counts.dead + counts.not_seen + counts.not_buildable +
    counts.over_limit + counts.by_engine
  match_replay = totals.replay
end
return hooks
)";

// Reads every layer of a 16-by-16 grid into one line of text.
constexpr const char* grid_probe = R"(local g = brain.grid({'sight', 'explored', 'water', 'height',
  'metal', 'own', 'allies', 'enemies', 'threat', 'radar'}, 16)
local parts = {}
for i = 1, 10 * 16 * 16 do
  parts[#parts + 1] = tostring(g:get(i):raw())
end
grid_text = table.concat(parts, ",")
radar_count = #me.radar
)";

// The enemies and the contacts a unit set holds, and how many of each.
constexpr const char* unit_set_probe = R"(local function set_text(who)
  local t, handles = brain.unit_set{who = who, fields = {'x', 'z', 'type'}, limit = 16}
  local parts = {}
  for i = 1, 3 * 16 do
    parts[#parts + 1] = tostring(t:get(i):raw())
  end
  return table.concat(parts, ",") .. "|" .. tostring(#handles), #handles
end
enemies_text, enemy_count = set_text('enemies')
contacts_text, contact_count = set_text('contacts')
)";

// The seen list as slots, and when it was filed.
constexpr const char* seen_probe = R"(local parts = {}
for _, unit in ipairs(me.seen) do
  parts[#parts + 1] = tostring(unit.slot)
end
seen_text = table.concat(parts, ",")
seen_count = #me.seen
seen_tick = me.seen_tick
)";

struct Chunk {
    const char* source{};
};

/// Flat ground at height 0 and one ray table of eight straight rays, enough
/// for true sight to stamp a unit's sight in the fixture's grid.
struct AltitudeTables {
    std::vector<sim::visibility_state::AltitudeCell> cells;
    std::vector<sim::visibility_state::AltitudeSightPattern> patterns;
    sim::visibility_state::AltitudeSightData data;

    AltitudeTables() : cells(static_cast<std::size_t>(sight_cells * sight_cells)), patterns(2) {
        // Every sight of 32 or more selects the first table: the second, the
        // last, is never read.
        constexpr std::array<std::array<int16_t, 2>, 8> directions{
            {{{1, 0}}, {{1, 1}}, {{0, 1}}, {{-1, 1}}, {{-1, 0}}, {{-1, -1}}, {{0, -1}}, {{1, -1}}}
        };
        for (const auto& direction : directions) {
            sim::visibility_state::SightRay ray;
            for (int16_t step = 1; step <= ray_reach; ++step)
                ray.offsets.push_back(
                    {static_cast<int16_t>(direction[0] * step),
                     static_cast<int16_t>(direction[1] * step)}
                );
            patterns[0].rays.push_back(ray);
        }
        data = sim::visibility_state::AltitudeSightData{sight_cells, sight_cells, cells, patterns};
    }

    AltitudeTables(const AltitudeTables&) = delete;
    AltitudeTables& operator=(const AltitudeTables&) = delete;
};

struct IntGlobal {
    const char* name{};
    lua_Integer value{};
    bool found{};
};

struct TextGlobal {
    const char* name{};
    std::string value;
    bool found{};
};

struct Report {
    int stops{};
    uint8_t player{};
    std::string message;
};

void stopped(void* context, uint8_t player, uint32_t, const host::ScriptError& error) {
    auto* report = static_cast<Report*>(context);
    report->stops += 1;
    report->player = player;
    report->message = error.message;
}

void listen(Fixture& fixture, Report& report) {
    brains::ReportHooks hooks;
    hooks.context = &report;
    hooks.stopped = &stopped;
    brains::set_report_hooks(*fixture.match, hooks);
}

/// Makes player 1 of the computer-build match a recorded player, mirrored
/// as playback mirrors every recorded player.
///
/// @param fixture the match
void record(Fixture& fixture) {
    fixture.match->simulation().players[computer].status = OA_PLAYER_STATUS_MIRRORED;
}

/// Leaves a match as playback leaves it once its players are bound: the
/// viewer is shown the whole map, the game's mapping and line-of-sight rules
/// cleared and the grids filled again, and a watch started afterwards keeps
/// the recorded game's rules.
///
/// @param fixture the match
/// @param recorded_rules the rules the recorded game was played under
void show_whole_map(Fixture& fixture, uint16_t recorded_rules) {
    auto& game = fixture.match->state().game;
    constexpr uint16_t shown_everywhere =
        sim::visibility_state::terrain_mapping | sim::visibility_state::update_sight_grid;
    game.visibility_flags = static_cast<uint8_t>(game.visibility_flags & ~shown_everywhere);
    fixture.match->reset_sight_buffers(true);
    fixture.match->set_watch_rules(recorded_rules);
}

/// Fills a match's sight grids as a match's start does: the terrain explored
/// by everyone when the rules have no mapping, by no one when they do.
///
/// @param fixture the match
void start_sight(Fixture& fixture) {
    fixture.match->reset_sight_buffers(true);
}

/// Seats one script for player 1, as a replay seat or as a computer seat.
brains::SeatOutcome seat_script(
    Fixture& fixture, const std::string& script, bool replay, const host::Bank* bank = nullptr
) {
    std::vector<brains::PackageFile> files;
    files.push_back(
        brains::PackageFile{
            "brain.lua",
            std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(script.data()), script.size()}
        }
    );
    brains::SeatSpec spec;
    spec.player = computer;
    spec.id = "steady-commander";
    spec.name = "Steady Commander";
    spec.version = "1.0";
    spec.entry = "brain.lua";
    spec.level = "steady";
    spec.difficulty = OA_DIFFICULTY_MEDIUM;
    spec.files = files;
    if (bank != nullptr)
        spec.bank = *bank;
    return replay ? brains::seat_replay_brain(*fixture.match, spec)
                  : brains::seat_brain(*fixture.match, spec);
}

void require_seated(const brains::SeatOutcome& outcome) {
    if (outcome.result == brains::SeatResult::seated)
        return;
    throw std::runtime_error(
        std::string("seat failed: ") + outcome.reason.data() + " " + outcome.error.message
    );
}

void expect_refused(const brains::SeatOutcome& outcome, const char* text) {
    if (outcome.result != brains::SeatResult::refused || std::string(outcome.reason.data()) != text)
        throw std::runtime_error(std::string("reason: ") + outcome.reason.data());
}

int push_chunk(void* context, lua_State* lua) {
    const auto* chunk = static_cast<const Chunk*>(context);
    if (luaL_loadstring(lua, chunk->source) != 0) {
        const char* message = lua_tostring(lua, -1);
        return luaL_error(lua, "%s", message != nullptr ? message : "probe failed to load");
    }
    return 0;
}

void probe(host::Sandbox& sandbox, const char* source) {
    Chunk chunk{source};
    host::CallHooks hooks;
    hooks.context = &chunk;
    hooks.push = push_chunk;
    host::ScriptError error;
    if (!sandbox.call("probe", hooks, error))
        throw std::runtime_error(error.message.empty() ? "probe failed" : error.message);
}

void read_int(void* context, lua_State* lua) {
    auto* box = static_cast<IntGlobal*>(context);
    lua_getglobal(lua, box->name);
    box->found = lua_isinteger(lua, -1) != 0;
    if (box->found)
        box->value = lua_tointeger(lua, -1);
    lua_pop(lua, 1);
}

void read_text(void* context, lua_State* lua) {
    auto* box = static_cast<TextGlobal*>(context);
    lua_getglobal(lua, box->name);
    box->found = lua_type(lua, -1) == LUA_TSTRING;
    if (box->found) {
        std::size_t length = 0;
        const char* text = lua_tolstring(lua, -1, &length);
        box->value.assign(text, length);
    }
    lua_pop(lua, 1);
}

lua_Integer global_int(host::Sandbox& sandbox, const char* name) {
    IntGlobal box{name, 0, false};
    host::ScriptError error;
    if (!sandbox.run_host("read-int", &box, read_int, error))
        throw std::runtime_error(error.message.empty() ? "read failed" : error.message);
    if (!box.found)
        throw std::runtime_error(std::string(name) + " is not an integer");
    return box.value;
}

std::string global_text(host::Sandbox& sandbox, const char* name) {
    TextGlobal box{name, {}, false};
    host::ScriptError error;
    if (!sandbox.run_host("read-text", &box, read_text, error))
        throw std::runtime_error(error.message.empty() ? "read failed" : error.message);
    if (!box.found)
        throw std::runtime_error(std::string(name) + " is not text");
    return box.value;
}

void expect_int(host::Sandbox& sandbox, const char* name, lua_Integer want) {
    const lua_Integer got = global_int(sandbox, name);
    if (got != want)
        throw std::runtime_error(std::string(name) + " got " + std::to_string(got));
}

void expect_text(host::Sandbox& sandbox, const char* name, const char* want) {
    const std::string got = global_text(sandbox, name);
    if (got != want)
        throw std::runtime_error(std::string(name) + " got " + got);
}

/// Asks brain.site whether ARMSOLAR may stand at a cell.
///
/// @param sandbox the seat's sandbox
/// @param cell the site's top-left cell, the same across and down
/// @return true when the site is clear
bool ask_site(host::Sandbox& sandbox, int32_t cell) {
    const std::string source = "site_clear = brain.site('ARMSOLAR', " + std::to_string(cell) +
                               ", " + std::to_string(cell) + ") and 1 or 0\n";
    probe(sandbox, source.c_str());
    return global_int(sandbox, "site_clear") == 1;
}

/// Asks the match the brains' site question for player 1 at a cell, through
/// the seat's view or through the match's own grids.
///
/// @param fixture the match
/// @param cell the site's top-left cell, the same across and down
/// @param seat_view whether the seat's own explored ground and sight count
/// @return true when the site is clear
bool site_through(Fixture& fixture, int32_t cell, bool seat_view) {
    sim::match_runtime::BuildSiteOptions options;
    options.mapped_player = computer;
    options.seat_view = seat_view;
    return fixture.match->building_site(collector, cell, cell, 0, computer, options).has_value();
}

host::Sandbox& sandbox_of(Fixture& fixture) {
    host::Sandbox* sandbox = brains::seat_sandbox(*fixture.match, computer);
    CHECK(sandbox != nullptr);
    return *sandbox;
}

void advance(Fixture& fixture) {
    ++fixture.match->state().game.tick;
    fixture.match->tick();
}

uint64_t state_hash(Fixture& fixture) {
    const oa::base::game_loop::Timing timing{};
    return oa::sim::trace::match_state_hash(*fixture.match, timing, 0, 0, nullptr);
}

void lift(Fixture& fixture, sim::unit_spawn::Slot& slot, int32_t cell_x, int32_t cell_z) {
    const auto centre = [](int32_t cell) {
        return static_cast<int32_t>(static_cast<uint32_t>(cell * 16 + 8) << 16);
    };
    fixture.match->place_unit_at(slot.unit_index, centre(cell_x), one_unit, centre(cell_z), 1);
}

/// The units of place_battle a test names.
struct Battle {
    uint16_t far{};   ///< the enemy out of player 1's sight
    uint16_t tower{}; ///< player 1's radar tower
};

/// Player 1's units near the local player's, a far enemy, an ally of player 1
/// and a radar tower, so every grid layer holds something.
///
/// @param fixture the match
/// @return the far enemy and the tower
Battle place_battle(Fixture& fixture) {
    fixture.match->simulation().players[ally_player].present = true;
    fixture.match->simulation().players[ally_player].status = OA_PLAYER_STATUS_LOCAL;
    std::array<uint8_t, 10> allies{};
    allies[computer] = 1;
    allies[ally_player] = 1;
    fixture.match->configure_player_alliances(computer, allies);
    fixture.match->configure_player_alliances(ally_player, allies);
    auto& own = fixture.spawn(computer, vehicle, 4, 4);
    auto& ally = fixture.spawn(ally_player, vehicle, 5, 4);
    auto& enemy = fixture.spawn(0, vehicle, 4, 5);
    auto& armed = fixture.spawn(0, silo, 6, 4);
    auto& far = fixture.spawn(0, vehicle, 40, 8);
    auto& tower = fixture.spawn(computer, vehicle, 8, 8);
    auto& blip = fixture.spawn(0, vehicle, 32, 8);
    lift(fixture, own, 4, 4);
    lift(fixture, ally, 5, 4);
    lift(fixture, enemy, 4, 5);
    lift(fixture, armed, 6, 4);
    lift(fixture, far, 40, 8);
    lift(fixture, tower, 8, 8);
    lift(fixture, blip, 32, 8);
    auto& table = fixture.match->state().unit_defs[vehicle];
    table.radar_distance = static_cast<int16_t>(radar_reach);
    table.sonar_distance = 0;
    tower.state_flags = static_cast<uint8_t>(tower.state_flags | OA_UNIT_STATE_ACTIVE);
    return Battle{static_cast<uint16_t>(far.unit_index), static_cast<uint16_t>(tower.unit_index)};
}

void test_seat_rules() {
    {
        Fixture fixture;
        expect_refused(
            seat_script(fixture, idle_script, true), "the player is not a recorded player"
        );
        CHECK(!fixture.match->player_watched(computer));
        CHECK(!fixture.match->player_contacts_kept(computer));
    }
    Fixture fixture;
    record(fixture);
    expect_refused(seat_script(fixture, idle_script, false), "the player is not a computer");
    require_seated(seat_script(fixture, idle_script, true));
    CHECK(brains::replay_brain_seated(*fixture.match, computer));
    CHECK(!brains::brain_seated(*fixture.match, computer));
    CHECK(fixture.match->player_watched(computer));
    CHECK(fixture.match->player_contacts_kept(computer));
    CHECK(fixture.match->simulation().players[computer].status == OA_PLAYER_STATUS_MIRRORED);
    expect_refused(seat_script(fixture, idle_script, true), "the seat already has a brain");

    // A replay seat that declines leaves no watch and no radar picture behind.
    Fixture declined;
    record(declined);
    const brains::SeatOutcome outcome =
        seat_script(declined, "return { fits = function() return 'not this one' end }\n", true);
    CHECK(outcome.result == brains::SeatResult::does_not_fit);
    CHECK(!brains::replay_brain_seated(*declined.match, computer));
    CHECK(!declined.match->player_watched(computer));
    CHECK(!declined.match->player_contacts_kept(computer));
}

void test_reads_as_the_player() {
    const char* reads = "player = me.player\n"
                        "replay = me.replay and 1 or 0\n"
                        "mode = game.mode\n"
                        "no_shared = brain.shared_random == nil and 1 or 0\n"
                        "no_setup = brain.setup_random == nil and 1 or 0\n";
    {
        Fixture fixture;
        record(fixture);
        require_seated(seat_script(fixture, idle_script, true));
        host::Sandbox& sandbox = sandbox_of(fixture);
        probe(sandbox, reads);
        expect_int(sandbox, "player", computer);
        expect_int(sandbox, "replay", 1);
        expect_text(sandbox, "mode", "replay");
        expect_int(sandbox, "no_shared", 1);
        expect_int(sandbox, "no_setup", 1);
    }
    Fixture fixture;
    require_seated(seat_script(fixture, idle_script, false));
    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(sandbox, reads);
    expect_int(sandbox, "player", computer);
    expect_int(sandbox, "replay", 0);
    expect_text(sandbox, "mode", "skirmish");
}

void test_orders_are_refused() {
    Fixture fixture;
    record(fixture);
    const auto slot = static_cast<uint16_t>(fixture.spawn(computer, vehicle, 10, 10).unit_index);
    fixture.spawn(computer, vehicle, 12, 10);
    fixture.spawn(0, vehicle, 30, 30);
    const int32_t squad_before = fixture.match->state().units[slot].squad;
    require_seated(seat_script(fixture, ordering_script, true));
    advance(fixture);
    host::Sandbox& sandbox = sandbox_of(fixture);
    expect_int(sandbox, "asked", order_methods);
    expect_int(sandbox, "given", 0);
    expect_int(sandbox, "turn_replay", order_methods);
    expect_int(sandbox, "turn_given", 0);
    expect_int(sandbox, "turn_other", 0);
    expect_int(sandbox, "match_replay", order_methods);
    expect_int(sandbox, "assigned", 0);
    expect_text(sandbox, "said_text", "refused replay");
    advance(fixture);
    expect_int(sandbox, "turn_replay", order_methods);
    expect_int(sandbox, "match_replay", 2 * order_methods);
    const brains::SeatOrders orders = brains::seat_orders(*fixture.match, computer);
    CHECK(orders.replay == 2 * order_methods);
    CHECK(orders.given == 0 && orders.by_engine == 0 && orders.not_own == 0);
    CHECK(fixture.match->orders(slot).primary == nullptr);
    CHECK(fixture.match->state().units[slot].squad == squad_before);
}

void test_match_unchanged() {
    Fixture watched;
    Fixture plain;
    for (Fixture* fixture : {&watched, &plain}) {
        record(*fixture);
        show_whole_map(*fixture, sim::visibility_state::update_sight_grid);
        fixture->spawn(computer, vehicle, 10, 10);
        fixture->spawn(computer, vehicle, 12, 10);
        fixture->spawn(0, vehicle, 14, 10);
        fixture->spawn(0, silo, 30, 30);
    }
    require_seated(seat_script(watched, ordering_script, true));
    CHECK(state_hash(watched) == state_hash(plain));
    for (uint32_t tick = 0; tick < 90; ++tick) {
        advance(watched);
        advance(plain);
        CHECK(watched.match->random_state() == plain.match->random_state());
        CHECK(state_hash(watched) == state_hash(plain));
    }
    CHECK(brains::replay_brain_seated(*watched.match, computer));
    expect_int(sandbox_of(watched), "match_replay", 90 * order_methods);
}

/// A computer seat plays player 1 in a match under some visibility rules.
/// The replay seat watches player 1 recorded in the same match as playback
/// leaves it: the viewer shown the whole map, the recorded rules those. Both
/// are seated before the units arrive, as a playback seats them before its
/// first tick, and read the same.
///
/// @param rules the match's and the recording's visibility rules
/// @param altitude the true sight tables, or null when the rules have none
/// @param allied_vision whether allies share their sight
///     (intel.allied-los-sharing), so the radar picture scans a pass for
///     the ally too
void reads_equal_a_computer_seat(
    uint16_t rules, const sim::visibility_state::AltitudeSightData* altitude, bool allied_vision
) {
    data::match_rules::MatchRules match_rules;
    match_rules.intel.allied_los_sharing.enabled = allied_vision;
    Fixture computer_seat(0, true, match_rules, 0, 1, {}, rules, false, 40, 0, 0, altitude);
    Fixture replay_seat(0, true, match_rules, 0, 1, {}, rules, false, 40, 0, 0, altitude);
    start_sight(computer_seat);
    record(replay_seat);
    show_whole_map(replay_seat, rules);
    require_seated(seat_script(computer_seat, idle_script, false));
    require_seated(seat_script(replay_seat, idle_script, true));
    const Battle seated_battle = place_battle(computer_seat);
    const Battle battle = place_battle(replay_seat);
    const uint16_t far = battle.far;
    advance(computer_seat);
    advance(replay_seat);
    // The viewer sees the far enemy through the whole map; the replay seat,
    // like the computer seat, does not.
    CHECK(replay_seat.match->unit_visible(computer, far));
    CHECK(!replay_seat.match->seat_sees_unit(computer, far));
    CHECK(!computer_seat.match->seat_sees_unit(computer, far));
    host::Sandbox& seated = sandbox_of(computer_seat);
    host::Sandbox& watching = sandbox_of(replay_seat);
    probe(seated, grid_probe);
    probe(watching, grid_probe);
    const std::string seated_grid = global_text(seated, "grid_text");
    CHECK(!seated_grid.empty());
    CHECK(seated_grid.find("65536") != std::string::npos);
    CHECK(global_text(watching, "grid_text") == seated_grid);
    CHECK(global_int(watching, "radar_count") == global_int(seated, "radar_count"));
    probe(seated, unit_set_probe);
    probe(watching, unit_set_probe);
    CHECK(global_text(watching, "enemies_text") == global_text(seated, "enemies_text"));
    CHECK(global_text(watching, "contacts_text") == global_text(seated, "contacts_text"));

    // The knowledge refresh at tick 30 files the same seen list, and the
    // radar picture has been scanned.
    while (replay_seat.match->state().game.tick < 30) {
        advance(computer_seat);
        advance(replay_seat);
    }
    probe(seated, seen_probe);
    probe(watching, seen_probe);
    CHECK(global_int(watching, "seen_count") > 0);
    CHECK(global_text(watching, "seen_text") == global_text(seated, "seen_text"));
    expect_int(watching, "seen_tick", 30);
    expect_int(seated, "seen_tick", 30);
    probe(seated, grid_probe);
    probe(watching, grid_probe);
    CHECK(global_text(watching, "grid_text") == global_text(seated, "grid_text"));
    probe(seated, unit_set_probe);
    probe(watching, unit_set_probe);
    CHECK(global_int(watching, "enemy_count") > 0);
    CHECK(global_int(watching, "contact_count") > 0);
    CHECK(global_text(watching, "enemies_text") == global_text(seated, "enemies_text"));
    CHECK(global_text(watching, "contacts_text") == global_text(seated, "contacts_text"));

    // The tower dies: its sight leaves both seats' sight alike.
    const std::string before_death = global_text(watching, "grid_text");
    for (Fixture* fixture : {&computer_seat, &replay_seat}) {
        const uint16_t tower = fixture == &replay_seat ? battle.tower : seated_battle.tower;
        fixture->match->kill_unit(
            tower, static_cast<uint8_t>(sim::match_runtime::DeathKind::dismissed)
        );
    }
    advance(computer_seat);
    advance(replay_seat);
    probe(seated, grid_probe);
    probe(watching, grid_probe);
    CHECK(global_text(watching, "grid_text") != before_death);
    CHECK(global_text(watching, "grid_text") == global_text(seated, "grid_text"));
}

void test_reads_equal_a_computer_seat() {
    // Standard sight with mapping; true sight without it, as most recorded
    // games were played; and allies sharing their sight.
    reads_equal_a_computer_seat(mapping_and_line_of_sight, nullptr, false);
    const AltitudeTables tables;
    reads_equal_a_computer_seat(true_sight, &tables.data, false);
    reads_equal_a_computer_seat(mapping_and_line_of_sight, nullptr, true);
}

/// Seats player 1 of each match, a computer seat and a replay seat, puts
/// player 1's unit beside the near site and plays one tick.
///
/// @param computer_seat the match a computer seat plays
/// @param replay_seat the match as playback leaves it
/// @param rules the visibility rules both are played under
void seat_beside_the_near_site(Fixture& computer_seat, Fixture& replay_seat, uint16_t rules) {
    start_sight(computer_seat);
    record(replay_seat);
    show_whole_map(replay_seat, rules);
    require_seated(seat_script(computer_seat, idle_script, false));
    require_seated(seat_script(replay_seat, idle_script, true));
    for (Fixture* fixture : {&computer_seat, &replay_seat})
        fixture->spawn(computer, vehicle, near_site, near_site + 4);
}

void test_sites_follow_the_seat_view() {
    // Line of sight without mapping: an enemy out of the seat's sight does
    // not refuse a site, though the playback's viewer sees it. One in sight
    // does.
    {
        Fixture computer_seat;
        Fixture replay_seat;
        seat_beside_the_near_site(
            computer_seat, replay_seat, sim::visibility_state::update_sight_grid
        );
        for (Fixture* fixture : {&computer_seat, &replay_seat}) {
            fixture->spawn(0, vehicle, near_site, near_site);
            fixture->spawn(0, vehicle, far_site, far_site);
        }
        advance(computer_seat);
        advance(replay_seat);
        host::Sandbox& seated = sandbox_of(computer_seat);
        host::Sandbox& watching = sandbox_of(replay_seat);
        CHECK(ask_site(seated, far_site));
        CHECK(ask_site(watching, far_site));
        CHECK(!ask_site(seated, near_site));
        CHECK(!ask_site(watching, near_site));
        // The match's own grids, the whole map in playback, would refuse it.
        CHECK(!site_through(replay_seat, far_site, false));
        CHECK(site_through(replay_seat, far_site, true));
        CHECK(site_through(computer_seat, far_site, false));
    }
    // Mapping and line of sight: ground the player has not explored refuses
    // a site, though the viewer is shown it; explored ground takes one.
    Fixture computer_seat(0, true, {}, 0, 1, {}, mapping_and_line_of_sight);
    Fixture replay_seat(0, true, {}, 0, 1, {}, mapping_and_line_of_sight);
    seat_beside_the_near_site(computer_seat, replay_seat, mapping_and_line_of_sight);
    advance(computer_seat);
    advance(replay_seat);
    host::Sandbox& seated = sandbox_of(computer_seat);
    host::Sandbox& watching = sandbox_of(replay_seat);
    CHECK(!ask_site(seated, far_site));
    CHECK(!ask_site(watching, far_site));
    CHECK(ask_site(seated, near_site));
    CHECK(ask_site(watching, near_site));
    CHECK(site_through(replay_seat, far_site, false));
    CHECK(!site_through(replay_seat, far_site, true));
}

// The first turns of a playback. A noted commander and a unit noted complete
// read as finished, including in the unit set. A later unit of a commander
// type, and a nanoframe, do not. The start list is filled. The seat's own
// start is the one nearest its commander's creation, and the other player's
// start stays nil. A live seat beside the same unfinished commander still
// reads it unfinished. The units' own remainders are not written.
constexpr const char* playback_reads = R"(local hooks = {}
local function set_builds()
  local tensor, handles = brain.unit_set{who = "own", fields = {"build"}, limit = 16}
  local by_slot = {}
  for i = 1, #handles do
    by_slot[handles[i].slot] = tensor:get(i):tonumber()
  end
  return by_slot
end
local function whole(value)
  if value == nil then return 0 end
  local n = value
  if type(value) ~= "number" then n = value:tonumber() end
  if n > 0.5 then return 1 end
  return 0
end
function hooks.onTick(tick)
  local builds = set_builds()
  local saw = {commander = 0, later = 0, ARMSOLAR = 0, ARMRELAY = 0, partial = 0}
  for _, unit in ipairs(me:units()) do
    local name = unit.type_name
    local finished = unit.finished and 1 or 0
    local remaining = unit.build_remaining:tonumber()
    local remaining_zero = remaining == 0 and 1 or 0
    local remaining_one = remaining == 1 and 1 or 0
    local remaining_half = remaining == 0.5 and 1 or 0
    local built = whole(builds[unit.slot])
    if name == "ARMCV" and remaining_half == 1 then
      saw.partial = 1
      partial_finished = finished
      partial_half = remaining_half
    elseif name == "ARMCV" and finished == 1 then
      saw.commander = 1
      commander_finished = finished
      commander_remaining_zero = remaining_zero
      commander_set_built = built
    elseif name == "ARMCV" then
      saw.later = 1
      later_finished = finished
      later_remaining_one = remaining_one
      later_set_built = built
    elseif name == "ARMSOLAR" then
      saw.ARMSOLAR = 1
      frame_finished = finished
      frame_remaining_one = remaining_one
      frame_set_built = built
    elseif name == "ARMRELAY" then
      saw.ARMRELAY = 1
      born_finished = finished
      born_remaining_zero = remaining_zero
      born_set_built = built
    end
  end
  if tick == 2 then
    cleared_commander = saw.commander
    cleared_finished = later_finished or -1
    cleared_set_built = later_set_built or -1
  end
  saw_commander = saw.commander
  saw_later = saw.later
  saw_frame = saw.ARMSOLAR
  saw_born = saw.ARMRELAY
  saw_partial = saw.partial
  local starts = game.map:starts()
  start_count = starts and #starts or 0
  if starts and starts[1] and starts[2] then
    first_index = starts[1].index
    second_index = starts[2].index
    first_x = starts[1].x:raw()
    second_z = starts[2].z:raw()
  end
  start_rule = game.starts or ""
  local rows = me:players()
  player_rows = #rows
  own_start = -1
  other_start = -1
  for i = 1, #rows do
    local row = rows[i]
    if row.player == me.player then
      own_start = row.start or -1
      if row.start_x then own_x = row.start_x:raw() end
      if row.start_z then own_z = row.start_z:raw() end
    else
      other_start = row.start or -1
      if row.start_x then other_x = row.start_x:raw() end
    end
  end
end
return hooks
)";

constexpr const char* live_reads = R"(local hooks = {}
function hooks.onTick()
  for _, unit in ipairs(me:units()) do
    local remaining = unit.build_remaining:tonumber()
    if unit.type_name == "ARMCV" then
      commander_finished = unit.finished and 1 or 0
      commander_remaining_one = remaining == 1 and 1 or 0
    elseif unit.type_name == "ARMSOLAR" then
      frame_finished = unit.finished and 1 or 0
      frame_remaining_one = remaining == 1 and 1 or 0
    end
  end
end
return hooks
)";

sim::unit_spawn::Slot& spawn_unfinished(Fixture& fixture, uint8_t player, Type type) {
    const auto at = [](int32_t cell) { return static_cast<uint32_t>(cell * 16 + 8) << 16; };
    sim::unit_spawn::Request request;
    request.player = player;
    request.type = type;
    request.position = {at(4), 0, at(4)};
    request.finished = false;
    request.state = 1;
    auto* slot = fixture.match->create(request);
    CHECK(slot && slot->unit);
    slot->unit->object_present = true;
    return *slot;
}

void test_replay_seat_reads_a_live_opening() {
    Fixture replay;
    record(replay);
    require_seated(seat_script(replay, playback_reads, true));
    auto& defs = replay.match->state().unit_defs[vehicle];
    defs.abilities = static_cast<uint32_t>(defs.abilities | OA_UNIT_DEF_ABILITY_COMMANDER);
    auto& commander = spawn_unfinished(replay, computer, vehicle);
    auto& later = spawn_unfinished(replay, computer, vehicle);
    auto& partial = spawn_unfinished(replay, computer, vehicle);
    partial.record.build_remaining = 0.5F;
    auto& frame = spawn_unfinished(replay, computer, collector);
    auto& born = spawn_unfinished(replay, computer, relay);
    brains::note_replay_birth(*replay.match, static_cast<uint16_t>(commander.unit_index), true);
    brains::note_replay_birth(*replay.match, static_cast<uint16_t>(born.unit_index), true);
    std::array<oa::data::brain_facts::MapStart, 2> markers{{
        oa::data::brain_facts::MapStart{0, 160, 320},
        oa::data::brain_facts::MapStart{1, 48, 64},
    }};
    std::array<int16_t, OA_PLAYER_COUNT> no_deal{};
    no_deal.fill(-1);
    brains::publish_replay_start_list(
        *replay.match, oa::data::brain_facts::StartRule::random, markers, no_deal
    );
    // Playback leaves this at 0. The seat must not read it as StartPos1.
    replay.match->state().game.players[0].start_position = 0;
    replay.match->state().game.players[computer].start_position = 0;
    const int32_t created_x = static_cast<int32_t>(commander.record.position.x);
    const int32_t created_z = static_cast<int32_t>(commander.record.position.z);
    brains::note_replay_commander_start(*replay.match, computer, created_x, created_z);
    brains::note_replay_commander_start(*replay.match, 0, 160 << 16, 320 << 16);
    brains::note_replay_commander_start(*replay.match, computer, 160 << 16, 320 << 16);
    advance(replay);
    host::Sandbox& sandbox = sandbox_of(replay);
    expect_int(sandbox, "saw_commander", 1);
    expect_int(sandbox, "commander_finished", 1);
    expect_int(sandbox, "commander_remaining_zero", 1);
    expect_int(sandbox, "commander_set_built", 1);
    expect_int(sandbox, "saw_later", 1);
    expect_int(sandbox, "later_finished", 0);
    expect_int(sandbox, "later_remaining_one", 1);
    expect_int(sandbox, "later_set_built", 0);
    expect_int(sandbox, "saw_partial", 1);
    expect_int(sandbox, "partial_finished", 0);
    expect_int(sandbox, "partial_half", 1);
    expect_int(sandbox, "saw_frame", 1);
    expect_int(sandbox, "frame_finished", 0);
    expect_int(sandbox, "frame_remaining_one", 1);
    expect_int(sandbox, "frame_set_built", 0);
    expect_int(sandbox, "saw_born", 1);
    expect_int(sandbox, "born_finished", 1);
    expect_int(sandbox, "born_remaining_zero", 1);
    expect_int(sandbox, "born_set_built", 1);
    expect_int(sandbox, "start_count", 2);
    expect_int(sandbox, "first_index", 1);
    expect_int(sandbox, "second_index", 2);
    expect_int(sandbox, "first_x", 160 * 65536);
    expect_int(sandbox, "second_z", 64 * 65536);
    expect_text(sandbox, "start_rule", "random");
    expect_int(sandbox, "player_rows", 2);
    expect_int(sandbox, "own_start", 2);
    expect_int(sandbox, "own_x", 48 * 65536);
    expect_int(sandbox, "own_z", 64 * 65536);
    expect_int(sandbox, "other_start", -1);
    CHECK(commander.record.build_remaining == 1.0F);
    CHECK(later.record.build_remaining == 1.0F);
    CHECK(frame.record.build_remaining == 1.0F);
    CHECK(born.record.build_remaining == 1.0F);
    CHECK(partial.record.build_remaining == 0.5F);

    brains::note_replay_birth(*replay.match, static_cast<uint16_t>(commander.unit_index), false);
    advance(replay);
    expect_int(sandbox, "cleared_commander", 0);
    expect_int(sandbox, "cleared_finished", 0);
    expect_int(sandbox, "cleared_set_built", 0);
    CHECK(commander.record.build_remaining == 1.0F);

    Fixture live;
    require_seated(seat_script(live, live_reads, false));
    live.match->state().unit_defs[vehicle].abilities = static_cast<uint32_t>(
        live.match->state().unit_defs[vehicle].abilities | OA_UNIT_DEF_ABILITY_COMMANDER
    );
    auto& live_commander = spawn_unfinished(live, computer, vehicle);
    auto& live_frame = spawn_unfinished(live, computer, collector);
    brains::note_replay_birth(*live.match, static_cast<uint16_t>(live_commander.unit_index), true);
    brains::note_replay_birth(*live.match, static_cast<uint16_t>(live_frame.unit_index), true);
    advance(live);
    host::Sandbox& live_sandbox = sandbox_of(live);
    expect_int(live_sandbox, "commander_finished", 0);
    expect_int(live_sandbox, "commander_remaining_one", 1);
    expect_int(live_sandbox, "frame_finished", 0);
    expect_int(live_sandbox, "frame_remaining_one", 1);
    CHECK(live_commander.record.build_remaining == 1.0F);
    CHECK(live_frame.record.build_remaining == 1.0F);
}

// Produced, requested and surplus are the rates playback stored on the player.
// Spent is the growth of the totals, less wasted, less the store change.
constexpr const char* economy_reads = R"(local hooks = {}
local function near(value, want)
  local n = value
  if type(value) ~= "number" then n = value:tonumber() end
  local gap = n - want
  if gap < 0 then gap = -gap end
  return gap < 0.05 and 1 or 0
end
function hooks.onTick(tick)
  if tick ~= 2 then return end
  energy_produced_ok = near(me.energy_produced, 12.5)
  energy_requested_ok = near(me.energy_requested, 4)
  energy_spent_ok = near(me.energy_spent, 420)
  energy_surplus_ok = near(me.energy_surplus, 8.5)
  metal_produced_ok = near(me.metal_produced, 1.25)
  metal_requested_ok = near(me.metal_requested, 0.5)
  metal_spent_ok = near(me.metal_spent, 60)
  metal_surplus_ok = near(me.metal_surplus, 0.75)
  brain.interface(2)
  local resources = me.resources
  replay_metal_ok = near(resources[1].spent, 60)
  replay_energy_ok = near(resources[2].spent, 420)
end
return hooks
)";

constexpr const char* live_economy_reads = R"(local hooks = {}
function hooks.onTick()
  local function zero(value)
    local n = value
    if type(value) ~= "number" then n = value:tonumber() end
    return n == 0 and 1 or 0
  end
  live_produced_zero = zero(me.energy_produced)
  live_spent_zero = zero(me.energy_spent)
end
return hooks
)";

void test_replay_economy_follows_the_records() {
    Fixture replay;
    record(replay);
    require_seated(seat_script(replay, economy_reads, true));
    oa::Player& player = replay.match->state().game.players[computer];
    player.energy = 0;
    player.metal = 0;
    player.energy_produced_total = 0;
    player.energy_requested_total = 0;
    player.energy_wasted_total = 0;
    player.metal_produced_total = 0;
    player.metal_requested_total = 0;
    player.metal_wasted_total = 0;
    advance(replay);
    player.energy_produced_total = 30;
    player.energy_requested_total = 15;
    player.energy_wasted_total = 6;
    player.energy = 10;
    player.metal_produced_total = 3;
    player.metal_requested_total = 1;
    player.metal_wasted_total = 0;
    player.metal = 1;
    player.energy_produced = 12.5F;
    player.energy_requested = 4.0F;
    player.metal_produced = 1.25F;
    player.metal_requested = 0.5F;
    advance(replay);
    host::Sandbox& sandbox = sandbox_of(replay);
    expect_int(sandbox, "energy_produced_ok", 1);
    expect_int(sandbox, "energy_requested_ok", 1);
    expect_int(sandbox, "energy_spent_ok", 1);
    expect_int(sandbox, "energy_surplus_ok", 1);
    expect_int(sandbox, "metal_produced_ok", 1);
    expect_int(sandbox, "metal_requested_ok", 1);
    expect_int(sandbox, "metal_spent_ok", 1);
    expect_int(sandbox, "metal_surplus_ok", 1);
    expect_int(sandbox, "replay_metal_ok", 1);
    expect_int(sandbox, "replay_energy_ok", 1);
    CHECK(player.energy_produced == 12.5F);
    CHECK(player.metal_produced == 1.25F);
    CHECK(player.energy_requested == 4.0F);
    CHECK(player.metal_requested == 0.5F);

    Fixture live;
    require_seated(seat_script(live, live_economy_reads, false));
    oa::Player& live_player = live.match->state().game.players[computer];
    live_player.energy_produced_total = 30;
    live_player.energy = 10;
    advance(live);
    expect_int(sandbox_of(live), "live_produced_zero", 1);
    expect_int(sandbox_of(live), "live_spent_zero", 1);
}

constexpr const char* start_row_reads = R"(local hooks = {}
function hooks.onTick()
  start_rule = game.starts or ""
  own_start = -1
  other_start = -1
  for _, row in ipairs(me:players()) do
    if row.player == me.player then
      own_start = row.start or -1
    else
      other_start = row.start or -1
    end
  end
end
return hooks
)";

// Fixed starts published before the seat's start runs stay when the commander
// stands on them. A commander on another start replaces the published one,
// and a second note for that player is not counted again. Random starts stay
// empty until the commander's create. A live list ignores the note, and a
// note before the replay list is published writes nothing.
void test_fixed_starts_show_every_noted_player() {
    std::array<oa::data::brain_facts::MapStart, 2> markers{{
        oa::data::brain_facts::MapStart{0, 160, 320},
        oa::data::brain_facts::MapStart{1, 48, 64},
    }};
    std::array<int16_t, OA_PLAYER_COUNT> dealt{};
    dealt.fill(-1);
    dealt[0] = 0;
    dealt[computer] = 1;
    Fixture replay;
    record(replay);
    brains::set_match_game_facts(*replay.match, {});
    brains::publish_replay_start_list(
        *replay.match, oa::data::brain_facts::StartRule::fixed, markers, dealt
    );
    require_seated(seat_script(replay, start_row_reads, true));
    advance(replay);
    host::Sandbox& sandbox = sandbox_of(replay);
    expect_text(sandbox, "start_rule", "fixed");
    expect_int(sandbox, "own_start", 2);
    expect_int(sandbox, "other_start", 1);
    brains::note_replay_commander_start(*replay.match, computer, 48 << 16, 64 << 16);
    CHECK(brains::replay_start_disagreements(*replay.match) == 0);
    brains::note_replay_commander_start(*replay.match, 0, 48 << 16, 64 << 16);
    CHECK(brains::replay_start_disagreements(*replay.match) == 1);
    brains::note_replay_commander_start(*replay.match, 0, 48 << 16, 64 << 16);
    CHECK(brains::replay_start_disagreements(*replay.match) == 1);
    advance(replay);
    expect_int(sandbox, "own_start", 2);
    expect_int(sandbox, "other_start", 2);

    Fixture random_replay;
    record(random_replay);
    require_seated(seat_script(random_replay, start_row_reads, true));
    std::array<int16_t, OA_PLAYER_COUNT> no_deal{};
    no_deal.fill(-1);
    brains::note_replay_commander_start(*random_replay.match, computer, 48 << 16, 64 << 16);
    brains::publish_replay_start_list(
        *random_replay.match, oa::data::brain_facts::StartRule::random, markers, no_deal
    );
    advance(random_replay);
    host::Sandbox& random_sandbox = sandbox_of(random_replay);
    expect_text(random_sandbox, "start_rule", "random");
    expect_int(random_sandbox, "own_start", -1);
    expect_int(random_sandbox, "other_start", -1);
    brains::note_replay_commander_start(*random_replay.match, computer, 48 << 16, 64 << 16);
    brains::note_replay_commander_start(*random_replay.match, 0, 160 << 16, 320 << 16);
    advance(random_replay);
    expect_int(random_sandbox, "own_start", 2);
    expect_int(random_sandbox, "other_start", -1);

    Fixture live;
    require_seated(seat_script(live, start_row_reads, false));
    std::array<int16_t, OA_PLAYER_COUNT> none{};
    none.fill(-1);
    brains::publish_match_starts(
        *live.match, oa::data::brain_facts::StartRule::random, markers, none
    );
    brains::note_replay_commander_start(*live.match, computer, 48 << 16, 64 << 16);
    advance(live);
    host::Sandbox& live_sandbox = sandbox_of(live);
    expect_text(live_sandbox, "start_rule", "random");
    expect_int(live_sandbox, "own_start", -1);
    expect_int(live_sandbox, "other_start", -1);
}

void test_failed_turns_remove_the_replay_seat() {
    {
        Fixture fixture;
        record(fixture);
        Report report;
        listen(fixture, report);
        require_seated(seat_script(
            fixture,
            "local hooks = {}\n"
            "function hooks.onTick(tick)\n"
            "  if tick >= 2 then error('stop here') end\n"
            "end\n"
            "return hooks\n",
            true
        ));
        advance(fixture);
        CHECK(brains::replay_brain_seated(*fixture.match, computer));
        advance(fixture);
        CHECK(report.stops == 1);
        CHECK(report.player == computer);
        CHECK(report.message.find("stop here") != std::string::npos);
        CHECK(!brains::replay_brain_seated(*fixture.match, computer));
        CHECK(!fixture.match->player_watched(computer));
        CHECK(!fixture.match->player_contacts_kept(computer));
        CHECK(fixture.match->simulation().players[computer].status == OA_PLAYER_STATUS_MIRRORED);
        advance(fixture);
        advance(fixture);
        CHECK(report.stops == 1);
    }
    const char* looping = "local hooks = {}\n"
                          "function hooks.onTick()\n"
                          "  local n = 0\n"
                          "  while true do n = n + 1 end\n"
                          "end\n"
                          "return hooks\n";
    {
        // A turn past its bank is cut short; the replay seat watches on.
        Fixture fixture;
        record(fixture);
        Report report;
        listen(fixture, report);
        const host::Bank small{1000, 1, host::default_call_time_limit};
        require_seated(seat_script(fixture, looping, true, &small));
        advance(fixture);
        advance(fixture);
        CHECK(report.stops == 0);
        CHECK(brains::replay_brain_seated(*fixture.match, computer));
        CHECK(fixture.match->player_watched(computer));
    }
    // Turns cut short for the hang limit in a row remove it.
    Fixture fixture;
    record(fixture);
    Report report;
    listen(fixture, report);
    const host::Bank hanging{
        1'000'000'000'000, 1, std::chrono::milliseconds(50), std::chrono::milliseconds(300)
    };
    require_seated(seat_script(fixture, looping, true, &hanging));
    advance(fixture);
    CHECK(report.stops == 1);
    CHECK(report.message.find("without finishing") != std::string::npos);
    CHECK(!brains::replay_brain_seated(*fixture.match, computer));
    CHECK(!fixture.match->player_watched(computer));
}

} // namespace

int main() {
    try {
        test_seat_rules();
        test_reads_as_the_player();
        test_orders_are_refused();
        test_match_unchanged();
        test_reads_equal_a_computer_seat();
        test_sites_follow_the_seat_view();
        test_replay_seat_reads_a_live_opening();
        test_replay_economy_follows_the_records();
        test_fixed_starts_show_every_noted_player();
        test_failed_turns_remove_the_replay_seat();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "replay seat test failed: %s\n", error.what());
        return 1;
    }
    std::puts("replay seat test passed");
    return 0;
}
