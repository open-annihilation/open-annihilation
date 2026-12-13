// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One seat's path search. The open heap, the marked grid, the budget, and
// the pass that shares that budget across the seats.

#include "oa/kingdoms/sim/movement/path_search.hpp"

#include "oa/kingdoms/sim/map/paths.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace oa::kingdoms::sim::movement {
namespace {

constexpr int32_t age_cap = 300;
constexpr int32_t age_gate = 7;
constexpr int32_t age_times = 5;
constexpr int32_t retry_age_step = 30;
constexpr int32_t age_bias = 35;
constexpr int32_t budget_high = 0x140000;
constexpr int32_t budget_low = 0x10000;
constexpr int32_t road_gate = 0x14000;
constexpr int32_t turn_high = 1000;
constexpr int32_t turn_low = 200;
constexpr int32_t turn_divisor = 800;
constexpr int32_t expand_at = 100;
constexpr int32_t expand_add = 0x28f;
constexpr int32_t expand_cap = 0x320000;
constexpr int32_t pop_cost = 10;
constexpr int32_t goal_cost = 0x32;
constexpr int32_t visit_cost = 7;
constexpr int32_t prepare_cost = 500;
constexpr int32_t share_weight = 5;
constexpr uint8_t seat_status_a = 1;
constexpr uint8_t seat_status_b = 2;
constexpr uint8_t seat_status_c = 3;
constexpr int32_t picture_reach = 4;
constexpr int32_t store_cap = 0x40;
constexpr int32_t world_double = 2;
constexpr int32_t world_shift = 3;
constexpr int32_t speed_dividend = 0x32;
constexpr int32_t nearest_start = 0x7fffffff;
constexpr int32_t class_below = 4;
constexpr int32_t class_five = 5;
constexpr int32_t class_seven = 7;
constexpr int32_t step_slot_count = 8;
constexpr int32_t probe_stride = 2;
constexpr int32_t float_depth_shift = 1;
constexpr int32_t picture_direction = 0;
constexpr int32_t mark_low_mask = 3;
constexpr int32_t mark_goal_bit = 4;
constexpr int32_t mark_closed = 2;
constexpr int32_t mark_open_low = 1;
constexpr int32_t mark_new = 3;
constexpr int32_t mark_kept = 5;
constexpr int32_t mark_wide = 0x40;
constexpr int32_t mark_skip_class = 0x18;
constexpr int32_t word_shift = 8;
constexpr int32_t bit_shift = 3;
constexpr int32_t bit_mask = 0x1f;
constexpr int32_t note_blocked = 0x1000;
constexpr int32_t note_off_grid = 0x2000;
constexpr int32_t retry_flag = 3;
constexpr int32_t step_bits = 7;
constexpr int32_t span_base = 2;
constexpr int32_t grow_full = -1;
constexpr int32_t free_none = -1;
constexpr int32_t depth_bonus = 3;
constexpr int32_t extra_default = 0x88;
constexpr int32_t extra_flat = 0x10;
constexpr int32_t class_cost_7 = 8;
constexpr int32_t class_cost_other = 0x18;
constexpr int32_t class_cost_4 = 0x30;
constexpr int32_t class_cost_4_float = 0x140;
constexpr int32_t class_cost_5 = 0x50;
constexpr int32_t float_extra = 5;
constexpr int32_t step_0 = 0;
constexpr int32_t step_50 = 0x50;
constexpr int32_t step_78 = 0x78;
constexpr int32_t step_a0 = 0xa0;
constexpr int32_t step_c8 = 0xc8;
constexpr int32_t factor_80 = 0x50;
constexpr int32_t factor_120 = 0x78;
constexpr int32_t factor_160 = 0xa0;
constexpr int32_t factor_200 = 0xc8;
constexpr int32_t factor_3 = 3;
constexpr int32_t factor_add = 0x10;
constexpr uint16_t mark_road = 0x800;
constexpr uint16_t mark_water = 0x1000;
constexpr uint32_t route_keep_0 = 0xfffffffeu;
constexpr uint32_t route_keep_1 = 0xfffffffd;
constexpr uint32_t route_keep_2 = 0xfffffffb;
constexpr uint32_t route_keep_3 = 0xfffffff7;
constexpr uint32_t route_set_0 = 1;
constexpr uint32_t route_set_1 = 2;
constexpr uint32_t route_set_2 = 4;
constexpr uint32_t route_set_3 = 8;
constexpr uint64_t bits_scale_plain = 0x3ff8000000000000ull;
constexpr uint64_t bits_scale_float = 0x4008000000000000ull;
constexpr uint64_t bits_age_scale = 0x40b999999999999aull;
constexpr uint64_t bits_unit_scale = 0x40f0000000000000ull;
constexpr uint64_t bits_road_24 = 0x3f38000000000000ull;
constexpr uint64_t bits_road_1 = 0x3ef0000000000000ull;
constexpr uint64_t bits_road_80 = 0x3f54000000000000ull;
constexpr int32_t picture_mask = 0xe0;
constexpr int32_t picture_mask_other = 0xeb;
constexpr int32_t picture_base_0 = 0x78;
constexpr int32_t picture_base_other = 0x3f;
constexpr int32_t picture_base_2 = 0x6d;
constexpr int32_t picture_base_3 = 0x67;
constexpr int32_t picture_base_4 = 0x73;
constexpr int32_t picture_base_5 = 0x75;
constexpr int32_t picture_base_6 = 0x63;
constexpr int32_t picture_base_7 = 0x66;
constexpr int8_t step_dx[8] = {0, -1, -1, -1, 0, 1, 1, 1};
constexpr int8_t step_dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

/// The route word is `flag_tail`, the word carried after `flags`.
uint32_t route_word(const KingdomsUnit& unit) {
    return unit.flag_tail;
}

void set_route_word(KingdomsUnit& unit, uint32_t word) {
    unit.flag_tail = word;
}

[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

[[nodiscard]] int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t trunc_low32(double value) noexcept {
    if (!(value > static_cast<double>(std::numeric_limits<int64_t>::min())) ||
        !(value < static_cast<double>(std::numeric_limits<int64_t>::max()))) {
        return 0;
    }
    const auto wide = static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint32_t>(wide));
}

[[nodiscard]] double bit_double(uint64_t bits) noexcept {
    return std::bit_cast<double>(bits);
}

[[nodiscard]] int32_t abs_diff(int32_t value) noexcept {
    const int32_t mask = value >> 31;
    return (value ^ mask) - mask;
}

[[nodiscard]] uint32_t pack_cell(int16_t x, int16_t y) noexcept {
    return static_cast<uint32_t>(static_cast<uint16_t>(x)) |
           (static_cast<uint32_t>(static_cast<uint16_t>(y)) << 16);
}

[[nodiscard]] bool floats(const KingdomsUnit& unit, const PathSearchHooks& hooks) {
    if (unit.motion == 0) {
        return false;
    }
    const KingdomsUnitDef* def = need(hooks.definition, "definition")(hooks.context, unit);
    if (def == nullptr) {
        not_implemented("definition");
    }
    if ((def->trait_flags & OA_KINGDOMS_TRAIT_FLOATER) == 0) {
        return false;
    }
    return def->min_water_depth > 0;
}

[[nodiscard]] uint16_t turn_now(const KingdomsUnit& unit, const PathSearchHooks& hooks) {
    const uint16_t marks = need(hooks.motion_marks, "motion_marks")(hooks.context, unit.motion);
    const KingdomsUnitDef* def = need(hooks.definition, "definition")(hooks.context, unit);
    if (def == nullptr) {
        not_implemented("definition");
    }
    const double unit_scale = bit_double(bits_road_1);
    if ((marks & mark_road) != 0) {
        const double scaled = static_cast<double>(def->turn_rate) *
                              static_cast<double>(def->road_multiplier) * unit_scale;
        return static_cast<uint16_t>(static_cast<uint32_t>(trunc_low32(scaled)));
    }
    if ((marks & mark_water) != 0) {
        const double scaled = static_cast<double>(def->turn_rate) *
                              static_cast<double>(def->water_multiplier) * unit_scale;
        return static_cast<uint16_t>(static_cast<uint32_t>(trunc_low32(scaled)));
    }
    return def->turn_rate;
}

[[nodiscard]] int32_t divide_turn(uint16_t turn, int32_t factor) noexcept {
    const int32_t gap = turn_high - static_cast<int32_t>(turn);
    return (gap * factor) / turn_divisor;
}

void store_path(const PathSearchHooks& hooks, const PathSearchPoint* points, int32_t count) {
    need(hooks.store_waypoints, "path_store_waypoints")(hooks.context, points, count);
}

[[nodiscard]] int32_t active_at(const PathSearchWorld& world, uint32_t index) {
    if (world.active_counts == nullptr || static_cast<int32_t>(index) >= world.active_slots ||
        static_cast<int32_t>(index) < 0) {
        end_list_full("active paths");
    }
    return world.active_counts[index];
}

[[nodiscard]] PathCell&
cell_at(PathSearch& search, PathSearchMemory& memory, int32_t x, int32_t y) {
    const uint32_t index =
        static_cast<uint32_t>(search.width) * static_cast<uint32_t>(y) + static_cast<uint32_t>(x);
    if (memory.cells == nullptr || index >= static_cast<uint32_t>(memory.cell_capacity)) {
        end_list_full("path grid");
    }
    return memory.cells[index];
}

void set_block_bit(PathSearchMemory& memory, uint32_t index) {
    const int32_t word = static_cast<int32_t>(index >> word_shift);
    const uint32_t bit = (index >> bit_shift) & static_cast<uint32_t>(bit_mask);
    if (memory.marks == nullptr || word < 0 || word >= memory.mark_capacity) {
        end_list_full("path marks");
    }
    memory.marks[word] |= 1u << bit;
}

[[nodiscard]] SearchNode& node_slot(PathSearchMemory& memory, int32_t slot) {
    if (memory.nodes == nullptr || slot < 0 || slot >= memory.node_capacity) {
        end_list_full("path nodes");
    }
    return memory.nodes[slot];
}

[[nodiscard]] SearchNode*& heap_at(PathSearchMemory& memory, int32_t index) {
    if (memory.heap == nullptr || index < 0 || index >= memory.heap_capacity) {
        end_list_full("path heap");
    }
    return memory.heap[index];
}

void sift_new(PathSearchMemory& memory, int32_t index) {
    auto** view = reinterpret_cast<oa::kingdoms::sim::map::PathHeapNode**>(memory.heap);
    oa::kingdoms::sim::map::path_sift_heap_up(view, index);
}

void bubble_existing(PathSearchMemory& memory, int32_t heap_pos) {
    if (heap_pos == 0) {
        return;
    }
    SearchNode* const moving = heap_at(memory, heap_pos);
    int32_t parent = (heap_pos - 1) >> 1;
    SearchNode* parent_node = heap_at(memory, parent);
    if (moving->key >= parent_node->key) {
        return;
    }
    heap_at(memory, heap_pos) = parent_node;
    parent_node->heap_index = heap_pos;
    int32_t hole = parent;
    while (hole != 0) {
        parent = (hole - 1) >> 1;
        parent_node = heap_at(memory, parent);
        if (moving->key >= parent_node->key) {
            break;
        }
        heap_at(memory, hole) = parent_node;
        parent_node->heap_index = hole;
        hole = parent;
        if (hole == 0) {
            break;
        }
    }
    heap_at(memory, hole) = moving;
    moving->heap_index = hole;
}

void unlink_node(
    PathSearch& search, PathSearchMemory& memory, SearchNode& node, const PathSearchHooks& hooks
) {
    const int32_t slot = static_cast<int32_t>(&node - memory.nodes);
    const int32_t old_pos = node.heap_index;
    node.heap_index = search.free_head;
    search.free_head = slot;
    search.heap_count -= 1;
    if (old_pos < search.heap_count) {
        SearchNode* const moved = heap_at(memory, search.heap_count);
        heap_at(memory, old_pos) = moved;
        moved->heap_index = old_pos;
        need(hooks.sift_down, "sift_down")(hooks.context, search, memory, old_pos);
    }
}

[[nodiscard]] PathParent view_of(const SearchNode& node) noexcept {
    PathParent parent{};
    parent.x = node.x;
    parent.y = node.y;
    parent.g = node.g;
    parent.key = node.key;
    parent.step_cost = node.step_cost;
    parent.depth = node.depth;
    return parent;
}

[[nodiscard]] int32_t step_word(const PathSearch& search, int32_t kind) noexcept {
    int32_t word = search.cost_class_other;
    if (kind == class_five) {
        word = search.cost_class_5;
    } else if (kind == class_below) {
        word = search.cost_class_4;
    } else if (kind == class_seven) {
        word = search.cost_class_7;
    }
    return static_cast<int16_t>(static_cast<uint16_t>(word));
}

void write_node(
    SearchNode& node,
    int32_t heap_pos,
    int16_t x,
    int16_t y,
    int32_t g,
    int32_t key,
    int16_t step,
    int16_t depth
) noexcept {
    node.heap_index = heap_pos;
    node.x = x;
    node.y = y;
    node.g = g;
    node.key = key;
    node.step_cost = step;
    node.depth = depth;
}

[[nodiscard]] int32_t picture_base(int32_t kind) noexcept {
    if (kind == 0) {
        return picture_base_0;
    }
    if (kind == 2) {
        return picture_base_2;
    }
    if (kind == 3) {
        return picture_base_3;
    }
    if (kind == class_below) {
        return picture_base_4;
    }
    if (kind == class_five) {
        return picture_base_5;
    }
    if (kind == 6) {
        return picture_base_6;
    }
    if (kind == class_seven) {
        return picture_base_7;
    }
    return picture_base_other;
}

[[nodiscard]] int32_t picture_and(int32_t kind) noexcept {
    if (kind < 0 || kind > 7 || kind == 1) {
        return picture_mask_other;
    }
    return picture_mask;
}

void give_up_picture(PathSearch& search, PathSearchMemory& memory, const PathSearchHooks& hooks) {
    volatile uint8_t kept = 0;
    for (int32_t x = -picture_reach; x <= picture_reach; ++x) {
        for (int32_t y = -picture_reach; y <= picture_reach; ++y) {
            const int32_t cell_x = static_cast<int32_t>(search.start_x) + x;
            const int32_t cell_y = static_cast<int32_t>(search.start_y) + y;
            const int32_t kind = need(hooks.terrain_class, "terrain_class")(
                hooks.context, search, cell_x, cell_y, picture_direction
            );
            const int32_t blocked = need(hooks.cell_blocked, "cell_blocked")(
                hooks.context, search.navigator, cell_x, cell_y
            );
            const uint8_t bits = blocked == 0 ? 0 : 0xff;
            const auto mask = static_cast<uint8_t>(picture_and(kind));
            const auto base = static_cast<uint8_t>(picture_base(kind));
            kept = static_cast<uint8_t>((bits & mask) + base);
        }
    }
    (void)kept;
    store_path(hooks, nullptr, 0);
    path_release_search(search, memory, hooks);
}

void clear_marked(PathSearch& search, PathSearchMemory& memory) {
    oa::kingdoms::sim::map::MarkedCells marked{};
    marked.cells = reinterpret_cast<oa::kingdoms::sim::map::PathCell*>(memory.cells);
    marked.count = search.cell_count;
    marked.marks = memory.marks;
    oa::kingdoms::sim::map::path_clear_marked_cells(marked);
}

void scale_road(PathSearch& search, const KingdomsUnit& unit, const PathSearchHooks& hooks) {
    const KingdomsUnitDef* def = need(hooks.definition, "definition")(hooks.context, unit);
    if (def == nullptr) {
        not_implemented("definition");
    }
    const int32_t road = def->road_multiplier;
    if (road < road_gate) {
        return;
    }
    search.cost_class_other = trunc_low32(static_cast<double>(road) * bit_double(bits_road_24));
    const KingdomsUnitDef* again = need(hooks.definition, "definition")(hooks.context, unit);
    const double scaled_class = static_cast<double>(again->road_multiplier) *
                                static_cast<double>(search.cost_class_4) * bit_double(bits_road_1);
    search.cost_class_4 = trunc_low32(scaled_class);
    const KingdomsUnitDef* third = need(hooks.definition, "definition")(hooks.context, unit);
    search.cost_class_5 =
        trunc_low32(static_cast<double>(third->road_multiplier) * bit_double(bits_road_80));
}

void write_turn_costs(PathSearch& search, const KingdomsUnit& unit, const PathSearchHooks& hooks) {
    search.step_cost[0] = step_0;
    search.step_cost[1] = step_50;
    search.step_cost[2] = step_78;
    search.step_cost[3] = step_a0;
    search.step_cost[4] = step_c8;
    search.step_cost[5] = step_a0;
    search.step_cost[6] = step_78;
    search.step_cost[7] = step_50;
    search.extra_cost = extra_default;
    search.depth_limit = static_cast<int32_t>(unit.footprint_x) + depth_bonus;
    const uint16_t first = turn_now(unit, hooks);
    if (first >= turn_high) {
        for (int32_t slot = 1; slot < step_slot_count; ++slot) {
            search.step_cost[slot] = step_0;
        }
        search.extra_cost = extra_flat;
        search.depth_limit = static_cast<int32_t>(unit.footprint_x);
        return;
    }
    const uint16_t second = turn_now(unit, hooks);
    if (second <= turn_low) {
        return;
    }
    const int32_t factors[7] = {
        factor_80, factor_120, factor_160, factor_200, factor_160, factor_120, factor_80
    };
    for (int32_t slot = 1; slot < step_slot_count; ++slot) {
        search.step_cost[slot] = divide_turn(turn_now(unit, hooks), factors[slot - 1]);
    }
    search.extra_cost = divide_turn(turn_now(unit, hooks), factor_120) + factor_add;
    search.depth_limit =
        divide_turn(turn_now(unit, hooks), factor_3) + static_cast<int32_t>(unit.footprint_x);
}

[[nodiscard]] uint16_t world_axis(uint16_t cell, uint16_t along) noexcept {
    const auto doubled =
        static_cast<uint16_t>(static_cast<uint32_t>(cell) * static_cast<uint32_t>(world_double));
    const auto summed = static_cast<uint16_t>(static_cast<uint32_t>(doubled) + along);
    return static_cast<uint16_t>(static_cast<uint32_t>(summed) << world_shift);
}

void reverse_store(
    PathSearch& search, const PathSearchPoint* ring, int32_t raw, const PathSearchHooks& hooks
) {
    const int32_t passed = raw >= store_cap ? store_cap : raw;
    PathSearchPoint worlds[store_cap]{};
    if (passed > 0) {
        const FootprintShift shift =
            need(hooks.footprint_shift, "footprint_shift")(hooks.context, search.footprint);
        int32_t index = raw;
        for (int32_t wrote = 0; wrote < passed; ++wrote) {
            index -= 1;
            const PathSearchPoint& point = ring[index & (store_cap - 1)];
            worlds[wrote].x = static_cast<int16_t>(
                world_axis(static_cast<uint16_t>(point.x), static_cast<uint16_t>(shift.along_x))
            );
            worlds[wrote].y = static_cast<int16_t>(
                world_axis(static_cast<uint16_t>(point.y), static_cast<uint16_t>(shift.along_y))
            );
        }
    }
    store_path(hooks, worlds, passed);
}

} // namespace

void path_mark_cell(PathSearch& search, PathSearchMemory& memory, uint32_t x, uint32_t y) {
    if (x >= static_cast<uint32_t>(search.width) || y >= static_cast<uint32_t>(search.height)) {
        return;
    }
    const uint32_t index = static_cast<uint32_t>(search.width) * y + x;
    if (memory.cells == nullptr || index >= static_cast<uint32_t>(memory.cell_capacity)) {
        end_list_full("path grid");
    }
    memory.cells[index].mark = static_cast<uint8_t>(memory.cells[index].mark | mark_goal_bit);
    set_block_bit(memory, index);
}

void path_expand_neighbor(
    PathSearch& search,
    PathSearchMemory& memory,
    const PathParent& parent,
    PathCell& cell,
    int32_t step,
    const PathSearchHooks& hooks
) {
    const int32_t octant = (static_cast<int32_t>(cell.direction) + step) & step_bits;
    const int32_t next_x = static_cast<int32_t>(parent.x) + step_dx[octant];
    const int32_t next_y = static_cast<int32_t>(parent.y) + step_dy[octant];
    if (static_cast<uint32_t>(next_x) >= static_cast<uint32_t>(search.width) ||
        static_cast<uint32_t>(next_y) >= static_cast<uint32_t>(search.height)) {
        cell.node_index = static_cast<int16_t>(octant);
        return;
    }
    PathCell& grid = cell_at(search, memory, next_x, next_y);
    const uint32_t low = grid.mark & static_cast<uint32_t>(mark_low_mask);
    if (low == static_cast<uint32_t>(mark_closed) || low == static_cast<uint32_t>(mark_new)) {
        grid.node_index = static_cast<int16_t>(octant);
        return;
    }
    if (low == 0u) {
        const uint32_t index = static_cast<uint32_t>(search.width) * static_cast<uint32_t>(next_y) +
                               static_cast<uint32_t>(next_x);
        set_block_bit(memory, index);
        const int32_t kind = need(hooks.terrain_class, "terrain_class")(
            hooks.context, search, next_x, next_y, octant
        );
        if (kind == class_five) {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_wide);
        }
        if (static_cast<uint32_t>(kind) < static_cast<uint32_t>(class_below) &&
            (grid.mark & mark_skip_class) == 0) {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_new);
            return;
        }
        const int32_t cost =
            need(hooks.cell_cost, "cell_cost")(hooks.context, search.navigator, next_x, next_y);
        if (cost > search.cost_limit) {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_open_low);
        } else {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_kept);
        }
        grid.direction = static_cast<uint8_t>(octant);
        const int16_t depth =
            step == 0 ? static_cast<int16_t>(parent.depth + 1) : static_cast<int16_t>(1);
        const int16_t step_cost = static_cast<int16_t>(step_word(search, kind));
        int32_t grown = wrap_add(search.direction_cost[octant], search.step_cost[step]);
        grown = wrap_add(grown, static_cast<int32_t>(step_cost));
        grown = wrap_add(grown, parent.g);
        if (step != 0 && static_cast<int32_t>(parent.depth) < search.depth_limit) {
            grown = wrap_add(grown, search.extra_cost);
        }
        const int64_t wide = static_cast<int64_t>(search.budget) * static_cast<int64_t>(cost);
        const int32_t shifted = static_cast<int32_t>(wide >> 16);
        const int32_t key = wrap_add(grown, shifted);
        if (search.root_pending != 0) {
            SearchNode& root = *heap_at(memory, 0);
            root.x = static_cast<int16_t>(next_x);
            root.y = static_cast<int16_t>(next_y);
            root.g = grown;
            root.key = key;
            root.step_cost = step_cost;
            root.depth = depth;
            need(hooks.sift_down, "sift_down")(hooks.context, search, memory, 0);
            search.root_pending = 0;
            grid.node_index = static_cast<int16_t>(&root - memory.nodes);
            return;
        }
        if (search.heap_count == search.capacity) {
            need(hooks.grow_nodes, "grow_nodes")(hooks.context, search, memory, grow_full);
        }
        const int32_t heap_pos = search.heap_count;
        search.heap_count = heap_pos + 1;
        int32_t slot = search.free_head;
        if (slot == free_none) {
            slot = search.high_water;
            search.high_water = slot + 1;
        } else {
            search.free_head = node_slot(memory, slot).heap_index;
        }
        SearchNode& node = node_slot(memory, slot);
        write_node(
            node,
            heap_pos,
            static_cast<int16_t>(next_x),
            static_cast<int16_t>(next_y),
            grown,
            key,
            step_cost,
            depth
        );
        heap_at(memory, heap_pos) = &node;
        sift_new(memory, heap_pos);
        grid.node_index = static_cast<int16_t>(slot);
        return;
    }
    const auto slot = static_cast<uint16_t>(grid.node_index);
    SearchNode& node = node_slot(memory, static_cast<int32_t>(slot));
    int32_t grown = wrap_add(search.direction_cost[octant], search.step_cost[step]);
    grown = wrap_add(grown, static_cast<int32_t>(node.step_cost));
    grown = wrap_add(grown, parent.g);
    if (step != 0 && static_cast<int32_t>(parent.depth) < search.depth_limit) {
        grown = wrap_add(grown, search.extra_cost);
    }
    if (grown >= node.g) {
        grid.node_index = static_cast<int16_t>(octant);
        return;
    }
    grid.direction = static_cast<uint8_t>(octant);
    const int32_t old_g = node.g;
    node.g = grown;
    node.key = wrap_add(node.key, wrap_add(grown, -old_g));
    node.depth = step == 0 ? static_cast<int16_t>(parent.depth + 1) : static_cast<int16_t>(1);
    if (search.root_pending != 0) {
        SearchNode* const old_root = heap_at(memory, 0);
        if (node.heap_index != 0) {
            bubble_existing(memory, node.heap_index);
        }
        if (old_root->heap_index != 0) {
            search.root_pending = 0;
            unlink_node(search, memory, *old_root, hooks);
        }
        return;
    }
    if (node.heap_index != 0) {
        bubble_existing(memory, node.heap_index);
    }
}

int32_t
path_pop_and_expand(PathSearch& search, PathSearchMemory& memory, const PathSearchHooks& hooks) {
    search.expand_count += 1;
    search.expand_total += 1;
    if (search.expand_count > expand_at) {
        search.budget = wrap_add(search.budget, expand_add);
        if (search.budget > expand_cap) {
            search.budget = expand_cap;
        }
    }
    if (search.root_pending != 0) {
        search.root_pending = 0;
        unlink_node(search, memory, *heap_at(memory, 0), hooks);
    }
    SearchNode* const root = heap_at(memory, 0);
    const PathParent parent = view_of(*root);
    if (search.root_pending == 0) {
        search.root_pending = 1;
    } else {
        unlink_node(search, memory, *heap_at(memory, 0), hooks);
    }
    PathCell& grid = cell_at(search, memory, parent.x, parent.y);
    if ((grid.mark & mark_goal_bit) != 0) {
        search.found_cell = pack_cell(parent.x, parent.y);
        return 1;
    }
    grid.mark =
        static_cast<uint8_t>((grid.mark & static_cast<uint8_t>(~mark_open_low)) | mark_closed);
    const int32_t span = search.neighbor_span;
    int32_t step = -span;
    if (step > span) {
        return 0;
    }
    while (step <= search.neighbor_span) {
        const PathParent copy = parent;
        path_expand_neighbor(search, memory, copy, grid, step & step_bits, hooks);
        step += 1;
    }
    return 0;
}

void path_trace_waypoints(
    PathSearch& search, PathSearchMemory& memory, uint32_t mode, const PathSearchHooks& hooks
) {
    PathSearchPoint ring[store_cap]{};
    int32_t raw = 0;
    if (mode != 0) {
        ring[0].x = static_cast<int16_t>(search.found_cell);
        ring[0].y = static_cast<int16_t>(search.found_cell >> 16);
        ring[1].x = search.start_x;
        ring[1].y = search.start_y;
        raw = 2;
        if (memory.unit == nullptr) {
            end_list_full("path unit");
        }
        if (search.straight_flag != 0) {
            set_route_word(*memory.unit, route_word(*memory.unit) | route_set_0);
        } else if (search.around_flag != 0) {
            set_route_word(*memory.unit, route_word(*memory.unit) | route_set_1);
        }
        reverse_store(search, ring, raw, hooks);
        return;
    }
    if (memory.unit == nullptr) {
        end_list_full("path unit");
    }
    if (search.cost_limit > 0) {
        set_route_word(*memory.unit, route_word(*memory.unit) | route_set_2);
    }
    int16_t walk_x = static_cast<int16_t>(search.found_cell);
    int16_t walk_y = static_cast<int16_t>(search.found_cell >> 16);
    ring[0].x = walk_x;
    ring[0].y = walk_y;
    raw = 1;
    PathCell& goal_cell = cell_at(search, memory, walk_x, walk_y);
    int32_t direction = static_cast<int8_t>(goal_cell.direction);
    const int32_t goal_x = static_cast<int32_t>(walk_x);
    const int32_t goal_y = static_cast<int32_t>(walk_y);
    const int32_t manhattan = abs_diff(goal_x - static_cast<int32_t>(search.start_x)) +
                              abs_diff(goal_y - static_cast<int32_t>(search.start_y));
    int32_t walked = 0;
    while (walk_x != search.start_x || walk_y != search.start_y) {
        walked += 1;
        PathCell& here = cell_at(search, memory, walk_x, walk_y);
        if ((here.mark & mark_wide) != 0 && search.cost_limit == 0) {
            const KingdomsUnitDef* def =
                need(hooks.definition, "definition")(hooks.context, *memory.unit);
            if (def != nullptr && def->speed_byte != 0) {
                uint32_t route = route_word(*memory.unit);
                if ((route & route_set_0) == 0) {
                    const int32_t threshold =
                        speed_dividend / static_cast<int32_t>(def->speed_byte);
                    const int32_t away_x = abs_diff(static_cast<int32_t>(walk_x) - search.start_x);
                    const int32_t away_y = abs_diff(static_cast<int32_t>(walk_y) - search.start_y);
                    if (away_x < threshold && away_y < threshold) {
                        route |= route_set_0;
                    } else if ((route & route_set_1) == 0) {
                        route |= route_set_1;
                    }
                } else if ((route & route_set_1) == 0) {
                    route |= route_set_1;
                }
                set_route_word(*memory.unit, route);
            }
        }
        const int32_t next_dir = static_cast<int8_t>(here.direction);
        if (next_dir != direction) {
            ring[raw & (store_cap - 1)].x = walk_x;
            ring[raw & (store_cap - 1)].y = walk_y;
            raw += 1;
            direction = next_dir;
        }
        if (direction < 0 || direction > step_bits) {
            end_list_full("direction");
        }
        walk_x = static_cast<int16_t>(walk_x - step_dx[direction]);
        walk_y = static_cast<int16_t>(walk_y - step_dy[direction]);
    }
    ring[raw & (store_cap - 1)].x = search.start_x;
    ring[raw & (store_cap - 1)].y = search.start_y;
    raw += 1;
    if (walked > manhattan) {
        set_route_word(*memory.unit, route_word(*memory.unit) | route_set_3);
        set_route_word(*memory.unit, route_word(*memory.unit) & route_keep_0);
        set_route_word(*memory.unit, route_word(*memory.unit) & route_keep_1);
    }
    reverse_store(search, ring, raw, hooks);
}

void path_prepare_search(
    PathSearch& search,
    PathSearchMemory& memory,
    uint32_t navigator,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks
) {
    int32_t budget = 0;
    path_budget_from_tick_age(search, memory, &budget, world, hooks);
    search.budget = budget;
    if (search.budget > budget_high || search.budget < budget_low) {
        search.budget = budget_high;
    }
    search.straight_flag = 0;
    search.around_flag = 0;
    if (memory.unit == nullptr) {
        end_list_full("path unit");
    }
    set_route_word(*memory.unit, route_word(*memory.unit) & route_keep_0);
    set_route_word(*memory.unit, route_word(*memory.unit) & route_keep_1);
    set_route_word(*memory.unit, route_word(*memory.unit) & route_keep_2);
    set_route_word(*memory.unit, route_word(*memory.unit) & route_keep_3);
    KingdomsUnit& unit = *memory.unit;
    search.cost_class_7 = class_cost_7;
    search.cost_class_other = class_cost_other;
    search.cost_class_4 = class_cost_4;
    if (floats(unit, hooks)) {
        search.cost_class_4 = class_cost_4_float;
    }
    search.cost_class_5 = class_cost_5;
    scale_road(search, unit, hooks);
    write_turn_costs(search, unit, hooks);
    if (floats(unit, hooks)) {
        search.depth_limit =
            static_cast<int32_t>(static_cast<uint32_t>(search.depth_limit) << float_depth_shift);
        search.extra_cost = static_cast<int32_t>(
            static_cast<uint32_t>(search.extra_cost) * static_cast<uint32_t>(float_extra)
        );
    }
    search.navigator = navigator;
    search.footprint = need(hooks.motion_follower, "motion_follower")(hooks.context, unit.motion);
    search.start_x = unit.cell[0];
    search.start_y = unit.cell[1];
    const int32_t primed = search.retry == retry_flag ? 1 : 0;
    need(hooks.prime_footprint, "prime_footprint")(hooks.context, search.footprint, &unit, primed);
    clear_marked(search, memory);
    PathProbeList probes{};
    probes.tag = static_cast<uint8_t>(navigator >> 24);
    need(hooks.probe_points, "probe_points")(hooks.context, search.navigator, &probes);
    int32_t best = nearest_start;
    for (int16_t* cursor = probes.begin; cursor != probes.end; cursor += probe_stride) {
        const int32_t px = static_cast<int32_t>(cursor[0]);
        const int32_t py = static_cast<int32_t>(cursor[1]);
        path_mark_cell(search, memory, static_cast<uint32_t>(px), static_cast<uint32_t>(py));
        const auto dx = static_cast<uint32_t>(static_cast<int32_t>(search.start_x) - px);
        const auto dy = static_cast<uint32_t>(static_cast<int32_t>(search.start_y) - py);
        const int32_t distance = static_cast<int32_t>(dx * dx + dy * dy);
        if (distance < best) {
            best = distance;
            search.nearest_x = px;
            search.nearest_y = py;
        }
    }
    const int32_t blocked = need(hooks.cell_blocked, "cell_blocked")(
        hooks.context, search.navigator, search.start_x, search.start_y
    );
    if (blocked != 0) {
        need(hooks.note_search, "note_search")(hooks.context, search.navigator, note_blocked);
        store_path(hooks, nullptr, 0);
        path_release_search(search, memory, hooks);
        std::free(probes.begin);
        return;
    }
    const int32_t cost = need(hooks.cell_cost, "cell_cost")(
        hooks.context, search.navigator, search.start_x, search.start_y
    );
    search.stored_cell_cost = cost;
    const auto sx = static_cast<uint32_t>(static_cast<int32_t>(search.start_x));
    const auto sy = static_cast<uint32_t>(static_cast<int32_t>(search.start_y));
    if (sx >= static_cast<uint32_t>(search.width) || sy >= static_cast<uint32_t>(search.height)) {
        need(hooks.note_search, "note_search")(hooks.context, search.navigator, note_off_grid);
        store_path(hooks, nullptr, 0);
        path_release_search(search, memory, hooks);
        std::free(probes.begin);
        return;
    }
    search.cleared = 0;
    std::free(probes.begin);
}

void path_release_search(
    PathSearch& search, PathSearchMemory& memory, const PathSearchHooks& hooks
) {
    need(hooks.restamp, "restamp")(hooks.context, search.footprint, memory.unit);
    memory.unit = nullptr;
    search.unit_slot = 0;
    search.footprint = 0;
}

void path_release_search_if_match(
    PathSearch& search, PathSearchMemory& memory, PathSearchGoal* goal, const PathSearchHooks& hooks
) {
    if (goal != memory.goal) {
        return;
    }
    if (memory.unit != nullptr) {
        search.release_count += 1;
        if (search.footprint != 0) {
            need(hooks.restamp, "restamp")(hooks.context, search.footprint, memory.unit);
        }
    }
    memory.unit = nullptr;
    search.unit_slot = 0;
    memory.goal = nullptr;
    search.goal_slot = 0;
    search.navigator = 0;
    search.footprint = 0;
}

int32_t* path_budget_from_tick_age(
    PathSearch& search,
    PathSearchMemory& memory,
    int32_t* out,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks
) {
    if (memory.unit == nullptr || world.game == nullptr || out == nullptr) {
        end_list_full("path unit");
    }
    const KingdomsPlayer* seat = need(hooks.seat_of, "seat_of")(hooks.context, *memory.unit);
    if (seat == nullptr) {
        not_implemented("seat_of");
    }
    const int32_t count = active_at(world, seat->index);
    if (search.seat_cursor >= path_search_seats) {
        end_list_full("seat stamps");
    }
    const int32_t seat_index = search.seat_cursor;
    if (search.seat_stamp[seat_index] == 0) {
        search.seat_stamp[seat_index] = static_cast<int32_t>(world.game->sim_tick);
    }
    uint32_t age = world.game->sim_tick - static_cast<uint32_t>(search.seat_stamp[seat_index]);
    if (age > static_cast<uint32_t>(age_cap)) {
        age = static_cast<uint32_t>(age_cap);
    }
    if (search.retry > 0) {
        const auto extra =
            static_cast<uint32_t>(search.retry) * static_cast<uint32_t>(retry_age_step);
        age += extra;
    }
    double scale = bit_double(bits_scale_plain);
    if (floats(*memory.unit, hooks)) {
        scale = bit_double(bits_scale_float);
    }
    const int32_t signed_age = static_cast<int32_t>(age);
    const double unit_scale = bit_double(bits_unit_scale);
    double raw = 0;
    if (signed_age >= age_gate) {
        uint32_t term = static_cast<uint32_t>(signed_age) * static_cast<uint32_t>(age_times) -
                        static_cast<uint32_t>(age_bias);
        if (count > world.path_count_limit) {
            term =
                term - static_cast<uint32_t>(world.path_count_limit) + static_cast<uint32_t>(count);
        }
        raw = static_cast<double>(static_cast<int32_t>(term)) * bit_double(bits_age_scale) +
              scale * unit_scale;
    } else if (count < world.path_count_limit) {
        raw = scale * unit_scale;
    } else {
        const int32_t gap = count - world.path_count_limit;
        raw = static_cast<double>(gap) * bit_double(bits_age_scale) + scale * unit_scale;
    }
    *out = trunc_low32(raw);
    return out;
}

void path_free_search_grid(PathSearchMemory& memory) {
    std::free(memory.mask_block);
    std::free(memory.grid_block);
    std::free(memory.node_block);
    std::free(memory.heap_block);
}

namespace {

struct SeatWeight {
    int32_t unweighted{};
    int32_t weighted{};
};

[[nodiscard]] bool seat_eligible(const KingdomsPlayer& seat, int32_t active) noexcept {
    if (seat.occupied == 0) {
        return false;
    }
    if (seat.status != seat_status_a && seat.status != seat_status_b &&
        seat.status != seat_status_c) {
        return false;
    }
    if (seat.index == static_cast<uint8_t>(path_search_seats)) {
        return false;
    }
    return active > 0;
}

[[nodiscard]] SeatWeight weigh_seats(const PathSearchWorld& world) {
    SeatWeight weight{};
    for (int32_t seat = 0; seat < path_search_seats; ++seat) {
        const int32_t active = active_at(world, static_cast<uint32_t>(seat));
        const KingdomsPlayer& player = world.game->players[seat];
        if (!seat_eligible(player, active)) {
            continue;
        }
        if (player.units_live == 0) {
            weight.unweighted += 1;
        } else {
            weight.weighted += 1;
        }
    }
    return weight;
}

void rotate_seat(PathSearch& search) {
    auto advance = [&]() {
        uint8_t next = static_cast<uint8_t>(search.seat_cursor + 1);
        if (next >= path_search_seats) {
            next = 0;
        }
        search.seat_cursor = next;
    };
    advance();
    while (search.seat_share[search.seat_cursor] <= 0) {
        advance();
    }
}

void run_phase(
    PathSearch& search,
    PathSearchMemory& memory,
    int32_t& step,
    bool& worked,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks
) {
    if (search.phase == 0) {
        step = prepare_cost;
        search.phase = 1;
        worked = true;
        if (memory.goal == nullptr) {
            not_implemented("navigator_of_goal");
        }
        const uint32_t navigator =
            need(hooks.navigator_of_goal, "navigator_of_goal")(hooks.context, *memory.goal);
        path_prepare_search(search, memory, navigator, world, hooks);
        return;
    }
    if (search.phase == 1) {
        worked = true;
        search.phase = 2;
        need(hooks.seed_search, "seed_search")(hooks.context, search, memory);
        return;
    }
    if (search.phase == 2 && (search.heap_count - search.root_pending) != 0 &&
        search.expand_count < search.expand_limit) {
        worked = true;
        if (search.budget_left <= 0) {
            return;
        }
        while ((search.heap_count - search.root_pending) != 0) {
            step = wrap_add(step, pop_cost);
            if (path_pop_and_expand(search, memory, hooks) != 0) {
                step = wrap_add(step, goal_cost);
                path_trace_waypoints(search, memory, 0, hooks);
                path_release_search(search, memory, hooks);
                return;
            }
            const int32_t extra = search.retry > 0 ? 1 : 0;
            search.neighbor_span = extra + span_base;
            if (step >= search.budget_left) {
                return;
            }
        }
        return;
    }
    worked = true;
    if (search.retry >= retry_flag) {
        give_up_picture(search, memory, hooks);
        return;
    }
    search.retry += 1;
    search.retry_total += 1;
    search.phase = 0;
}

void visit_seat(
    PathSearch& search,
    PathSearchMemory& memory,
    int32_t& step,
    bool& worked,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks,
    int32_t* visited
) {
    const int32_t seat = search.seat_cursor;
    step = wrap_add(step, visit_cost);
    visited[seat] += 1;
    const KingdomsPlayer& player = world.game->players[seat];
    const UnitWindow window = need(hooks.unit_window, "unit_window")(hooks.context, player);
    KingdomsUnit*& cursor = memory.unit_cursor[static_cast<std::size_t>(seat)];
    if (cursor == window.end) {
        search.seat_stamp[seat] = static_cast<int32_t>(world.game->sim_tick);
        cursor = window.begin;
    } else {
        cursor += 1;
    }
    KingdomsUnit* const unit = cursor;
    if (unit == nullptr) {
        return;
    }
    const bool alive = (unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
    const bool held = (unit->flags & unit_path_hold) != 0;
    if (!alive || held || unit->motion == 0) {
        return;
    }
    const uint32_t follower =
        need(hooks.motion_follower, "motion_follower")(hooks.context, unit->motion);
    if (follower == 0) {
        return;
    }
    PathSearchGoal* const goal = need(hooks.query_goal, "query_goal")(hooks.context, unit->motion);
    memory.goal = goal;
    search.goal_slot = goal == nullptr ? 0 : 1;
    if (goal == nullptr) {
        return;
    }
    worked = true;
    memory.unit = unit;
    search.unit_slot = 1;
    search.retry = 0;
    search.phase = 0;
}

} // namespace

void path_advance_seat_searches(
    PathSearch& search,
    PathSearchMemory& memory,
    int32_t divisor,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks
) {
    if (divisor <= 0 || world.game == nullptr || world.game->player_count == 0) {
        return;
    }
    search.pass_count += 1;
    const SeatWeight weight = weigh_seats(world);
    if (weight.unweighted + weight.weighted == 0) {
        search.empty_count += 1;
        return;
    }
    const int32_t weighted_total = weight.unweighted + weight.weighted * share_weight;
    const int32_t base = (search.share_numerator / divisor) / weighted_total;
    search.budget_left = 0;
    int32_t modulus[path_search_seats]{};
    int32_t visited[path_search_seats]{};
    for (int32_t seat = 0; seat < path_search_seats; ++seat) {
        const int32_t active = active_at(world, static_cast<uint32_t>(seat));
        const KingdomsPlayer& player = world.game->players[seat];
        if (!seat_eligible(player, active)) {
            search.seat_share[seat] = 0;
            modulus[seat] = 0;
            continue;
        }
        const int32_t share = player.units_live == 0 ? base : base * share_weight;
        search.seat_share[seat] = share;
        search.budget_left += share;
        modulus[seat] = world.visit_modulus;
    }
    bool worked = false;
    while (search.budget_left > 0) {
        search.step_spent = 0;
        bool skip_step = false;
        if (memory.unit == nullptr) {
            rotate_seat(search);
            const int32_t seat = search.seat_cursor;
            if (visited[seat] >= modulus[seat]) {
                search.budget_left -= search.seat_share[seat];
                search.seat_share[seat] = 0;
                skip_step = true;
            } else {
                visit_seat(search, memory, search.step_spent, worked, world, hooks, visited);
            }
        } else {
            const bool alive = (memory.unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
            const bool held = (memory.unit->flags & unit_path_hold) != 0;
            if (!alive || held) {
                path_release_search_if_match(search, memory, memory.goal, hooks);
                rotate_seat(search);
                const int32_t seat = search.seat_cursor;
                if (visited[seat] >= modulus[seat]) {
                    search.budget_left -= search.seat_share[seat];
                    search.seat_share[seat] = 0;
                    skip_step = true;
                } else {
                    visit_seat(search, memory, search.step_spent, worked, world, hooks, visited);
                }
            } else {
                run_phase(search, memory, search.step_spent, worked, world, hooks);
            }
        }
        if (skip_step) {
            continue;
        }
        search.budget_left -= search.step_spent;
        search.seat_share[search.seat_cursor] -= search.step_spent;
    }
    if (worked) {
        search.worked_count += 1;
    }
}

} // namespace oa::kingdoms::sim::movement
