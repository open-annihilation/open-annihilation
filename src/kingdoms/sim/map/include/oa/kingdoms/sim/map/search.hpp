// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat search lists, the sight bit under a view, a cell search, the search
// grid, the sea-level byte and the shroud tint.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/visibility/shroud.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {

/// One cell of a search grid. The mark byte, the facing byte and the node word.
struct SearchCell {
    uint8_t marks{};
    uint8_t facing{};
    int16_t node{};
};

OA_ASSERT_SIZE(SearchCell, 4);
OA_ASSERT_OFFSET(SearchCell, marks, 0);
OA_ASSERT_OFFSET(SearchCell, facing, 1);
OA_ASSERT_OFFSET(SearchCell, node, 2);

/// One open-list node. Twenty bytes. The low half of `tail` is not written.
struct SearchNode {
    int32_t link{};
    int32_t packed{};
    int32_t zero{};
    int32_t cost{};
    int32_t tail{};
};

OA_ASSERT_SIZE(SearchNode, 0x14);
OA_ASSERT_OFFSET(SearchNode, link, 0);
OA_ASSERT_OFFSET(SearchNode, packed, 4);
OA_ASSERT_OFFSET(SearchNode, zero, 8);
OA_ASSERT_OFFSET(SearchNode, cost, 0xc);
OA_ASSERT_OFFSET(SearchNode, tail, 0x10);

#pragma pack(push, 1)

/// A list head: a mark byte, three untouched pad bytes, and three counts.
///
/// `live` is 0 when the list has no storage and 1 when it does. `count` is how
/// many entries are live. `room` is how many the store can hold.
struct ListHead {
    uint8_t mark{};
    uint8_t pad[3]{};
    int32_t live{};
    int32_t count{};
    int32_t room{};
};

OA_ASSERT_SIZE(ListHead, 16);
OA_ASSERT_OFFSET(ListHead, mark, 0);
OA_ASSERT_OFFSET(ListHead, live, 4);
OA_ASSERT_OFFSET(ListHead, count, 8);
OA_ASSERT_OFFSET(ListHead, room, 12);

/// The search lists kept for one seat.
///
/// @quirk player_seat holds the seat index. The seat's address does not fit in
///        the four bytes, so the index is stored in its place.
struct SeatSearch {
    int32_t player_seat{};
    uint8_t seat{};
    ListHead opened{};
    ListHead second{};
    ListHead third{};
    ListHead fourth{};
    int32_t bare_a[3]{};
    int32_t bare_b[3]{};
    int16_t half_width{};
    int16_t half_height{};
    int32_t after_half{};
    ListHead narrow{};
    int32_t after_narrow{};
    uint8_t gap_before_pending[4]{};
    int32_t pending{};
    ListHead words_first{};
    ListHead words_second{};
    ListHead spare{};
    ListHead marks{};
    ListHead bytes_hook{};
    ListHead dwords_a{};
    ListHead dwords_b{};
    ListHead dwords_c{};
    int32_t before_patrol{};
    int16_t patrol_a{};
    int16_t patrol_b{};
    int16_t patrol_c{};
    int16_t patrol_d{};
    int32_t patrol_six{};
    int16_t patrol_e{};
    int16_t patrol_f{};
    int16_t patrol_g{};
    int16_t patrol_h{};
    int32_t patrol_nine{};
    int32_t after_patrol{};
};

OA_ASSERT_SIZE(SeatSearch, 0x121);
OA_ASSERT_OFFSET(SeatSearch, player_seat, 0x0);
OA_ASSERT_OFFSET(SeatSearch, seat, 0x4);
OA_ASSERT_OFFSET(SeatSearch, opened, 0x5);
OA_ASSERT_OFFSET(SeatSearch, second, 0x15);
OA_ASSERT_OFFSET(SeatSearch, third, 0x25);
OA_ASSERT_OFFSET(SeatSearch, fourth, 0x35);
OA_ASSERT_OFFSET(SeatSearch, bare_a, 0x45);
OA_ASSERT_OFFSET(SeatSearch, bare_b, 0x51);
OA_ASSERT_OFFSET(SeatSearch, half_width, 0x5d);
OA_ASSERT_OFFSET(SeatSearch, half_height, 0x5f);
OA_ASSERT_OFFSET(SeatSearch, after_half, 0x61);
OA_ASSERT_OFFSET(SeatSearch, narrow, 0x65);
OA_ASSERT_OFFSET(SeatSearch, after_narrow, 0x75);
OA_ASSERT_OFFSET(SeatSearch, gap_before_pending, 0x79);
OA_ASSERT_OFFSET(SeatSearch, pending, 0x7d);
OA_ASSERT_OFFSET(SeatSearch, words_first, 0x81);
OA_ASSERT_OFFSET(SeatSearch, words_second, 0x91);
OA_ASSERT_OFFSET(SeatSearch, spare, 0xa1);
OA_ASSERT_OFFSET(SeatSearch, marks, 0xb1);
OA_ASSERT_OFFSET(SeatSearch, bytes_hook, 0xc1);
OA_ASSERT_OFFSET(SeatSearch, dwords_a, 0xd1);
OA_ASSERT_OFFSET(SeatSearch, dwords_b, 0xe1);
OA_ASSERT_OFFSET(SeatSearch, dwords_c, 0xf1);
OA_ASSERT_OFFSET(SeatSearch, before_patrol, 0x101);
OA_ASSERT_OFFSET(SeatSearch, patrol_a, 0x105);
OA_ASSERT_OFFSET(SeatSearch, patrol_six, 0x10d);
OA_ASSERT_OFFSET(SeatSearch, patrol_e, 0x111);
OA_ASSERT_OFFSET(SeatSearch, patrol_nine, 0x119);
OA_ASSERT_OFFSET(SeatSearch, after_patrol, 0x11d);

/// The view rectangle and the two extents a sight test rejects outside.
///
/// The four fields sit far apart in the view, so the view's owner passes them
/// here. The sight words are passed beside the match.
struct SightWindow {
    int16_t origin_x{};
    int16_t origin_y{};
    uint32_t extent_x{};
    uint32_t extent_y{};
};

/// One running search. Grids, nodes and the touched words are spans beside it.
///
/// A base field is 0 when nothing is assigned and 1 when the owner's span is.
/// A native pointer does not fit in the four bytes.
struct Search {
    int32_t node_base{};
    int32_t heap_base{};
    int32_t free_head{};
    int32_t bump{};
    int32_t node_capacity{};
    int32_t heap_count{};
    int32_t open_flag{};
    int32_t cells_base{};
    int32_t width{};
    int32_t height{};
    int32_t cell_count{};
    int32_t touched_base{};
    int16_t start_x{};
    int16_t start_y{};
    int16_t result_x{};
    int16_t result_y{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t step_result{};
    int32_t phase_mark{};
    int32_t budget{};
    int32_t near_mark{};
    int32_t far_mark{};
    int32_t cost_scale{};
    int32_t unit_base{};
    int32_t finished{};
    int32_t phase{};
    int32_t waypoint_base{};
    int32_t mover_base{};
    int32_t path_tag{};
    int32_t zero_70{};
    int32_t zero_74{};
    int32_t zero_78{};
    int32_t zero_7c{};
    int32_t zero_80{};
    int32_t zero_84{};
    int32_t zero_88{};
    int32_t zero_8c{};
    int32_t pace_w0{};
    int32_t pace_d0{};
    int32_t pace_w1{};
    int32_t pace_d1{};
    int32_t pace_w2{};
    int32_t pace_d2{};
    int32_t pace_w3{};
    int32_t pace_d3{};
    int32_t step_limit{};
    uint8_t gap_after_limit[0x18]{};
    int32_t best_distance{};
    int32_t cur_x{};
    int32_t cur_y{};
    int32_t straight{};
    int32_t other{};
    int32_t sevens{};
    int32_t steps{};
    int32_t step_budget{};
    int32_t area_budget{};
    int32_t follow_x{};
    int32_t follow_y{};
    int32_t wall_x{};
    int32_t wall_y{};
    int32_t saved_x{};
    int32_t saved_y{};
    int32_t wall_dir{};
    int32_t wall_back{};
    int32_t wall_moved{};
    uint8_t seat{};
    oa_ref32 seat_units[10]{};
    int32_t seat_hold[10]{};
    int32_t budget_limit{};
    int32_t seat_clear[10]{};
    int32_t expand_count{};
    int32_t expand_total{};
    int32_t seed_count{};
    int32_t pass_count{};
    int32_t worked_count{};
    int32_t empty_count{};
    int32_t release_count{};
    int32_t area_mode{};
    int32_t retry_total{};
    int32_t before_band_a{};
    int32_t before_band_b{};
    int32_t band[16]{};
    int32_t tail_pace[8]{};
    uint8_t gap_before_cap[4]{};
    int32_t limit_a{};
    int32_t limit_b{};
    uint8_t end_a{};
    uint8_t end_b{};
};

OA_ASSERT_SIZE(Search, 0x22b);
OA_ASSERT_OFFSET(Search, node_base, 0x0);
OA_ASSERT_OFFSET(Search, heap_base, 0x4);
OA_ASSERT_OFFSET(Search, free_head, 0x8);
OA_ASSERT_OFFSET(Search, bump, 0xc);
OA_ASSERT_OFFSET(Search, node_capacity, 0x10);
OA_ASSERT_OFFSET(Search, heap_count, 0x14);
OA_ASSERT_OFFSET(Search, open_flag, 0x18);
OA_ASSERT_OFFSET(Search, cells_base, 0x1c);
OA_ASSERT_OFFSET(Search, width, 0x20);
OA_ASSERT_OFFSET(Search, height, 0x24);
OA_ASSERT_OFFSET(Search, cell_count, 0x28);
OA_ASSERT_OFFSET(Search, touched_base, 0x2c);
OA_ASSERT_OFFSET(Search, start_x, 0x30);
OA_ASSERT_OFFSET(Search, start_y, 0x32);
OA_ASSERT_OFFSET(Search, result_x, 0x34);
OA_ASSERT_OFFSET(Search, result_y, 0x36);
OA_ASSERT_OFFSET(Search, goal_x, 0x38);
OA_ASSERT_OFFSET(Search, goal_y, 0x3c);
OA_ASSERT_OFFSET(Search, step_result, 0x40);
OA_ASSERT_OFFSET(Search, phase_mark, 0x44);
OA_ASSERT_OFFSET(Search, budget, 0x48);
OA_ASSERT_OFFSET(Search, near_mark, 0x4c);
OA_ASSERT_OFFSET(Search, far_mark, 0x50);
OA_ASSERT_OFFSET(Search, cost_scale, 0x54);
OA_ASSERT_OFFSET(Search, unit_base, 0x58);
OA_ASSERT_OFFSET(Search, finished, 0x5c);
OA_ASSERT_OFFSET(Search, phase, 0x60);
OA_ASSERT_OFFSET(Search, waypoint_base, 0x64);
OA_ASSERT_OFFSET(Search, mover_base, 0x68);
OA_ASSERT_OFFSET(Search, path_tag, 0x6c);
OA_ASSERT_OFFSET(Search, zero_70, 0x70);
OA_ASSERT_OFFSET(Search, pace_w0, 0x90);
OA_ASSERT_OFFSET(Search, pace_d0, 0x94);
OA_ASSERT_OFFSET(Search, pace_w3, 0xa8);
OA_ASSERT_OFFSET(Search, pace_d3, 0xac);
OA_ASSERT_OFFSET(Search, step_limit, 0xb0);
OA_ASSERT_OFFSET(Search, gap_after_limit, 0xb4);
OA_ASSERT_OFFSET(Search, best_distance, 0xcc);
OA_ASSERT_OFFSET(Search, cur_x, 0xd0);
OA_ASSERT_OFFSET(Search, cur_y, 0xd4);
OA_ASSERT_OFFSET(Search, straight, 0xd8);
OA_ASSERT_OFFSET(Search, other, 0xdc);
OA_ASSERT_OFFSET(Search, sevens, 0xe0);
OA_ASSERT_OFFSET(Search, steps, 0xe4);
OA_ASSERT_OFFSET(Search, step_budget, 0xe8);
OA_ASSERT_OFFSET(Search, area_budget, 0xec);
OA_ASSERT_OFFSET(Search, follow_x, 0xf0);
OA_ASSERT_OFFSET(Search, follow_y, 0xf4);
OA_ASSERT_OFFSET(Search, wall_x, 0xf8);
OA_ASSERT_OFFSET(Search, wall_y, 0xfc);
OA_ASSERT_OFFSET(Search, saved_x, 0x100);
OA_ASSERT_OFFSET(Search, saved_y, 0x104);
OA_ASSERT_OFFSET(Search, wall_dir, 0x108);
OA_ASSERT_OFFSET(Search, wall_back, 0x10c);
OA_ASSERT_OFFSET(Search, wall_moved, 0x110);
OA_ASSERT_OFFSET(Search, seat, 0x114);
OA_ASSERT_OFFSET(Search, seat_units, 0x115);
OA_ASSERT_OFFSET(Search, seat_hold, 0x13d);
OA_ASSERT_OFFSET(Search, budget_limit, 0x165);
OA_ASSERT_OFFSET(Search, seat_clear, 0x169);
OA_ASSERT_OFFSET(Search, expand_count, 0x191);
OA_ASSERT_OFFSET(Search, expand_total, 0x195);
OA_ASSERT_OFFSET(Search, seed_count, 0x199);
OA_ASSERT_OFFSET(Search, area_mode, 0x1ad);
OA_ASSERT_OFFSET(Search, before_band_a, 0x1b5);
OA_ASSERT_OFFSET(Search, before_band_b, 0x1b9);
OA_ASSERT_OFFSET(Search, band, 0x1bd);
OA_ASSERT_OFFSET(Search, tail_pace, 0x1fd);
OA_ASSERT_OFFSET(Search, gap_before_cap, 0x21d);
OA_ASSERT_OFFSET(Search, limit_a, 0x221);
OA_ASSERT_OFFSET(Search, limit_b, 0x225);
OA_ASSERT_OFFSET(Search, end_a, 0x229);
OA_ASSERT_OFFSET(Search, end_b, 0x22a);

#pragma pack(pop)

/// Calls a search makes into routines this module does not declare yet.
///
/// An unset call ends the program and names it. The result, where there is
/// one, is the whole register. Distance, the step octant, the open-list sift,
/// the marked-cell clear and the word-list resizes are routines this module
/// already has, so they are called directly.
struct SearchHooks {
    void* context{};

    /// Object the distance call is made on. The mover slot holds a flag, so
    /// the object is passed beside the search. Two cell words are forwarded.
    void* held{};

    /// Call held on `held`. The two words are the cell. The whole return is
    /// the signed distance; 0 means the cell is the goal. Unset ends the program.
    uint32_t (*held_call)(void* context, void* held, uint32_t first, uint32_t second){};

    /// How a cell can be entered. The search is the object. The direction is
    /// the whole value passed with the cell. A result below 4 blocks the step.
    /// 4, 5 and 7 are counted apart from the rest. Whole unsigned result.
    uint32_t (*cell_passability)(
        void* context, Search& search, int32_t x, int32_t y, int32_t direction
    ){};

    /// ORs `flag` into the mover. Called even when the mover slot is empty;
    /// the mark call checks the slot. The flag is 0x1000 or 0x2000.
    void (*mark_mover)(void* context, Search& search, uint32_t flag){};

    /// Walks the path. The flag is the whole value 1. The search is the object.
    void (*walk_path)(void* context, Search& search, uint32_t flag){};

    /// Clears the path. Zeroes the unit slot and the path tag.
    void (*clear_path)(void* context, Search& search){};

    /// Closes the waypoint list. The object is the waypoint slot. Both
    /// arguments are 0.
    void (*close_waypoints)(void* context, Search& search, int32_t first, int32_t second){};

    /// Takes a free node index. When free_head is -1, returns bump and then
    /// adds 1 to bump. Otherwise returns free_head and stores that node's link
    /// as the new free_head. Whole signed result.
    int32_t (*alloc_node_index)(
        void* context, Search& search, SearchNode* nodes, int32_t node_count
    ){};

    /// Writes the patrol distances into the seat before the lists are resized.
    void (*seed_patrol)(void* context, SeatSearch& seat){};

    /// Fills one row per unit definition. Called last.
    void (*fill_def_rows)(void* context, SeatSearch& seat){};

    /// Integer value of one command token. The whole register is returned.
    /// An index below 0 or at or above the token count returns `fallback`.
    int32_t (*token_int)(void* context, int32_t index, int32_t fallback){};
};

/// Prepares one seat's search lists from the match.
///
/// The low byte of `seat_word` selects the seat. The high byte is copied into
/// each list's mark. The map halves are the tile counts divided by two, toward
/// zero, and then kept as signed 16-bit values. Patrol distances are written
/// before the lists grow. A definition count that does not fit the owner's
/// store ends the program.
///
/// @param seat lists and the patrol distances
/// @param game match; the seat, the map size and the definition count are read
/// @param seat_word low byte is the seat, high byte is the list mark
/// @param narrow bytes of the narrow list
/// @param words_first words of the first word list
/// @param words_second words of the second word list
/// @param marks bytes of the mark list
/// @param byte_words bytes of the byte-word list
/// @param dword_a words of the first dword list
/// @param dword_b words of the second dword list
/// @param dword_c words of the third dword list
/// @param hooks patrol distances and the definition rows
/// @return the same seat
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
);

/// Returns 1 when the seat's sight bit is set at the cell under `x`, `y`.
///
/// A point outside either extent returns 0. The cell is the view origin shifted
/// down by two bits, plus the point shifted down by one bit. The shift of the
/// origin and of the map size keeps the sign. A cell outside the halved map
/// returns 0. The bit is 1 shifted by the low five bits of the seat, and the
/// result is 0 or 1.
///
/// @param window view origin and the two extents
/// @param game match; the map size selects the sight stride
/// @param seat seat whose bit is tested
/// @param x point, compared with the first extent
/// @param y point, compared with the second extent
/// @param sight sight words, one per halved cell
/// @return 1 when the bit is set, otherwise 0
/// @quirk A negative map width rejects the origin cell, because the halved
///        width is negative and the cell is not less than it.
int32_t map_sight_bit_set(
    const SightWindow& window,
    const KingdomsGame& game,
    uint8_t seat,
    uint32_t x,
    uint32_t y,
    std::span<const uint16_t> sight
);

/// Steps a cell search and returns how it stopped.
///
/// Phase 0 measures the start. A distance of 0 stores the start as the result
/// and returns -1. A blocked start returns the distance. Otherwise the start
/// is marked and the neighbourhood from three cells west and north through
/// three cells east and south is probed. Phase 1 walks toward the goal, phase
/// 2 follows a wall and phase 3 slides along it. The step budget is the sum of
/// the match's tile counts times 20. A cell whose bit 2 is set is the goal.
///
/// @param search the running search
/// @param game match; the tile counts set the step budget
/// @param cells search cells, four bytes each
/// @param touched one bit per cell, in words of 32
/// @param unit the moving unit, read when a step reports 5
/// @param def the unit's definition; its speed byte sets the near radius
/// @param hooks passability and the held distance call
/// @return -2 when the budget runs out, -1 when the goal is stored, 0 when a
///         later phase reaches the goal, or the best distance
int32_t path_step_cell_search(
    Search& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const SearchHooks& hooks
);

/// Seeds one open-list node from the latest step.
///
/// A step of -2 marks the search finished. A step of -1 charges the budget,
/// marks the mover, walks the path and clears it. A step of 0 marks the mover
/// and seeds. A positive step marks the mover with the other flag; when the
/// step is not below the limit the waypoints are closed and the path is
/// cleared, and otherwise the node is seeded.
///
/// @param search the running search
/// @param game match; the tile counts set the area budget
/// @param cells search cells
/// @param touched touched words
/// @param nodes node store; a grow past it ends the program
/// @param heap heap indices; a grow past it ends the program
/// @param unit the moving unit; its heading mixes into the cell byte
/// @param def the unit's definition, passed on to the step
/// @param hooks the step's calls, the mover mark, the walk, the clear, the
///        waypoints and the node index
/// @quirk The low half of the node's tail word is left unset. The stored word
///        keeps 100 in the high half and 0 in the low half.
/// @quirk The facing byte mixes the touched bit with the heading. Bits of that
///        mask above the low half do not reach the three bits that are stored,
///        and a mask bit in the low half is replaced by the heading.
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
);

/// Builds an empty search grid for the match's map.
///
/// The cell count is the map area rounded up to a multiple of 8. The touched
/// words are filled, then each marked cell's first byte is cleared and the
/// words are cleared with it. Ten seats are copied. The budget limit and the
/// step limit are left as they were.
///
/// @param search the search to fill
/// @param game match; the map size and the first ten seats are read
/// @param cells cell store; fewer cells than the rounded area ends the program
/// @param touched touched words; too few ends the program
/// @return the same search
/// @quirk A map whose rounded cell count is 0 ends the program. The touched
///        size would wrap.
/// @quirk A negative tile count wraps the area. The grid stops instead of
///        asking for a block the store cannot hold.
/// @quirk The clear of the last mark group can write a full group of cells
///        past the rounded count. The cell span has to cover that group.
Search& path_alloc_search_grid(
    Search& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched
);

/// Stores the low byte of command token 1 as the sea level.
///
/// Token 1 is read as a signed integer. The low eight bits are stored. A
/// missing token stores 0.
///
/// @param game match; sea_level is written
/// @param hooks token text; unset ends the program
void map_command_set_sea_level(KingdomsGame& game, const SearchHooks& hooks);

/// Stores three command tokens as the shroud tint when at least four are present.
///
/// A count below 4 returns without reading a token. Otherwise tokens 1, 2 and
/// 3 are clamped to a byte: a value above 255 becomes 255, and a negative
/// value becomes 0. They are stored as red, green and blue.
///
/// @param token_count how many tokens the command holds; compared as signed
/// @param shroud tint bytes
/// @param hooks token text; unset ends the program
void map_set_tint_rgb(int32_t token_count, visibility::Shroud& shroud, const SearchHooks& hooks);

/// Names of the search routines declared here that have no body yet.
///
/// @return those names; every routine here has a body, so the list is empty
[[nodiscard]] std::span<const std::string_view> search_not_implemented() noexcept;

} // namespace oa::kingdoms::sim::map
