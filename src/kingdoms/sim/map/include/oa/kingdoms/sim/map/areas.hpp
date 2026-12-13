// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight disks, free cells, typed field text, and the lists a map load builds.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {

/// Names of this unit that have no body yet.
///
/// @return the names; every routine of this unit has a body
[[nodiscard]] std::span<const std::string_view> area_not_implemented() noexcept;

/// How many map names one list holds. A further name ends the program.
inline constexpr int32_t map_name_limit = 256;

/// How many area records one load keeps, including the Anywhere record.
inline constexpr int32_t area_record_limit = 32;

/// How many group pairs one load keeps.
inline constexpr int32_t area_pair_limit = 32;

/// How many seat records one map source holds.
inline constexpr int32_t seat_record_limit = 8;

/// How many five-byte notes one seat record holds.
inline constexpr int32_t seat_note_limit = 4;

/// Member slots released together.
inline constexpr int32_t member_slot_count = 10;

/// Bytes of one named record. The name is the leading C string.
inline constexpr std::size_t name_record_bytes = 0x110;

/// Bytes of one area or free-cell window. The four cell edges are the last four words.
inline constexpr std::size_t area_record_bytes = 0x110;

/// Bytes of one typed-field input.
inline constexpr std::size_t typed_input_bytes = 0x144;

/// Bytes copied out of a typed field.
inline constexpr std::size_t typed_field_bytes = 0x57;

/// Bytes of one member record whose two buffer triples are released.
inline constexpr std::size_t member_record_bytes = 0x21;

/// Bytes of one text blob read for a group item: a four-byte head and five 64-byte parts.
inline constexpr std::size_t area_blob_bytes = 0x144;

/// Bytes of one kept group pair.
inline constexpr std::size_t area_pair_bytes = 0x20;

/// One named record. Only the leading C string is compared.
struct NameRecord {
    char name[name_record_bytes]{};
};

OA_ASSERT_SIZE(NameRecord, name_record_bytes);

/// One area record, also the window a free-cell search reads.
///
/// The name occupies the first 256 bytes. x0, z0, x1 and z1 are the last four
/// words. A free-cell search reads only those four.
struct AreaRecord {
    char name[0x100]{};
    int32_t x0{};
    int32_t z0{};
    int32_t x1{};
    int32_t z1{};
};

OA_ASSERT_SIZE(AreaRecord, area_record_bytes);
OA_ASSERT_OFFSET(AreaRecord, x0, 0x100);
OA_ASSERT_OFFSET(AreaRecord, z0, 0x104);
OA_ASSERT_OFFSET(AreaRecord, x1, 0x108);
OA_ASSERT_OFFSET(AreaRecord, z1, 0x10c);

/// One typed-field input. The first word selects the case. The rest is text and bytes.
struct TypedInput {
    int32_t type{};
    uint8_t rest[typed_input_bytes - sizeof(int32_t)]{};
};

OA_ASSERT_SIZE(TypedInput, typed_input_bytes);

#pragma pack(push, 1)

/// The decoded head of one typed field.
///
/// Unset words are 0. A text case writes at `text` and, when the text is
/// longer than the 64-byte gap, continues into the words that follow it.
struct TypedField {
    int32_t type{};
    int32_t first{};
    int32_t second{};
    uint8_t mark{};
    char text[64]{};
    uint16_t type_word{};
    int32_t name_index{};
    int32_t name_index_b{};
};

OA_ASSERT_SIZE(TypedField, typed_field_bytes);
OA_ASSERT_OFFSET(TypedField, first, 0x4);
OA_ASSERT_OFFSET(TypedField, second, 0x8);
OA_ASSERT_OFFSET(TypedField, mark, 0xc);
OA_ASSERT_OFFSET(TypedField, text, 0xd);
OA_ASSERT_OFFSET(TypedField, type_word, 0x4d);
OA_ASSERT_OFFSET(TypedField, name_index, 0x4f);
OA_ASSERT_OFFSET(TypedField, name_index_b, 0x53);

/// The sight record a disk is stamped from.
///
/// This is the sight stored on a unit. The cell, the height, the extent and
/// the live byte are still unnamed on that record, so the disk is passed
/// beside the unit. The position copy is the same three words the unit stores.
struct LosDisk {
    uint8_t carried[8]{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    int16_t cell_x{};
    int16_t cell_z{};
    int32_t height{};
    int16_t sight_distance{};
    uint8_t extent{};
    uint8_t live{};
};

OA_ASSERT_SIZE(LosDisk, 0x20);
OA_ASSERT_OFFSET(LosDisk, pos_x, 0x8);
OA_ASSERT_OFFSET(LosDisk, pos_y, 0xc);
OA_ASSERT_OFFSET(LosDisk, pos_z, 0x10);
OA_ASSERT_OFFSET(LosDisk, cell_x, 0x14);
OA_ASSERT_OFFSET(LosDisk, cell_z, 0x16);
OA_ASSERT_OFFSET(LosDisk, height, 0x18);
OA_ASSERT_OFFSET(LosDisk, sight_distance, 0x1c);
OA_ASSERT_OFFSET(LosDisk, extent, 0x1e);
OA_ASSERT_OFFSET(LosDisk, live, 0x1f);

/// Three words of a buffer list. Zero means the list is empty.
struct BufferTriple {
    int32_t begin{};
    int32_t end{};
    int32_t cap{};
};

/// One of the ten slots released with a member buffer.
struct MemberSlot {
    uint8_t tag{};
    uint8_t pad[3]{};
    BufferTriple first{};
    uint8_t tag_b{};
    uint8_t pad_b[3]{};
    BufferTriple second{};
};

OA_ASSERT_SIZE(MemberSlot, 0x20);

/// One walked member. The two triples sit at byte 5 and byte 0x15.
struct MemberRecord {
    uint8_t head[5]{};
    BufferTriple low{};
    uint8_t gap[4]{};
    BufferTriple high{};
};

OA_ASSERT_SIZE(MemberRecord, member_record_bytes);
OA_ASSERT_OFFSET(MemberRecord, low, 0x5);
OA_ASSERT_OFFSET(MemberRecord, high, 0x15);

/// Five bytes stored for one seat: a code, then a word.
struct SeatNote {
    uint8_t code{};
    int32_t value{};
};

OA_ASSERT_SIZE(SeatNote, 5);

#pragma pack(pop)

/// Two height bytes per cell. `columns` is also the column count of the grid
/// a refreshed disk must lie inside, and `rows` is the row count.
struct HeightGrid {
    const uint8_t* bytes{};
    int32_t columns{};
    int32_t rows{};
};

/// The effect object marked when the stamped seat is the periodic seat.
///
/// A null function ends the program on that path. The disk stores 1 in the
/// returned object's mark byte.
struct SightHooks {
    void* context{};
    uint8_t* (*effect_object)(void* context){};
};

/// Lists of map names, the open of the first name, and the release of each name.
///
/// `list_map_files` fills both lists and does not itself open a map.
/// `open_listed_map` receives the first name of the second list. A null
/// function ends the program when that call is reached.
/// `release_shared_text` is called with the address of each name slot, second
/// list then first list. It may release the text; the list is then dropped.
struct MapListHooks {
    void* context{};
    void (*list_map_files)(
        void* context,
        const char** first,
        int32_t* first_count,
        const char** second,
        int32_t* second_count
    ){};
    void (*open_listed_map)(void* context, const char* name){};
    void (*release_shared_text)(void* context, const char** slot){};
};

/// The unit-type word and the file calls a map load uses.
///
/// `find_unit_type` returns the low 16 bits of the type word; a missing name
/// returns 0. The file calls ignore their result except `open_file`, whose
/// zero result means the load stops, and `tell_file`, whose result is the
/// absolute position. A null function ends the program when the call is
/// reached. `read_file` writes `size` bytes at `dest`.
struct AreaHooks {
    void* context{};
    uint32_t (*find_unit_type)(void* context, const char* name){};
    void* (*open_file)(void* context, const char* path){};
    void (*read_file)(void* context, void* file, void* dest, int32_t size){};
    void (*close_file)(void* context, void* file){};
    int32_t (*tell_file)(void* context, void* file){};
    void (*seek_file)(void* context, void* file, int32_t position){};
    /// Rewrites `pair` from `kept`. Both are area_pair_bytes long.
    void (*pack_rule)(void* context, uint8_t* pair, const uint8_t* kept){};
};

/// One picture body. `slots` holds `slot_count` pointers when that count is
/// positive, and at least the first pointer when the body is dropped.
struct PictureBody {
    int16_t slot_count{};
    void* extra{};
    void** slots{};
};

/// One picture-table row. The body pointer is the only word the release reads.
struct PictureRow {
    PictureBody* body{};
};

/// Picture tables and surface slots that sit in unnamed bytes of the match.
///
/// The four surface words are the slots released before the weapon pictures.
/// `colorlogos_tail` is the word released before those slots. `effects` is the
/// list walked and then dropped. The three picture rows are released in the
/// order rows_full, rows_partial, rows_free.
struct LoadedPictures {
    void* colorlogos_tail{};
    oa_ref32 surface_slot[4]{};
    void** effects{};
    int32_t effect_count{};
    PictureRow* rows_full{};
    int32_t rows_full_count{};
    PictureRow* rows_partial{};
    int32_t rows_partial_count{};
    PictureRow* rows_free{};
    int32_t rows_free_count{};
};

/// Surface and picture releases used while a loaded map is dropped.
///
/// `lock_surfaces` returns the lock. `open_surface` is called on that lock and
/// returns the surface. `unlock_surfaces` is called on a second lock.
/// `release_slot` takes one field address; `kind` is 0 for the eight early
/// fields and 1 for the four pictures. `release_render` receives the render
/// object four bytes after `extra`. A null function ends the program when
/// the call is reached.
struct LoadedMapHooks {
    void* context{};
    void* (*lock_surfaces)(void* context){};
    void* (*open_surface)(void* context, void* lock){};
    void (*unlock_surfaces)(void* context, void* lock){};
    void (*destroy_effect)(void* context, void* effect){};
    void (*release_def)(void* context, void* def){};
    void (*release_render)(void* context, void* extra_plus_4){};
    void (*release_slot)(void* context, void* surface, void* field, int32_t kind){};
};

/// Member buffers a load builds on the stack and then releases.
struct MemberBuffers {
    uint8_t tag_areas{};
    BufferTriple areas{};
    uint8_t tag_records{};
    MemberRecord* records{};
    int32_t record_count{};
    uint8_t tag_mid{};
    BufferTriple mid{};
    uint8_t tag_high{};
    BufferTriple high{};
    MemberSlot slots[member_slot_count]{};
    AreaRecord area_items[area_record_limit]{};
    int32_t area_count{};
};

/// One seat record appended by a map load.
struct SeatRecord {
    int32_t seat{};
    uint8_t nested[area_pair_limit][area_pair_bytes]{};
    int32_t nested_count{};
    SeatNote notes[seat_note_limit]{};
    int32_t note_count{};
};

/// Reports whether the first byte is a space.
///
/// @param text the byte that is tested; the following bytes are not read
/// @return 1 when the byte is 0x20, otherwise 0
[[nodiscard]] int32_t is_space(const char* text) noexcept;

/// Returns the index of the record whose leading name matches.
///
/// The compare walks the longer of the two lengths, folds A through Z, and
/// stops at the first empty byte. An empty name matches an empty name.
///
/// @param records the records, or null when the list is absent
/// @param count how many records `records` holds
/// @param name the name to find
/// @return the index, or -1 when the list is absent, `count` is not positive,
///         or no name matches
[[nodiscard]] int32_t
find_record_by_name(const NameRecord* records, int32_t count, const char* name) noexcept;

/// Paints or clears one sight disk.
///
/// A live disk asked to paint, or a clear disk asked to clear, changes
/// nothing. Otherwise each covered cell gains or loses one on the seat's
/// line-of-sight byte. Cells within one step of the centre are always
/// covered. Farther cells are covered when the height difference, scaled by
/// the sight distance over the extent, reaches them. The seat bit is merged
/// into the sight words only when `mark` is not zero. The periodic seat also
/// marks its effect object.
///
/// @param disk the sight being stamped; live becomes `apply` when the call does not return early
/// @param player the seat whose line-of-sight bytes and index are used
/// @param los_bytes the seat's per-cell bytes; the pitch is `player.los_pitch`
/// @param game the match whose map size and periodic seat are read
/// @param sight_words the sight-word grid, one word per cell of the half map
/// @param heights the two height bytes per cell
/// @param apply 0 clears, any other value paints
/// @param mark when not zero, the seat bit is merged into each painted sight word
/// @param hooks the effect object used for the periodic seat
void stamp_sight_disk(
    LosDisk& disk,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    uint16_t* sight_words,
    const HeightGrid& heights,
    uint8_t apply,
    uint8_t mark,
    const SightHooks& hooks
) noexcept;

/// Stores a new cell and height, clearing the old disk when either moved.
///
/// The cell is the integer half of the copied position, divided by 32 toward
/// zero. The height is that integer half of the vertical position plus the
/// extent. A height change of 5 or less, with the same cell, leaves the disk
/// alone. A live disk, or a match with line of sight on, is cleared first.
/// The new disk is painted only when the cell lies inside the height grid.
///
/// @param disk the sight, including the copied position
/// @param player the seat passed to the stamp
/// @param los_bytes the seat's per-cell bytes
/// @param game the match
/// @param settings line of sight and mapping; a null settings pointer is not used
/// @param sight_words the sight-word grid
/// @param heights the height grid and its size
/// @param hooks the effect object used while clearing or painting
void refresh_sight_disk(
    LosDisk& disk,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    uint16_t* sight_words,
    const HeightGrid& heights,
    const SightHooks& hooks
) noexcept;

/// Copies the unit position onto the sight and lifts the copy above the sea.
///
/// The unit's own position is left as it stands. The copied vertical position
/// is raised to one level above the sea when it is below that. The sight disk
/// is then refreshed.
///
/// @param unit the unit whose position is copied
/// @param disk the sight that receives the copy and is refreshed
/// @param player the seat passed to the refresh
/// @param los_bytes the seat's per-cell bytes
/// @param game the match, including the sea level
/// @param settings line of sight and mapping
/// @param sight_words the sight-word grid
/// @param heights the height grid
/// @param hooks the effect object used by the refresh
void clamp_height_above_sea(
    KingdomsUnit& unit,
    LosDisk& disk,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    uint16_t* sight_words,
    const HeightGrid& heights,
    const SightHooks& hooks
) noexcept;

/// Opens the first name of the second map list, then releases both lists.
///
/// @param hooks the list, the open, and the text release
void open_first_listed_map(const MapListHooks& hooks) noexcept;

/// Releases every buffer a member record owns, last slot first.
///
/// Each of the ten slots drops both of its triples. The high triple, the mid
/// triple, both triples of each walked record, the record list and the area
/// triple follow. The tags and the bytes between those triples are left as
/// they stand. Payload bytes already stored in `area_items` are left in
/// place; `area_count` becomes 0.
///
/// @param buffers the buffers
void release_member_buffers(MemberBuffers& buffers) noexcept;

/// Decodes one typed field into the 0x57-byte head.
///
/// @param records the name list consulted by the name cases
/// @param count how many records `records` holds
/// @param[out] out the decoded head; words the case does not write are 0
/// @param in the typed input
/// @param hooks `find_unit_type` for the cases that name a unit
void decode_typed_fields(
    const NameRecord* records,
    int32_t count,
    TypedField& out,
    const TypedInput& in,
    const AreaHooks& hooks
) noexcept;

/// Writes the world position of a free cell inside a window.
///
/// A null window or a null definition writes three zeros. A cell whose plot
/// is out of the map, whose ground id is 0, or whose unit is missing or not
/// alive is free. The scan walks z outside x. A finished scan uses the centre
/// of the window. The position is written with a vertical value of 0, then
/// passed to map_snap_immobile_to_cell. That call ends the program until the
/// footprint snap has a body, so the written position is not returned.
///
/// @param[out] pos_x horizontal result, in 16.16 world units
/// @param[out] pos_y vertical result; the search stores 0 before the snap
/// @param[out] pos_z depth result
/// @param window the cell window, or null
/// @param def the definition whose footprint is applied, or null
/// @param game the match whose map size is read
/// @param plots the plot grid, row by row, `game.map_tiles_x` plots per row
/// @param units the unit array the ground id indexes; a null array makes every
///        nonzero id free
/// @param unit_count how many units `units` holds
/// @param hooks the footprint height
void find_free_cell(
    int32_t& pos_x,
    int32_t& pos_y,
    int32_t& pos_z,
    const AreaRecord* window,
    const KingdomsUnitDef* def,
    const KingdomsGame& game,
    const MapPlot* plots,
    const KingdomsUnit* units,
    int32_t unit_count,
    const CellHeightHooks& hooks
) noexcept;

/// Reads an area section and attaches it to one seat.
///
/// A file that does not open leaves every record alone. A leading float other
/// than 1 closes the file and returns. Two counted tables are skipped, then
/// the groups, an Anywhere window, and the area records are read. The seat
/// index is stored on a new seat record, each kept group is packed into that
/// record, and a note of code 0x73 is stored with `player_mark`. The scratch
/// buffers are then released.
///
/// @param path the file name; the load passes it to `open_file`
/// @param group_seat a group whose index is 0 or this value plus one is kept
/// @param seat_index stored on the new seat record
/// @param player_mark stored with the 0x73 note
/// @param game the match whose map size sizes the Anywhere window
/// @param[in,out] scratch the stack buffers; filled, then released
/// @param[in,out] seats the seat records
/// @param[in,out] seat_count how many of `seats` are in use
/// @param hooks the file, the pack, and the member release
void load_areas(
    const char* path,
    int32_t group_seat,
    int32_t seat_index,
    uint8_t player_mark,
    const KingdomsGame& game,
    MemberBuffers& scratch,
    SeatRecord* seats,
    int32_t& seat_count,
    const AreaHooks& hooks
) noexcept;

/// Releases the pictures and tables a loaded map owns.
///
/// @param game the match; the named picture fields are released by address
/// @param[in,out] pictures the unnamed tables; counts are cleared
/// @param hooks the surface, the effect, and the picture releases
void release_loaded_maps(
    KingdomsGame& game, LoadedPictures& pictures, const LoadedMapHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::map
