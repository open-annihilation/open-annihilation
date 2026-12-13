// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path marks, step octants, the open-list sift, held calls, bounded word
// lists, a clock-padded tail, a weighted named sound and moving a unit cell.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::audio::sound {
struct SoundPlace;
struct SoundPlayback;
} // namespace oa::kingdoms::audio::sound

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
/// and anything past the key, are not read here. The node's full layout belongs
/// to the path search's records, so no size is stated here.
struct PathHeapNode {
    int32_t index{};
    uint8_t unread[8]{};
    int32_t key{};
};

OA_ASSERT_OFFSET(PathHeapNode, index, 0);
OA_ASSERT_OFFSET(PathHeapNode, key, 0xc);

/// Words the owner stores. The count is how many are in use.
///
/// The count is bounded by the match's definition count: the one routine that
/// sizes these lists sets every one of them to that count, and nothing else
/// changes their size. The owner gives at least that capacity.
struct DwordWords {
    uint32_t* words{};
    int32_t count{};
    int32_t capacity{};
};

/// Bytes the owner stores. The count is how many are in use.
///
/// The count is bounded by the match's definition count: the one routine that
/// sizes these lists sets every one of them to that count, and nothing else
/// changes their size. The owner gives at least that capacity.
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

/// One weighted choice: a clip name until it is resolved, then a sound-table index.
struct SoundChoice {
    /// Clip name, or null. Cleared once the index is stored, and a null name
    /// skips resolving.
    ///
    /// The row table's owner holds the text for as long as the table lives.
    /// The match keeps no copy that this routine could free, so storing the
    /// index and clearing the field is all that happens to the name here.
    const char* clip{};

    /// Sound-table index played for this choice.
    int32_t sound_index{};
};

/// One named row of choices. The first two members are the pick's weight
/// count and weight total, in that order.
struct SoundRow {
    int32_t weight_count{};
    float weight_total{};
    const char* name{};
    const float* weights{};
    SoundChoice* choices{};
};

/// Rows of one sound group. The program's record is twelve bytes: a word
/// that is not read, the row count, then the rows.
struct SoundGroup {
    uint32_t unread{};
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
    /// The simulation core binds this with its weighted pick. The first eight
    /// bytes of the row are that routine's weight count and total, and the
    /// weights follow in the row's weight list. It returns one before the count
    /// when the count is not positive.
    int32_t (*pick)(void* context, const SoundRow* row){};

    /// Sound-table index for a clip name.
    ///
    /// The routine passes a null first text and the clip name second. A null
    /// first text means the second is looked up in the match's sound keys.
    int32_t (*resolve_clip)(void* context, const char* first, const char* second){};

    /// Plays the sound-table index at the priority and position.
    ///
    /// The module that owns sound binds this with its positional play, and
    /// passes the playback record on to it. The play's return is not used.
    void (*play_at_position)(
        void* context,
        int32_t sound_index,
        int32_t priority,
        const audio::sound::SoundPlace& place,
        const audio::sound::SoundPlayback& playback
    ){};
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
/// The shared search heap, which both games use, replaces this routine. The
/// node's size belongs to the path search's records, so none is stated here.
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

/// Plays the named row of a sound group at a position.
///
/// A group of -1 returns without reading the table. Otherwise the group's
/// rows are searched for `name`, two bytes at a time, and a miss uses the
/// first row. A null name keeps the first row and does not compare. The pick
/// chooses a choice on that row. A choice that still has a clip name is
/// resolved, the sound index is stored and the name is cleared. The index is
/// then played at the priority and position, including an index of 0 and a
/// choice that was already resolved.
///
/// @param group group index, or -1 to play nothing
/// @param name row name; null keeps the first row
/// @param priority priority the play is given; the one caller passes 4
/// @param place world position the sound is played at
/// @param groups group table; not read when `group` is -1
/// @param hooks pick, resolve and play
/// @param playback match state passed on to the play
void sim_play_weighted_named_sound(
    int32_t group,
    const char* name,
    int32_t priority,
    const audio::sound::SoundPlace& place,
    const SoundGroup* groups,
    const WeightedSoundHooks& hooks,
    const audio::sound::SoundPlayback& playback
);

/// Stores a unit's position, and moves its cell when the cell or occupy code changes.
///
/// The cell is the position minus the footprint shifted up by 19 bits, plus
/// half a cell, shifted down by 20, kept to sixteen bits. The footprint is a
/// signed cell count. The occupy argument is compared whole against the low
/// two flag bits. When the cell and those bits already match, only the
/// position is written. Otherwise the footprint ids are cleared, then the
/// position, the cell and the low two occupy bits are written on the flags the
/// clear left, then the unit is linked. Either way the position-written bit is
/// set afterwards, on the flags the link left, so the link sees the flags
/// without that bit.
///
/// @param unit unit whose position, cell, footprint and flags are updated
/// @param pos_x world x, in 16.16
/// @param pos_y world y, in 16.16
/// @param pos_z world z, in 16.16
/// @param occupy occupy code; bits above the low two force a move and are not stored
/// @param world plots and the match the footprint routines read
/// @param hooks calls the footprint routines make; used only when the cell or
///        the occupy code changes
/// @quirk The footprint shift wraps. A footprint of -32768 shifts away to zero.
/// @quirk The link runs before the position-written bit is set.
void sim_move_unit_cell(
    KingdomsUnit& unit,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    uint32_t occupy,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Names of the path routines declared here that have no body yet.
///
/// @return those names; every routine here has a body, so the list is empty
[[nodiscard]] std::span<const std::string_view> path_not_implemented() noexcept;

} // namespace oa::kingdoms::sim::map
