// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Canal Crossing, seed 1234567. The computer is the second occupied seat, so
// its build grids are the second eight draws. Those draws happen when the
// first commander is placed, before either commander's opening random value.
// At the sweep whose generator word is 0x185af266 the site search then puts
// the 3 by 3 land building at 0x1e580000, 0x1a180000.
#include "oa/sim/ai.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/script.hpp"

#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include "oa/formats/cob.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/test/match_services.hpp"

using namespace oa;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(std::string("line ") + std::to_string(__LINE__) + ": " #x);   \
    } while (false)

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
    std::vector<sim::spatial_state::Plot> plots =
        std::vector<sim::spatial_state::Plot>(map_cells * map_cells);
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
        types[structure].footprint_x = types[structure].footprint_z = footprint;
        defs[structure].unit_name = "CORMEX";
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
    CHECK(fixture.match->random_state() == opening_state);
    const std::array<sim::unit_spawn::StartMarker, 2> markers{{
        {1, 0, 96, 96},
        {1, 1, 160, 96},
    }};
    Start start;
    const auto human = fixture.match->start_player(0, {1, 0, 0, 100}, markers, 0, 256, 128, start);
    const auto computer =
        fixture.match->start_player(1, {1, 0, 0, 100}, markers, 1, 256, 128, start);
    CHECK(human.unit != nullptr && computer.unit != nullptr);
    auto* players = sim::ai::match_computer_players(*fixture.match);
    CHECK(players != nullptr && players->initialized != 0);
    // First seat, draws 0..7. Second seat, draws 8..15.
    CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    CHECK(same(players->players[0].knowledge.water_grid, 32, 16, -6, -7, 6));
    CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
    CHECK(same(players->players[1].knowledge.water_grid, 25, 15, 10, -1, 6));
    // The opening load pass of a new match keeps those grids. Drawing them
    // again would take the values after the commanders' opening draws.
    fixture.match->finish_load();
    fixture.match->run_load_pass();
    CHECK(players->initialized != 0);
    CHECK(same(players->players[0].knowledge.land_grid, 12, 12, 5, -1, 3));
    CHECK(same(players->players[0].knowledge.water_grid, 32, 16, -6, -7, 6));
    CHECK(same(players->players[1].knowledge.land_grid, 20, 12, -7, -4, 3));
    CHECK(same(players->players[1].knowledge.water_grid, 25, 15, 10, -1, 6));

    Probe probe;
    probe.stream.restore(sweep_state);
    // Power toss, six build scores, then the metal toss. The site search follows.
    constexpr uint32_t sweep_bounds[] = {5, 18, 36, 55, 73, 92, 97, 255};
    for (const auto bound : sweep_bounds)
        (void)probe.stream.bounded(bound);
    CHECK(probe.stream.state() == site_search_state);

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
    CHECK(place(14, false, &site));
    CHECK(site.x == 0x1e580000 && site.z == 0x1a180000 && site.y == 0);
    // The same draws from a centre on a step boundary. One more or one less
    // in the radius, the angle range, the offset scale, or the cell rounding
    // then lands on another cell.
    oa::FixedVec3 edge{};
    CHECK(place(14, false, &edge, -204222657, -199521889));
    CHECK(edge.x == -203948032 && edge.z == -203948032 && edge.y == 0);
    // Depth 0 selects the water grid. The same draws then miss the land site.
    CHECK(players->types != nullptr);
    players->types[structure].min_water_depth = 0;
    oa::FixedVec3 water{};
    CHECK(place(14, false, &water));
    CHECK(water.x != 0x1e580000 || water.z != 0x1a180000);
    players->types[structure].min_water_depth = -10000;
    CHECK(!place(15, false, &site));
    CHECK(place(0, true, &site));
    // Every one of the 30 tries is refused, so a shorter or longer search
    // changes how many cells were tested.
    probe.never_clear = true;
    probe.clears = 0;
    probe.stream.restore(site_search_state);
    ai.knowledge.placement_radius = 0;
    CHECK(!sim::ai::computer_place_build(
        players, host, ai, ai.knowledge.base_position, structure, &site
    ));
    CHECK(probe.clears == 30);
}
} // namespace

int main() {
    try {
        build_site_uses_the_second_seats_opening_grid();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
