// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Canal Crossing, seed 1234567. The computer is the second occupied seat, so
// its build grids are the second eight draws. Those draws happen at the
// match's start, before either commander's opening random value.
// At the sweep whose generator word is 0x185af266 the site search then puts
// the 3 by 3 land building at 0x1e580000, 0x1a180000.
#include "oa/sim/ai.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/mission_unit_binding.hpp"
#include "oa/sim/match_runtime/script.hpp"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include "oa/base/game_math.hpp"
#include "oa/formats/cob.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/test/check.hpp"
#include "oa/test/match_services.hpp"

using namespace oa;

namespace oa::sim::ai {
bool computer_place_build(
    const ComputerPlayers* state,
    const ComputerHost& host,
    ComputerPlayer& ai,
    const oa::FixedVec3& builder,
    uint16_t type_id,
    oa::FixedVec3* site
) noexcept;
} // namespace oa::sim::ai

namespace {
constexpr int32_t map_cells = 16;
constexpr uint32_t opening_state = 0x66f043f5u;
constexpr uint32_t sweep_state = 0x185af266u;
constexpr uint32_t site_search_state = 0x0688c6adu;
constexpr int32_t search_x = 524386143;
constexpr int32_t search_z = 449642683;
constexpr uint16_t commander = 1;
constexpr uint16_t structure = 2;
constexpr int32_t footprint = 3;
// Thirty tries, numbered from 0. The last one is the only clear cell.
constexpr int last_attempt = 29;

struct Start : sim::unit_spawn::StartHost {
    uint16_t commander_type_for_side(uint8_t) override { return commander; }

    void report_missing_start_position(int32_t) override {}

    void set_camera_position(int32_t, int32_t, uint32_t) override {}
};

struct Probe {
    sim::match_runtime::SharedRandom stream{0};
    int metal = 0;
    int clears = 0;
    bool hold_until_last = false;
    bool never_clear = false;
};

uint32_t draw(void* context, uint32_t bound) {
    return static_cast<Probe*>(context)->stream.bounded(bound);
}

bool site_clear(void* context, uint16_t, int32_t, int32_t) {
    auto* probe = static_cast<Probe*>(context);
    if (probe->never_clear) {
        ++probe->clears;
        return false;
    }
    if (!probe->hold_until_last)
        return true;
    const bool accept = probe->clears == last_attempt;
    ++probe->clears;
    return accept;
}

uint8_t cell_metal(void* context, int32_t, int32_t) {
    return static_cast<uint8_t>(static_cast<Probe*>(context)->metal);
}

using Services = oa::test::QuietServices;
using Scenario = oa::test::EmptyScenario;

struct Fixture {
    formats::tnt::Map map;
    std::vector<sim::visibility_state::TerrainCell> terrain =
        std::vector<sim::visibility_state::TerrainCell>(map_cells * map_cells);
    std::array<sim::visibility_state::SightMask, 1> masks{};
    std::shared_ptr<formats::objects3d::Model> model =
        std::make_shared<formats::objects3d::Model>();
    std::shared_ptr<formats::cob::CobProgram> script = std::make_shared<formats::cob::CobProgram>();
    std::array<sim::unit_spawn::LoadedType, 3> loaded{};
    std::array<sim::unit_spawn::Type, 3> types{};
    std::array<data::unit_definitions::UnitDefinition, 3> defs{};
    std::array<data::unit_definitions::RuntimeDefinitionMetadata, 3> metadata{};
    std::array<sim::match_runtime::RuntimeTypeFields, 3> fields{};
    std::vector<uint8_t> yard = std::vector<uint8_t>(footprint * footprint, 4);
    data::unit_definitions::UnitTargetCategoryMasks target_masks;
    sim::combat_state::WeaponRegistry weapons;
    std::vector<sim::map_runtime::PlotHeights> plots =
        std::vector<sim::map_runtime::PlotHeights>(map_cells * map_cells);
    Services services;
    Scenario scenario;
    std::unique_ptr<sim::match_runtime::Match> match;

    Fixture() {
        map.attribute_width = map.attribute_height = map_cells;
        map.attributes.resize(map_cells * map_cells);
        masks[0].width = masks[0].height = 1;
        masks[0].pixels = {1};
        model->objects.resize(1);
        model->objects[0].name = "root";
        model->objects[0].vertices = {{0, 0, 0}, {0, 20 << 16, 0}};
        script->code = {sim::script_vm::opcode::return_};
        script->scripts = {{"Create", 0}};
        script->entry_points = {0};
        script->piece_names = {"root"};
        for (std::size_t i = 1; i < types.size(); ++i) {
            loaded[i].model = model;
            loaded[i].script = script;
            types[i].simulation.flags = OA_UNIT_DEF_FLAG_AVAILABLE;
            types[i].simulation.maximum_health = 100;
            types[i].model = reinterpret_cast<uintptr_t>(model.get());
            types[i].cob = reinterpret_cast<uintptr_t>(script.get());
            defs[i].side = "CORE";
            defs[i].min_water_depth = -10000;
            fields[i].definition = &defs[i];
            fields[i].runtime_metadata = &metadata[i];
            fields[i].target_masks = &target_masks;
            fields[i].yard_mask = yard;
            loaded[i].type = types[i];
        }
        types[commander].footprint_x = types[commander].footprint_z = 1;
        // The opening random is taken for every unit. These two stay structures,
        // so placing them does not ask for a movement class.
        types[commander].bm_code = 0;
        types[commander].build_angle = 0;
        defs[commander].unit_name = "CORCOM";
        loaded[commander].unit_name = "CORCOM";
        types[structure].footprint_x = types[structure].footprint_z = footprint;
        defs[structure].unit_name = "CORMEX";
        loaded[structure].unit_name = "CORMEX";
        defs[structure].extracts_metal = 0.0F;
        sim::match_runtime::OfflineInputs input{
            map,
            loaded,
            types,
            fields,
            weapons,
            terrain,
            masks,
            8,
            8,
            4,
            2,
            0,
            30,
            1234567,
            &scenario,
            {},
            plots,
            {}
        };
        match = std::make_unique<sim::match_runtime::Match>(input, services);
        match->configure_strategic_environment({0, 0.5F, 0});
        for (uint8_t player = 0; player < 2; ++player) {
            match->simulation().players[player].present = true;
            match->simulation().players[player].status =
                player == 0 ? OA_PLAYER_STATUS_LOCAL : OA_PLAYER_STATUS_COMPUTER;
            std::array<uint8_t, 10> allies{};
            allies[player] = 1;
            match->configure_player_alliances(player, allies);
        }
    }
};

bool same(
    const sim::ai::PlacementGrid& grid, int step_x, int step_z, int phase_x, int phase_z, int margin
) {
    return grid.step_x == step_x && grid.step_z == step_z && grid.phase_x == phase_x &&
           grid.phase_z == phase_z && grid.margin == margin;
}

void build_site_uses_the_second_seats_opening_grid() {
    Fixture fixture;
    OA_CHECK(fixture.match->random_state() == opening_state);
    const std::array<sim::unit_spawn::StartMarker, 2> markers{{
        {1, 0, 96, 96},
        {1, 1, 160, 96},
    }};
    Start start;
    const auto human = fixture.match->start_player(0, {1, 0, 0, 100}, markers, 0, 256, 128, start);
    const auto computer =
        fixture.match->start_player(1, {1, 0, 0, 100}, markers, 1, 256, 128, start);
    OA_CHECK(human.unit != nullptr && computer.unit != nullptr);
    auto* players = sim::ai::match_computer_players(*fixture.match);
    OA_CHECK(players != nullptr && players->initialized != 0);
    if (players == nullptr || players->initialized == 0)
        return;
    // First seat, draws 0..7. Second seat, draws 8..15.
    OA_CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    OA_CHECK(same(players->players[0].knowledge.water_grid, 32, 16, -6, -7, 6));
    OA_CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
    OA_CHECK(same(players->players[1].knowledge.water_grid, 25, 15, 10, -1, 6));
    // The opening load pass of a new match keeps those grids. Drawing them
    // again would take the values after the commanders' opening draws.
    fixture.match->finish_load();
    fixture.match->run_load_pass();
    OA_CHECK(players->initialized != 0);
    OA_CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    OA_CHECK(same(players->players[0].knowledge.water_grid, 32, 16, -6, -7, 6));
    OA_CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
    OA_CHECK(same(players->players[1].knowledge.water_grid, 25, 15, 10, -1, 6));

    Probe probe;
    probe.stream.restore(sweep_state);
    // Power toss, six build scores, then the metal toss. The site search follows.
    constexpr uint32_t sweep_bounds[] = {5, 18, 36, 55, 73, 92, 97, 255};
    for (const auto bound : sweep_bounds)
        (void)probe.stream.bounded(bound);
    OA_CHECK(probe.stream.state() == site_search_state);

    sim::ai::ComputerHost host{};
    host.context = &probe;
    host.world = &fixture.match->state();
    host.map_cells_x = map_cells;
    host.map_cells_z = map_cells;
    host.surface_metal = 7;
    host.random = draw;
    host.site_clear = site_clear;
    host.cell_metal = cell_metal;
    auto& ai = players->players[1];
    const auto place =
        [&](int metal, bool hold, oa::FixedVec3* site, int32_t x = search_x, int32_t z = search_z) {
            probe.stream.restore(site_search_state);
            probe.metal = metal;
            probe.clears = 0;
            probe.hold_until_last = hold;
            ai.knowledge.placement_radius = 0;
            ai.knowledge.base_position = {x, 0, z};
            return sim::ai::computer_place_build(
                players, host, ai, ai.knowledge.base_position, structure, site
            );
        };
    // Surface metal 7 and 14 under every cell of the 3 by 3 meets the ceiling
    // and keeps the first try. One more under a cell is over the ceiling.
    oa::FixedVec3 site{};
    OA_CHECK(place(14, false, &site));
    OA_CHECK(site.x == 0x1e580000 && site.z == 0x1a180000 && site.y == 0);
    // The same draws from a centre on a step boundary. One more or one less
    // in the radius, the angle range, the offset scale, or the cell rounding
    // then lands on another cell.
    oa::FixedVec3 edge{};
    OA_CHECK(place(14, false, &edge, -204222657, -199521889));
    OA_CHECK(edge.x == -203948032 && edge.z == -203948032 && edge.y == 0);
    // Depth 0 selects the water grid. The same draws then miss the land site.
    OA_CHECK(players->types != nullptr);
    if (players->types == nullptr)
        return;
    players->types[structure].min_water_depth = 0;
    oa::FixedVec3 water{};
    OA_CHECK(place(14, false, &water));
    OA_CHECK(water.x != 0x1e580000 || water.z != 0x1a180000);
    players->types[structure].min_water_depth = -10000;
    OA_CHECK(!place(15, false, &site));
    OA_CHECK(place(0, true, &site));
    // Every one of the 30 tries is refused, so a shorter or longer search
    // changes how many cells were tested.
    probe.never_clear = true;
    probe.clears = 0;
    probe.stream.restore(site_search_state);
    ai.knowledge.placement_radius = 0;
    OA_CHECK(!sim::ai::computer_place_build(
        players, host, ai, ai.knowledge.base_position, structure, &site
    ));
    OA_CHECK(probe.clears == 30);
}

// Canal Crossing, seed 1234567. Seat 0's eight draws, taken before its first one.
constexpr uint32_t seat_bounds[8] = {10, 3, 12, 12, 20, 3, 32, 16};
constexpr uint32_t seat_values[8] = {1, 1, 11, 5, 18, 2, 10, 1};
// The draw a unit takes after both seats' grids, and before any later draw.
constexpr uint16_t first_unit_bob = 63112;

struct CaughtSetup {
    bool called{};
    int calls{};
    sim::match_runtime::SetUpRecord record{};
};

void catch_setup(
    void* context,
    sim::match_runtime::Match&,
    uint8_t player,
    const sim::match_runtime::SetUpRecord& record
) {
    if (player != 0)
        return;
    auto* caught = static_cast<CaughtSetup*>(context);
    caught->called = true;
    ++caught->calls;
    caught->record = record;
}

void a_hook_after_placement_receives_the_draws() {
    Fixture fixture;
    const std::array<sim::unit_spawn::StartMarker, 2> markers{{
        {1, 0, 96, 96},
        {1, 1, 160, 96},
    }};
    Start start;
    (void)fixture.match->start_player(0, {1, 0, 0, 100}, markers, 0, 256, 128, start);
    (void)fixture.match->start_player(1, {1, 0, 0, 100}, markers, 1, 256, 128, start);
    const auto after_placement = fixture.match->random_state();
    CaughtSetup caught;
    sim::match_runtime::SeatHooks hooks;
    hooks.context = &caught;
    hooks.set_up = catch_setup;
    fixture.match->set_seat_hooks(0, hooks);
    OA_CHECK(caught.called);
    OA_CHECK(caught.record.stream_state == opening_state);
    OA_CHECK(caught.record.draw_count == 8);
    for (int draw_index = 0; draw_index < 8; ++draw_index) {
        OA_CHECK(caught.record.draws[draw_index].bound == seat_bounds[draw_index]);
        OA_CHECK(caught.record.draws[draw_index].value == seat_values[draw_index]);
    }
    OA_CHECK(fixture.match->random_state() == after_placement);
    auto* players = sim::ai::match_computer_players(*fixture.match);
    OA_CHECK(players != nullptr);
    if (players == nullptr)
        return;
    OA_CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    // The record is handed once: not again when the same seat's hooks are
    // installed again, nor on the next set-up calls or ticks.
    fixture.match->set_seat_hooks(0, hooks);
    sim::ai::prepare_match_computer_players(*fixture.match);
    fixture.match->tick();
    fixture.match->tick();
    OA_CHECK(caught.calls == 1);
    // A seat whose hook arrives after the first tick came to it after the
    // start: no record is handed, though that seat's draws were kept.
    bool late_called = false;
    sim::match_runtime::SeatHooks late_hooks;
    late_hooks.context = &late_called;
    late_hooks.set_up = [](void* context,
                           sim::match_runtime::Match&,
                           uint8_t,
                           const sim::match_runtime::SetUpRecord&) {
        *static_cast<bool*>(context) = true;
    };
    fixture.match->set_seat_hooks(1, late_hooks);
    OA_CHECK(!late_called);
}

// The seats, made computers or given a profile after a unit stands, are the
// ones the computer players are prepared from: creating a unit draws nothing
// for them.
void a_unit_created_first_leaves_the_grids_to_the_start() {
    Fixture fixture;
    const sim::unit_spawn::Request request{0, structure, {96u << 16, 0, 96u << 16}, true, 1, 0};
    auto* slot = fixture.match->create(request);
    OA_CHECK(slot != nullptr);
    auto* players = sim::ai::match_computer_players(*fixture.match);
    OA_CHECK(players != nullptr && players->initialized == 0);
}

// Mission start: the grids are the first sixteen draws, then the first
// mission unit's opening draw.
void a_mission_draws_the_grids_before_its_units() {
    Fixture fixture;
    OA_CHECK(fixture.match->random_state() == opening_state);
    data::campaign::MissionUnit entry{};
    entry.unit_name = "CORMEX";
    entry.x = 96 << 16;
    entry.z = 96 << 16;
    entry.health_percent = 100;
    entry.player = 2;
    OA_CHECK(sim::match_runtime::create_mission_units(*fixture.match, &entry, 1));
    const sim::unit_spawn::Slot* placed = nullptr;
    for (const auto& slot : fixture.match->world().slots)
        if (slot.unit_index != 0 && slot.record.type_index != 0 && placed == nullptr)
            placed = &slot;
    OA_CHECK(placed != nullptr);
    if (placed == nullptr)
        return;
    OA_CHECK(placed->bob_phase == first_unit_bob);
    auto* players = sim::ai::match_computer_players(*fixture.match);
    OA_CHECK(players != nullptr && players->initialized != 0);
    if (players == nullptr)
        return;
    OA_CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    OA_CHECK(same(players->players[0].knowledge.water_grid, 32, 16, -6, -7, 6));
    OA_CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
    OA_CHECK(same(players->players[1].knowledge.water_grid, 25, 15, 10, -1, 6));
}

// Canal Crossing's save loaded with seed 1234567: the load's start draws the
// grids from the new match's generator, then the save's two units are
// restored, each with its opening draw. The load pass keeps those grids.
void a_load_draws_the_grids_before_the_restored_units() {
    Fixture fixture;
    OA_CHECK(fixture.match->random_state() == opening_state);
    sim::ai::prepare_match_computer_players(*fixture.match);
    OA_CHECK(fixture.match->random_state() == 0x6bf448c6u);
    for (const uint16_t id : {uint16_t{1}, uint16_t{2}}) {
        const uint32_t x = id == 1 ? 96u : 160u;
        const sim::unit_spawn::Request request{
            static_cast<uint8_t>(id - 1), commander, {x << 16, 0, 96u << 16}, true, 1, 0
        };
        OA_CHECK(fixture.match->create(request) != nullptr);
    }
    OA_CHECK(fixture.match->random_state() == 0x3d2c959eu);
    auto* players = sim::ai::match_computer_players(*fixture.match);
    OA_CHECK(players != nullptr && players->initialized != 0);
    if (players == nullptr)
        return;
    fixture.match->finish_load();
    fixture.match->run_load_pass();
    OA_CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    OA_CHECK(same(players->players[0].knowledge.water_grid, 32, 16, -6, -7, 6));
    OA_CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
    OA_CHECK(same(players->players[1].knowledge.water_grid, 25, 15, 10, -1, 6));
}

void an_opening_load_pass_draws_the_grids() {
    Fixture fixture;
    OA_CHECK(fixture.match->random_state() == opening_state);
    fixture.match->finish_load();
    fixture.match->run_load_pass();
    auto* players = sim::ai::match_computer_players(*fixture.match);
    OA_CHECK(players != nullptr && players->initialized != 0);
    if (players == nullptr || players->initialized == 0)
        return;
    OA_CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    OA_CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
}

// The load is finished first. A restored opening record then says the grids
// were already drawn, and it does not carry the bit finish_load took (that
// bit was false). The pass still draws them from the opening generator word.
void a_restored_opening_record_draws_the_grids() {
    Fixture fixture;
    OA_CHECK(fixture.match->random_state() == opening_state);
    fixture.match->finish_load();
    auto* players = sim::ai::match_computer_players(*fixture.match);
    OA_CHECK(players != nullptr);
    if (players == nullptr)
        return;
    players->initialized = 1;
    players->players[0].knowledge.land_grid.step_x = 0;
    fixture.match->run_load_pass();
    OA_CHECK(players->initialized != 0);
    OA_CHECK(fixture.match->random_state() != opening_state);
    OA_CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    OA_CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
}

struct Replay {
    uint32_t rng{};
    int clear[30]{};
    int acc[30]{};
    int attempts{};
    int accepted{};
    int remaining{};
    int cells[60]{};
    int cell_pairs{};
};

uint32_t replay_random(void* context, uint32_t bound) {
    return base::game_math::random_bounded(static_cast<Replay*>(context)->rng, bound);
}

bool replay_clear(void* context, uint16_t, int32_t cell_x, int32_t cell_z) {
    auto* replay = static_cast<Replay*>(context);
    if (replay->cell_pairs < 30) {
        replay->cells[replay->cell_pairs * 2] = cell_x;
        replay->cells[replay->cell_pairs * 2 + 1] = cell_z;
    }
    ++replay->cell_pairs;
    const int index = replay->attempts < 30 ? replay->attempts : 29;
    ++replay->attempts;
    const bool clear = replay->clear[index] != 0;
    if (clear) {
        const int taken = replay->accepted < 30 ? replay->accepted : 29;
        ++replay->accepted;
        replay->remaining = replay->acc[taken];
    }
    return clear;
}

uint8_t replay_metal(void* context, int32_t, int32_t) {
    auto* replay = static_cast<Replay*>(context);
    const int give = replay->remaining > 255 ? 255 : replay->remaining;
    replay->remaining -= give;
    return static_cast<uint8_t>(give);
}

bool replay_miss(void*, uint16_t, int32_t, int32_t) {
    return false;
}

bool replay_feature(void*, int32_t, int32_t) {
    return false;
}

// Recorded build-site searches. Each answer is the site, the radius left,
// the generator word left and every cell tested.
struct ProgramCase {
    const char* name{};
    uint32_t seed{};
    int32_t map_x{};
    int32_t map_z{};
    int32_t surface{};
    int32_t base[3]{};
    int32_t builder[3]{};
    int32_t radius{};
    int16_t land[5]{};
    int16_t water[5]{};
    int16_t footprint_x{};
    int16_t footprint_z{};
    int16_t depth{};
    bool extracts{};
    int clear[30]{};
    int acc[30]{};
    bool placed{};
    int32_t site_x{};
    int32_t site_z{};
    int32_t radius_after{};
    uint32_t rng_after{};
    int cell_pairs{};
    int cells[60]{};
};

void recorded_sites_match_the_program() {
    const ProgramCase cases[] = {
        {
            "extractor takes the grid",
            1857468191u,
            512,
            229,
            255,
            {29959821, 19317261, 5252522},
            {382534193, 14801430, 54162094},
            160,
            {14, 34, 17, -6, 3},
            {4, 33, 3, -20, 6},
            6,
            10,
            255,
            true,
            {1, 1, 0, 0, 0, 1, 0, 1, 1, 0, 0, 1, 0, 0, 1,
             0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1},
            {9249,  15300, 15300, 15300, 0,     15300, 15300, 15300, 470,   15300,
             15300, 15300, 15300, 0,     4421,  5244,  0,     4604,  15300, 15300,
             4660,  15300, 3699,  15001, 15300, 0,     15300, 15300, 15300, 15300},
            true,
            367001600,
            -1048576,
            0,
            1816257268u,
            1,
            {347, -6},
        },
        {
            "radius resets after a placement",
            820458206u,
            488,
            64,
            1,
            {416966397, 516244, 66788352},
            {334527285, 10228522, 54608195},
            320,
            {14, 13, 5, 5, 3},
            {29, 15, -6, 6, 6},
            3,
            4,
            20,
            false,
            {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
             1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
            {539, 25, 25, 2797, 58, 25, 0, 25, 48, 33, 62, 24, 24, 24, 24,
             0,   25, 23, 25,   25, 23, 0, 24, 25, 65, 0,  25, 24, 24, 0},
            true,
            371720192,
            57671680,
            0,
            1454061102u,
            7,
            {351, 36, 359, 40, 331, 68, 345, 69, 321, 39, 314, 54, 353, 53},
        },
        {
            "radius grows after none",
            1143595410u,
            256,
            512,
            7,
            {26742400, 13029999, 349853361},
            {35231348, 1422440, 428673809},
            0,
            {14, 12, 4, -5, 3},
            {16, 16, -1, 3, 6},
            3,
            4,
            -10000,
            false,
            {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
             0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
            {169, 167, 336, 0, 0,    336, 169, 167, 0, 167,  169, 168, 336, 169, 168,
             213, 167, 336, 0, 1368, 167, 336, 169, 0, 1072, 701, 169, 167, 169, 0},
            false,
            286331153,
            858993459,
            160,
            41571274u,
            30,
            {36,  391, 25,  393, 25,  395, 24,  393, 34,  394, 35,  393, 32,  383, 23,
             393, 36,  393, 35,  394, 39,  393, 22,  382, 39,  383, 37,  391, 39,  394,
             33,  392, 38,  392, 35,  392, 19,  395, 32,  381, 32,  392, 19,  394, 32,
             391, 21,  393, 32,  391, 35,  383, 36,  394, 23,  391, 35,  391, 38,  395},
        },
        {
            "extractor goes to the metal spots",
            1102245893u,
            1008,
            256,
            100,
            {212975706, 1608783, 82460158},
            {455266932, 1594261, 146387883},
            16128,
            {10, 9, -17, -6, 3},
            {7, 1, 18, 9, 6},
            3,
            3,
            -10000,
            true,
            {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
             1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
            {1799, 1801, 850,  1801, 1801, 1801, 1801, 2295, 1799, 0,
             1801, 1799, 1799, 1812, 1842, 1799, 0,    1801, 1800, 1801,
             2295, 1801, 2295, 1801, 1806, 0,    1799, 2295, 1800, 0},
            false,
            286331153,
            858993459,
            16128,
            1252784629u,
            0,
            {},
        },
        {
            "extractor toss stays under 256",
            857720903u,
            64,
            512,
            100,
            {35777654, 104053, 481258530},
            {61966066, 15599090, 531972},
            320,
            {20, 11, 8, -1, 3},
            {28, 15, 0, -4, 6},
            6,
            8,
            20,
            true,
            {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
             0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
            {12240, 9599, 9599,  12240, 9600,  9600,  9600, 9601,  9599,  11846,
             9600,  9601, 9600,  9600,  12240, 9601,  9600, 9600,  9601,  3186,
             9632,  2525, 12240, 9599,  9601,  12240, 4112, 12240, 10231, 9600},
            false,
            286331153,
            858993459,
            480,
            1513802477u,
            30,
            {59, 11, 62, 41, 69, -4, 43, -4, 29, 11, 38, -4, 34, 11, 69, 11, 32, -4, 31, 11,
             42, 41, 56, 11, 37, -4, 38, 11, 28, 26, 40, 26, 71, 11, 34, 11, 68, 26, 57, 11,
             70, 11, 30, 11, 42, 26, 56, -4, 62, -4, 31, 26, 37, 11, 60, 11, 34, 11, 69, -4},
        },
        {
            "a footprint that is not square",
            1000840766u,
            256,
            64,
            5,
            {263450080, 1615922, 11390224},
            {2878090, 8923944, 16258797},
            4212,
            {14, 12, 2, -3, 3},
            {15, 16, -2, 5, 6},
            12,
            2,
            -10000,
            false,
            {0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
             0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
            {0,    239, 239, 240, 0,   3520, 0,    241, 240,  0,   239, 239, 1198, 480, 241,
             5278, 249, 241, 283, 265, 241,  4582, 240, 5880, 240, 241, 253, 0,    480, 0},
            true,
            301989888,
            -39845888,
            0,
            1647855839u,
            2,
            {464, -69, 282, -39},
        },
    };
    for (const auto& program_case : cases) {
        Replay replay;
        replay.rng = program_case.seed;
        for (int index = 0; index < 30; ++index) {
            replay.clear[index] = program_case.clear[index];
            replay.acc[index] = program_case.acc[index];
        }
        sim::ai::ComputerHost host{};
        host.context = &replay;
        host.map_cells_x = program_case.map_x;
        host.map_cells_z = program_case.map_z;
        host.surface_metal = program_case.surface;
        host.random = replay_random;
        host.site_clear = replay_clear;
        host.cell_metal = replay_metal;
        host.building_site = replay_miss;
        host.metal_feature = replay_feature;
        sim::ai::ComputerPlayers state{};
        state.types =
            static_cast<sim::ai::ComputerType*>(std::calloc(2, sizeof(sim::ai::ComputerType)));
        state.type_count = 2;
        OA_CHECK(state.types != nullptr);
        if (state.types == nullptr)
            return;
        auto& type = state.types[1];
        type.footprint_x = program_case.footprint_x;
        type.footprint_z = program_case.footprint_z;
        type.min_water_depth = program_case.depth;
        type.extracts_metal = program_case.extracts ? 0.5F : 0.0F;
        sim::ai::ComputerPlayer ai;
        auto& knowledge = ai.knowledge;
        knowledge.base_position = {
            program_case.base[0], program_case.base[1], program_case.base[2]
        };
        knowledge.placement_radius = program_case.radius;
        const int16_t* grids[] = {program_case.land, program_case.water};
        sim::ai::PlacementGrid* written[] = {&knowledge.land_grid, &knowledge.water_grid};
        for (int grid = 0; grid < 2; ++grid) {
            written[grid]->step_x = grids[grid][0];
            written[grid]->step_z = grids[grid][1];
            written[grid]->phase_x = grids[grid][2];
            written[grid]->phase_z = grids[grid][3];
            written[grid]->margin = grids[grid][4];
        }
        const oa::FixedVec3 builder{
            program_case.builder[0], program_case.builder[1], program_case.builder[2]
        };
        oa::FixedVec3 site{0x11111111, 0x22222222, 0x33333333};
        const bool placed = sim::ai::computer_place_build(&state, host, ai, builder, 1, &site);
        OA_CHECK(placed == program_case.placed);
        OA_CHECK(knowledge.placement_radius == program_case.radius_after);
        OA_CHECK(replay.rng == program_case.rng_after);
        OA_CHECK(site.x == program_case.site_x && site.z == program_case.site_z);
        OA_CHECK(replay.cell_pairs == program_case.cell_pairs);
        const int pairs = replay.cell_pairs < program_case.cell_pairs ? replay.cell_pairs
                                                                      : program_case.cell_pairs;
        for (int pair = 0; pair < pairs; ++pair) {
            OA_CHECK(replay.cells[pair * 2] == program_case.cells[pair * 2]);
            OA_CHECK(replay.cells[pair * 2 + 1] == program_case.cells[pair * 2 + 1]);
        }
        std::free(state.types);
    }
}
} // namespace

int main() {
    build_site_uses_the_second_seats_opening_grid();
    a_hook_after_placement_receives_the_draws();
    a_unit_created_first_leaves_the_grids_to_the_start();
    a_mission_draws_the_grids_before_its_units();
    a_load_draws_the_grids_before_the_restored_units();
    an_opening_load_pass_draws_the_grids();
    a_restored_opening_record_draws_the_grids();
    recorded_sites_match_the_program();
    return oa::test::check_exit_status();
}
