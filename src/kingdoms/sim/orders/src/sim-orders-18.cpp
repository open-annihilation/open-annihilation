// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint tests, order targets, command rectangles, reclaim points and squad slots.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/sim/air_goal_shared.hpp"

#include <cstdint>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {
namespace bank = oa::data::save_bank;
using oa::sim::air_goal_shared::seek_turn_to_heading;

constexpr oa_ref32 base_kind = 1;
constexpr oa_ref32 seek_kind = 3;
constexpr int32_t flag_bits = 1;
constexpr int32_t coordinate_bits = 32;
constexpr int32_t heading_bits = 16;

template <typename T>
T* need(T* value, const char* name) {
    if (value == nullptr)
        not_implemented(name);
    return value;
}

[[nodiscard]] int32_t wrapped_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

/// A clear turn flag leaves the old heading in place.
void unpack_fields(SeekGoal& goal, void* reader, const PlacementHooks& hooks) {
    auto read = need(hooks.read_bits, "read_bits");
    auto coordinate = [&] {
        return static_cast<int32_t>(read(hooks.context, reader, coordinate_bits));
    };
    goal.flags = static_cast<uint16_t>(read(hooks.context, reader, flag_bits));
    goal.point = {coordinate(), coordinate(), coordinate()};
    goal.step = {coordinate(), coordinate(), coordinate()};
    if ((goal.flags & seek_turn_to_heading) != 0)
        goal.heading = static_cast<uint16_t>(read(hooks.context, reader, heading_bits));
}

} // namespace

OrderTarget::Owner& order_target_base(OrderTarget::Owner& owner, oa_ref32 order) {
    owner = {base_kind, order};
    return owner;
}

SeekGoal& seek_goal_read(
    SeekGoal& goal,
    const KingdomsOrder& order,
    bank::Bank& saved,
    const char* name,
    const PlacementHooks& hooks
) {
    order_target_base(goal.owner, order.self);
    goal.owner.kind = seek_kind;
    bank::bank_open_blob_name(&saved, name);
    bank::bank_blob_seek(&saved, 0);
    SeekGoalImage image{};
    if (bank::bank_blob_read(&saved, &image, sizeof(image)) != sizeof(image))
        return goal;

    const uint32_t word = image.unit_slot | (static_cast<uint32_t>(image.flags) << 16);
    goal.unit = need(hooks.unit_from_word, "unit_from_word")(hooks.context, word, saved);
    goal.flags = image.flags;
    goal.point = image.point;
    goal.step = image.step;
    goal.hold = image.hold;
    goal.heading = image.heading;
    goal.carried_after_heading = image.carried_after_heading;
    return goal;
}

uint32_t seek_goal_write(
    const SeekGoal& goal, bank::Bank& saved, const char* name, const PlacementHooks& hooks
) {
    SeekGoalImage image{};
    if (goal.unit != 0) {
        const auto& unit = need(hooks.unit, "unit")(hooks.context, goal.unit);
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
            image.unit_slot = unit.slot_index;
    }
    image.flags = goal.flags;
    image.point = goal.point;
    image.step = goal.step;
    image.hold = goal.hold;
    image.heading = goal.heading;
    image.carried_after_heading = goal.carried_after_heading;
    bank::bank_open_blob_name(&saved, name);
    bank::bank_blob_seek(&saved, 0);
    bank::bank_blob_write(&saved, &image, sizeof(image));
    return 1;
}

void seek_goal_pack(const SeekGoal& goal, void* writer, const PlacementHooks& hooks) {
    auto write = need(hooks.write_bits, "write_bits");
    auto send = [&](map::CellPoint point) {
        write(hooks.context, writer, static_cast<uint32_t>(point.x), coordinate_bits);
        write(hooks.context, writer, static_cast<uint32_t>(point.y), coordinate_bits);
        write(hooks.context, writer, static_cast<uint32_t>(point.z), coordinate_bits);
    };
    write(hooks.context, writer, goal.flags, flag_bits);
    send(goal.point);
    send(goal.step);
    if ((goal.flags & seek_turn_to_heading) != 0)
        write(hooks.context, writer, goal.heading, heading_bits);
}

SeekGoal&
seek_goal_unpack(SeekGoal& goal, oa_ref32 unit, void* reader, const PlacementHooks& hooks) {
    order_target_base(goal.owner, 0);
    goal.unit = unit;
    goal.owner.kind = seek_kind;
    unpack_fields(goal, reader, hooks);
    return goal;
}

SeekGoal& seek_goal_unpack_free(SeekGoal& goal, void* reader, const PlacementHooks& hooks) {
    order_target_base(goal.owner, 0);
    goal.owner.kind = seek_kind;
    unpack_fields(goal, reader, hooks);
    return goal;
}

void seek_goal_set_heading(SeekGoal& goal, uint16_t heading) {
    goal.flags |= seek_turn_to_heading;
    goal.heading = heading;
}

uint32_t command_rect_contains(const CommandArea& rect, int32_t x, int32_t y) {
    uint32_t result = static_cast<uint32_t>(rect.pad_x);
    const int32_t left = wrapped_add(rect.origin_x, rect.pad_x);
    const int32_t right = wrapped_add(wrapped_add(rect.origin_x, rect.extent_x), rect.pad_x);
    if (x < left || right <= x) {
        result &= 0xffffff00u;
        return result;
    }
    result = static_cast<uint32_t>(rect.pad_y);
    const int32_t bottom = wrapped_add(rect.origin_y, rect.pad_y);
    const int32_t top = wrapped_add(wrapped_add(rect.origin_y, rect.extent_y), rect.pad_y);
    if (y < bottom || top <= y) {
        result &= 0xffffff00u;
        return result;
    }
    result = (result & 0xffffff00u) | 1u;
    return result;
}

namespace {

/// Nibble bit that blocks a cell while the mode byte is set.
constexpr uint32_t k_nibble_block = 8u;

/// Low bits of a nibble. Mode zero blocks a value below the open threshold.
constexpr uint32_t k_nibble_low = 7u;

/// Mode zero stores and walks a nibble whose low bits reach this value.
constexpr uint32_t k_nibble_open = 4u;

/// How far a step may run, as a multiple of the gap or of the span.
constexpr int32_t k_step_multiple = 3;

/// Index 0 faces -z. Each increment turns one eighth of a circle toward -x.
constexpr int8_t k_dir_x[8] = {0, -1, -1, -1, 0, 1, 1, 1};
constexpr int8_t k_dir_z[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

[[nodiscard]] int16_t cell_x(uint32_t packed) noexcept {
    return static_cast<int16_t>(packed);
}

[[nodiscard]] int16_t cell_z(uint32_t packed) noexcept {
    return static_cast<int16_t>(packed >> 16);
}

[[nodiscard]] uint32_t pack_cell(uint16_t x, uint16_t z) noexcept {
    return static_cast<uint32_t>(x) | (static_cast<uint32_t>(z) << 16);
}

[[nodiscard]] uint32_t step_cell(uint32_t cell, int dir, int sign) noexcept {
    const auto x = static_cast<uint16_t>(cell_x(cell) + sign * k_dir_x[dir]);
    const auto z = static_cast<uint16_t>(cell_z(cell) + sign * k_dir_z[dir]);
    return pack_cell(x, z);
}

[[nodiscard]] uint32_t border_cell(uint32_t origin, int32_t row, int32_t col) noexcept {
    const auto x = static_cast<uint16_t>(cell_x(origin) + row);
    const auto z = static_cast<uint16_t>(cell_z(origin) + col);
    return pack_cell(x, z);
}

[[nodiscard]] bool
nibble_blocks(const YardGrid& yard, int32_t x, int32_t z, uint8_t mode) noexcept {
    const uint32_t index = static_cast<uint32_t>(z >> 3) * static_cast<uint32_t>(yard.width) +
                           static_cast<uint32_t>(x);
    const auto shift = static_cast<uint32_t>(z & 7) << 2;
    const uint32_t nibble = yard.words[index] >> shift;
    if (mode != 0)
        return (nibble & k_nibble_block) != 0;
    return (nibble & k_nibble_low) < k_nibble_open;
}

[[nodiscard]] bool cell_open(const YardGrid& yard, uint32_t cell, uint8_t mode) noexcept {
    const int32_t x = cell_x(cell);
    const int32_t z = cell_z(cell);
    if (static_cast<uint32_t>(x) >= static_cast<uint32_t>(yard.width))
        return false;
    if (static_cast<uint32_t>(z) >= static_cast<uint32_t>(yard.height))
        return false;
    return !nibble_blocks(yard, x, z, mode);
}

void append_cell(PlacementCells& cells, uint32_t cell) {
    if (cells.begin == nullptr) {
        if (cells.storage == nullptr || cells.capacity <= 0)
            not_implemented("placement cells");
        cells.begin = cells.storage;
        cells.end = cells.storage;
        cells.cap = cells.storage + cells.capacity;
    } else if (cells.end >= cells.cap || cells.end - cells.begin >= k_placement_cell_limit) {
        not_implemented("placement cells");
    }
    *cells.end++ = cell;
}

[[nodiscard]] int pick_dir(int32_t dx, int32_t dz) noexcept {
    if (dx < 0)
        return 2;
    if (dx > 0)
        return 6;
    if (dz <= 0)
        return 0;
    return 4;
}

[[nodiscard]] bool step_accepts(uint32_t current, uint32_t trial, uint32_t other) noexcept {
    int32_t other_dx = cell_x(other) - cell_x(current);
    int32_t trial_dx = cell_x(trial) - cell_x(current);
    int32_t other_dz = cell_z(other) - cell_z(current);
    int32_t trial_dz = cell_z(trial) - cell_z(current);
    if (other_dx < 0) {
        other_dx = -other_dx;
        trial_dx = -trial_dx;
    }
    if (other_dz < 0) {
        other_dz = -other_dz;
        trial_dz = -trial_dz;
    }
    if (trial_dz == 0 && trial_dx > 0 && trial_dx <= other_dx)
        return true;
    return trial_dx == other_dx && trial_dz > 0 && trial_dz <= other_dz;
}

} // namespace

uint8_t cell_inside(uint32_t point, uint32_t origin, uint32_t span) noexcept {
    if (cell_x(point) < cell_x(origin) || cell_z(point) < cell_z(origin))
        return 0;
    if (cell_x(point) > cell_x(origin) + cell_x(span) - 1)
        return 0;
    return cell_z(point) <= cell_z(origin) + cell_z(span) - 1;
}

uint8_t sim_probe_placement(
    const YardGrid& yard,
    uint32_t origin,
    uint32_t span,
    uint32_t other,
    uint32_t rect,
    uint32_t mode_word,
    uint32_t limit_word,
    PlacementCells& cells
) {
    const auto mode = static_cast<uint8_t>(mode_word);
    const auto limit_on = static_cast<uint8_t>(limit_word);
    if (cell_inside(other, origin, span))
        return 1;
    if (cell_inside(origin, other, rect))
        return 1;

    const int32_t row_count = cell_x(span);
    const int32_t cols = cell_z(span);
    for (int32_t row = 0; row < row_count; ++row) {
        for (int32_t col = 0; col < cols; ++col) {
            const bool edge = row == 0 || row == row_count - 1 || col == 0 || col == cols - 1;
            if (!edge)
                continue;
            const uint32_t cell = border_cell(origin, row, col);
            if (cell_open(yard, cell, mode))
                append_cell(cells, cell);
        }
    }

    // Try the last open border cell first. A failed detour can discard that
    // cell and restart from the preceding one.
    const int32_t limit_triple = k_step_multiple * (cols + row_count);
    const int32_t step_cap = k_step_multiple * (std::abs(cell_x(origin) - cell_x(other)) +
                                                std::abs(cell_z(origin) - cell_z(other)));
    for (;;) {
        if (cells.begin == nullptr || cells.end - cells.begin < 1)
            return 0;
        uint32_t current = cells.end[-1];
        int32_t steps = 0;
        if (cell_inside(current, other, rect))
            return 1;

        uint32_t saved{};
        uint32_t mark{};
        int fan{};
        int home{};
        bool turned{};
        int alt{};
        int next_dir{};
        int back{};

    walk:
        {
            const int32_t dx = cell_x(other) - cell_x(current);
            const int32_t dz = cell_z(other) - cell_z(current);
            int dir = pick_dir(dx, dz);
            const uint32_t next = step_cell(current, dir, 1);
            if (!cell_open(yard, next, mode)) {
                dir = (dir + 2) & 7;
                saved = current;
                mark = current;
                fan = dir;
                home = dir;
                turned = false;
                goto fan_forward;
            }
            if (cell_inside(next, other, rect))
                return 1;
            steps += 1;
            current = next;
            if (limit_on != 0 && step_cap < steps)
                return 0;
            goto walk;
        }

    // Trace both sides of the obstruction until a trial rejoins the
    // direct path or the two searches meet.
    fan_forward:
        alt = (fan - 3) & 7;
        next_dir = (fan - 2) & 7;
        fan = next_dir;
    try_forward:
        {
            const uint32_t trial = step_cell(saved, next_dir, 1);
            if (!cell_open(yard, trial, mode)) {
                if (next_dir == alt)
                    goto pop_cell;
                next_dir = (next_dir + 1) & 7;
                fan = next_dir;
                goto try_forward;
            }
            if (saved == mark && next_dir == home && turned)
                goto pop_cell;
            steps += 1;
            saved = trial;
            if (limit_on != 0 && step_cap < steps)
                return 0;
            turned = true;
            if (cell_inside(trial, other, rect))
                return 1;
            if (step_accepts(current, trial, other)) {
                current = trial;
                goto walk;
            }
            alt = (home + 3) & 7;
            back = (home + 2) & 7;
            home = back;
        }
    try_back:
        {
            const uint32_t trial = step_cell(mark, back, -1);
            if (!cell_open(yard, trial, mode)) {
                if (back == alt)
                    goto pop_cell;
                back = (back - 1) & 7;
                home = back;
                goto try_back;
            }
            if (saved == mark && fan == back)
                goto pop_cell;
            steps += 1;
            mark = trial;
            if (limit_on != 0 && step_cap < steps)
                return 0;
            if (cell_inside(trial, other, rect))
                return 1;
            if (!step_accepts(current, trial, other))
                goto fan_forward;
            current = trial;
            goto walk;
        }

    pop_cell:
        if (steps >= limit_triple)
            return 0;
        cells.end -= 1;
    }
}

namespace {

constexpr uint8_t metal_with_sight_fallback = 10;
constexpr uint32_t reclaimable_feature = 0x80u;

[[nodiscard]] bool accepts_feature(
    const map::MapPlot& plot,
    const KingdomsUnitDef& definition,
    const KingdomsFeature* feature_defs,
    const features::FeatureAnimation* animations,
    const KingdomsGame& game
) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_RESURRECT) != 0 &&
        static_cast<uint8_t>(feature_flight_mark(&plot, game, feature_defs, animations)) != 0)
        return true;
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_ANIMATE) != 0 &&
        static_cast<uint8_t>(feature_wide_mark(&plot, game, feature_defs, animations)) != 0)
        return true;
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) == 0 ||
        static_cast<uint8_t>(feature_low_byte_mark(&plot, game, feature_defs, animations)) == 0)
        return false;
    const uint16_t index = map::feature_index(game, plot);
    return (feature_defs[index].flags & reclaimable_feature) != 0;
}

[[nodiscard]] uint32_t squared_gap(int32_t a, int32_t b) noexcept {
    const int64_t gap = static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
    return static_cast<uint32_t>((gap * gap) >> 32);
}

} // namespace

int32_t nearest_reclaim_point(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const uint8_t* los_bytes,
    const uint16_t* sight,
    const KingdomsFeature* feature_defs,
    const features::FeatureAnimation* animations,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    const KingdomsMatchSettings& settings,
    const map::CellPoint& from,
    const map::CellPoint& to,
    map::CellPoint& out
) {
    const int32_t y = wrapped_add(from.y, to.y) / 2;
    int32_t found = 0;
    int32_t best = 0;
    for (int32_t z = from.z; z <= to.z; z = wrapped_add(z, OA_KINGDOMS_CELL)) {
        for (int32_t x = from.x; x <= to.x; x = wrapped_add(x, OA_KINGDOMS_CELL)) {
            const map::CellPoint point{x, y, z};
            const map::MapPlot* plot = map::map_plot_cell_at_world(game, plots, point);
            if (plot == nullptr ||
                !accepts_feature(*plot, definition, feature_defs, animations, game))
                continue;

            const visibility::MapPoint sample{x, y, z};
            if (!visibility::local_seat_sees_point(
                    seat, sample, settings, sight, los_bytes, game.periodic_seat
                )) {
                if (plot->metal != metal_with_sight_fallback ||
                    visibility::seat_sees_point(seat, sample, sight, game.periodic_seat) == 0)
                    continue;
            }

            const auto distance =
                static_cast<int32_t>(squared_gap(unit.pos_x, x) + squared_gap(unit.pos_z, z));
            if (found != 0 && distance >= best)
                continue;
            found = 1;
            best = distance;
            out = point;
        }
    }
    return found;
}

void issue_squad_order(
    const map::UnitWindow& window, uint32_t squad, SquadIssue issue, OrderQueueEnv& env
) {
    for (KingdomsUnit* unit = window.begin; unit <= window.end; ++unit) {
        if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit->flags & unit_held) != 0 ||
            unit->squad_index != squad)
            continue;
        const uint8_t kind = sim_choose_order_script(
            *need(env.choice_hooks, "choice_hooks"),
            *need(env.game, "game"),
            *need(env.choice_view, "choice_view"),
            env.assist_mode,
            issue.command,
            *unit,
            issue.target,
            issue.point,
            0
        );
        if (kind == 0)
            continue;
        int32_t position[3]{};
        if (issue.point != nullptr) {
            position[0] = issue.point->x;
            position[1] = issue.point->y;
            position[2] = issue.point->z;
        }
        order_issue_built(
            kind,
            issue.drop_gate,
            *unit,
            issue.target,
            issue.point != nullptr ? position : nullptr,
            issue.count,
            issue.extra,
            0,
            0,
            nullptr,
            nullptr,
            env
        );
    }
}

namespace {
/// Finds the requested row in the table named by the seat. The first entry is unused.
template <typename Row>
Row* ground_slot(const KingdomsPlayer* seat, int32_t slot, Row* slots) {
    if (seat == nullptr || slot < 1 || slot >= seat_squad_slots || seat->squads == 0)
        return nullptr;
    if (slots == nullptr)
        not_implemented("squads");
    return &slots[slot];
}
} // namespace

void sim_set_slot_watched(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = ground_slot(seat, slot, slots);
    if (row == nullptr || row->watched == value)
        return;
    row->dirty = 1;
    slots[slot].watched = value;
}

int32_t sim_slot_occupied(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = ground_slot(seat, slot, slots);
    return row != nullptr ? row->occupied : 0;
}

void sim_set_ground_roster(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    if (SquadSlot* row = ground_slot(seat, slot, slots))
        row->ground_roster = value;
}

int32_t sim_ground_roster(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = ground_slot(seat, slot, slots);
    return row != nullptr ? row->ground_roster : 0;
}

void sim_set_ground_listed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    if (SquadSlot* row = ground_slot(seat, slot, slots))
        row->ground_listed = value;
}

int32_t sim_ground_listed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = ground_slot(seat, slot, slots);
    return row != nullptr ? row->ground_listed : 0;
}

void sim_set_ground_roster_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    if (SquadSlot* row = ground_slot(seat, slot, slots))
        row->ground_roster_footprint = value;
}

int32_t
sim_ground_roster_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = ground_slot(seat, slot, slots);
    return row != nullptr ? row->ground_roster_footprint : 0;
}

void sim_set_ground_listed_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    if (SquadSlot* row = ground_slot(seat, slot, slots))
        row->ground_listed_footprint = value;
}

int32_t
sim_ground_listed_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = ground_slot(seat, slot, slots);
    return row != nullptr ? row->ground_listed_footprint : 0;
}

void sim_set_ground_roster_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
) {
    if (SquadSlot* row = ground_slot(seat, slot, slots))
        row->ground_roster_average = {x, y, z};
}

SquadPoint* sim_copy_ground_roster_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
) {
    if (out == nullptr)
        not_implemented("ground_roster_average");
    const SquadSlot* row = ground_slot(seat, slot, slots);
    *out = row != nullptr ? row->ground_roster_average : SquadPoint{};
    return out;
}

void sim_set_ground_listed_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
) {
    if (SquadSlot* row = ground_slot(seat, slot, slots))
        row->ground_listed_average = {x, y, z};
}

} // namespace oa::kingdoms::sim::orders
