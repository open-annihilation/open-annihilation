// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Cells, forms and records of the tests' own, with the access the shared
// steps ask for, so that nothing but those steps decides a scene's result.
#pragma once

#include "oa/sim/feature_lists.hpp"
#include "oa/sim/features_shared/placement.hpp"
#include "oa/sim/occupancy_shared/terrain.hpp"
#include "placement_scenes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

namespace oa::sim::features_shared::scene_map {

namespace shared = oa::sim::features_shared;

inline constexpr int32_t pool_size = 0x800;
inline constexpr uint8_t record_flag = 1;
inline constexpr uint8_t seat_flags = 0x78;

struct Form {
    int16_t footprint_x{};
    int16_t footprint_z{};
    uint16_t dead_feature{};
    const scenes::Form* scene{};
    uint16_t burnt_feature = shared::no_feature;
    uint32_t burn_weapon{};
    uint8_t spread_chance{};
    uint16_t spark_time{};
    uint16_t damage{}; ///< hit points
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
    uint32_t picture{}; ///< sequence a picture's record plays
    uint32_t shadow{};  ///< sequence of its shadow
    int32_t wait{};     ///< ticks until a fire spreads
};

struct Map {
    using Definition = Form;
    using Record = scene_map::Record;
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

    /// Cells in a row of the scenes' map.
    int32_t columns() const { return scenes::map_columns; }

    /// Rows of the scenes' map.
    int32_t rows() const { return scenes::map_rows; }

    /// The cell at an index, or null past the map.
    Cell* cell(shared::CellIndex index) {
        return index >= 0 && index < std::ssize(cells) ? &cells[static_cast<std::size_t>(index)]
                                                       : nullptr;
    }

    /// Index of the cell in a column and row, or off_map.
    shared::CellIndex index_at(int32_t x, int32_t z) const {
        return x >= 0 && z >= 0 && x < columns() && z < rows() ? z * columns() + x
                                                               : shared::off_map;
    }

    /// The form a cell's word names.
    const Form* definition(uint16_t word) const { return &forms.at(word); }

    /// The form a wreck's word names.
    const Form* wreck_form(uint16_t word) const { return &forms.at(word); }

    /// A picture has no record while it stands.
    static bool is_picture(const Form& form) { return form.scene->picture; }

    /// A reclaim does not remove such a form.
    static bool is_indestructible(const Form& form) { return form.scene->indestructible; }

    /// The form a reclaimed feature leaves, or no_feature.
    static uint16_t reclaimed_form(const Form& form) { return form.scene->reclaimed; }

    /// The cell's slot word names a record.
    static bool has_record(const Cell& cell) { return (cell.flags & record_flag) != 0; }

    /// Marks or unmarks a cell as holding a record.
    static void set_has_record(Cell& cell, bool on) {
        cell.flags = static_cast<uint8_t>((cell.flags & ~record_flag) | (on ? record_flag : 0));
    }

    /// The record slot, damage or way back a cell holds.
    static uint16_t slot_word(const Cell& cell) { return cell.slot; }

    /// Writes a cell's slot word.
    static void set_slot_word(Cell& cell, uint16_t word) { cell.slot = word; }

    /// Writes the seat that placed a cell's feature.
    static void set_seat(Cell& cell, uint8_t seat) {
        cell.flags = static_cast<uint8_t>((cell.flags & ~seat_flags) | ((seat << 3) & seat_flags));
    }

    /// The record in a slot.
    Record* record(uint16_t slot) { return &records.at(slot); }

    /// The record's feature was reclaimed, not destroyed.
    static bool was_reclaimed(const Record& record) { return (record.state & 2) != 0; }

    /// Where a record's model stands and how it is turned.
    static Pose pose(const Record& record) { return {record.position, record.angles}; }

    /// Puts a record's model at a pose.
    static void set_pose(Record& record, const Pose& pose) {
        record.position = pose.position;
        record.angles = pose.angles;
    }

    /// Starts a model's record at its anchor, undamaged.
    static void begin_record(Record& record, uint16_t word, int16_t x, int16_t z) {
        record.damage = 0;
        record.form = word;
        record.x = x;
        record.z = z;
    }

    /// Ground height under a point of the scenes' map.
    int32_t ground_height(const Point& at) const {
        return oa::sim::occupancy_shared::ground_height(
            at[0] >> 16, at[2] >> 16, columns(), rows(), [](int32_t x, int32_t z) {
                return scenes::cell_height(x, z);
            }
        );
    }

    /// Middle of a form's footprint, on the ground.
    Point centre(int32_t x, int32_t z, const Form& form) const {
        Point at{(2 * x + form.footprint_x) << 19, 0, (2 * z + form.footprint_z) << 19};
        at[1] = ground_height(at) * 65536;
        return at;
    }

    /// Moves a slot to the active (0), settled (1) or free (2) list.
    void move(int32_t slot, int32_t to) {
        int32_t* const searched[] = {&heads[0], &heads[1], &heads[2]};
        oa::sim::feature_lists::move_slot(
            records.data(), slot, searched[to], searched, 3, pool_size, true
        );
    }

    /// Takes the first free record into the active list.
    shared::Claim<Record> take_record() {
        const int32_t slot = heads[2];
        if (slot < 0)
            return {};
        move(slot, 0);
        auto& taken = records[static_cast<std::size_t>(slot)];
        taken.state &= ~1;
        return {&taken, static_cast<uint16_t>(slot)};
    }

    /// Numbers a new model and notes the call.
    void create_model(Record& record, const Form& form) {
        calls.push_back({scenes::Called::create, {static_cast<int32_t>(&form - forms.data())}});
        record.model = models++;
    }

    /// Frees a record, and its model when it has one.
    void release(uint16_t slot, const Form& form) {
        auto& freed = records.at(slot);
        if (!form.scene->picture) {
            calls.push_back({scenes::Called::destroy, {freed.model}});
            freed.model = 0;
        }
        move(slot, 2);
    }

    /// Nothing happens before a removal in the scenes.
    static void before_removal(shared::CellIndex, const Form&) {}

    /// Notes the smoke a placed vent starts.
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

    /// Notes a changed footprint.
    void footprint_changed(shared::CellIndex index, const Form& form) {
        calls.push_back(
            {scenes::Called::stamp,
             {static_cast<int32_t>(index) % columns(),
              static_cast<int32_t>(index) / columns(),
              form.footprint_x,
              form.footprint_z}}
        );
    }

    /// Sea level of the scene.
    int32_t sea_level() const { return sea; }

    /// Places a feature at a pose.
    Record* place(shared::CellIndex anchor, uint16_t word, const Pose& pose, uint8_t seat) {
        return shared::place(*this, anchor, word, &pose.position, &pose.angles, seat);
    }

    /// Starts a record sinking.
    static void sink(Record& record, int32_t speed) {
        record.velocity[1] = speed;
        record.velocity[2] = 0;
    }

    /// A wreck at rest needs nothing more.
    static void rest(const Record&) {}
};

/// Copies three recorded values.
inline std::array<int32_t, 3> three(const int32_t (&values)[3]) {
    return {values[0], values[1], values[2]};
}

} // namespace oa::sim::features_shared::scene_map
