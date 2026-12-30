// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs the recorded placements over cells, forms and records of this test's
// own, so that nothing but the shared steps decides the result.
#include "oa/sim/features_shared/placement.hpp"

#include "oa/test/check.hpp"
#include "placement_scenes.hpp"
#include "scene_map.hpp"

#include <cstdio>

namespace {

namespace shared = oa::sim::features_shared;
namespace scenes = oa::sim::features_shared::scenes;
using shared::scene_map::Map;
using shared::scene_map::pool_size;
using shared::scene_map::three;

/// Sets up a scene's forms, cells and pool.
Map start(const scenes::Scene& scene) {
    Map map;
    map.sea = scene.sea_level;
    for (const auto& form : scenes::forms) {
        auto& made = map.forms.emplace_back();
        made.footprint_x = form.width;
        made.footprint_z = form.depth;
        made.dead_feature = form.dead;
        made.scene = &form;
    }
    oa::sim::feature_lists::initialize_free_list<pool_size>(map.records.data());
    for (int32_t slot = 0; slot < scene.taken; ++slot)
        (void)map.take_record();
    for (int32_t i = 0; i < scene.records.count; ++i) {
        const auto& from = scenes::record_states[scene.records.first + i];
        auto& to = map.records[static_cast<std::size_t>(from.slot)];
        to.model = from.model;
        to.position = three(from.position);
        to.velocity = three(from.velocity);
        to.angles = three(from.angles);
        to.damage = from.damage;
        to.x = from.x;
        to.z = from.z;
        to.form = from.form;
        to.state = from.state;
    }
    for (int32_t i = 0; i < scene.cells.count; ++i) {
        const auto& from = scenes::cell_states[scene.cells.first + i];
        map.cells[static_cast<std::size_t>(from.index)] = {from.flags, from.slot, from.feature};
    }
    return map;
}

/// Runs the scene's step.
///
/// @return what the step gave back, as the scene records it
int32_t run(Map& map, const scenes::Scene& scene) {
    const auto position = three(scene.position);
    const auto angles = three(scene.angles);
    const auto seat = static_cast<uint8_t>(scene.seat);
    const auto [x, z] = scene.at;
    const auto index = shared::CellIndex{z} * map.columns() + x;
    switch (scene.step) {
    case scenes::Step::clear:
        return shared::clear(map, index, scene.flag != 0) ? 1 : 0;
    case scenes::Step::place: {
        const auto* placed = shared::place(
            map,
            index,
            scene.word,
            scene.has_position ? &position : nullptr,
            scene.has_angles ? &angles : nullptr,
            seat
        );
        return placed != nullptr ? static_cast<int32_t>(placed - map.records.data()) : -1;
    }
    case scenes::Step::replace:
        shared::replace(map, x, z, scene.flag != 0);
        return 0;
    case scenes::Step::wreck:
        if (shared::place_wreck(
                map, scene.word, scene.level, x, z, {position, angles}, seat, scene.sinks
            )
                .smokes &&
            scene.flag != 0)
            map.calls.push_back({scenes::Called::smoke, {position[0], position[1], position[2]}});
        return 0;
    }
    return 0;
}

/// Compares every cell, the recorded records, the list heads and the calls.
void check(const Map& map, const scenes::Scene& scene) {
    int32_t next = scene.cells_after.first;
    const int32_t end = next + scene.cells_after.count;
    for (int32_t index = 0; index < std::ssize(map.cells); ++index) {
        const auto& cell = map.cells[static_cast<std::size_t>(index)];
        scenes::CellState expected{index, shared::no_feature, 0, 0};
        if (next < end && scenes::cell_states[next].index == index)
            expected = scenes::cell_states[next++];
        OA_CHECK(cell.feature == expected.feature);
        OA_CHECK(cell.slot == expected.slot);
        OA_CHECK(cell.flags == expected.flags);
    }
    OA_CHECK(next == end);
    OA_CHECK(map.heads == three(scene.heads));
    for (int32_t i = 0; i < scene.records_after.count; ++i) {
        const auto& expected = scenes::record_states[scene.records_after.first + i];
        const auto& record = map.records[static_cast<std::size_t>(expected.slot)];
        OA_CHECK(record.next == expected.next && record.prev == expected.prev);
        OA_CHECK(record.model == expected.model && record.form == expected.form);
        OA_CHECK(record.position == three(expected.position));
        OA_CHECK(record.velocity == three(expected.velocity));
        OA_CHECK(record.angles == three(expected.angles));
        OA_CHECK(record.damage == expected.damage && record.state == expected.state);
        OA_CHECK(record.x == expected.x && record.z == expected.z);
    }
    OA_CHECK(std::ssize(map.calls) == scene.calls.count);
    for (int32_t i = 0; i < scene.calls.count && i < std::ssize(map.calls); ++i)
        OA_CHECK(map.calls[static_cast<std::size_t>(i)] == scenes::calls[scene.calls.first + i]);
}

} // namespace

int main() {
    for (const auto& scene : scenes::all) {
        const int before = oa::test::failed_checks();
        Map map = start(scene);
        OA_CHECK(run(map, scene) == scene.result);
        check(map, scene);
        if (oa::test::failed_checks() != before)
            std::fprintf(stderr, "in scene: %s\n", scene.name);
    }
    return oa::test::check_exit_status();
}
