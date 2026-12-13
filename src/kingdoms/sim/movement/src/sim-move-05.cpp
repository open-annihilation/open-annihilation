// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Circle, ring, rectangle and airborne movement goals.

#include "oa/kingdoms/sim/movement/goals.hpp"

#include "oa/kingdoms/sim/movement/not_implemented.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"

#include "oa/base/game_math.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::movement {
namespace {

constexpr int32_t k_radius_wide = 30000;
constexpr int32_t k_square_bias = 0x80;
constexpr int32_t k_square_mask = 0xff;
constexpr int32_t k_square_shift = 8;
constexpr int32_t k_wide_mask = 0x0f;
constexpr int32_t k_wide_shift = 4;
constexpr uint32_t k_cell_bias = 0x80000u;
constexpr int32_t k_cell_shift = 20;
constexpr int32_t k_footprint_shift = 19;
constexpr int32_t k_ring_pad = 100;
constexpr int32_t k_axis_long = 18;
constexpr int32_t k_axis_short = 7;
constexpr int32_t k_rect_long = 16;
constexpr int32_t k_rect_short = 6;
constexpr int32_t k_ring_shift = 4;
constexpr int32_t k_circle_cells = 1;
constexpr int32_t k_flag_unit = 5;
constexpr int32_t k_flag_point = 0x20;
constexpr int32_t k_flag_bound = 0xa3;
constexpr int32_t k_range_fill = 0xffff;
constexpr int32_t k_record_circle = 16;
constexpr int32_t k_record_span = 0x14;
constexpr int32_t k_record_air = 0x36;
constexpr uint32_t k_alive = OA_KINGDOMS_UNIT_ALIVE;
constexpr uint16_t k_select_range = 0x01;
constexpr uint16_t k_select_across = 0x08;
constexpr uint16_t k_select_along = 0x10;
constexpr uint16_t k_select_position = 0x20;
constexpr uint16_t k_select_spare = 0x40;

constexpr uint16_t k_ring_headings[] = {
    0x1000,
    0x2000,
    0x3000,
    0x5000,
    0x6000,
    0x7000,
    0x9000,
    0xa000,
    0xb000,
    0xd000,
    0xe000,
    0xf000,
};

[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn require_hook(Fn function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

int32_t neg32(int32_t value) {
    return static_cast<int32_t>(static_cast<uint32_t>(0) - static_cast<uint32_t>(value));
}

int32_t wrap_add(int32_t left, int32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

int32_t wrap_sub(int32_t left, int32_t right) {
    return wrap_add(left, neg32(right));
}

int32_t wrap_mul(int32_t left, int32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) * static_cast<uint32_t>(right));
}

int32_t abs32(int32_t value) {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t sign = static_cast<uint32_t>(value >> 31);
    return static_cast<int32_t>((bits ^ sign) - sign);
}

int32_t scaled_square(int32_t radius) {
    if (radius > k_radius_wide) {
        const int32_t narrowed = (radius + ((radius >> 31) & k_wide_mask)) >> k_wide_shift;
        return wrap_mul(narrowed, narrowed);
    }
    const int32_t lifted = wrap_add(wrap_mul(radius, radius), k_square_bias);
    return (lifted + ((lifted >> 31) & k_square_mask)) >> k_square_shift;
}

int32_t world_to_cell(int32_t world, int16_t footprint) {
    const uint32_t foot = static_cast<uint32_t>(static_cast<int32_t>(footprint))
                          << static_cast<uint32_t>(k_footprint_shift);
    const uint32_t sum = static_cast<uint32_t>(world) - foot + k_cell_bias;
    return static_cast<int32_t>(sum) >> k_cell_shift;
}

int32_t cell_to_world(int16_t cell, int16_t footprint) {
    const uint32_t mixed = static_cast<uint32_t>(static_cast<int32_t>(footprint)) +
                           (static_cast<uint32_t>(static_cast<int32_t>(cell)) << 1);
    return static_cast<int32_t>(mixed << static_cast<uint32_t>(k_footprint_shift));
}

GoalCell cell_of(int32_t world_x, int32_t world_z, int16_t footprint_x, int16_t footprint_z) {
    GoalCell cell{};
    cell.x = static_cast<int16_t>(world_to_cell(world_x, footprint_x));
    cell.z = static_cast<int16_t>(world_to_cell(world_z, footprint_z));
    return cell;
}

GoalCell cell_from_unit(int32_t world_x, int32_t world_z, const KingdomsUnit& unit) {
    return cell_of(world_x, world_z, unit.footprint_x, unit.footprint_z);
}

int32_t average_shifted(int32_t inner, int32_t outer) {
    const int32_t sum = wrap_add(inner, outer);
    const int32_t half = (sum - (sum >> 31)) >> 1;
    return static_cast<int32_t>(static_cast<uint32_t>(half) << 16);
}

uint64_t square_i32(int32_t value) {
    const uint64_t extended = static_cast<uint64_t>(static_cast<int64_t>(value));
    const uint64_t magnitude = value < 0 ? static_cast<uint64_t>(0) - extended : extended;
    return magnitude * magnitude;
}

uint32_t isqrt_u64(uint64_t value) {
    uint64_t remainder = value;
    uint64_t root = 0;
    uint64_t bit = uint64_t{1} << 62;
    while (bit > remainder) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (remainder >= root + bit) {
            remainder -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return static_cast<uint32_t>(root);
}

int32_t wrapping_gap_sum(int32_t dx, int32_t dz) {
    return wrap_add(wrap_mul(dx, dx), wrap_mul(dz, dz));
}

int32_t weighted(int32_t adx, int32_t adz) {
    if (adx > adz) {
        return wrap_add(wrap_mul(adz, k_axis_short), wrap_mul(adx, k_axis_long));
    }
    return wrap_add(wrap_mul(adx, k_axis_short), wrap_mul(adz, k_axis_long));
}

int32_t shift_then_abs(int32_t value) {
    const int32_t shifted = static_cast<int32_t>(
        static_cast<uint32_t>(abs32(value)) << static_cast<uint32_t>(k_ring_shift)
    );
    return abs32(shifted);
}

void clear_cells(GoalCellList& cells) {
    cells.count = 0;
}

void append_cell(GoalCellList& cells, GoalCell cell, const char* name) {
    if (cells.count < 0 || static_cast<std::size_t>(cells.count) >= cells.storage.size()) {
        end_list_full(name);
    }
    cells.storage[static_cast<std::size_t>(cells.count)] = cell;
    cells.count = wrap_add(cells.count, 1);
}

void append_packed(GoalCellList& cells, int32_t x, int32_t z, const char* name) {
    GoalCell cell{};
    cell.x = static_cast<int16_t>(x);
    cell.z = static_cast<int16_t>(z);
    append_cell(cells, cell, name);
}

void bind_and_rewind(void* stream, void* source, const GoalHooks& hooks) {
    require_hook(hooks.stream_bind, "stream_bind")(hooks.context, stream, source);
    require_hook(hooks.stream_seek, "stream_seek")(hooks.context, stream, 0);
}

int32_t read_record(void* stream, void* dest, int32_t size, const GoalHooks& hooks) {
    return require_hook(hooks.stream_read, "stream_read")(hooks.context, stream, dest, size);
}

void write_record(void* stream, const void* src, int32_t size, const GoalHooks& hooks) {
    require_hook(hooks.stream_write, "stream_write")(hooks.context, stream, src, size);
}

bool stream_present(GoalNavigator* navigator, void* stream, void* source) {
    return navigator != nullptr && stream != nullptr && source != nullptr;
}

uint16_t live_slot(const KingdomsUnit* unit) {
    if (unit == nullptr || (unit->flags & k_alive) == 0) {
        return 0;
    }
    return unit->slot_index;
}

void make_empty(AirborneLink& link, const GoalHooks& hooks) {
    require_hook(hooks.link_make, "link_make")(hooks.context, &link, nullptr, 0);
}

void rebind_link(AirborneLink& link, KingdomsUnit* unit, const GoalHooks& hooks) {
    require_hook(hooks.link_rebind, "link_rebind")(hooks.context, &link, unit);
}

void unlink_link(AirborneLink& link, const GoalHooks& hooks) {
    require_hook(hooks.link_unlink, "link_unlink")(hooks.context, &link);
}

uint32_t read_field(void* reader, int32_t width, const GoalHooks& hooks) {
    return require_hook(hooks.read_bits, "read_bits")(hooks.context, reader, width);
}

void write_field(void* writer, int32_t value, int32_t width, const GoalHooks& hooks) {
    require_hook(hooks.write_bits, "write_bits")(hooks.context, writer, value, width);
}

void store_optional_shorts(
    AirborneGoal& goal, uint16_t flags, void* reader, const GoalHooks& hooks
) {
    if ((flags & k_select_along) != 0) {
        goal.along = static_cast<int16_t>(read_field(reader, 16, hooks));
    } else {
        goal.along = 0;
    }
    if ((flags & k_select_across) != 0) {
        goal.across = static_cast<int16_t>(read_field(reader, 16, hooks));
    } else {
        goal.across = 0;
    }
    if ((flags & k_select_spare) != 0) {
        goal.spare = static_cast<int16_t>(read_field(reader, 16, hooks));
    } else {
        goal.spare = 0;
    }
    if ((flags & k_select_position) != 0) {
        goal.x = static_cast<int32_t>(read_field(reader, 32, hooks));
        goal.y = static_cast<int32_t>(read_field(reader, 32, hooks));
        goal.z = static_cast<int32_t>(read_field(reader, 32, hooks));
    }
}

uint32_t record_word(const AirborneGoalRecord& record, std::size_t offset) {
    uint32_t word = 0;
    std::memcpy(&word, reinterpret_cast<const uint8_t*>(&record) + offset, sizeof word);
    return word;
}

} // namespace

CircleGoal& path_init_circle_goal(
    CircleGoal& goal, GoalNavigator* navigator, int32_t world_x, int32_t world_z, int32_t radius
) {
    const KingdomsUnit& unit = *navigator->unit;
    goal.navigator = navigator;
    goal.cell = cell_from_unit(world_x, world_z, unit);
    goal.radius = radius;
    goal.radius_squared = scaled_square(radius);
    return goal;
}

CircleGoal& path_load_circle_goal(
    CircleGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
) {
    goal.navigator = navigator;
    if (!stream_present(navigator, stream, source)) {
        return goal;
    }
    bind_and_rewind(stream, source, hooks);
    CircleGoalRecord record{};
    if (read_record(stream, &record, k_record_circle, hooks) != k_record_circle) {
        return goal;
    }
    goal.cell = record.cell;
    goal.radius = record.radius;
    goal.radius_squared = record.radius_squared;
    return goal;
}

int32_t path_save_circle_goal(
    const CircleGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
) {
    (void)ignored;
    CircleGoalRecord record{};
    record.cell = goal.cell;
    record.radius = goal.radius;
    record.radius_squared = goal.radius_squared;
    bind_and_rewind(stream, source, hooks);
    write_record(stream, &record, k_record_circle, hooks);
    return 1;
}

void path_push_circle_cell(const CircleGoal& goal, GoalCellList& cells) {
    clear_cells(cells);
    for (int32_t index = 0; index < k_circle_cells; ++index) {
        (void)index;
        append_cell(cells, goal.cell, "circle_cells");
    }
}

int32_t path_cell_in_circle(const CircleGoal& goal, int32_t x, int32_t z) {
    const int32_t dx = wrap_sub(x, goal.cell.x);
    const int32_t dz = wrap_sub(z, goal.cell.z);
    return wrapping_gap_sum(dx, dz) <= goal.radius_squared ? 1 : 0;
}

int32_t path_circle_world_point(const CircleGoal& goal, NavPoint& out) {
    const KingdomsUnit& unit = *goal.navigator->unit;
    out.x = cell_to_world(goal.cell.x, unit.footprint_x);
    out.z = cell_to_world(goal.cell.z, unit.footprint_z);
    return 1;
}

int32_t path_unit_in_circle(const CircleGoal& goal, const KingdomsUnit& unit) {
    return path_cell_in_circle(goal, unit.cell[0], unit.cell[1]);
}

int32_t path_circle_distance(const CircleGoal& goal, int32_t x, int32_t z) {
    const int32_t adx = abs32(wrap_sub(x, goal.cell.x));
    const int32_t adz = abs32(wrap_sub(z, goal.cell.z));
    const int32_t weight = weighted(adx, adz);
    if (weight < goal.radius) {
        return 0;
    }
    return wrap_sub(weight, goal.radius);
}

RingGoal& path_init_ring_goal(
    RingGoal& goal,
    GoalNavigator* navigator,
    int32_t world_x,
    int32_t world_z,
    int32_t outer,
    int32_t inner
) {
    const KingdomsUnit& unit = *navigator->unit;
    if (inner >= outer) {
        outer = wrap_add(wrap_add(inner, inner), k_ring_pad);
    }
    goal.navigator = navigator;
    goal.outer = outer;
    goal.inner = inner;
    goal.cell = cell_from_unit(world_x, world_z, unit);
    goal.outer_squared = scaled_square(outer);
    return goal;
}

RingGoal& path_load_ring_goal(
    RingGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
) {
    goal.navigator = navigator;
    if (!stream_present(navigator, stream, source)) {
        return goal;
    }
    bind_and_rewind(stream, source, hooks);
    RingGoalRecord record{};
    if (read_record(stream, &record, k_record_span, hooks) != k_record_span) {
        return goal;
    }
    goal.cell = record.cell;
    goal.inner = record.inner;
    goal.outer = record.outer;
    goal.outer_squared = record.outer_squared;
    return goal;
}

int32_t path_save_ring_goal(
    const RingGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
) {
    (void)ignored;
    RingGoalRecord record{};
    record.cell = goal.cell;
    record.inner = goal.inner;
    record.outer = goal.outer;
    record.outer_squared = goal.outer_squared;
    bind_and_rewind(stream, source, hooks);
    write_record(stream, &record, k_record_span, hooks);
    return 1;
}

void path_push_ring_samples(const RingGoal& goal, GoalCellList& cells) {
    clear_cells(cells);
    const KingdomsUnit& unit = *goal.navigator->unit;
    const int32_t centre_x = cell_to_world(goal.cell.x, unit.footprint_x);
    const int32_t centre_z = cell_to_world(goal.cell.z, unit.footprint_z);
    const int32_t radius = average_shifted(goal.inner, goal.outer);
    const int32_t axis_x[] = {
        centre_x, centre_x, wrap_add(centre_x, radius), wrap_sub(centre_x, radius)
    };
    const int32_t axis_z[] = {
        wrap_add(centre_z, radius), wrap_sub(centre_z, radius), centre_z, centre_z
    };
    for (int32_t index = 0; index < 4; ++index) {
        const GoalCell cell = cell_from_unit(axis_x[index], axis_z[index], unit);
        append_cell(cells, cell, "ring_samples");
    }
    for (uint16_t heading : k_ring_headings) {
        const int32_t step_x = neg32(oa::base::game_math::sine_scaled(heading, radius));
        const int32_t step_z = neg32(oa::base::game_math::cosine_scaled(heading, radius));
        const GoalCell cell =
            cell_from_unit(wrap_add(centre_x, step_x), wrap_add(centre_z, step_z), unit);
        append_cell(cells, cell, "ring_samples");
    }
}

int32_t path_ring_world_point(const RingGoal& goal, NavPoint& out) {
    const KingdomsUnit& unit = *goal.navigator->unit;
    out.x = cell_to_world(goal.cell.x, unit.footprint_x);
    out.z = cell_to_world(goal.cell.z, unit.footprint_z);
    WorldPoint source{};
    source.x = unit.pos_x;
    source.y = unit.pos_y;
    source.z = unit.pos_z;
    WorldPoint cell_point{};
    cell_point.x = out.x;
    cell_point.y = out.y;
    cell_point.z = out.z;
    const auto angle = static_cast<uint16_t>(sim_heading_between_points(source, cell_point));
    const int32_t scale = average_shifted(goal.inner, goal.outer);
    int32_t sine = oa::base::game_math::sine_scaled(angle, scale);
    int32_t cosine = oa::base::game_math::cosine_scaled(angle, scale);
    sine = neg32(sine);
    cosine = neg32(cosine);
    const int32_t height = out.y;
    out.x = wrap_sub(out.x, sine);
    out.z = wrap_sub(out.z, cosine);
    out.y = height;
    return 1;
}

int32_t path_cell_in_ring(const RingGoal& goal, int32_t x, int32_t z) {
    const int32_t dx = wrap_sub(x, goal.cell.x);
    const int32_t dz = wrap_sub(z, goal.cell.z);
    if (wrapping_gap_sum(dx, dz) > goal.outer_squared) {
        return 0;
    }
    const int32_t shifted_x =
        static_cast<int32_t>(static_cast<uint32_t>(dx) << static_cast<uint32_t>(k_ring_shift));
    const int32_t shifted_z =
        static_cast<int32_t>(static_cast<uint32_t>(dz) << static_cast<uint32_t>(k_ring_shift));
    const uint64_t sum = square_i32(shifted_x) + square_i32(shifted_z);
    if (goal.inner <= 0) {
        return 1;
    }
    const uint64_t inner = static_cast<uint64_t>(static_cast<int64_t>(goal.inner));
    return inner * inner <= sum ? 1 : 0;
}

int32_t path_ring_distance(const RingGoal& goal, int32_t x, int32_t z) {
    const int32_t dx = wrap_sub(x, goal.cell.x);
    const int32_t dz = wrap_sub(z, goal.cell.z);
    const int32_t adx = abs32(dx);
    const int32_t adz = abs32(dz);
    const int32_t weight = weighted(adx, adz);
    if (weight > goal.outer) {
        return wrap_sub(weight, goal.outer);
    }
    const uint64_t sum = square_i32(shift_then_abs(dx)) + square_i32(shift_then_abs(dz));
    const int32_t root = static_cast<int32_t>(isqrt_u64(sum));
    if (root < goal.inner) {
        return wrap_sub(goal.inner, root);
    }
    return 0;
}

RectGoal&
path_init_rect_goal(RectGoal& goal, GoalNavigator* navigator, uint32_t origin, uint32_t extent) {
    const KingdomsUnit& unit = *navigator->unit;
    const int32_t origin_x = static_cast<int16_t>(origin);
    const int32_t origin_z = static_cast<int16_t>(origin >> 16);
    const int32_t extent_x = static_cast<int16_t>(extent);
    const int32_t extent_z = static_cast<int16_t>(extent >> 16);
    goal.navigator = navigator;
    goal.left = origin_x - static_cast<int32_t>(unit.footprint_x);
    goal.bottom = origin_z - static_cast<int32_t>(unit.footprint_z);
    goal.right = wrap_add(extent_x, origin_x);
    goal.top = wrap_add(extent_z, origin_z);
    return goal;
}

RectGoal& path_load_rect_goal(
    RectGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
) {
    goal.navigator = navigator;
    bind_and_rewind(stream, source, hooks);
    RectGoalRecord record{};
    if (read_record(stream, &record, k_record_span, hooks) != k_record_span) {
        return goal;
    }
    goal.left = record.left;
    goal.right = record.right;
    goal.bottom = record.bottom;
    goal.top = record.top;
    return goal;
}

int32_t path_save_rect_goal(
    const RectGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
) {
    (void)ignored;
    RectGoalRecord record{};
    record.left = goal.left;
    record.right = goal.right;
    record.bottom = goal.bottom;
    record.top = goal.top;
    bind_and_rewind(stream, source, hooks);
    write_record(stream, &record, k_record_span, hooks);
    return 1;
}

void path_push_rect_edges(const RectGoal& goal, GoalCellList& cells) {
    clear_cells(cells);
    int32_t column = goal.left;
    while (column <= goal.right) {
        append_packed(cells, column, goal.bottom, "rect_edges");
        append_packed(cells, column, goal.top, "rect_edges");
        column = wrap_add(column, 1);
    }
    int32_t row = wrap_add(goal.bottom, 1);
    const int32_t last = wrap_sub(goal.top, 1);
    while (row <= last) {
        append_packed(cells, goal.left, row, "rect_edges");
        append_packed(cells, goal.right, row, "rect_edges");
        row = wrap_add(row, 1);
    }
}

int32_t path_rect_world_point(const RectGoal& goal, NavPoint& out) {
    const KingdomsUnit& unit = *goal.navigator->unit;
    const int32_t unit_x = unit.cell[0];
    const int32_t unit_z = unit.cell[1];
    int16_t snapped_x = unit.cell[0];
    bool clamped = false;
    if (unit_x <= goal.left) {
        clamped = true;
        snapped_x = static_cast<int16_t>(goal.left);
    } else if (unit_x >= goal.right) {
        clamped = true;
        snapped_x = static_cast<int16_t>(goal.right);
    }
    int16_t snapped_z = unit.cell[1];
    if (unit_z <= goal.bottom) {
        snapped_z = static_cast<int16_t>(goal.bottom);
    } else if (unit_z >= goal.top) {
        snapped_z = static_cast<int16_t>(goal.top);
    } else if (!clamped) {
        const int32_t x = snapped_x;
        const int32_t left_gap = wrap_sub(x, goal.left);
        const int32_t right_gap = wrap_sub(goal.right, x);
        const int32_t bottom_gap = wrap_sub(unit_z, goal.bottom);
        const int32_t top_gap = wrap_sub(goal.top, unit_z);
        if (left_gap <= right_gap && left_gap <= bottom_gap && left_gap <= top_gap) {
            snapped_x = static_cast<int16_t>(goal.left);
        } else if (right_gap <= bottom_gap && right_gap <= top_gap) {
            snapped_x = static_cast<int16_t>(goal.right);
        } else if (top_gap > bottom_gap) {
            snapped_z = static_cast<int16_t>(goal.bottom);
        } else {
            snapped_z = static_cast<int16_t>(goal.top);
        }
    }
    out.x = cell_to_world(snapped_x, unit.footprint_x);
    out.z = cell_to_world(snapped_z, unit.footprint_z);
    return 1;
}

int32_t path_cell_on_rect(const RectGoal& goal, int32_t x, int32_t z) {
    const bool on_column = x == goal.left || x == goal.right;
    if (on_column && z >= goal.bottom && z <= goal.top) {
        return 1;
    }
    const bool on_row = z == goal.bottom || z == goal.top;
    if (on_row && x >= goal.left && x <= goal.right) {
        return 1;
    }
    return 0;
}

int32_t path_rect_distance(const RectGoal& goal, int32_t x, int32_t z) {
    int32_t x_gap = 0;
    const bool outside_x = x < goal.left || x > goal.right;
    if (x < goal.left) {
        x_gap = wrap_sub(goal.left, x);
    } else if (x > goal.right) {
        x_gap = wrap_sub(x, goal.right);
    }
    if (outside_x) {
        int32_t z_gap = 0;
        if (z < goal.bottom) {
            z_gap = wrap_sub(goal.bottom, z);
        } else if (z > goal.top) {
            z_gap = wrap_sub(z, goal.top);
        } else {
            return static_cast<int32_t>(static_cast<uint32_t>(x_gap) << 4);
        }
        if (x_gap > z_gap) {
            return wrap_add(wrap_mul(x_gap, k_rect_long), wrap_mul(z_gap, k_rect_short));
        }
        return wrap_add(wrap_mul(z_gap, k_rect_long), wrap_mul(x_gap, k_rect_short));
    }
    if (z < goal.bottom) {
        return static_cast<int32_t>(static_cast<uint32_t>(wrap_sub(goal.bottom, z)) << 4);
    }
    if (z > goal.top) {
        return static_cast<int32_t>(static_cast<uint32_t>(wrap_sub(z, goal.top)) << 4);
    }
    const int32_t left_gap = wrap_sub(x, goal.left);
    const int32_t right_gap = wrap_sub(goal.right, x);
    int32_t across = left_gap < right_gap ? left_gap : right_gap;
    const int32_t bottom_gap = wrap_sub(z, goal.bottom);
    const int32_t top_gap = wrap_sub(goal.top, z);
    const int32_t along = bottom_gap < top_gap ? bottom_gap : top_gap;
    if (across < along) {
        return static_cast<int32_t>(static_cast<uint32_t>(across) << 4);
    }
    return static_cast<int32_t>(static_cast<uint32_t>(along) << 4);
}

void path_write_vtol_goal(const AirborneGoal& goal, void* writer, const GoalHooks& hooks) {
    const uint16_t flags = goal.flags;
    write_field(writer, flags, 8, hooks);
    if ((flags & k_select_range) != 0) {
        write_field(writer, goal.range, 16, hooks);
        write_field(writer, live_slot(goal.link.unit), 16, hooks);
    }
    if ((flags & k_select_along) != 0) {
        write_field(writer, goal.along, 16, hooks);
    }
    if ((flags & k_select_across) != 0) {
        write_field(writer, goal.across, 16, hooks);
    }
    if ((flags & k_select_spare) != 0) {
        write_field(writer, goal.spare, 16, hooks);
    }
    if ((flags & k_select_position) != 0) {
        write_field(writer, goal.x, 32, hooks);
        write_field(writer, goal.y, 32, hooks);
        write_field(writer, goal.z, 32, hooks);
    }
}

AirborneGoal& path_load_vtol_goal(
    AirborneGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
) {
    goal.navigator = navigator;
    make_empty(goal.link, hooks);
    AirborneLink temporary{};
    make_empty(temporary, hooks);
    bind_and_rewind(stream, source, hooks);
    AirborneGoalRecord record{};
    if (read_record(stream, &record, k_record_air, hooks) == k_record_air) {
        const KingdomsUnit* held = require_hook(hooks.unit_from_word, "unit_from_word")(
            hooks.context, record_word(record, 8), stream
        );
        const KingdomsUnit* bound = require_hook(hooks.unit_from_word, "unit_from_word")(
            hooks.context, record_word(record, 0x1a), stream
        );
        goal.held = const_cast<KingdomsUnit*>(held);
        rebind_link(goal.link, const_cast<KingdomsUnit*>(bound), hooks);
        goal.flags = record.flags;
        goal.across = record.across;
        goal.along = record.along;
        goal.spare = record.spare;
        goal.range = record.range;
        goal.x = record.x;
        goal.y = record.y;
        goal.tail = record.tail;
        goal.z = record.z;
    }
    unlink_link(temporary, hooks);
    return goal;
}

int32_t path_save_vtol_goal(
    const AirborneGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
) {
    (void)ignored;
    AirborneLink temporary{};
    make_empty(temporary, hooks);
    AirborneGoalRecord record{};
    record.held_slot = live_slot(goal.held);
    record.bound_slot = live_slot(goal.link.unit);
    record.flags = goal.flags;
    record.along = goal.along;
    record.across = goal.across;
    record.spare = goal.spare;
    record.range = goal.range;
    record.x = goal.x;
    record.y = goal.y;
    record.z = goal.z;
    record.tail = goal.tail;
    bind_and_rewind(stream, source, hooks);
    write_record(stream, &record, k_record_air, hooks);
    unlink_link(temporary, hooks);
    return 1;
}

AirborneGoal& path_read_vtol_goal(
    AirborneGoal& goal,
    KingdomsUnit* held,
    void* reader,
    std::span<KingdomsUnit> units,
    const GoalHooks& hooks
) {
    goal.navigator = nullptr;
    goal.held = held;
    make_empty(goal.link, hooks);
    const uint16_t flags = static_cast<uint16_t>(read_field(reader, 8, hooks));
    goal.flags = flags;
    if ((flags & k_select_range) != 0) {
        goal.range = static_cast<int16_t>(read_field(reader, 16, hooks));
        const uint32_t index_word = read_field(reader, 16, hooks);
        KingdomsUnit* chosen = nullptr;
        const uint16_t index = static_cast<uint16_t>(index_word);
        if (index != 0 && units.data() != nullptr && index < units.size()) {
            KingdomsUnit& candidate = units[index];
            const bool alive = (candidate.flags & k_alive) != 0;
            const bool excluded = (candidate.flags & airborne_excluded) != 0;
            if (alive && !excluded) {
                chosen = &candidate;
            }
        }
        rebind_link(goal.link, chosen, hooks);
    }
    store_optional_shorts(goal, flags, reader, hooks);
    return goal;
}

AirborneGoal& path_read_vtol_goal_loose(AirborneGoal& goal, void* reader, const GoalHooks& hooks) {
    goal.navigator = nullptr;
    make_empty(goal.link, hooks);
    const uint16_t flags = static_cast<uint16_t>(read_field(reader, 8, hooks));
    goal.flags = flags;
    if ((flags & k_select_range) != 0) {
        goal.range = static_cast<int16_t>(read_field(reader, 16, hooks));
        (void)read_field(reader, 16, hooks);
    }
    store_optional_shorts(goal, flags, reader, hooks);
    return goal;
}

AirborneGoal& path_init_vtol_goal_at_unit(
    AirborneGoal& goal,
    GoalNavigator* navigator,
    KingdomsUnit* unit,
    int32_t heading,
    const GoalHooks& hooks
) {
    goal.navigator = navigator;
    goal.range = static_cast<int16_t>(heading);
    make_empty(goal.link, hooks);
    goal.along = 0;
    goal.across = 0;
    goal.flags = static_cast<uint16_t>(k_flag_unit);
    goal.held = navigator->unit;
    goal.x = goal.held->pos_x;
    goal.y = goal.held->pos_y;
    goal.z = goal.held->pos_z;
    rebind_link(goal.link, unit, hooks);
    return goal;
}

AirborneGoal& path_init_vtol_goal_at_point(
    AirborneGoal& goal, GoalNavigator* navigator, const NavPoint& point, const GoalHooks& hooks
) {
    goal.navigator = navigator;
    make_empty(goal.link, hooks);
    goal.x = point.x;
    goal.y = point.y;
    goal.z = point.z;
    goal.along = 0;
    goal.across = 0;
    goal.range = static_cast<int16_t>(k_range_fill);
    goal.flags = static_cast<uint16_t>(k_flag_point);
    goal.held = navigator->unit;
    return goal;
}

AirborneGoal& path_init_vtol_goal_bound(
    AirborneGoal& goal,
    GoalNavigator* navigator,
    KingdomsUnit* unit,
    const NavPoint& point,
    const GoalHooks& hooks
) {
    goal.navigator = navigator;
    make_empty(goal.link, hooks);
    rebind_link(goal.link, unit, hooks);
    goal.x = point.x;
    goal.y = point.y;
    goal.z = point.z;
    goal.along = 0;
    goal.across = 0;
    goal.range = static_cast<int16_t>(k_range_fill);
    goal.held = navigator->unit;
    goal.flags = static_cast<uint16_t>(k_flag_bound);
    return goal;
}

} // namespace oa::kingdoms::sim::movement
