// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight disks, free cells, typed field text, and the lists a map load builds.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/packed_pair.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::tick {
struct EffectSlot;
}

namespace oa::kingdoms::sim::map {

/// Names of this unit that have no body yet.
///
/// @return the names; every routine of this unit has a body
[[nodiscard]] std::span<const std::string_view> area_not_implemented() noexcept;

/// How many map names one list holds.
///
/// Nothing in the program caps either name list. This unit's two arrays hold
/// 256 names, and that capacity is passed to the list hook before it writes.
/// A count above 256 ends the program. The lists are built when a map is
/// opened, not stored in a shipped file, so no file was measured.
inline constexpr int32_t map_name_limit = 256;

/// How many area records one load keeps, including the Anywhere record.
///
/// Nothing in the program caps the area list. Anywhere is one record, then
/// the file's areas. The largest run recorded for this load is 2. The store
/// holds 32, a margin of 30. Shipped scenario archives were not unpacked.
inline constexpr int32_t area_record_limit = 32;

/// How many kept pairs one load hands to the pack hook.
///
/// Nothing in the program caps the kept-pair list. The largest run recorded
/// for this load is 2. The store holds 32, a margin of 30. Shipped scenario
/// archives were not unpacked.
inline constexpr int32_t area_pair_limit = 32;

/// How many 324-byte entries one side of a kept pair holds.
///
/// Nothing in the program caps a run of entries. The longest run in a shipped
/// scenario is the 11 actions of one rule of Frey River Plain. The store holds
/// 16, a margin of 5.
inline constexpr int32_t area_entry_limit = 16;

/// How many load records one caller holds.
///
/// One record is appended for each seat that loads. The match walks ten seats
/// (OA_KINGDOMS_PLAYER_COUNT). The program's list grows without a smaller cap,
/// so the store holds one record per seat.
inline constexpr int32_t seat_record_limit = 10;

/// How many five-byte notes one load record holds.
///
/// Nothing in the program caps the note list. The load appends one note, and a
/// rule adds one only for a code the list does not hold. A code is one byte, so
/// the store holds one note for each.
inline constexpr int32_t seat_note_limit = 256;

/// How many nine-byte counters one load record holds.
///
/// Nothing in the program caps the counter list. A rule adds a counter only for
/// a number the list does not hold, and each action names one number, so the
/// store holds one counter for each action a seat can keep.
inline constexpr int32_t seat_counter_limit = area_pair_limit * area_entry_limit;

/// Slots of two lists built with the load record. The setup walks ten.
inline constexpr int32_t member_slot_count = 10;

/// Bytes of one area or free-cell window. The four cell edges are the last four words.
inline constexpr std::size_t area_record_bytes = 0x110;

/// Bytes of one typed-field input.
inline constexpr std::size_t typed_input_bytes = 0x144;

/// Bytes copied out of a typed field.
inline constexpr std::size_t typed_field_bytes = 0x57;

/// Bytes of one file entry: a dword and five 64-byte parts.
inline constexpr std::size_t area_entry_bytes = 0x144;

/// One area record, also the window a free-cell search reads.
///
/// The name occupies the first 256 bytes. x0, z0, x1 and z1 are the last four
/// words. A free-cell search reads only those four. A name search compares
/// the leading C string.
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

/// One 324-byte entry read from a group pair and kept for the pack hook.
struct AreaEntry {
    int32_t head{};
    uint8_t parts[5][0x40]{};
};

OA_ASSERT_SIZE(AreaEntry, area_entry_bytes);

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

/// Three words of a list. Zero means the list is empty.
struct ListWords {
    int32_t begin{};
    int32_t end{};
    int32_t cap{};
};

/// Tag and three words of one list.
///
/// The setup leaves `tag` unset. This store writes 0. A host address is never
/// stored in a record.
struct ListHeader {
    uint8_t tag{};
    uint8_t pad[3]{};
    ListWords words{};
};

OA_ASSERT_SIZE(ListHeader, 16);

/// One of the ten slots. Each holds two lists. The tags are left unset by
/// the setup; this store writes 0.
struct MemberSlot {
    uint8_t tag{};
    uint8_t pad[3]{};
    ListWords first{};
    uint8_t tag_b{};
    uint8_t pad_b[3]{};
    ListWords second{};
};

OA_ASSERT_SIZE(MemberSlot, 0x20);

/// The 392-byte load record: a seat, four lists, and ten slots of two lists.
struct AreaLoadHeader {
    int32_t seat{};
    uint8_t starting{}; ///< set while the rules run for the first time
    uint8_t pad_after_starting[3]{};
    ListHeader areas{};
    ListHeader pairs{};
    ListHeader nines{};
    ListHeader notes{};
    MemberSlot slots[member_slot_count]{};
};

OA_ASSERT_SIZE(AreaLoadHeader, 0x188);

/// Five bytes stored for one seat: a code, then a word.
struct SeatNote {
    uint8_t code{};
    int32_t value{};
};

OA_ASSERT_SIZE(SeatNote, 5);

/// A numbered counter the rules set. It moves by one each second.
struct SeatCounter {
    int32_t number{};
    uint8_t counts_up{}; ///< zero counts down
    int32_t value{};
};

OA_ASSERT_SIZE(SeatCounter, 9);
OA_ASSERT_OFFSET(SeatCounter, counts_up, 4);
OA_ASSERT_OFFSET(SeatCounter, value, 5);

#pragma pack(pop)

/// One load record. The 392-byte header is the record the program appends.
/// The areas, packed pairs, notes and counters it appends to sit in the stores
/// after that header. The ten slots are headers only.
struct AreaLoadRecord {
    AreaLoadHeader head{};
    AreaRecord areas[area_record_limit]{};
    int32_t area_count{};
    PackedPair packed[area_pair_limit]{};
    int32_t packed_count{};
    SeatNote notes[seat_note_limit]{};
    int32_t note_count{};
    SeatCounter counters[seat_counter_limit]{};
    int32_t counter_count{};
};

OA_ASSERT_OFFSET(AreaLoadRecord, areas, 0x188);

/// A kept group pair, including every 324-byte entry read for it.
///
/// `tag` and `tag_b` are the high byte of the seat group plus one. The pack
/// hook receives this pair.
struct KeptPair {
    uint8_t tag{};
    uint8_t pad[3]{};
    int32_t first_count{};
    AreaEntry first[area_entry_limit]{};
    uint8_t tag_b{};
    uint8_t pad_b[3]{};
    int32_t second_count{};
    AreaEntry second[area_entry_limit]{};
};

/// The effect object marked when the stamped seat is the periodic seat.
///
/// A null function ends the program on that path. The stamp stores 1 in the
/// returned object's mark byte.
struct SightHooks {
    void* context{};
    oa::kingdoms::sim::core::tick::EffectSlot* (*effect_object)(void* context){};
};

/// Lists of map names, the open of the first name, and the release of each name.
///
/// `list_map_files` fills both lists and does not itself open a map. `capacity`
/// is how many names each array can hold; the hook must not write past it.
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
        int32_t* second_count,
        int32_t capacity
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
/// reached. `read_file` writes `size` bytes at `dest`. `pack_rule` reads the
/// kept pair, entries included, and writes one 33-byte packed pair.
struct AreaHooks {
    void* context{};
    uint32_t (*find_unit_type)(void* context, const char* name){};
    void* (*open_file)(void* context, const char* path){};
    void (*read_file)(void* context, void* file, void* dest, int32_t size){};
    void (*close_file)(void* context, void* file){};
    int32_t (*tell_file)(void* context, void* file){};
    void (*seek_file)(void* context, void* file, int32_t position){};
    void (*pack_rule)(void* context, PackedPair* out, const KeptPair* kept){};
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
/// `colorlogos_tail` is the word released before those slots. The allocation
/// behind it is not one this record owns, so the stored word is left as it
/// stands and is not cleared. `effects` is the list walked and then dropped.
/// The three picture rows are released in the order rows_full, rows_partial,
/// rows_free.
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

/// Reports whether the first byte is a space.
///
/// @param text the byte that is tested; the following bytes are not read
/// @return 1 when the byte is 0x20, otherwise 0
[[nodiscard]] int32_t is_space(const char* text) noexcept;

/// Returns the index of the first area whose leading name matches.
///
/// The compare is the whole of both names, folding A through Z, and it stops
/// at the first empty byte. An empty name matches an empty name. Comparing
/// the longer length and stopping at that empty byte is equal exactly when
/// the whole names are: a name that only begins with the other does not match.
///
/// @param records the areas, or null when the list is absent
/// @param count how many records `records` holds
/// @param name the name to find
/// @return the first index, or -1 when the list is absent, `count` is not
///         positive, or no name matches
[[nodiscard]] int32_t
find_record_by_name(const AreaRecord* records, int32_t count, const char* name) noexcept;

/// Paints or clears one sight disk on the unit's own sight.
///
/// A live disk asked to paint, or a clear disk asked to clear, changes
/// nothing. Otherwise each covered cell gains or loses one on the seat's
/// line-of-sight byte. Cells within one step of the centre are always
/// covered. Farther cells are covered when the height difference, scaled by
/// the sight distance over the extent, reaches them. The seat bit is merged
/// into the sight words only when `mark` is not zero. The periodic seat also
/// marks its effect object. `height_bytes` is the buffer `game.height_bytes`
/// refers to, two bytes per cell, `game.height_columns` of them per row.
///
/// @param sight the unit's sight; live becomes `apply` when the call does not return early
/// @param player the seat whose line-of-sight bytes and index are used
/// @param los_bytes the seat's per-cell bytes; the pitch is `player.los_pitch`
/// @param game the match whose map size, height counts and periodic seat are read
/// @param sight_words the sight-word grid, one word per cell of the half map
/// @param height_bytes two height bytes per cell, or null when the disk never reads them
/// @param apply 0 clears, any other value paints and is stored in live
/// @param mark when not zero, the seat bit is merged into each painted sight word
/// @param hooks the effect object used for the periodic seat
void stamp_sight_disk(
    KingdomsSight& sight,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    uint16_t* sight_words,
    const uint8_t* height_bytes,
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
/// @param sight the unit's sight, including the copied position
/// @param player the seat passed to the stamp
/// @param los_bytes the seat's per-cell bytes
/// @param game the match
/// @param settings line of sight and mapping; a null settings pointer is not used
/// @param sight_words the sight-word grid
/// @param height_bytes the height bytes, two per cell
/// @param hooks the effect object used while clearing or painting
void refresh_sight_disk(
    KingdomsSight& sight,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    uint16_t* sight_words,
    const uint8_t* height_bytes,
    const SightHooks& hooks
) noexcept;

/// Copies the unit position onto its sight and lifts that copy above the sea.
///
/// The unit's own position is left as it stands. The copied vertical position
/// is raised to one level above the sea when it is below that, and that is
/// the only place the copy is written. The sight disk is then refreshed.
///
/// @param unit the unit whose position is copied onto `unit.sight`
/// @param player the seat passed to the refresh
/// @param los_bytes the seat's per-cell bytes
/// @param game the match, including the sea level
/// @param settings line of sight and mapping
/// @param sight_words the sight-word grid
/// @param height_bytes the height bytes
/// @param hooks the effect object used by the refresh
void clamp_height_above_sea(
    KingdomsUnit& unit,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    uint16_t* sight_words,
    const uint8_t* height_bytes,
    const SightHooks& hooks
) noexcept;

/// Opens the first name of the second map list, then releases both lists.
///
/// @param hooks the list, the open, and the text release
void open_first_listed_map(const MapListHooks& hooks) noexcept;

/// Releases every buffer a load record owns, last slot first.
///
/// Each of the ten slots drops both of its list words. The note list, the
/// nine-byte list, both list words of each packed pair, the pair list and the
/// area list follow. The tags and the bytes between those words are left as
/// they stand. Area and note bytes already stored are left in place;
/// `area_count` and `packed_count` become 0.
///
/// @param record the load record
void release_member_buffers(AreaLoadRecord& record) noexcept;

/// Decodes one typed field into the 0x57-byte head.
///
/// "All Players" is recognised by comparing the whole name. A compare that
/// stops at the first zero byte is equal exactly when the whole names are,
/// so a longer name that only begins with those eleven letters does not match.
/// A number that is not that name is parsed at the eleventh byte and then
/// reduced by one.
///
/// @param records the areas consulted by the name cases
/// @param count how many records `records` holds
/// @param[out] out the decoded head; words the case does not write are 0
/// @param in the typed input
/// @param hooks `find_unit_type` for the cases that name a unit
void decode_typed_fields(
    const AreaRecord* records,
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
/// of the window. The centre subtracts the edges as unsigned values and then
/// halves that difference as signed, so a window whose far edge wraps still
/// reaches the centre. The position is written with a vertical value of 0,
/// then passed to map_snap_immobile_to_cell for the height of a structure.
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
/// @param unit_count one past the last index the caller counts. The program's
///        bound is inclusive: a unit at the end of the array is read. Passing
///        one past that last index makes `id >= unit_count` the same test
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

/// Reads an area file and appends one load record.
///
/// A file that does not open leaves every record alone. A leading float of 1
/// is accepted, and so is a value that is not a number. Any other value
/// closes the file and returns. Two counted
/// tables are skipped. Every 324-byte entry of each pair is kept. Pairs whose
/// group is 0 or one past `group_seat` are handed to the pack hook. Anywhere
/// is stored first, then the file's areas, on the record that is appended.
/// Each kept pair becomes one 33-byte packed pair on that record, and a note
/// of code 0x73 is stored with `player_mark`. The scratch record is then
/// released. `player_mark` is the last byte before the colour on the seat's
/// player info. The owner of KingdomsPlayerInfo is asked to name that byte;
/// until then the load takes it as this argument.
///
/// @param path the file name; the load passes it to `open_file`
/// @param group_seat a group whose index is 0 or this value plus one is kept
/// @param seat_index stored on the new record
/// @param player_mark stored with the 0x73 note; the last byte before the colour
/// @param game the match whose map size sizes the Anywhere window
/// @param records the load records
/// @param[in,out] record_count how many of `records` are in use
/// @param hooks the file and the pack
void load_areas(
    const char* path,
    int32_t group_seat,
    int32_t seat_index,
    uint8_t player_mark,
    const KingdomsGame& game,
    AreaLoadRecord* records,
    int32_t& record_count,
    const AreaHooks& hooks
) noexcept;

/// Releases the pictures and tables a loaded map owns.
///
/// @param game the match; the named picture fields are released by address
/// @param[in,out] pictures the unnamed tables; counts are cleared. The
///        colour-logo tail is left as it stands
/// @param hooks the surface, the effect, and the picture releases
void release_loaded_maps(
    KingdomsGame& game, LoadedPictures& pictures, const LoadedMapHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::map
