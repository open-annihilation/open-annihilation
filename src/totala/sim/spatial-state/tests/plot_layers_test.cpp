// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Site availability as units enter and leave the two occupancy layers.
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/spatial_state/spatial.hpp"
#include "oa/test/check.hpp"
#include "oa/test/match_services.hpp"

#include <array>
#include <memory>
#include <vector>

namespace {
using namespace oa;
namespace spatial = sim::spatial_state;
using spatial::Error;
using Cell = std::array<int16_t, 2>;

struct Host final : spatial::Host {
    Cell origin{}, extent{};
    uint32_t previous{}, current{};

    void refresh_plot_height_range(Cell, Cell) override {}

    void notify_footprint_changed(Cell cell, Cell size) override {
        origin = cell;
        extent = size;
    }

    void notify_object_footprint_removed(spatial::Unit& u, uint32_t old) override {
        previous = old;
        current = u.object_tick;
    }
};

void layers() {
    formats::tnt::Map map;
    map.attribute_width = 16;
    map.attribute_height = 32;
    map.sea_level = 20;
    map.attributes.resize(512);
    std::vector<sim::visibility_state::TerrainCell> terrain(512);
    std::vector<sim::map_runtime::PlotHeights> plots(512);
    std::array<sim::visibility_state::SightMask, 1> masks{};
    masks[0].width = masks[0].height = 1;
    masks[0].pixels = {1};
    std::array<sim::unit_spawn::LoadedType, 2> loaded{};
    std::array<sim::unit_spawn::Type, 2> types{};
    types[1].footprint_x = 2;
    types[1].footprint_z = 1;
    auto model = std::make_shared<formats::objects3d::Model>();
    model->objects.resize(1);
    model->objects[0].name = "root";
    types[1].model = reinterpret_cast<sim::unit_spawn::AssetHandle>(model.get());
    types[1].simulation.flags = OA_UNIT_DEF_FLAG_AVAILABLE;
    types[1].simulation.maximum_health = 100;
    types[1].bm_code = 1;
    loaded[1].model = model;
    loaded[1].type = types[1];
    std::array<sim::match_runtime::RuntimeTypeFields, 2> fields{};
    const std::array<uint8_t, 2> yard{0x8f, 0x8f};
    data::unit_definitions::UnitDefinition def;
    def.can_move = true;
    def.sight_distance = 160;
    def.max_velocity_fixed = 65536;
    data::unit_definitions::RuntimeDefinitionMetadata metadata;
    metadata.max_water_depth = 10000;
    metadata.min_water_depth = -10000;
    metadata.max_slope = 255;
    data::unit_definitions::UnitTargetCategoryMasks targets;
    fields[1].definition = &def;
    fields[1].movement_class = 0;
    fields[1].runtime_metadata = &metadata;
    fields[1].target_masks = &targets;
    fields[1].yard_mask = yard;
    sim::combat_state::WeaponRegistry registry;
    test::QuietServices services;
    test::EmptyScenario scenario;
    sim::match_runtime::OfflineInputs input{
        map,
        loaded,
        types,
        fields,
        registry,
        terrain,
        masks,
        8,
        16,
        4,
        2,
        0,
        30,
        1,
        &scenario,
        {},
        plots,
        {}
    };
    input.rules.orders.build_site_kickout.enabled = true;
    input.rules.orders.build_site_kickout.place_over_own_units = true;
    sim::match_runtime::Match match(input, services);
    auto& w = match.spatial();
    Host host;
    // The plot's occupants, and its canonical plot: heights, feature word
    // and the claim mark.
    auto& tile = w.plots[49];
    auto& cell = match.state().plots[49];
    cell.low_height = cell.high_height = 30;
    match.state().plots[50].low_height = match.state().plots[50].high_height = 30;
    const auto site = [&](uint16_t skip = 0) { return match.building_site(1, 1, 3, skip); };
    OA_CHECK(!site());
    // A geothermal vent under the special-site cell, with another flag bit
    // the claim mark keeps.
    std::array<oa::FeatureDef, 1> vent{};
    vent[0].footprint_x = vent[0].footprint_z = 1;
    vent[0].flags = OA_FEATURE_FLAG_GEOTHERMAL;
    match.adopt_feature_defs(vent);
    cell.feature = 0;
    cell.flags = 128;
    OA_CHECK(spatial::plot_geo_feature(w, 49) && !spatial::plot_feature_blocks(w, 49));
    OA_CHECK(site() == 30);
    auto& air = w.units[1];
    air.id = 1;
    air.cell = {1, 3};
    air.footprint = {1, 1};
    air.position = {128u << 16, 0, 256u << 16};
    air.flags = 2;
    air.object_present = true;
    w.tick = 17;
    OA_CHECK(spatial::register_unit(air, w, host) == Error::none);
    OA_CHECK(air.bucket_linked && air.bucket == 5 && w.buckets[5].head == 1);
    OA_CHECK(tile.air == 1 && tile.ground == 0 && site() == 30);
    auto& unit = w.units[2];
    unit.id = 2;
    unit.cell = {1, 3};
    unit.footprint = {1, 1};
    unit.flags = 1;
    unit.bm_code = 1;
    unit.max_slope = 5;
    unit.max_water_slope = 2;
    unit.min_water_depth = -20;
    unit.max_water_depth = 10;
    OA_CHECK(spatial::register_unit(unit, w, host) == Error::none);
    OA_CHECK(tile.ground == 2 && tile.air == 1 && !site() && site(2) == 30);
    OA_CHECK(spatial::can_occupy(unit, 0, {1, 3}, 1, w) == false);
    OA_CHECK(spatial::can_occupy(unit, 2, {1, 3}, 1, w) == true);
    cell.low_height = 15;
    cell.high_height = 20;
    OA_CHECK(spatial::can_occupy(unit, 2, {1, 3}, 1, w) == true);
    cell.high_height = 21;
    OA_CHECK(spatial::can_occupy(unit, 2, {1, 3}, 1, w) == false);
    cell.low_height = cell.high_height = 30;
    OA_CHECK(spatial::remove_unit(unit, w, host) == Error::none);
    OA_CHECK(host.origin == unit.cell && host.extent == unit.footprint && site() == 30);
    w.tick = 29;
    OA_CHECK(spatial::remove_unit(air, w, host) == Error::none);
    OA_CHECK(tile.air == 0 && host.previous == 17 && host.current == 29);
    // An unmarked flyer is only filed. A pending update uses the air word.
    air.flags = 0;
    OA_CHECK(spatial::register_unit(air, w, host) == Error::none);
    OA_CHECK(tile.air == 0 && air.bucket_linked);
    air.flags = 0x08000000u;
    OA_CHECK(spatial::update_occupancy(air, w) == Error::none);
    OA_CHECK(tile.air == 1 && tile.ground == 0);
    air.flags = 2;
    OA_CHECK(spatial::remove_unit(air, w, host) == Error::none);
    const std::array<uint8_t, 1> gate{5};
    unit.yard_mask = gate;
    unit.flags = 0x20000001u;
    OA_CHECK(spatial::register_unit(unit, w, host) == Error::none);
    OA_CHECK(cell.flags == 130 && spatial::plot_claimed_by_yard(w, 49) && !site(2));
    tile.ground = 1;
    OA_CHECK(!spatial::can_change_yard(unit, 0, w));
    OA_CHECK(spatial::can_change_yard(unit, 1, w));
    OA_CHECK(spatial::remove_unit(unit, w, host) == Error::none);
    OA_CHECK(cell.flags == 128 && !spatial::plot_claimed_by_yard(w, 49) && tile.ground == 1);
    OA_CHECK(site(1) == 30);
    air.owner_object_present = true;
    air.owner_status = 2;
    OA_CHECK(spatial::occupy(tile, false, unit, w) == Error::none);
    OA_CHECK(tile.ground == 1 && unit.flags == 0x28000001u);
    air.owner_status = 3;
    OA_CHECK(spatial::occupy(tile, false, unit, w) == Error::none);
    OA_CHECK(tile.ground == 2 && air.flags == 0x0c000002u);
    tile.ground = static_cast<uint16_t>(w.units.size());
    OA_CHECK(spatial::occupy(tile, false, unit, w) == Error::invalid_unit_id);
    spatial::Bucket chain{};
    spatial::bucket_push_front(chain, unit);
    OA_CHECK(chain.head == 2 && unit.next_in_bucket == 0);
    OA_CHECK(spatial::rectangles_overlap({2, 5}, {4, 2}, {5, 6}, {1, 1}));
    OA_CHECK(!spatial::rectangles_overlap({2, 5}, {4, 2}, {6, 6}, {1, 1}));
    OA_CHECK(spatial::rectangles_overlap({2, 5}, {4, 2}, {2, 5}, {1, 1}));

    // The owner's build cursor can displace a mobile occupant, even in the skipped slot.
    tile.ground = 0;
    match.reset_sight_buffers(true);
    match.simulation().players[0].present = true;
    match.simulation().players[0].status = 1;
    const auto* mover = match.create({0, 1, {72u << 16, 32u << 16, 72u << 16}, true, 1, 0});
    OA_CHECK(mover != nullptr);
    if (mover) {
        OA_CHECK(match.ground_runtime(mover->unit_index) != nullptr);
        tile.ground = mover->unit_index;
        bool displaced = false;
        sim::match_runtime::BuildSiteOptions options{};
        options.over_own_units = &displaced;
        OA_CHECK(match.building_site(1, 1, 3, mover->unit_index, 0, options) == 30);
        OA_CHECK(displaced);
    }
}
} // namespace

int main() {
    layers();
    return oa::test::check_exit_status();
}
