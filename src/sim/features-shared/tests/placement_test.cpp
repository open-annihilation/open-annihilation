// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs the recorded placements over cells, forms and records of this test's
// own, so that nothing but the shared steps decides the result.
#include "oa/sim/features_shared/placement.hpp"

#include "oa/sim/feature_lists.hpp"
#include "oa/sim/occupancy_shared/terrain.hpp"
#include "oa/test/check.hpp"
#include "placement_scenes.hpp"

#include <array>
#include <cstdio>
#include <vector>

namespace {

namespace shared = oa::sim::features_shared;
namespace scenes = oa::sim::features_shared::scenes;

constexpr int32_t pool_size = 0x800;
constexpr uint8_t record_flag = 1;
constexpr uint8_t seat_flags = 0x78;

struct Form {
    int16_t footprint_x{};
    int16_t footprint_z{};
    uint16_t dead_feature{};
    const scenes::Form* scene{};
};

struct Cell {
    uint8_t flags{};
    uint16_t slot{};
    uint16_t feature = shared::no_feature;
};

struct Record {
    int32_t state{};
    std::array<int32_t, 3> position{};
    std::array<int32_t, 3> angles{};
    std::array<int32_t, 3> velocity{};
    int16_t prev{};
    int16_t next{};
    int32_t model{};
    int32_t damage{};
    int32_t form{};
    int32_t x{};
    int32_t z{};
};

struct Map {
    using Definition = Form;
    using Record = ::Record;
    using Point = std::array<int32_t, 3>;
    using Angles = std::array<int32_t, 3>;
    using Pose = shared::Pose<Point, Angles>;
    static constexpr uint16_t first_reserved = 0xfffb;
    static constexpr uint8_t no_seat = 10;
    static constexpr bool reclaim_clears_indestructible = false;

    std::vector<Cell> cells =
        std::vector<Cell>(static_cast<std::size_t>(scenes::map_columns * scenes::map_rows));
    std::vector<Form> forms;
    std::vector<Record> records = std::vector<Record>(pool_size);
    std::array<int32_t, 3> heads{-1, -1, 0};
    int32_t sea{};
    int32_t models = scenes::first_model;
    std::vector<scenes::Call> calls;

    int32_t columns() const { return scenes::map_columns; }

    int32_t rows() const { return scenes::map_rows; }

    Cell* cell(shared::CellIndex index) {
        return index >= 0 && index < std::ssize(cells) ? &cells[static_cast<std::size_t>(index)]
                                                       : nullptr;
    }

    shared::CellIndex index_at(int32_t x, int32_t z) const {
        return x >= 0 && z >= 0 && x < columns() && z < rows() ? z * columns() + x
                                                               : shared::off_map;
    }

    const Form* definition(uint16_t word) const { return &forms.at(word); }

    const Form* wreck_form(uint16_t word) const { return &forms.at(word); }

    static bool is_picture(const Form& form) { return form.scene->picture; }

    static bool is_indestructible(const Form& form) { return form.scene->indestructible; }

    static uint16_t reclaimed_form(const Form& form) { return form.scene->reclaimed; }

    static bool has_record(const Cell& cell) { return (cell.flags & record_flag) != 0; }

    static void set_has_record(Cell& cell, bool on) {
        cell.flags = static_cast<uint8_t>((cell.flags & ~record_flag) | (on ? record_flag : 0));
    }

    static uint16_t slot_word(const Cell& cell) { return cell.slot; }

    static void set_slot_word(Cell& cell, uint16_t word) { cell.slot = word; }

    static void set_seat(Cell& cell, uint8_t seat) {
        cell.flags = static_cast<uint8_t>((cell.flags & ~seat_flags) | ((seat << 3) & seat_flags));
    }

    Record* record(uint16_t slot) { return &records.at(slot); }

    static bool was_reclaimed(const Record& record) { return (record.state & 2) != 0; }

    static Pose pose(const Record& record) { return {record.position, record.angles}; }

    static void set_pose(Record& record, const Pose& pose) {
        record.position = pose.position;
        record.angles = pose.angles;
    }

    static void begin_record(Record& record, uint16_t word, int16_t x, int16_t z) {
        record.damage = 0;
        record.form = word;
        record.x = x;
        record.z = z;
    }

    int32_t ground_height(const Point& at) const {
        return oa::sim::occupancy_shared::ground_height(
            at[0] >> 16, at[2] >> 16, columns(), rows(), [](int32_t x, int32_t z) {
                return scenes::cell_height(x, z);
            }
        );
    }

    Point centre(int32_t x, int32_t z, const Form& form) const {
        Point at{(2 * x + form.footprint_x) << 19, 0, (2 * z + form.footprint_z) << 19};
        at[1] = ground_height(at) * 65536;
        return at;
    }

    void move(int32_t slot, int32_t to) {
        int32_t* const searched[] = {&heads[0], &heads[1], &heads[2]};
        oa::sim::feature_lists::move_slot(
            records.data(), slot, searched[to], searched, 3, pool_size, true
        );
    }

    shared::Claim<Record> take_record() {
        const int32_t slot = heads[2];
        if (slot < 0)
            return {};
        move(slot, 0);
        auto& taken = records[static_cast<std::size_t>(slot)];
        taken.state &= ~1;
        return {&taken, static_cast<uint16_t>(slot)};
    }

    void create_model(Record& record, const Form& form) {
        calls.push_back({scenes::Called::create, {static_cast<int32_t>(&form - forms.data())}});
        record.model = models++;
    }

    void release(uint16_t slot, const Form& form) {
        auto& freed = records.at(slot);
        if (!form.scene->picture) {
            calls.push_back({scenes::Called::destroy, {freed.model}});
            freed.model = 0;
        }
        move(slot, 2);
    }

    static void before_removal(shared::CellIndex, const Form&) {}

    void after_placement(shared::CellIndex index, const Form& form, const Point* position) {
        if (!form.scene->vent)
            return;
        const auto at = position != nullptr ? *position
                                            : centre(
                                                  static_cast<int32_t>(index) % columns(),
                                                  static_cast<int32_t>(index) / columns(),
                                                  form
                                              );
        calls.push_back({scenes::Called::vent, {at[0], at[1], at[2]}});
    }

    void footprint_changed(shared::CellIndex index, const Form& form) {
        calls.push_back(
            {scenes::Called::stamp,
             {static_cast<int32_t>(index) % columns(),
              static_cast<int32_t>(index) / columns(),
              form.footprint_x,
              form.footprint_z}}
        );
    }

    int32_t sea_level() const { return sea; }

    Record* place(shared::CellIndex anchor, uint16_t word, const Pose& pose, uint8_t seat) {
        return shared::place(*this, anchor, word, &pose.position, &pose.angles, seat);
    }

    static void sink(Record& record, int32_t speed) {
        record.velocity[1] = speed;
        record.velocity[2] = 0;
    }

    static void rest(const Record&) {}
};

std::array<int32_t, 3> three(const int32_t (&values)[3]) {
    return {values[0], values[1], values[2]};
}

/// Sets up a scene's forms, cells and pool.
Map start(const scenes::Scene& scene) {
    Map map;
    map.sea = scene.sea_level;
    for (const auto& form : scenes::forms)
        map.forms.push_back({form.width, form.depth, form.dead, &form});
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
