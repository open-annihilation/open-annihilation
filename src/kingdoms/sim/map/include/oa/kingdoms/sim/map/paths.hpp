// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path marks, step octants, the open-list sift, held calls, bounded word
// lists, a clock-padded tail, a weighted named sound and moving a unit cell.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/unit.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {

/// One path cell. Only the first byte is cleared when its mark bit is set.
struct PathCell {
    uint8_t open{};
    uint8_t rest[3]{};
};

OA_ASSERT_SIZE(PathCell, 4);
OA_ASSERT_OFFSET(PathCell, open, 0);
OA_ASSERT_OFFSET(PathCell, rest, 1);

/// Open-list node. The sift reads the index and the key. Bytes between them,
/// and anything past the key, are not read here.
struct PathHeapNode {
    int32_t index{};
    uint8_t unread[8]{};
    int32_t key{};
};

OA_ASSERT_SIZE(PathHeapNode, 16);
OA_ASSERT_OFFSET(PathHeapNode, index, 0);
OA_ASSERT_OFFSET(PathHeapNode, key, 0xc);

/// Words the owner stores. The count is how many are in use.
struct DwordWords {
    uint32_t* words{};
    int32_t count{};
    int32_t capacity{};
};

/// Bytes the owner stores. The count is how many are in use.
struct ByteWords {
    uint8_t* bytes{};
    int32_t count{};
    int32_t capacity{};
};

/// Path cells and the mark words that select them.
///
/// One mark word covers 256 cells, eight cells to a bit. The last group is
/// the only one that stops at `count`. `marks` holds at least one word.
struct MarkedCells {
    PathCell* cells{};
    int32_t count{};
    uint32_t* marks{};
};

/// Forwards two words to the call held on a path.
///
/// The return is the held call's return. An unset call ends the program.
struct HeldCallHooks {
    void* context{};

    /// Called with the held object and the two words. The whole return is kept.
    uint32_t (*held_call)(void* context, void* held, uint32_t first, uint32_t second){};
};

/// Seconds the tail pad is taken from. An unset call ends the program.
struct TailClockHooks {
    void* context{};

    /// Seconds. Multiplied by 1000 and truncated toward zero.
    double (*seconds)(void* context){};
};

/// Owner storage for a zeroed tail.
///
/// The pad in front of the tail is at most 6992 bytes, so the store must
/// hold the requested size plus 6992 bytes.
struct TailStore {
    uint8_t* bytes{};
    uint32_t capacity{};
};

/// One weighted choice: a clip name until it is resolved, then a handle.
struct SoundChoice {
    /// Clip name. Cleared once the handle is stored. Null skips resolving.
    const char* clip{};
    uint32_t handle{};
};

/// One named row of choices. The pick reads the weight count, the scale and
/// the weights. The name is the row's key.
struct SoundRow {
    int32_t weight_count{};
    float scale{};
    const char* name{};
    const float* weights{};
    SoundChoice* choices{};
};

/// Rows of one sound group. The caller passes the table; there is no global.
struct SoundGroup {
    int32_t row_count{};
    SoundRow* rows{};
};

/// Pick, resolve and play for a weighted named sound.
///
/// An unset call ends the program on the path that needs it. A group of -1
/// plays nothing and calls none of these.
struct WeightedSoundHooks {
    void* context{};

    /// Choice index for this row. The whole return is the index.
    ///
    /// The weighted pick binds this. It reads the row's weight count, scale
    /// and weights, and returns one before the count when the count is not
    /// positive.
    int32_t (*pick)(void* context, const SoundRow* row){};

    /// Handle for a clip name. `selector` is 0. The sound-name table binds this.
    uint32_t (*resolve_clip)(void* context, int32_t selector, const char* clip){};

    /// Plays `handle` at the two place words. The return is ignored.
    ///
    /// The positional play binds this. A handle of 0 is still played.
    void (*play_at)(void* context, uint32_t handle, uint32_t place_a, uint32_t place_b){};
};

/// Clears a unit's footprint, then links it on the cell it moved to.
///
/// An unset call ends the program when the cell or the occupy code changes.
/// A matching cell and occupy code stores the position and calls neither.
struct CellMoveHooks {
    void* context{};

    /// Called before the position, the cell and the occupy bits are written.
    void (*clear_footprint)(void* context, KingdomsUnit* unit){};

    /// Called after those writes and before the position-written bit is set.
    void (*link_unit)(void* context, KingdomsUnit* unit){};
};

/// Sets how many words the list holds.
///
/// An equal count changes nothing and does not read `fill`. A smaller count
/// leaves the spare words in place. A larger count writes `fill` into each
/// new word, up to the capacity the owner gave.
///
/// @param store words, count and capacity
/// @param count words the list should hold
/// @param fill word written into each new entry
/// @quirk A count above the capacity ends the program. The list is not grown.
void util_resize_dword_vector(DwordWords& store, uint32_t count, uint32_t fill);

/// Sets how many bytes the list holds.
///
/// An equal count changes nothing and does not read `fill`. A smaller count
/// leaves the spare bytes in place. A larger count writes `fill` into each
/// new byte, up to the capacity the owner gave.
///
/// @param store bytes, count and capacity
/// @param count bytes the list should hold
/// @param fill byte written into each new entry
/// @quirk A count above the capacity ends the program. The list is not grown.
void util_resize_byte_vector(ByteWords& store, uint32_t count, uint8_t fill);

/// Copies bytes from `src` through the end onto `dest`, then stores the new end.
///
/// The bytes after the new end are left as they were. `src` begins at or
/// after `dest`. An empty span, where `dest` and `src` are both the end,
/// changes nothing.
///
/// @param store bytes and count; the capacity is not read
/// @param dest where the kept tail is written
/// @param src first byte of the tail that is kept
void util_erase_byte_span(ByteWords& store, uint8_t* dest, uint8_t* src);

/// Clears the open byte of each cell whose mark bit is set, then clears the mark.
///
/// A mark word of zero is left, and its cells are not read. Full groups before
/// the last one clear eight cells for every set bit. The last group clears a
/// cell only when its checked index is below `count`, and still clears the
/// mark word when the count admits none of them. A count of zero, or a
/// negative count, still clears a set mark and writes no cell.
///
/// @param path cells, count and mark words
/// @quirk In the last group every set bit is checked against that group's
///        first eight indexes, while the clear is written in the bit's own
///        eight cells. A later bit can clear its first cell when only the
///        group's first index is inside the count.
void path_clear_marked_cells(MarkedCells& path);

/// Forwards `first` and `second` to the held call and returns what it returns.
///
/// @param held object the call is made on
/// @param first first word
/// @param second second word
/// @param hooks held call; unset ends the program
/// @return the held call's return
uint32_t forward_held_call(void* held, uint32_t first, uint32_t second, const HeldCallHooks& hooks);

/// Octant of a step, from its x and z deltas and a movement class.
///
/// Classes 0, 2, 4 and 6 use a tight corner. Classes 1, 3, 5 and 7 use a wide
/// one. Any other class, including a class above 7, uses the middle corner.
/// A class is read as unsigned, so a negative class is one of the others.
/// Zero deltas land on the diagonal of the positive quadrant.
///
/// @param dx step in x; negative is west
/// @param dy step in z; negative is north
/// @param move_class movement class, compared as unsigned
/// @return the octant, 0 through 7
[[nodiscard]] uint32_t path_octant_from_delta(int32_t dx, int32_t dy, uint32_t move_class) noexcept;

/// Sifts the node at `index` up while its key is less than its parent's.
///
/// The parent of an index is one below that index, halved. Index 0 returns
/// without reading the heap. An equal key, or a key already in order, writes
/// nothing. Each swap stores the node's new index in the node.
///
/// @param heap nodes, parent before child
/// @param index node to sift; zero returns at once
void path_sift_heap_up(PathHeapNode** heap, int32_t index) noexcept;

/// Returns a zeroed tail inside the owner's store, with a clock pad in front.
///
/// Seconds are multiplied by 1000 and truncated toward zero. That count
/// modulo 1000, times 7, is aligned down to a multiple of 4. The pointer is
/// that many bytes into the store, and the following `size` bytes are zero.
/// The pad is left as the owner filled it. A pad plus `size` that the store
/// cannot hold ends the program.
///
/// @param store owner bytes and how many there are
/// @param size bytes to zero at the returned pointer
/// @param hooks clock; unset ends the program
/// @return the first zeroed byte
uint8_t* util_alloc_zeroed_tail(TailStore& store, uint32_t size, const TailClockHooks& hooks);

/// Plays the named row of a sound group at two place words.
///
/// A group of -1 returns without reading the table. Otherwise the group's
/// rows are searched for `name`, two bytes at a time, and a miss uses the
/// first row. A null name keeps the first row and does not compare. The pick
/// chooses a choice on that row. A choice that still has a clip name is
/// resolved, the handle is stored and the name is dropped. The handle is then
/// played, including a handle of 0 and a choice that was already resolved.
///
/// @param group group index, or -1 to play nothing
/// @param name row name; null keeps the first row
/// @param place_a first place word passed to the play
/// @param place_b second place word passed to the play
/// @param groups group table; not read when `group` is -1
/// @param hooks pick, resolve and play
void sim_play_weighted_named_sound(
    int32_t group,
    const char* name,
    uint32_t place_a,
    uint32_t place_b,
    const SoundGroup* groups,
    const WeightedSoundHooks& hooks
);

/// Stores a unit's position, and moves its cell when the cell or occupy code changes.
///
/// The cell is the position minus the footprint shifted up by 19 bits, plus
/// half a cell, shifted down by 20, kept to sixteen bits. The footprint is a
/// signed cell count. The occupy argument is compared whole against the low
/// two flag bits. When the cell and those bits already match, only the
/// position is written. Otherwise the footprint is cleared, then the position,
/// the cell and the low two occupy bits are written, then the unit is linked.
/// Either way the position-written bit is set afterwards, so the link sees the
/// flags without that bit.
///
/// @param unit unit whose position, cell, footprint and flags are updated
/// @param pos_x world x, in 16.16
/// @param pos_y world y, in 16.16
/// @param pos_z world z, in 16.16
/// @param occupy occupy code; bits above the low two force a move and are not stored
/// @param hooks footprint clear and unit link, used only when the cell or the
///        occupy code changes
/// @quirk The footprint shift wraps. A footprint of -32768 shifts away to zero.
/// @quirk The link runs before the position-written bit is set.
void sim_move_unit_cell(
    KingdomsUnit& unit,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    uint32_t occupy,
    const CellMoveHooks& hooks
);

/// Names of the path routines declared here that have no body yet.
///
/// @return those names; every routine here has a body, so the list is empty
[[nodiscard]] std::span<const std::string_view> path_not_implemented() noexcept;

} // namespace oa::kingdoms::sim::map
