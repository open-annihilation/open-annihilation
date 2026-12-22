// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Units gathered near a point, the build drawn from that picture, and the cell class.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

struct ActivateGate;
struct ActivateReadiness;

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> nearby_units_not_implemented = {};

/// Seats that keep a picture. Seat 0 is the first.
inline constexpr int32_t k_seat_count = 10;

/// Most unit pointers one gather holds.
///
/// The pool is `units_per_player` slots for each of the ten seats, plus the spare slot.
/// `units_per_player` is at most `OA_KINGDOMS_UNIT_MODULUS_MAX`, so a list never needs more
/// than that pool. A full list ends the program and names the list.
inline constexpr int32_t k_nearby_unit_limit =
    OA_KINGDOMS_PLAYER_COUNT * OA_KINGDOMS_UNIT_MODULUS_MAX + 1;

/// World position. x, then height, then z, each in 16.16.
using WorldPoint = oa::kingdoms::sim::map::CellPoint;

/// Unit pointers a gather appends. The caller owns `units`. A null pointer or a count past
/// the capacity is empty only when the count is zero; a full list ends the program.
struct NearbyUnitList {
    KingdomsUnit** units{};
    int32_t count{};
    int32_t capacity{};
};

/// One seat's picture of nearby units and the bytes a build weight reads.
///
/// The caller owns the record and every table it points at. A seat holds one picture.
struct SeatPicture {
    NearbyUnitList primary{};
    NearbyUnitList second{};
    NearbyUnitList third{};
    NearbyUnitList yard{};
    WorldPoint anchor{};
    /// Signed priority byte for each definition index.
    const int8_t* priorities{};
    int32_t stored_dword{};
    /// Nonzero allows the second list into an empty gather.
    int32_t second_list_flag{};
    int32_t build_dword{};
    /// Signed limit word for each definition index.
    const int16_t* limits{};
    /// Signed weight byte for each definition index.
    const int8_t* weights{};
    /// Unsigned limit byte for each definition index.
    const uint8_t* limit_counts{};
};

#pragma pack(push, 1)

/// The grid a cell search reads. `classes` is 0 when no class words are assigned and 1 when
/// the owner's span is; a native pointer does not fit in the four bytes.
struct SearchGrid {
    uint8_t gap_before_spans[4]{};
    /// Cells the search covers from its origin, along x.
    int16_t span_x{};
    /// Cells the search covers from its origin, along z.
    int16_t span_z{};
    uint8_t gap_before_size[0x338]{};
    uint32_t width{};
    uint32_t height{};
    oa_ref32 classes{};
};

OA_ASSERT_SIZE(SearchGrid, 0x34c);
OA_ASSERT_OFFSET(SearchGrid, span_x, 0x4);
OA_ASSERT_OFFSET(SearchGrid, span_z, 0x6);
OA_ASSERT_OFFSET(SearchGrid, width, 0x340);
OA_ASSERT_OFFSET(SearchGrid, height, 0x344);
OA_ASSERT_OFFSET(SearchGrid, classes, 0x348);

/// The movement probe of a search. Only the two signed cell words it stores are read.
struct SearchProbe {
    uint8_t gap_before_cells[0x78]{};
    int16_t cell_x{};
    int16_t cell_z{};
};

OA_ASSERT_SIZE(SearchProbe, 0x7c);
OA_ASSERT_OFFSET(SearchProbe, cell_x, 0x78);
OA_ASSERT_OFFSET(SearchProbe, cell_z, 0x7a);

/// The search that classifies cells. `probe` and `grid` are 0 when nothing is assigned and 1
/// when the owner's record is; a native pointer does not fit in the four bytes.
struct CellSearch {
    uint8_t gap_before_origin[0x30]{};
    int16_t origin_x{};
    int16_t origin_z{};
    uint8_t gap_before_probe[0x24]{};
    oa_ref32 probe{};
    uint8_t gap_before_grid[0x10]{};
    oa_ref32 grid{};
    uint8_t gap_before_seat[0x114 - 0x70]{};
    uint8_t seat{};
    uint8_t gap_before_depth[0x1ad - 0x115]{};
    int32_t depth{};
};

OA_ASSERT_SIZE(CellSearch, 0x1b1);
OA_ASSERT_OFFSET(CellSearch, origin_x, 0x30);
OA_ASSERT_OFFSET(CellSearch, origin_z, 0x32);
OA_ASSERT_OFFSET(CellSearch, probe, 0x58);
OA_ASSERT_OFFSET(CellSearch, grid, 0x6c);
OA_ASSERT_OFFSET(CellSearch, seat, 0x114);
OA_ASSERT_OFFSET(CellSearch, depth, 0x1ad);

#pragma pack(pop)

/// What the match keeps beside the search, owned by the caller: the packed class words of the
/// grid (eight classes in each word, low nibble first), the map's plots and the sight words.
struct SearchViews {
    std::span<const uint32_t> classes{};
    std::span<const oa::kingdoms::sim::map::MapPlot> plots{};
    std::span<const uint16_t> sight{};
};

/// Calls the gather makes into other parts of the match.
///
/// An unset call ends the program and names the hook. It does not skip. `random_bounded` is
/// called directly. The caller owns that state: the match keeps one state, and these routines
/// take it by reference.
///
/// A result noted as a low byte is the byte the caller tests. The rest of the register is not
/// a result. A weapon hook that takes a slot receives the whole slot word, and uses the low
/// byte of that word as the slot index.
struct NearbyHooks {
    void* context{};

    /// Definition of a unit. Must be set when a routine reads the definition. A null result
    /// ends the program.
    const KingdomsUnitDef* (*unit_definition)(void* context, const KingdomsUnit& unit){};

    /// Weapon named by definition slot `slot`, or null when that slot is empty.
    /// Whole register. Slot is the low byte of the word the caller holds.
    const KingdomsWeapon* (*defined_weapon)(
        void* context, const KingdomsUnitDef& definition, int32_t slot
    ){};

    /// Weapon stored on the live unit in `slot`. Whole register.
    const KingdomsWeapon* (*slot_weapon)(void* context, const KingdomsUnit& unit, int32_t slot){};

    /// Seat that owns the unit. A null result ends the program: the caller reads the seat.
    KingdomsPlayer* (*unit_owner)(void* context, const KingdomsUnit& unit){};

    /// Marks word of the unit's motion. Bits 0x800 and 0x1000 select the scaled turn.
    uint16_t (*motion_marks)(void* context, const KingdomsUnit& unit){};

    /// Category bit words. `which` 0, 1 and 2 are the three weapon lists. `which` 3 is the
    /// unit list. The definition stores each list in a 32-bit slot; this returns the words.
    const uint32_t* (*category_words)(
        void* context, const KingdomsUnitDef& definition, int32_t which
    ){};

    /// Side text compared when a build entry is drawn. The definition stores the side in a
    /// 32-bit slot. A null result ends the program.
    const char* (*side_text)(void* context, const KingdomsUnitDef& definition){};

    /// Yard byte, or null when the definition has no yard map. Bit 0x80 is the yard bit.
    /// The definition stores the map in a 32-bit slot.
    const uint8_t* (*yard_mark)(void* context, const KingdomsUnitDef& definition){};

    /// Build-entry type words. The count is the definition's first build-list word, read as
    /// signed. The words themselves are the second build-list slot.
    const uint16_t* (*build_entries)(void* context, const KingdomsUnitDef& definition){};

    /// Per-type limit. Whole register. Zero means the type is not built. `limit_word` is the
    /// signed word from the picture. Only the low byte of `seat` is read.
    int32_t (*type_limit)(void* context, int32_t seat, uint32_t type_id, int32_t limit_word){};

    /// Refreshes the picture's counts. Thiscall on the picture, no further argument.
    void (*refresh_counts)(void* context, SeatPicture& picture){};

    /// Initialises `storage` for `seat` and returns the picture to keep. Thiscall on the
    /// storage. The return may be a different picture, and that return is what the seat keeps.
    SeatPicture* (*init_picture)(void* context, SeatPicture& storage, int32_t seat){};

    /// Writes build priorities. Thiscall. A null picture is a real call, made when the seat
    /// could not keep a picture.
    void (*write_priorities)(void* context, SeatPicture* picture){};

    /// Low byte of the weapon behavior's extra-draw query. Stored, and tested again per target.
    uint8_t (*behavior_extra)(void* context, const KingdomsWeapon& weapon){};

    /// Low byte. Nonzero requires the target to pass the stone checks.
    uint8_t (*behavior_stone)(void* context, const KingdomsWeapon& weapon){};

    /// Low byte. Nonzero requires the target to pass the freeze checks.
    uint8_t (*behavior_freeze)(void* context, const KingdomsWeapon& weapon){};

    /// Low byte. Nonzero requires the target to pass the hold checks.
    uint8_t (*behavior_hold)(void* context, const KingdomsWeapon& weapon){};

    /// Weapon range. Whole register, signed. `slot` is the whole slot word.
    int32_t (*weapon_range)(void* context, const KingdomsUnit& unit, uint32_t slot){};

    /// Damage query. Whole register. Zero rejects the target. `slot` is the whole slot word.
    int32_t (*weapon_damage)(
        void* context, const KingdomsUnit& attacker, const KingdomsUnit& target, uint32_t slot
    ){};

    /// Minimum-range query. Whole register. Nonzero scales the score, and with no motion it
    /// rejects the target. `slot` is the whole slot word.
    int32_t (*weapon_min_range)(
        void* context, const KingdomsUnit& attacker, const KingdomsUnit& target, uint32_t slot
    ){};

    /// Positive divisor of the score. Whole register. Zero rejects the target. Thiscall on the
    /// weapon, with the target as the only argument.
    int32_t (*damage_divisor)(
        void* context, const KingdomsWeapon& weapon, const KingdomsUnit& target
    ){};

    /// Heading from `from` to `to`, low 16 bits. The two positions are the points passed.
    int16_t (*heading_between)(void* context, const WorldPoint& from, const WorldPoint& to){};

    /// Low byte. Nonzero snaps the cell. May replace `cell`. Used when the yard bit is set.
    /// Thiscall on the picture. Arguments are the definition, the search centre, and the cell.
    uint8_t (*feature_cell)(
        void* context,
        SeatPicture& picture,
        const KingdomsUnitDef& definition,
        const WorldPoint& origin,
        uint32_t& cell
    ){};

    /// Low byte. Same contract as `feature_cell`, used when the yard bit is clear.
    uint8_t (*yard_cell)(
        void* context,
        SeatPicture& picture,
        const KingdomsUnitDef& definition,
        const WorldPoint& origin,
        uint32_t& cell
    ){};

    /// Occupied-cell probe. Whole register. `probe` is the search's probe object. The height
    /// argument is 0. The program reads a stack slot it never stores.
    int32_t (*occupied_cell)(
        void* context, const SearchProbe& probe, int32_t x, int32_t y, int32_t z
    ){};
};

/// Build dword stored on the seat's picture.
///
/// @param seat seat index, 0 through 9
/// @param seats ten pictures; a missing picture ends the program
/// @return the build dword
int32_t read_picture_build_dword(int32_t seat, SeatPicture* const* seats) noexcept;

/// Gathers listed units inside `radius` of `point` onto `out`.
///
/// The primary list is walked first. The second list is walked only when `out` is still empty
/// and the picture's second-list flag is nonzero. A seat outside 0 through 9, or a missing
/// picture, leaves `out` unchanged. `ignored` is not read.
///
/// A listed unit is alive with the held flag clear. The held flag is bit 0x1000 of the unit
/// flags; the unit record does not name it yet. Distance uses the high halves of the squared
/// x and z deltas, added with 32-bit wrap, and a signed compare with the squared radius.
///
/// @param seat seat index
/// @param point world point; height is not read
/// @param radius radius, squared before the walk
/// @param ignored not read
/// @param[in,out] out units appended in list order
/// @param seats ten pictures
/// @quirk A negative wrapped distance sum compares as inside the radius.
void sim_insert_sorted(
    int32_t seat,
    const WorldPoint& point,
    int32_t radius,
    int32_t ignored,
    NearbyUnitList& out,
    SeatPicture* const* seats
) noexcept;

/// Appends listed units from the third list that lie inside `radius`.
///
/// A seat outside 0 through 9, or a missing picture, leaves `out` unchanged. The distance test
/// matches `sim_insert_sorted`.
///
/// @param seat seat index
/// @param point world point; height is not read
/// @param radius radius, squared before the walk
/// @param ignored not read
/// @param[in,out] out units appended in list order
/// @param seats ten pictures
void append_third_list_inside_radius(
    int32_t seat,
    const WorldPoint& point,
    int32_t radius,
    int32_t ignored,
    NearbyUnitList& out,
    SeatPicture* const* seats
) noexcept;

/// Reports whether any listed primary-list unit lies inside `radius`.
///
/// @param seat seat index; outside 0 through 9 returns 0
/// @param point world point; height is not read
/// @param radius radius, squared before the walk
/// @param seats ten pictures; a missing picture returns 0
/// @return 1 when a listed unit is inside, otherwise 0. The caller reads only the low byte of
///         the result; the rest of the register is not a result.
[[nodiscard]] int32_t any_unit_inside_radius(
    int32_t seat, const WorldPoint& point, int32_t radius, SeatPicture* const* seats
) noexcept;

/// Sums the signed weight bytes of listed primary-list units inside `radius`.
///
/// The weight index is the unit's type index. A missing weight table ends the program when a
/// unit is inside the radius.
///
/// @param seat seat index; outside 0 through 9 returns 0
/// @param point world point; height is not read
/// @param radius radius, squared before the walk
/// @param seats ten pictures; a missing picture returns 0
/// @return the signed sum, or 0 when no listed unit is inside
[[nodiscard]] int32_t sum_weights_inside_radius(
    int32_t seat, const WorldPoint& point, int32_t radius, SeatPicture* const* seats
) noexcept;

/// Refreshes the picture when the seat has one.
///
/// @param seat seat index
/// @param seats ten pictures; a missing picture returns
/// @param hooks `refresh_counts` is thiscall on that picture
void refresh_picture_counts(int32_t seat, SeatPicture** seats, const NearbyHooks& hooks) noexcept;

/// Keeps a picture for the seat and writes its priorities.
///
/// `storage` is the record the seat would allocate. A null storage stores no picture and still
/// writes priorities with a null picture. The picture kept is the one `init_picture` returns.
///
/// @param seat seat index
/// @param storage picture storage, or null when none is available
/// @param[in,out] seats ten pictures
/// @param hooks `init_picture`, then `write_priorities`
/// @quirk Opening a seat that already has a picture replaces it.
void open_seat_picture(
    int32_t seat, SeatPicture* storage, SeatPicture** seats, const NearbyHooks& hooks
) noexcept;

/// Drops the seat's picture.
///
/// The lists are cleared and the seat slot is cleared. The caller owns the record, so it is
/// not released. A missing picture leaves the slot clear.
///
/// @param seat seat index
/// @param[in,out] seats ten pictures
void close_seat_picture(int32_t seat, SeatPicture** seats) noexcept;

/// Appends yard units inside `radius`.
///
/// A unit is kept when its definition has both the builder and airbase traits, its activity
/// low bit is set, and it lies inside the radius. The alive flag is not read. A missing
/// picture ends the program.
///
/// @param seat seat index
/// @param point world point; height is not read
/// @param radius radius, squared before the walk
/// @param[in,out] out units appended in list order
/// @param seats ten pictures
/// @param hooks `unit_definition` for each unit on the yard list
void append_yard_units_inside_radius(
    int32_t seat,
    const WorldPoint& point,
    int32_t radius,
    NearbyUnitList& out,
    SeatPicture* const* seats,
    const NearbyHooks& hooks
) noexcept;

/// Picks the lowest-scored listed target for one weapon slot.
///
/// Candidates come from `sim_insert_sorted`. At most 50 are scored. The ordinary winner is
/// returned when one was stored, otherwise the category winner. `block_when_clear` is the byte
/// that rejects a target the shoot-me trait does not cover, when the attacker's seat status
/// is not 2.
///
/// @param unit attacker
/// @param slot whole slot word; the low byte selects the weapon. The high byte is stored by the
///        program into an unused vector byte and is not read again.
/// @param use_weapon_range nonzero uses one range query; zero may query the range twice
/// @param seats ten pictures, indexed by the attacker's seat byte
/// @param[in,out] gathered caller-owned buffer; emptied by the call
/// @param[in,out] random_state draw state
/// @param block_when_clear zero rejects an uncovered target
/// @param hooks weapon, definition, motion and heading calls
/// @return the chosen unit, or null when none scored below the starting score
/// @quirk When the sight is not greater than the first range, the range is queried again and
///        the second result is the radius.
/// @quirk A fire-at-will attacker draws from the largest positive bound instead of the distance.
/// @quirk Bit 0x800 of the motion marks selects the road scale even when bit 0x1000 is also set.
/// @quirk An equal score does not replace the stored winner.
/// @quirk The score of the ordinary branch halves the first draw and adds the second, in that order.
KingdomsUnit* sim_pick_nearby_slot(
    KingdomsUnit& unit,
    uint32_t slot,
    int32_t use_weapon_range,
    SeatPicture* const* seats,
    NearbyUnitList& gathered,
    uint32_t& random_state,
    uint8_t block_when_clear,
    const NearbyHooks& hooks
) noexcept;

/// Copies the picture's anchor into `out`.
///
/// @param seat seat index
/// @param[out] out three words, x then height then z
/// @param seats ten pictures
void copy_picture_anchor(int32_t seat, WorldPoint& out, SeatPicture* const* seats) noexcept;

/// Copies the anchor reflected across the map width.
///
/// The same map width is subtracted from the anchor x and from the anchor z. The height word
/// is cleared. `ignored` is not read.
///
/// @param seat seat index
/// @param ignored not read
/// @param[out] out reflected point
/// @param seats ten pictures
/// @param game match whose map width is the horizontal pixel count
/// @quirk Both axes use the horizontal map width.
void copy_picture_anchor_mirrored(
    int32_t seat,
    int32_t ignored,
    WorldPoint& out,
    SeatPicture* const* seats,
    const KingdomsGame& game
) noexcept;

/// Weight of one build type on this picture.
///
/// Zero when the type limit is zero. Otherwise the limit byte times the signed priority byte,
/// times 100, divided by 10000 toward zero.
///
/// @param seat seat index, passed whole to the limit call
/// @param type_id type word in the low 16 bits; the whole word is passed to the limit call
/// @param seats ten pictures
/// @param hooks `type_limit`
/// @return the signed weight, or 0 when the type is not built
[[nodiscard]] int32_t build_type_weight(
    int32_t seat, uint32_t type_id, SeatPicture* const* seats, const NearbyHooks& hooks
) noexcept;

/// Draws one build-list entry and keeps it when the side text matches the factory.
///
/// Entries with a non-positive weight are skipped. A nonzero `yard_selector` keeps entries
/// whose yard bit is set; zero keeps entries whose yard bit is clear. The draw replaces the
/// remembered type when it falls inside that entry's weight.
///
/// @param seat seat index
/// @param factory factory unit
/// @param yard_selector nonzero selects yard entries
/// @param definitions definition array, indexed by the type word
/// @param seats ten pictures
/// @param[in,out] random_state draw state
/// @param hooks limit, yard and side calls
/// @return the type word, or 0 when none is kept. The caller reads only the low word of the
///         result; the high half of the register is not a result.
[[nodiscard]] int32_t draw_build_entry(
    int32_t seat,
    const KingdomsUnit& factory,
    int32_t yard_selector,
    const KingdomsUnitDef* definitions,
    SeatPicture* const* seats,
    uint32_t& random_state,
    const NearbyHooks& hooks
) noexcept;

/// Snaps a build cell into world x and z when the cell search accepts it.
///
/// The yard bit selects the feature search; a clear bit selects the yard search. On success,
/// x is the definition's footprint width plus twice the cell x, shifted left 19, and z is the
/// definition's footprint height plus twice the cell z, shifted left 19. `origin` only goes to
/// the search. The search works on its own copy of `cell`, so the caller's word is not changed.
/// The height word of `out` is left unchanged, and `out` is left alone when the search refuses.
///
/// @param seat seat index
/// @param origin world position at the centre of the search
/// @param cell cell word the search starts from; the cell it settles on is used
/// @param definition unit being placed
/// @param[out] out world point; height is not written
/// @param seats ten pictures
/// @param hooks `feature_cell` or `yard_cell`, and `yard_mark`
/// @return low byte from the selected search
[[nodiscard]] uint8_t snap_build_cell(
    int32_t seat,
    const WorldPoint& origin,
    uint32_t cell,
    const KingdomsUnitDef& definition,
    WorldPoint& out,
    SeatPicture* const* seats,
    const NearbyHooks& hooks
) noexcept;

/// Dword stored beside the build dword.
///
/// @param seat seat index
/// @param seats ten pictures
/// @return the stored dword
int32_t read_picture_stored_dword(int32_t seat, SeatPicture* const* seats) noexcept;

/// Flag that allows the second gather list.
///
/// @param seat seat index
/// @param seats ten pictures
/// @return the flag dword
int32_t read_picture_second_list_flag(int32_t seat, SeatPicture* const* seats) noexcept;

/// Class of one search cell.
///
/// Zero when the cell lies outside the grid. Five when the sight bit is clear and the cell is
/// outside the origin margin on both axes. Class 3 can return 4 for a gate of the same seat
/// and 3 for a gate of another seat, or 3 when no gate is found. Class 2 returns 2 inside its
/// margin and otherwise the occupied-cell result. Any other class is returned as stored.
/// `ignored` is not read.
///
/// @param search search state
/// @param grid the grid `search` names
/// @param probe the probe `search` names
/// @param views class words, plots and sight words beside the search
/// @param cell_x cell column
/// @param cell_z cell row
/// @param ignored not read
/// @param game match whose player table holds the squad group
/// @param squad the squad group's head and the byte its gate returns when closed; read only
///        when the seat's squad-group slot is nonzero
/// @param readiness the two readiness bytes the squad gate reads
/// @param pool_begin first unit of the pool
/// @param pool_end last unit address the walk still accepts
/// @param hooks definition and occupied-cell calls
/// @return the class
/// @quirk The program reads a stack slot it never writes and passes that word as the probe
///        height. The engine passes 0.
/// @quirk The probe's cell words are the low 16 bits of the cell arguments, sign-extended.
[[nodiscard]] int32_t classify_search_cell(
    const CellSearch& search,
    const SearchGrid& grid,
    const SearchProbe& probe,
    const SearchViews& views,
    int32_t cell_x,
    int32_t cell_z,
    int32_t ignored,
    const KingdomsGame& game,
    const ActivateGate& squad,
    const ActivateReadiness& readiness,
    KingdomsUnit* pool_begin,
    KingdomsUnit* pool_end,
    const NearbyHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::orders
