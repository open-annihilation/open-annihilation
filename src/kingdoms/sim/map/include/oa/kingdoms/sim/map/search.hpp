// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat search lists, the sight bit under a view, a cell search, the search
// grid, the sea-level byte and the shroud tint.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/search_records.hpp"
#include "oa/kingdoms/sim/visibility/shroud.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {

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
/// `player_seat` holds the seat's index: the seat's address does not fit in
/// the four bytes, so the index stands for it.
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
    int32_t targeting_upgrade{}; ///< A completed, active unit provides targeting.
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
OA_ASSERT_OFFSET(SeatSearch, targeting_upgrade, 0x79);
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

#pragma pack(pop)

/// Calls a search makes into routines this module does not declare yet.
///
/// An unset call ends the program and names it. The result, where there is
/// one, is the whole register. Distance, the step octant, the marked-cell
/// clear and the word-list resizes are routines this module already has, so
/// they are called directly.
struct SearchHooks {
    void* context{};

    /// The navigator: the object the search holds at `PathSearch::navigator`.
    /// The distance call and the mover mark are made on it.
    void* held{};

    /// Call held on `held`. The two words are the cell. The whole return is
    /// the signed distance; 0 means the cell is the goal. Unset ends the program.
    uint32_t (*held_call)(void* context, void* held, uint32_t first, uint32_t second){};

    /// Terrain class of a cell. The search is the object. The direction is
    /// the whole value passed with the cell. A result below 4, compared as
    /// unsigned, blocks the step. 4, 5 and 7 are counted apart from the rest.
    uint32_t (*cell_passability)(
        void* context, PathSearch& search, int32_t x, int32_t y, int32_t direction
    ){};

    /// Marks the mover. Called on `held`, the navigator, with the flag 0x1000
    /// or 0x2000 as the one argument. The routine it binds reads the
    /// navigator's second word and, when that word is not null, ORs the flag
    /// into a flag word of the object it points to. The navigator itself
    /// is not checked: the call is made whatever the slot holds.
    void (*mark_mover)(void* context, void* held, uint32_t flag){};

    /// Walks the path back and stores its corners. The search is the object
    /// and the flag is the whole value 1. The caller binds it to
    /// `path_trace_waypoints` of the movement module (`movement/path_search.hpp`).
    void (*walk_path)(void* context, PathSearch& search, uint32_t flag){};

    /// Releases the search: zeroes the unit slot and the footprint. The caller
    /// binds it to `path_release_search` of the movement module.
    void (*clear_path)(void* context, PathSearch& search){};

    /// Stores an empty path. Called on the object the search holds at
    /// `PathSearch::goal_slot`, with both arguments 0. The caller binds it to
    /// `path_store_waypoints` (`movement/path_nav.hpp`) with a null list and a
    /// count of 0, on the navigator the search holds.
    void (*close_waypoints)(void* context, PathSearch& search, int32_t first, int32_t second){};

    /// Empties the open list: the heap count, the high-water mark and the
    /// pending-root flag become 0 and the free head -1. The shared search heap
    /// binds this; until it does, an unset hook ends the program.
    void (*heap_reset)(void* context, PathSearch& search){};

    /// Pushes one node onto the open list and returns its index in `nodes`.
    ///
    /// `node` carries the cell, the cost so far, the key and the depth; the
    /// heap stores them in the node it takes and sets the node's heap slot.
    /// With a pending root the node replaces the root and sifts down;
    /// otherwise a full store grows by half its capacity plus 16, the node
    /// takes the next free index and sifts up. The shared search heap binds
    /// this; until it does, an unset hook ends the program.
    int32_t (*heap_insert)(
        void* context,
        PathSearch& search,
        std::span<SearchNode> nodes,
        std::span<int32_t> heap,
        const SearchNode& node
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
/// A point outside either extent, compared as unsigned, returns 0. The cell
/// is the view origin shifted down by two bits, plus the point shifted down by
/// one bit. Every shift keeps the sign. A cell not below the halved map width
/// or height returns 0. The word at the halved width times the cell row plus
/// the cell column is then read. The bit is 1 shifted by the low five bits of
/// the seat, and the result is 0 or 1.
///
/// @param window view origin and the two extents
/// @param game match; the map size selects the sight stride
/// @param seat seat whose bit is tested
/// @param x point, compared with the first extent
/// @param y point, compared with the second extent
/// @param sight sight words, one per halved cell; a cell whose word is not in
///        the span ends the program
/// @return 1 when the bit is set, otherwise 0
/// @quirk A negative map width rejects the origin cell, because the halved
///        width is negative and the cell is not less than it.
/// @quirk A point of 2^31 or more inside an extent shifts to a negative cell.
///        When both map tests pass, the word read is before the sight words,
///        which ends the program.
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
/// Phase 0 measures the start. A distance of 0 stores the start as the found
/// cell and returns -1. A blocked start returns the distance. Otherwise the
/// start is marked and the neighbourhood from three cells west and north
/// through three cells east and south is probed, column by column. Phase 1
/// walks toward the goal, phase 2 heads straight along one axis and phase 3
/// slides along the wall it met, one lap a step. A lap stops, returning the
/// best distance, when it finds itself back where the lap began: the wall
/// point as it stands before the step is the saved point, with the same two
/// headings, after the wall point has moved once. The probe budget is the sum
/// of the match's tile counts times 20. A cell whose bit 2 is set is the goal.
///
/// @param search the running search
/// @param game match; the tile counts set the step budget
/// @param cells search cells, four bytes each
/// @param touched one bit per cell, in words of 32
/// @param unit the moving unit, read when a step reports 5
/// @param def the unit's definition; its speed byte sets the near radius
/// @param hooks passability and the held distance call
/// @return -2 when the work budget runs out, -1 when the goal is stored, 0
///         when a later phase reaches the goal, or the best distance
int32_t path_step_cell_search(
    PathSearch& search,
    const KingdomsGame& game,
    std::span<SearchCell> cells,
    std::span<uint32_t> touched,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const SearchHooks& hooks
);

/// Runs the cell search, then seeds the open list from where it stopped.
///
/// The cell search's result is stored. -2 sets the stage to 1, so the next
/// pass seeds again. -1 adds 30 to the work spent, marks the mover with
/// 0x1000, walks the path and releases the search. 0 marks the mover with
/// 0x1000 and seeds. Any other result marks the mover with 0x2000; a result
/// not below the start distance, compared as signed, stores an empty path and
/// releases the search, and a smaller one seeds.
///
/// To seed, the open list is emptied, the expand limit is set from the map
/// area and the retry count (twice the area above 2, the area over 10 / retry
/// for 1 and 2, the area over 20 otherwise, each division toward zero), and
/// the start cell is touched, marked with bit 0 and given its direction from
/// the heading. One node is pushed: the start cell, a cost so far of 0, the
/// start distance times the distance weight shifted down 16 with the sign
/// kept as the key, and a depth of 100. The cell takes the node's index, the
/// neighbour span becomes 4, the expand count 0, and the seed count gains one.
///
/// @param search the running search
/// @param game match; the tile counts set the probe budget and the expand limit
/// @param cells search cells
/// @param touched touched words
/// @param nodes node store, given to the heap. The open list is emptied
///        before the push, so it holds one node and its index is always 0; a
///        store with no room grows to 16
/// @param heap heap entries, given to the heap; one is used
/// @param unit the moving unit; its heading sets the start cell's direction
/// @param def the unit's definition, passed on to the cell search
/// @param hooks the cell search's calls, the mover mark, the walk, the
///        release, the empty path, and the open list's reset and push
/// @quirk The direction byte mixes the touched bit with the heading. Bits of
///        that mask above the low half do not reach the three bits that are
///        stored, and a mask bit in the low half is replaced by the heading.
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
);

/// Builds an empty search grid for the match's map.
///
/// The cell count is the map area rounded up to a multiple of 8. The touched
/// words are filled, then each marked cell's first byte is cleared and the
/// words are cleared with it. Ten seats are copied. The turn costs are 0 and
/// the move costs 0x10 straight and 0x17 diagonal. The work budget and the
/// start distance are left as they were.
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
/// @quirk A map under 256 cells clears no cell: its one touched word is the
///        last word, which is cleared before the marks are read, so the cells
///        keep what the store held.
PathSearch& path_alloc_search_grid(
    PathSearch& search,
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

/// Names of the search steps that have no body here yet.
///
/// The open list's reset and push are the shared search heap's: until that
/// heap binds `SearchHooks::heap_reset` and `SearchHooks::heap_insert`, a
/// seed that reaches them ends the program.
///
/// @return the open list's reset and push
[[nodiscard]] std::span<const std::string_view> search_not_implemented() noexcept;

} // namespace oa::kingdoms::sim::map
