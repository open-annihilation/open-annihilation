// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat search lists, the sight bit under a view, a cell search, the search
// grid, the sea-level byte and the shroud tint.

#include "oa/kingdoms/sim/map/search.hpp"

#include "oa/kingdoms/sim/map/path_heap.hpp"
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

/// How many nodes a seeded search may expand, from the area and the retry count.
[[nodiscard]] int32_t expand_limit_of(const KingdomsGame& game, int32_t mode) noexcept {
    const int32_t area = map_area(game);
    if (mode > 2) {
        return static_cast<int32_t>(static_cast<uint32_t>(area) << 1);
    }
    if (mode > 0) {
        return area / (10 / mode);
    }
    return divide_by_20(area);
}

/// The start distance times the distance weight, shifted down by 16 with the sign kept.
[[nodiscard]] int32_t scaled_cost(int32_t distance, int32_t scale) noexcept {
    const int64_t product = static_cast<int64_t>(distance) * static_cast<int64_t>(scale);
    return static_cast<int32_t>(product >> 16);
}

/// Cell index width * y + x, wrapping in 32 bits. Ends when the cell is absent.
[[nodiscard]] uint32_t
cell_index(const PathSearch& search, int32_t x, int32_t y, std::size_t cells) {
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

/// Three direction bits. The touched bit's high half is mixed in and does not
/// reach them; its low half is replaced by the heading.
[[nodiscard]] uint8_t direction_bits(uint32_t index, uint16_t heading) noexcept {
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
colinear_with_goal(const PathSearch& search, int32_t step_x, int32_t step_y) noexcept {
    int32_t goal_x = search.goal_x - search.follow_x;
    int32_t goal_y = search.goal_y - search.follow_y;
    int32_t move_x = step_x - search.follow_x;
    int32_t move_y = step_y - search.follow_y;
    if (goal_x < 0) {
        goal_x = static_cast<int32_t>(0U - static_cast<uint32_t>(goal_x));
        move_x = static_cast<int32_t>(0U - static_cast<uint32_t>(move_x));
    }
    if (goal_y < 0) {
        goal_y = static_cast<int32_t>(0U - static_cast<uint32_t>(goal_y));
        move_y = static_cast<int32_t>(0U - static_cast<uint32_t>(move_y));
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
void keep_closer(PathSearch& search, int32_t distance) noexcept {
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
ask_pass(PathSearch& search, int32_t x, int32_t y, int32_t direction, const SearchHooks& hooks) {
    return require_hook(hooks.cell_passability, "cell passability")(
        hooks.context, search, x, y, direction
    );
}

/// Marks a cell and, for a step of 5, records whether it is near the start.
void note_reached(
    PathSearch& search,
    SearchCell& cell,
    int32_t x,
    int32_t y,
    uint32_t pass,
    uint8_t accept_bit,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def
) {
    cell.mark = static_cast<uint8_t>(cell.mark | accept_bit);
    if (pass != 5) {
        return;
    }
    if (search.class5_near_start == 0) {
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
            search.class5_near_start = 1;
            cell.mark = static_cast<uint8_t>(cell.mark | 0x40);
            return;
        }
    }
    if (search.class5_beyond_start == 0) {
        search.class5_beyond_start = 1;
    }
    cell.mark = static_cast<uint8_t>(cell.mark | 0x40);
}

/// Phase 2 and 3 store the old mark with bit 3, or with 0x48 when the step is 5.
void note_wall(SearchCell& cell, uint32_t pass) noexcept {
    const uint8_t old = cell.mark;
    cell.mark = static_cast<uint8_t>(old | 8);
    if (pass == 5) {
        cell.mark = static_cast<uint8_t>(old | 0x48);
    }
}

/// Copies the current cell into the result shorts.
void store_current(PathSearch& search) noexcept {
    search.found_x = static_cast<int16_t>(search.cur_x);
    search.found_y = static_cast<int16_t>(search.cur_y);
}

/// Saves the current cell as the wall-follow start and switches to phase 2.
void begin_follow(PathSearch& search) noexcept {
    search.follow_x = search.cur_x;
    search.follow_y = search.cur_y;
    search.cell_search_phase = 2;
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

/// Writes one seat's unit list. An index past the ten slots ends the program.
void copy_player_seat(PathSearch& search, const KingdomsGame& game, int32_t index) {
    const int32_t slots =
        static_cast<int32_t>(sizeof search.unit_cursor / sizeof search.unit_cursor[0]);
    if (index >= slots) {
        end_not_implemented("player seats");
    }
    search.seat_share[index] = 0;
    search.unit_cursor[index] = game.players[index].units_begin;
    search.seat_stamp[index] = 0;
}

/// Empties the open list, touches and marks the start cell, and pushes the
/// start node.
void plant_node(
    PathSearch& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    std::span<SearchNode> nodes,
    std::span<int32_t> heap,
    const KingdomsUnit* unit
) {
    PathHeap open({search, nodes, heap});
    open.reset();
    const int32_t key = scaled_cost(search.start_distance, search.distance_weight);
    search.expand_limit = expand_limit_of(game, search.retry);
    const uint32_t index = cell_index(
        search,
        static_cast<int32_t>(search.start_x),
        static_cast<int32_t>(search.start_y),
        cells.size()
    );
    touch_cell(touched, index);
    SearchCell& cell = cells[index];
    cell.mark = static_cast<uint8_t>(cell.mark | 1);
    if (unit == nullptr) {
        end_not_implemented("search unit");
    }
    cell.direction = direction_bits(index, unit->heading);
    SearchNode node{};
    node.x = search.start_x;
    node.y = search.start_y;
    node.cost_so_far = 0;
    node.key = key;
    node.depth = 100;
    cell.node_index = static_cast<int16_t>(open.insert(node));
    search.neighbor_span = 4;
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
    PathSearch& search,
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
        search.found_x = search.start_x;
        search.found_y = search.start_y;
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
    search.class4_steps = 0;
    search.other_steps = 0;
    search.class7_steps = 0;
    search.probe_count = 0;
    search.cell_search_phase = 1;
    search.probe_budget = (game.map_tiles_y + game.map_tiles_x) * 0x14;
    const uint32_t index = cell_index(search, search.cur_x, search.cur_y, cells.size());
    touch_cell(touched, index);
    cells[index].mark = static_cast<uint8_t>(cells[index].mark | 0x20);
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
    PathSearch& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const SearchHooks& hooks,
    int32_t& stopped
) {
    search.work_spent += 8;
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
    search.probe_count += 1;
    if (pass < 4) {
        begin_follow(search);
        return false;
    }
    if (pass == 4) {
        if (search.class4_steps > 2) {
            begin_follow(search);
            return false;
        }
        search.class4_steps += 1;
    } else if (pass == 7) {
        if (search.class7_steps < 3) {
            search.class7_steps += 1;
        } else if (search.other_steps > 2) {
            begin_follow(search);
            return false;
        }
    } else {
        search.other_steps += 1;
    }
    search.cur_x = next_x;
    search.cur_y = next_y;
    const uint32_t index = cell_index(search, next_x, next_y, cells.size());
    touch_cell(touched, index);
    note_reached(search, cells[index], next_x, next_y, pass, 0x10, unit, def);
    if ((cells[index].mark & 4) != 0) {
        store_current(search);
        stopped = -1;
        return true;
    }
    keep_closer(search, ask_distance(search.cur_x, search.cur_y, hooks));
    return false;
}

/// One phase-2 step. `leave` is set when the phase changes. A stop sets `stopped`.
bool phase_follow(
    PathSearch& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const SearchHooks& hooks,
    bool& leave,
    int32_t& stopped
) {
    search.work_spent += 7;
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
    search.probe_count += 1;
    if (pass < 4) {
        search.wall_x = search.follow_x;
        search.wall_y = search.follow_y;
        search.saved_x = search.follow_x;
        search.saved_y = search.follow_y;
        const int32_t turned = static_cast<int32_t>((static_cast<uint32_t>(direction) + 2u) & 7u);
        search.wall_dir = turned;
        search.wall_back = turned;
        search.wall_moved = 0;
        search.cell_search_phase = 3;
        leave = true;
        return false;
    }
    search.follow_x = next_x;
    search.follow_y = next_y;
    const uint32_t index = cell_index(search, next_x, next_y, cells.size());
    touch_cell(touched, index);
    cells[index].direction = static_cast<uint8_t>(direction);
    note_wall(cells[index], pass);
    if ((cells[index].mark & 4) != 0) {
        stopped = 0;
        return true;
    }
    keep_closer(search, ask_distance(search.follow_x, search.follow_y, hooks));
    return false;
}

/// Probes one wall direction. `along` above 0 steps forward; otherwise the
/// probe backs up and the passability direction is four octants around.
uint32_t probe_wall(
    PathSearch& search,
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
    search.probe_count += 1;
    return pass;
}

/// Marks a wall cell. Returns true when bit 2 is set and the search should stop.
bool accept_wall(
    PathSearch& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    int32_t x,
    int32_t y,
    int32_t facing,
    uint32_t pass
) {
    const uint32_t index = cell_index(search, x, y, cells.size());
    touch_cell(touched, index);
    cells[index].direction = static_cast<uint8_t>(facing);
    note_wall(cells[index], pass);
    return (cells[index].mark & 4) != 0;
}

/// One phase-3 lap. `leave` is set when the search returns to phase 2.
bool phase_slide(
    PathSearch& search,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const SearchHooks& hooks,
    bool& leave,
    int32_t& stopped
) {
    search.work_spent += 9;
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
    if (search.wall_x == search.saved_x && search.wall_y == search.saved_y &&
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
        search.cell_search_phase = 2;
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
        search.cell_search_phase = 2;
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
    PathSearch& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const SearchHooks& hooks
) {
    int32_t stopped = 0;
    if (search.cell_search_phase == 0) {
        if (phase_start(search, game, cells, touched, hooks, stopped)) {
            return stopped;
        }
    }
    if (search.cell_search_phase == 1 && search.work_spent < search.work_budget) {
        bool done = false;
        do {
            done = phase_walk(search, cells, touched, unit, def, hooks, stopped);
            if (done) {
                return stopped;
            }
            if (search.cell_search_phase != 1) {
                break;
            }
        } while (search.work_spent < search.work_budget);
    }
    if (search.work_spent < search.work_budget) {
        do {
            if (search.probe_budget < search.probe_count) {
                return search.best_distance;
            }
            if (search.cell_search_phase == 2 && search.work_spent < search.work_budget) {
                bool leave = false;
                do {
                    if (phase_follow(search, cells, touched, hooks, leave, stopped)) {
                        return stopped;
                    }
                    if (leave) {
                        break;
                    }
                } while (search.work_spent < search.work_budget);
            }
            if (search.cell_search_phase == 3 && search.work_spent < search.work_budget) {
                bool leave = false;
                do {
                    if (phase_slide(search, cells, touched, hooks, leave, stopped)) {
                        return stopped;
                    }
                    if (leave) {
                        break;
                    }
                } while (search.work_spent < search.work_budget);
            }
        } while (search.work_spent < search.work_budget);
    }
    return -2;
}

void path_seed_search_node(
    PathSearch& search,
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
    search.cell_search_result = step;
    if (step == -2) {
        search.stage = 1;
        return;
    }
    if (step == -1) {
        search.work_spent += 0x1e;
        require_hook(hooks.mark_mover, "mover mark")(hooks.context, hooks.held, 0x1000u);
        require_hook(hooks.walk_path, "path walk")(hooks.context, search, 1u);
        require_hook(hooks.clear_path, "path clear")(hooks.context, search);
        return;
    }
    if (step == 0) {
        require_hook(hooks.mark_mover, "mover mark")(hooks.context, hooks.held, 0x1000u);
    } else {
        require_hook(hooks.mark_mover, "mover mark")(hooks.context, hooks.held, 0x2000u);
        if (!(step < search.start_distance)) {
            require_hook(hooks.close_waypoints, "path waypoints")(hooks.context, search, 0, 0);
            require_hook(hooks.clear_path, "path clear")(hooks.context, search);
            return;
        }
    }
    plant_node(search, game, cells, touched, nodes, heap, unit);
}

PathSearch& path_alloc_search_grid(
    PathSearch& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched
) {
    search.node_slot = 0;
    search.heap_slot = 0;
    search.node_capacity = 0;
    PathHeap({search, {}, {}}).reset();
    search.width = 0;
    search.height = 0;
    search.cell_count = 0;
    search.cells_slot = 0;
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
    search.cells_slot = aligned == 0 ? 0 : 1;
    int32_t grouped = aligned + 0xff;
    grouped >>= 8;
    const int32_t byte_count = grouped * 4;
    if (byte_count <= 0 || static_cast<std::size_t>(byte_count / 4) > touched.size()) {
        end_list_full("touched cells");
    }
    search.touched_slot = 1;
    fill_touched(touched, aligned, byte_count);
    MarkedCells marked;
    marked.cells = reinterpret_cast<PathCell*>(cells.data());
    marked.count = search.cell_count;
    marked.marks = touched.data();
    path_clear_marked_cells(marked);
    search.unit_slot = 0;
    search.work_spent = 0;
    search.seat_cursor = 0;
    for (int32_t index = 0; index < 10; index += 1) {
        copy_player_seat(search, game, index);
    }
    search.before_band_a = 0;
    const int32_t wide = 0x10;
    const int32_t diag = 0x17;
    search.move_cost[0] = wide;
    search.move_cost[2] = wide;
    search.move_cost[4] = wide;
    search.move_cost[6] = wide;
    search.turn_cost[0] = 0;
    search.move_cost[1] = diag;
    search.move_cost[3] = diag;
    search.move_cost[5] = diag;
    search.move_cost[7] = diag;
    search.turn_cost[1] = 0;
    search.turn_cost[2] = 0;
    search.turn_cost[3] = 0;
    search.turn_cost[4] = 0;
    search.turn_cost[5] = 0;
    search.turn_cost[6] = 0;
    search.turn_cost[7] = 0;
    search.expand_count = 0;
    search.expand_total = 0;
    search.seed_count = 0;
    search.pass_count = 0;
    search.worked_count = 0;
    search.empty_count = 0;
    search.release_count = 0;
    search.retry = 0;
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
    search.share_numerator = cap;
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

void PathNodes::reserve(std::size_t next) {
    if (next > limit || next > nodes.size() || next > heap.size())
        end_list_full("path_nodes");
    search.node_capacity = static_cast<int32_t>(next);
    if (!search.node_slot)
        search.node_slot = 1;
    if (!search.heap_slot)
        search.heap_slot = 1;
}

uint32_t PathNodes::append_node() {
    const auto slot = high_water();
    if (slot >= limit || slot >= nodes.size())
        end_list_full("path_nodes");
    ++search.node_high_water;
    return static_cast<uint32_t>(slot);
}

SearchNode& PathNodes::node(uint32_t slot) const {
    if (slot >= limit || slot >= nodes.size())
        end_list_full("path_nodes");
    return nodes[slot];
}

int32_t& PathNodes::entry(std::size_t position) const {
    if (position >= limit || position >= heap.size())
        end_list_full("path_nodes");
    return heap[position];
}

} // namespace oa::kingdoms::sim::map
