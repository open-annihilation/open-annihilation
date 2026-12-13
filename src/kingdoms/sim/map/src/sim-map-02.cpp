// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat search lists, the sight bit under a view, a cell search, the search
// grid, the sea-level byte and the shroud tint.

#include "oa/kingdoms/sim/map/search.hpp"

#include "oa/kingdoms/sim/map/paths.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::map {
namespace {

static_assert(sizeof(KingdomsPlayer) == 0x110);
static_assert(10 * 0x110 == 0xaa0);
static_assert(OA_KINGDOMS_PLAYER_RECORD_COUNT == 11);
static_assert(sizeof(SearchNode) == 0x14);

/// East, west and the diagonals, indexed by the step octant.
constexpr int8_t k_step_x[8] = {0, -1, -1, -1, 0, 1, 1, 1};

/// North is negative. Indexed by the same octant as k_step_x.
constexpr int8_t k_step_y[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

/// Names `name` and ends the program.
[[noreturn]] void end_not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Names `name` and ends the program. Nothing past the store is written.
[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Returns `fn`, or ends the program naming `name` when it is unset.
template <typename Fn>
Fn require_hook(Fn fn, const char* name) {
    if (fn == nullptr) {
        end_not_implemented(name);
    }
    return fn;
}

/// Absolute value by the xor and shift sequence. The most negative value stays.
[[nodiscard]] int32_t absolute(int32_t value) noexcept {
    const int32_t sign = value >> 31;
    return static_cast<int32_t>(
        (static_cast<uint32_t>(value) ^ static_cast<uint32_t>(sign)) - static_cast<uint32_t>(sign)
    );
}

/// Signed divide by 20. Negatives go toward zero.
[[nodiscard]] int32_t divide_by_20(int32_t value) noexcept {
    const int64_t product =
        static_cast<int64_t>(value) * static_cast<int64_t>(static_cast<int32_t>(0x66666667));
    int32_t high = static_cast<int32_t>(product >> 32);
    high >>= 3;
    const uint32_t sign = static_cast<uint32_t>(high) >> 31;
    return static_cast<int32_t>(static_cast<uint32_t>(high) + sign);
}

/// Low 32 bits of the map area.
[[nodiscard]] int32_t map_area(const KingdomsGame& game) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(game.map_tiles_y) * static_cast<uint32_t>(game.map_tiles_x)
    );
}

/// How far a seed may spread, from the area and the area mode.
[[nodiscard]] int32_t area_budget_of(const KingdomsGame& game, int32_t mode) noexcept {
    const int32_t area = map_area(game);
    if (mode > 2) {
        return static_cast<int32_t>(static_cast<uint32_t>(area) << 1);
    }
    if (mode > 0) {
        return area / (10 / mode);
    }
    return divide_by_20(area);
}

/// step_limit times cost_scale, shifted down by 16 with the sign kept.
[[nodiscard]] int32_t scaled_cost(int32_t step_limit, int32_t scale) noexcept {
    const int64_t product = static_cast<int64_t>(step_limit) * static_cast<int64_t>(scale);
    return static_cast<int32_t>(product >> 16);
}

/// Cell index width * y + x, wrapping in 32 bits. Ends when the cell is absent.
[[nodiscard]] uint32_t cell_index(const Search& search, int32_t x, int32_t y, std::size_t cells) {
    const uint32_t index =
        static_cast<uint32_t>(search.width) * static_cast<uint32_t>(y) + static_cast<uint32_t>(x);
    if (index >= cells) {
        end_list_full("search cells");
    }
    return index;
}

/// ORs the cell's touched bit. Ends when the word is absent.
void touch_cell(std::span<uint32_t> touched, uint32_t index) {
    const uint32_t word = index >> 8;
    if (word >= touched.size()) {
        end_list_full("touched cells");
    }
    const uint32_t bit = 1u << ((index >> 3) & 31u);
    touched[word] |= bit;
}

/// Three facing bits. The touched bit's high half is mixed in and does not
/// reach them; its low half is replaced by the heading.
[[nodiscard]] uint8_t facing_bits(uint32_t index, uint16_t heading) noexcept {
    const uint32_t bit = 1u << ((index >> 3) & 31u);
    const uint32_t mixed = (bit & 0xffff0000u) | heading;
    const uint32_t sum = mixed + 0x1000u;
    return static_cast<uint8_t>(static_cast<int32_t>(sum) >> 13) & 7u;
}

/// Adds the octant's step. The octant is one of the eight table entries.
void step_by(int32_t direction, int32_t& x, int32_t& y) {
    const uint32_t index = static_cast<uint32_t>(direction);
    x += k_step_x[index];
    y += k_step_y[index];
}

/// The wall point lies on the segment from the follow point to the goal.
[[nodiscard]] bool
colinear_with_goal(const Search& search, int32_t step_x, int32_t step_y) noexcept {
    int32_t goal_x = search.goal_x - search.follow_x;
    int32_t goal_y = search.goal_y - search.follow_y;
    int32_t move_x = step_x - search.follow_x;
    int32_t move_y = step_y - search.follow_y;
    if (goal_x < 0) {
        goal_x = static_cast<int32_t>(-static_cast<uint32_t>(goal_x));
        move_x = static_cast<int32_t>(-static_cast<uint32_t>(move_x));
    }
    if (goal_y < 0) {
        goal_y = static_cast<int32_t>(-static_cast<uint32_t>(goal_y));
        move_y = static_cast<int32_t>(-static_cast<uint32_t>(move_y));
    }
    if (move_y == 0 && move_x > 0 && move_x <= goal_x) {
        return true;
    }
    if (move_x == goal_x && move_y > 0 && move_y <= goal_y) {
        return true;
    }
    return false;
}

/// Keeps the smaller distance.
void keep_closer(Search& search, int32_t distance) noexcept {
    if (distance < search.best_distance) {
        search.best_distance = distance;
    }
}

/// Asks for the distance. The held call's whole return is read as signed.
[[nodiscard]] int32_t ask_distance(int32_t x, int32_t y, const SearchHooks& hooks) {
    HeldCallHooks held{};
    held.context = hooks.context;
    held.held_call = hooks.held_call;
    const uint32_t raw =
        forward_held_call(hooks.held, static_cast<uint32_t>(x), static_cast<uint32_t>(y), held);
    return static_cast<int32_t>(raw);
}

/// Asks whether a cell can be entered. Unset ends the program.
[[nodiscard]] uint32_t
ask_pass(Search& search, int32_t x, int32_t y, int32_t direction, const SearchHooks& hooks) {
    return require_hook(hooks.cell_passability, "cell passability")(
        hooks.context, search, x, y, direction
    );
}

/// Marks a cell and, for a step of 5, records whether it is near the start.
void note_reached(
    Search& search,
    SearchCell& cell,
    int32_t x,
    int32_t y,
    uint32_t pass,
    uint8_t accept_bit,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def
) {
    cell.marks = static_cast<uint8_t>(cell.marks | accept_bit);
    if (pass != 5) {
        return;
    }
    if (search.near_mark == 0) {
        if (unit == nullptr) {
            end_not_implemented("search unit");
        }
        if (def == nullptr) {
            end_not_implemented("unit definition");
        }
        if (def->speed_byte == 0) {
            end_not_implemented("unit speed");
        }
        const int32_t radius = static_cast<int32_t>(0x32u / static_cast<uint32_t>(def->speed_byte));
        const int32_t dx = absolute(x - static_cast<int32_t>(search.start_x));
        const int32_t dy = absolute(y - static_cast<int32_t>(search.start_y));
        if (dx < radius && dy < radius) {
            search.near_mark = 1;
            cell.marks = static_cast<uint8_t>(cell.marks | 0x40);
            return;
        }
    }
    if (search.far_mark == 0) {
        search.far_mark = 1;
    }
    cell.marks = static_cast<uint8_t>(cell.marks | 0x40);
}

/// Phase 2 and 3 store the old mark with bit 3, or with 0x48 when the step is 5.
void note_wall(SearchCell& cell, uint32_t pass) noexcept {
    const uint8_t old = cell.marks;
    cell.marks = static_cast<uint8_t>(old | 8);
    if (pass == 5) {
        cell.marks = static_cast<uint8_t>(old | 0x48);
    }
}

/// Copies the current cell into the result shorts.
void store_current(Search& search) noexcept {
    search.result_x = static_cast<int16_t>(search.cur_x);
    search.result_y = static_cast<int16_t>(search.cur_y);
}

/// Saves the current cell as the wall-follow start and switches to phase 2.
void begin_follow(Search& search) noexcept {
    search.follow_x = search.cur_x;
    search.follow_y = search.cur_y;
    search.phase = 2;
}

/// Mark byte, then the three counts. The pad bytes stay as they were.
void init_list(ListHead& head, uint8_t mark) noexcept {
    head.mark = mark;
    head.live = 0;
    head.count = 0;
    head.room = 0;
}

/// Copies the resized count back onto the list head. A positive count marks it live.
void take_count(ListHead& head, int32_t count) noexcept {
    head.count = count;
    if (count > 0) {
        head.live = 1;
    }
    if (head.room < head.count) {
        head.room = head.count;
    }
}

/// Grows or shrinks a byte list. A fresh list has a count of 0, so it grows.
/// A shrink copies an empty tail, which leaves the prefix and stores the new count.
void resize_bytes(ListHead& head, std::span<uint8_t> store, uint32_t need, const char* name) {
    const uint32_t size = head.live == 0 ? 0u : static_cast<uint32_t>(head.count);
    if (size < need) {
        if (store.size() < need) {
            end_list_full(name);
        }
        for (uint32_t index = size; index < need; index += 1) {
            store[index] = 0;
        }
        head.live = 1;
        head.count = static_cast<int32_t>(need);
        if (head.room < head.count) {
            head.room = head.count;
        }
    } else if (head.live != 0 && need < size) {
        ByteWords words;
        words.bytes = store.data();
        words.count = static_cast<int32_t>(size);
        words.capacity = static_cast<int32_t>(store.size());
        util_erase_byte_span(words, store.data() + need, store.data() + size);
        head.count = words.count;
    }
}

/// Resizes a byte-word list, filling each new byte with 0.
void resize_byte_words(ListHead& head, std::span<uint8_t> store, uint32_t need) {
    ByteWords words;
    words.bytes = store.data();
    words.count = head.live == 0 ? 0 : head.count;
    words.capacity = static_cast<int32_t>(store.size());
    const uint8_t fill = 0;
    util_resize_byte_vector(words, need, fill);
    take_count(head, words.count);
}

/// Resizes a dword-word list, filling each new word with 0.
void resize_dword_words(ListHead& head, std::span<uint32_t> store, uint32_t need) {
    DwordWords words;
    words.words = store.data();
    words.count = head.live == 0 ? 0 : head.count;
    words.capacity = static_cast<int32_t>(store.size());
    const uint32_t fill = 0;
    util_resize_dword_vector(words, need, fill);
    take_count(head, words.count);
}

/// Grows or shrinks a word list. The shrink only stores the new count.
void resize_words(ListHead& head, std::span<uint16_t> store, uint32_t need, const char* name) {
    const uint32_t size = head.live == 0 ? 0u : static_cast<uint32_t>(head.count);
    if (size < need) {
        if (store.size() < need) {
            end_list_full(name);
        }
        for (uint32_t index = size; index < need; index += 1) {
            store[index] = 0;
        }
        head.live = 1;
        head.count = static_cast<int32_t>(need);
        if (head.room < head.count) {
            head.room = head.count;
        }
    } else if (head.live != 0 && need < size) {
        head.count = static_cast<int32_t>(need);
    }
}

/// Sifts heap[0] down toward the cheaper child. Returns the node that was there.
[[nodiscard]] int32_t sift_down(
    Search& search,
    std::span<SearchNode> nodes,
    std::span<int32_t> heap,
    int32_t packed,
    int32_t cost
) {
    if (heap.empty()) {
        end_list_full("search nodes");
    }
    const int32_t saved = heap[0];
    if (saved < 0 || static_cast<std::size_t>(saved) >= nodes.size()) {
        end_list_full("search nodes");
    }
    SearchNode& seeded = nodes[static_cast<std::size_t>(saved)];
    seeded.packed = packed;
    seeded.zero = 0;
    seeded.cost = cost;
    seeded.tail = static_cast<int32_t>(static_cast<uint32_t>(100) << 16);
    int32_t parent = 0;
    for (;;) {
        const int32_t right = parent * 2 + 2;
        const int32_t left = parent * 2 + 1;
        int32_t next = parent;
        if (right < search.heap_count) {
            const int32_t right_index = heap[static_cast<std::size_t>(right)];
            const int32_t left_index = heap[static_cast<std::size_t>(left)];
            const int32_t right_cost = nodes[static_cast<std::size_t>(right_index)].cost;
            const int32_t left_cost = nodes[static_cast<std::size_t>(left_index)].cost;
            const int32_t child = right_cost < left_cost ? right : left;
            const int32_t child_cost = right_cost < left_cost ? right_cost : left_cost;
            if (child_cost < seeded.cost) {
                next = child;
            }
        } else if (left < search.heap_count) {
            const int32_t left_index = heap[static_cast<std::size_t>(left)];
            if (nodes[static_cast<std::size_t>(left_index)].cost < seeded.cost) {
                next = left;
            }
        }
        if (next == parent) {
            break;
        }
        const int32_t child_index = heap[static_cast<std::size_t>(next)];
        heap[static_cast<std::size_t>(parent)] = child_index;
        nodes[static_cast<std::size_t>(child_index)].link = parent;
        parent = next;
    }
    heap[static_cast<std::size_t>(parent)] = saved;
    seeded.link = parent;
    search.open_flag = 0;
    return saved;
}

/// Writes one seat's unit list. An index past the ten slots ends the program.
void copy_player_seat(Search& search, const KingdomsGame& game, int32_t index) {
    const int32_t slots =
        static_cast<int32_t>(sizeof search.seat_units / sizeof search.seat_units[0]);
    if (index >= slots) {
        end_not_implemented("player seats");
    }
    search.seat_hold[index] = 0;
    search.seat_units[index] = game.players[index].units_begin;
    search.seat_clear[index] = 0;
}

/// Grows the node store when the open list has filled it. The first grow is 16.
void grow_nodes(Search& search, std::span<SearchNode> nodes, std::span<int32_t> heap) {
    if (search.heap_count != search.node_capacity) {
        return;
    }
    int32_t grown = -1;
    if (search.node_capacity > -1) {
        const int32_t half = search.node_capacity >> 1;
        grown = half + search.node_capacity + 0x10;
    }
    if (grown < 1 || static_cast<std::size_t>(grown) > nodes.size() ||
        static_cast<std::size_t>(grown) > heap.size()) {
        end_list_full("search nodes");
    }
    search.node_capacity = grown;
    search.node_base = 1;
    search.heap_base = 1;
}

/// Writes one seeded node and sifts it. The open flag is stored as 0, so the
/// sift-down body does not run.
void plant_node(
    Search& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    std::span<SearchNode> nodes,
    std::span<int32_t> heap,
    const KingdomsUnit* unit,
    const SearchHooks& hooks
) {
    search.heap_count = 0;
    search.bump = 0;
    search.open_flag = 0;
    const int32_t cost = scaled_cost(search.step_limit, search.cost_scale);
    const uint16_t start_x = static_cast<uint16_t>(search.start_x);
    const uint16_t start_y = static_cast<uint16_t>(search.start_y);
    search.free_head = -1;
    search.area_budget = area_budget_of(game, search.area_mode);
    const uint32_t index = cell_index(
        search,
        static_cast<int32_t>(search.start_x),
        static_cast<int32_t>(search.start_y),
        cells.size()
    );
    touch_cell(touched, index);
    SearchCell& cell = cells[index];
    cell.marks = static_cast<uint8_t>(cell.marks | 1);
    if (unit == nullptr) {
        end_not_implemented("search unit");
    }
    cell.facing = facing_bits(index, unit->heading);
    const int32_t packed = static_cast<int32_t>(start_x) | (static_cast<int32_t>(start_y) << 16);
    int32_t node_index = 0;
    if (search.open_flag != 0) {
        node_index = sift_down(search, nodes, heap, packed, cost);
    } else {
        grow_nodes(search, nodes, heap);
        const int32_t slot = search.heap_count;
        search.heap_count = slot + 1;
        if (slot < 0 || static_cast<std::size_t>(slot) >= heap.size()) {
            end_list_full("search nodes");
        }
        node_index = require_hook(hooks.alloc_node_index, "node index")(
            hooks.context, search, nodes.data(), static_cast<int32_t>(nodes.size())
        );
        if (node_index < 0 || static_cast<std::size_t>(node_index) >= nodes.size()) {
            end_list_full("search nodes");
        }
        SearchNode& node = nodes[static_cast<std::size_t>(node_index)];
        node.packed = packed;
        node.zero = 0;
        node.cost = cost;
        node.tail = static_cast<int32_t>(static_cast<uint32_t>(100) << 16);
        node.link = slot;
        heap[static_cast<std::size_t>(slot)] = node_index;
        PathHeapNode* ranked = reinterpret_cast<PathHeapNode*>(&node);
        path_sift_heap_up(&ranked, slot);
    }
    cell.node = static_cast<int16_t>(node_index);
    search.phase_mark = 4;
    search.expand_count = 0;
    search.seed_count += 1;
}

/// Fills the touched words, then clears the last dword and sets the tail bits.
void fill_touched(std::span<uint32_t> touched, int32_t aligned, int32_t byte_count) {
    const uint32_t dword_count = static_cast<uint32_t>(byte_count - 1) >> 2;
    const uint32_t byte_tail = static_cast<uint32_t>(byte_count - 1) & 3u;
    for (uint32_t index = 0; index < dword_count; index += 1) {
        touched[index] = 0xffffffffu;
    }
    auto* tail = reinterpret_cast<uint8_t*>(touched.data() + dword_count);
    for (uint32_t index = 0; index < byte_tail; index += 1) {
        tail[index] = static_cast<uint8_t>(0xff);
    }
    const int32_t words = byte_count / 4;
    touched[static_cast<std::size_t>(words - 1)] = 0;
    uint32_t cursor = static_cast<uint32_t>(aligned - 0x100);
    if (cursor < static_cast<uint32_t>(aligned)) {
        while (cursor < static_cast<uint32_t>(aligned)) {
            const uint32_t word = cursor >> 8;
            if (word >= touched.size()) {
                end_list_full("touched cells");
            }
            const uint32_t bit = 1u << ((cursor >> 3) & 31u);
            touched[word] |= bit;
            cursor += 1;
        }
    }
}

/// Phase 0. Returns true when the search should stop, and sets `stopped`.
bool phase_start(
    Search& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const SearchHooks& hooks,
    int32_t& stopped
) {
    const int32_t distance = ask_distance(
        static_cast<int32_t>(search.start_x), static_cast<int32_t>(search.start_y), hooks
    );
    search.best_distance = distance;
    if (distance == 0) {
        search.result_x = search.start_x;
        search.result_y = search.start_y;
        stopped = -1;
        return true;
    }
    const uint32_t pass = ask_pass(
        search, static_cast<int32_t>(search.start_x), static_cast<int32_t>(search.start_y), 0, hooks
    );
    if (pass < 4) {
        stopped = search.best_distance;
        return true;
    }
    search.cur_x = static_cast<int32_t>(search.start_x);
    search.cur_y = static_cast<int32_t>(search.start_y);
    search.straight = 0;
    search.other = 0;
    search.sevens = 0;
    search.steps = 0;
    search.phase = 1;
    search.step_budget = (game.map_tiles_y + game.map_tiles_x) * 0x14;
    const uint32_t index = cell_index(search, search.cur_x, search.cur_y, cells.size());
    touch_cell(touched, index);
    cells[index].marks = static_cast<uint8_t>(cells[index].marks | 0x20);
    bool blocked = false;
    for (int32_t dx = -3; dx < 4 && !blocked; dx += 1) {
        for (int32_t dy = -3; dy < 4; dy += 1) {
            const uint32_t around =
                ask_pass(search, search.cur_x + dx, search.cur_y + dy, 0, hooks);
            if (around < 4) {
                begin_follow(search);
                blocked = true;
                break;
            }
        }
    }
    return false;
}

/// One phase-1 step. Returns true when the search stops, and sets `stopped`.
bool phase_walk(
    Search& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const SearchHooks& hooks,
    int32_t& stopped
) {
    search.budget += 8;
    if (search.best_distance == 0) {
        store_current(search);
        stopped = -1;
        return true;
    }
    const int32_t direction = static_cast<int32_t>(path_octant_from_delta(
        search.goal_x - search.cur_x, search.goal_y - search.cur_y, 0xffffffffu
    ));
    int32_t next_x = search.cur_x;
    int32_t next_y = search.cur_y;
    step_by(direction, next_x, next_y);
    const uint32_t pass = ask_pass(search, next_x, next_y, direction, hooks);
    search.steps += 1;
    if (pass < 4) {
        begin_follow(search);
        return false;
    }
    if (pass == 4) {
        if (search.straight > 2) {
            begin_follow(search);
            return false;
        }
        search.straight += 1;
    } else if (pass == 7) {
        if (search.sevens < 3) {
            search.sevens += 1;
        } else if (search.other > 2) {
            begin_follow(search);
            return false;
        }
    } else {
        search.other += 1;
    }
    search.cur_x = next_x;
    search.cur_y = next_y;
    const uint32_t index = cell_index(search, next_x, next_y, cells.size());
    touch_cell(touched, index);
    note_reached(search, cells[index], next_x, next_y, pass, 0x10, unit, def);
    if ((cells[index].marks & 4) != 0) {
        store_current(search);
        stopped = -1;
        return true;
    }
    keep_closer(search, ask_distance(search.cur_x, search.cur_y, hooks));
    return false;
}

/// One phase-2 step. `leave` is set when the phase changes. A stop sets `stopped`.
bool phase_follow(
    Search& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const SearchHooks& hooks,
    bool& leave,
    int32_t& stopped
) {
    search.budget += 7;
    if (search.best_distance == 0) {
        stopped = 0;
        return true;
    }
    int32_t direction = 6;
    const int32_t dx = search.goal_x - search.follow_x;
    if (dx < 0) {
        direction = 2;
    } else if (dx < 1) {
        const uint32_t south = static_cast<uint32_t>(search.goal_y - search.follow_y < 1);
        direction = static_cast<int32_t>((south - 1u) & 4u);
    }
    int32_t next_x = search.follow_x;
    int32_t next_y = search.follow_y;
    step_by(direction, next_x, next_y);
    const uint32_t pass = ask_pass(search, next_x, next_y, direction, hooks);
    search.steps += 1;
    if (pass < 4) {
        search.wall_x = search.follow_x;
        search.wall_y = search.follow_y;
        search.saved_x = search.follow_x;
        search.saved_y = search.follow_y;
        const int32_t turned = static_cast<int32_t>((static_cast<uint32_t>(direction) + 2u) & 7u);
        search.wall_dir = turned;
        search.wall_back = turned;
        search.wall_moved = 0;
        search.phase = 3;
        leave = true;
        return false;
    }
    search.follow_x = next_x;
    search.follow_y = next_y;
    const uint32_t index = cell_index(search, next_x, next_y, cells.size());
    touch_cell(touched, index);
    cells[index].facing = static_cast<uint8_t>(direction);
    note_wall(cells[index], pass);
    if ((cells[index].marks & 4) != 0) {
        stopped = 0;
        return true;
    }
    keep_closer(search, ask_distance(search.follow_x, search.follow_y, hooks));
    return false;
}

/// Probes one wall direction. `along` above 0 steps forward; otherwise the
/// probe backs up and the passability direction is four octants around.
uint32_t probe_wall(
    Search& search,
    int32_t direction,
    int32_t origin_x,
    int32_t origin_y,
    int32_t along,
    int32_t& x,
    int32_t& y,
    const SearchHooks& hooks
) {
    x = origin_x;
    y = origin_y;
    int32_t step_x = 0;
    int32_t step_y = 0;
    step_by(direction, step_x, step_y);
    int32_t asked = direction;
    if (along > 0) {
        x += step_x;
        y += step_y;
    } else {
        x -= step_x;
        y -= step_y;
        asked = static_cast<int32_t>((static_cast<uint32_t>(direction) - 4u) & 7u);
    }
    const uint32_t pass = ask_pass(search, x, y, asked, hooks);
    search.steps += 1;
    return pass;
}

/// Marks a wall cell. Returns true when bit 2 is set and the search should stop.
bool accept_wall(
    Search& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    int32_t x,
    int32_t y,
    int32_t facing,
    uint32_t pass
) {
    const uint32_t index = cell_index(search, x, y, cells.size());
    touch_cell(touched, index);
    cells[index].facing = static_cast<uint8_t>(facing);
    note_wall(cells[index], pass);
    return (cells[index].marks & 4) != 0;
}

/// One phase-3 lap. `leave` is set when the search returns to phase 2.
bool phase_slide(
    Search& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const SearchHooks& hooks,
    bool& leave,
    int32_t& stopped
) {
    search.budget += 9;
    const int32_t saved_dir = search.wall_dir;
    search.wall_dir = static_cast<int32_t>((static_cast<uint32_t>(saved_dir) - 2u) & 7u);
    int32_t next_x = 0;
    int32_t next_y = 0;
    uint32_t pass =
        probe_wall(search, search.wall_dir, search.wall_x, search.wall_y, 1, next_x, next_y, hooks);
    while (pass < 4) {
        if (search.wall_dir == static_cast<int32_t>((static_cast<uint32_t>(saved_dir) - 3u) & 7u)) {
            stopped = search.best_distance;
            return true;
        }
        search.wall_dir = static_cast<int32_t>((static_cast<uint32_t>(search.wall_dir) + 1u) & 7u);
        pass = probe_wall(
            search, search.wall_dir, search.wall_x, search.wall_y, 1, next_x, next_y, hooks
        );
    }
    if (next_x == search.saved_x && next_y == search.saved_y &&
        search.wall_dir == search.wall_back && search.wall_moved != 0) {
        stopped = search.best_distance;
        return true;
    }
    search.wall_x = next_x;
    search.wall_y = next_y;
    search.wall_moved = 1;
    if (accept_wall(search, cells, touched, next_x, next_y, search.wall_dir, pass)) {
        stopped = 0;
        return true;
    }
    if (colinear_with_goal(search, search.wall_x, search.wall_y)) {
        search.follow_x = search.wall_x;
        search.follow_y = search.wall_y;
        search.phase = 2;
        leave = true;
        return false;
    }
    keep_closer(search, ask_distance(search.wall_x, search.wall_y, hooks));
    const int32_t saved_back = search.wall_back;
    search.wall_back = static_cast<int32_t>((static_cast<uint32_t>(saved_back) + 2u) & 7u);
    pass = probe_wall(
        search, search.wall_back, search.saved_x, search.saved_y, -1, next_x, next_y, hooks
    );
    while (pass < 4) {
        if (search.wall_back ==
            static_cast<int32_t>((static_cast<uint32_t>(saved_back) + 3u) & 7u)) {
            stopped = search.best_distance;
            return true;
        }
        search.wall_back =
            static_cast<int32_t>((static_cast<uint32_t>(search.wall_back) - 1u) & 7u);
        pass = probe_wall(
            search, search.wall_back, search.saved_x, search.saved_y, -1, next_x, next_y, hooks
        );
    }
    if (search.wall_x == search.saved_x && search.wall_y == search.saved_y &&
        search.wall_dir == search.wall_back) {
        stopped = search.best_distance;
        return true;
    }
    search.saved_x = next_x;
    search.saved_y = next_y;
    if (accept_wall(search, cells, touched, next_x, next_y, search.wall_back, pass)) {
        stopped = 0;
        return true;
    }
    if (colinear_with_goal(search, search.saved_x, search.saved_y)) {
        search.follow_x = search.saved_x;
        search.follow_y = search.saved_y;
        search.phase = 2;
        leave = true;
        return false;
    }
    keep_closer(search, ask_distance(search.saved_x, search.saved_y, hooks));
    return false;
}

/// Clamps one tint channel to a byte.
[[nodiscard]] uint8_t clamp_channel(int32_t value) noexcept {
    if (value < 0x100) {
        if (value < 0) {
            return 0;
        }
        return static_cast<uint8_t>(value);
    }
    return static_cast<uint8_t>(0xff);
}

} // namespace

SeatSearch& map_init_seat_search_state(
    SeatSearch& seat,
    const KingdomsGame& game,
    uint32_t seat_word,
    std::span<uint8_t> narrow,
    std::span<uint16_t> words_first,
    std::span<uint16_t> words_second,
    std::span<uint8_t> marks,
    std::span<uint8_t> byte_words,
    std::span<uint32_t> dword_a,
    std::span<uint32_t> dword_b,
    std::span<uint32_t> dword_c,
    const SearchHooks& hooks
) {
    const uint32_t seat_index = seat_word & 0xffu;
    if (seat_index >= 11u) {
        end_not_implemented("player seat");
    }
    const uint8_t mark = static_cast<uint8_t>(seat_word >> 24);
    seat.player_seat = static_cast<int32_t>(seat_index);
    seat.seat = static_cast<uint8_t>(seat_index);
    init_list(seat.opened, mark);
    init_list(seat.second, mark);
    init_list(seat.third, mark);
    init_list(seat.fourth, mark);
    seat.bare_a[0] = 0;
    seat.bare_a[1] = 0;
    seat.bare_a[2] = 0;
    seat.bare_b[0] = 0;
    seat.bare_b[1] = 0;
    seat.bare_b[2] = 0;
    seat.half_width = static_cast<int16_t>(game.map_tiles_x / 2);
    seat.half_height = static_cast<int16_t>(game.map_tiles_y / 2);
    seat.after_half = 0;
    init_list(seat.narrow, mark);
    seat.after_narrow = 0;
    init_list(seat.words_first, mark);
    init_list(seat.words_second, mark);
    init_list(seat.spare, mark);
    init_list(seat.marks, mark);
    init_list(seat.bytes_hook, mark);
    init_list(seat.dwords_a, mark);
    init_list(seat.dwords_b, mark);
    init_list(seat.dwords_c, mark);
    seat.before_patrol = 0;
    seat.after_patrol = 0;
    require_hook(hooks.seed_patrol, "patrol distances")(hooks.context, seat);
    if (game.unit_def_count < 0) {
        end_list_full("unit definitions");
    }
    const uint32_t need = static_cast<uint32_t>(game.unit_def_count);
    resize_bytes(seat.marks, marks, need, "mark list");
    seat.pending = 0;
    resize_words(seat.words_first, words_first, need, "first word list");
    resize_words(seat.words_second, words_second, need, "second word list");
    resize_bytes(seat.narrow, narrow, need, "narrow list");
    resize_byte_words(seat.bytes_hook, byte_words, need);
    resize_dword_words(seat.dwords_a, dword_a, need);
    resize_dword_words(seat.dwords_b, dword_b, need);
    resize_dword_words(seat.dwords_c, dword_c, need);
    require_hook(hooks.fill_def_rows, "definition rows")(hooks.context, seat);
    return seat;
}

int32_t map_sight_bit_set(
    const SightWindow& window,
    const KingdomsGame& game,
    uint8_t seat,
    uint32_t x,
    uint32_t y,
    std::span<const uint16_t> sight
) {
    if (!(x < window.extent_x && y < window.extent_y)) {
        return 0;
    }
    const int32_t shifted_x = static_cast<int32_t>(x) >> 1;
    const int32_t shifted_y = static_cast<int32_t>(y) >> 1;
    if (shifted_x < 0 || shifted_y < 0) {
        end_not_implemented("sight grid");
    }
    const int32_t cell_x = (static_cast<int32_t>(window.origin_x) >> 2) + shifted_x;
    const int32_t cell_y = (static_cast<int32_t>(window.origin_y) >> 2) + shifted_y;
    const int32_t half_w = game.map_tiles_x >> 1;
    const int32_t half_h = game.map_tiles_y >> 1;
    if (!(cell_x < half_w && cell_y < half_h)) {
        return 0;
    }
    const int32_t index = half_w * cell_y + cell_x;
    if (index < 0 || static_cast<std::size_t>(index) >= sight.size()) {
        end_not_implemented("sight grid");
    }
    const uint32_t bit = 1u << (seat & 31u);
    if ((static_cast<uint32_t>(sight[static_cast<std::size_t>(index)]) & bit) != 0) {
        return 1;
    }
    return 0;
}

int32_t path_step_cell_search(
    Search& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const SearchHooks& hooks
) {
    int32_t stopped = 0;
    if (search.phase == 0) {
        if (phase_start(search, game, cells, touched, hooks, stopped)) {
            return stopped;
        }
    }
    if (search.phase == 1 && search.budget < search.budget_limit) {
        bool done = false;
        do {
            done = phase_walk(search, cells, touched, unit, def, hooks, stopped);
            if (done) {
                return stopped;
            }
            if (search.phase != 1) {
                break;
            }
        } while (search.budget < search.budget_limit);
    }
    if (search.budget < search.budget_limit) {
        do {
            if (search.step_budget < search.steps) {
                return search.best_distance;
            }
            if (search.phase == 2 && search.budget < search.budget_limit) {
                bool leave = false;
                do {
                    if (phase_follow(search, cells, touched, hooks, leave, stopped)) {
                        return stopped;
                    }
                    if (leave) {
                        break;
                    }
                } while (search.budget < search.budget_limit);
            }
            if (search.phase == 3 && search.budget < search.budget_limit) {
                bool leave = false;
                do {
                    if (phase_slide(search, cells, touched, hooks, leave, stopped)) {
                        return stopped;
                    }
                    if (leave) {
                        break;
                    }
                } while (search.budget < search.budget_limit);
            }
        } while (search.budget < search.budget_limit);
    }
    return -2;
}

void path_seed_search_node(
    Search& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    std::span<SearchNode> nodes,
    std::span<int32_t> heap,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const SearchHooks& hooks
) {
    const int32_t step = path_step_cell_search(search, game, cells, touched, unit, def, hooks);
    search.step_result = step;
    if (step == -2) {
        search.finished = 1;
        return;
    }
    if (step == -1) {
        search.budget += 0x1e;
        require_hook(hooks.mark_mover, "mover mark")(hooks.context, search, 0x1000u);
        require_hook(hooks.walk_path, "path walk")(hooks.context, search, 1u);
        require_hook(hooks.clear_path, "path clear")(hooks.context, search);
        return;
    }
    if (step == 0) {
        require_hook(hooks.mark_mover, "mover mark")(hooks.context, search, 0x1000u);
    } else {
        require_hook(hooks.mark_mover, "mover mark")(hooks.context, search, 0x2000u);
        if (!(step < search.step_limit)) {
            require_hook(hooks.close_waypoints, "path waypoints")(hooks.context, search, 0, 0);
            require_hook(hooks.clear_path, "path clear")(hooks.context, search);
            return;
        }
    }
    plant_node(search, game, cells, touched, nodes, heap, unit, hooks);
}

Search& path_alloc_search_grid(
    Search& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched
) {
    search.node_base = 0;
    search.heap_base = 0;
    search.node_capacity = 0;
    search.heap_count = 0;
    search.free_head = -1;
    search.bump = 0;
    search.open_flag = 0;
    search.width = 0;
    search.height = 0;
    search.cell_count = 0;
    search.cells_base = 0;
    search.width = game.map_tiles_x;
    search.height = game.map_tiles_y;
    const uint32_t product =
        static_cast<uint32_t>(game.map_tiles_x) * static_cast<uint32_t>(game.map_tiles_y);
    const uint32_t aligned_u = (product + 7u) & ~7u;
    if (aligned_u > static_cast<uint32_t>(INT32_MAX) ||
        (aligned_u != 0 && aligned_u > cells.size())) {
        end_list_full("search cells");
    }
    const int32_t aligned = static_cast<int32_t>(aligned_u);
    search.cell_count = aligned;
    search.cells_base = aligned == 0 ? 0 : 1;
    int32_t grouped = aligned + 0xff;
    grouped >>= 8;
    const int32_t byte_count = grouped * 4;
    if (byte_count <= 0 || static_cast<std::size_t>(byte_count / 4) > touched.size()) {
        end_list_full("touched cells");
    }
    search.touched_base = 1;
    fill_touched(touched, aligned, byte_count);
    MarkedCells marked;
    marked.cells = reinterpret_cast<PathCell*>(cells.data());
    marked.count = search.cell_count;
    marked.marks = touched.data();
    path_clear_marked_cells(marked);
    search.unit_base = 0;
    search.budget = 0;
    search.seat = 0;
    for (int32_t index = 0; index < 10; index += 1) {
        copy_player_seat(search, game, index);
    }
    search.before_band_a = 0;
    const int32_t wide = 0x10;
    const int32_t diag = 0x17;
    search.pace_w0 = wide;
    search.pace_w1 = wide;
    search.pace_w2 = wide;
    search.pace_w3 = wide;
    search.zero_70 = 0;
    search.pace_d0 = diag;
    search.pace_d1 = diag;
    search.pace_d2 = diag;
    search.pace_d3 = diag;
    search.zero_74 = 0;
    search.zero_78 = 0;
    search.zero_7c = 0;
    search.zero_80 = 0;
    search.zero_84 = 0;
    search.zero_88 = 0;
    search.zero_8c = 0;
    search.expand_count = 0;
    search.expand_total = 0;
    search.seed_count = 0;
    search.pass_count = 0;
    search.worked_count = 0;
    search.empty_count = 0;
    search.release_count = 0;
    search.area_mode = 0;
    search.retry_total = 0;
    search.before_band_b = 0;
    for (int32_t index = 0; index < 8; index += 1) {
        search.band[index * 2] = 0;
        search.band[index * 2 + 1] = 0;
        search.tail_pace[index] = 0;
    }
    const int32_t cap = 12000;
    search.end_a = 0;
    search.limit_a = cap;
    search.limit_b = cap;
    search.end_b = 0;
    return search;
}

void map_command_set_sea_level(KingdomsGame& game, const SearchHooks& hooks) {
    const int32_t token = require_hook(hooks.token_int, "token text")(hooks.context, 1, 0);
    game.sea_level = static_cast<uint8_t>(token);
}

void map_set_tint_rgb(int32_t token_count, visibility::Shroud& shroud, const SearchHooks& hooks) {
    if (token_count < 4) {
        return;
    }
    const int32_t red = require_hook(hooks.token_int, "token text")(hooks.context, 1, 0);
    const int32_t green = require_hook(hooks.token_int, "token text")(hooks.context, 2, 0);
    const int32_t blue = require_hook(hooks.token_int, "token text")(hooks.context, 3, 0);
    visibility::set_shroud_tint(
        shroud, clamp_channel(red), clamp_channel(green), clamp_channel(blue)
    );
}

std::span<const std::string_view> search_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::map
