// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A clamped turn, piece angles packed with the unit, the blood piece, and the
// occupy code a script hears at sea.
#pragma once

#include "oa/kingdoms/core/unit.hpp"

#include "oa/base/layout.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::calls {

/// One script name, and the weapon slot as its second value.
inline constexpr const char* query_weapon_name = "QueryWeapon";

/// One script name, and the weapon slot as its second value.
inline constexpr const char* aim_from_name = "AimFrom";

/// Occupy code an air unit stores.
inline constexpr int32_t air_occupy_code = 5;

/// Steering bit that scales the turn limit by the definition's road multiplier.
inline constexpr uint16_t road_turn_scale = 0x800;

/// Steering bit that scales the turn limit by the water multiplier.
///
/// Used only when `road_turn_scale` is clear.
inline constexpr uint16_t water_turn_scale = 0x1000;

/// Set on the unit while a nonzero turn step is applied to its heading.
inline constexpr uint32_t heading_changed_bit = 0x4000;

/// Angle units in one degree. A full circle is 65536 units.
inline constexpr int32_t angle_units_per_degree = 182;

/// Bytes from the start of the script machine to the first piece.
inline constexpr uint32_t script_piece_array_offset = 0x1cc;

/// Turn step stored for one unit, and the degree count last given to TurnDirection.
///
/// The bytes before the two counts belong to the movement record that holds this
/// state. This record is that prefix.
#pragma pack(push, 1)

struct TurnStep {
    /// Bytes the movement record keeps in front of the step.
    uint8_t carried[0x24]{};
    /// Step applied to the heading, after the limit. A request of zero stores zero.
    int16_t clamped_step{};
    /// Degree count last passed to TurnDirection. Zero until the first start.
    int16_t started_degrees{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(TurnStep, 0x28);
OA_ASSERT_OFFSET(TurnStep, clamped_step, 0x24);
OA_ASSERT_OFFSET(TurnStep, started_degrees, 0x26);

/// Six coordinates of one piece, in model space.
///
/// The first three are the piece origin. The second three are the other end of
/// the direction. Z is subtracted when the point is moved into the world.
#pragma pack(push, 1)

struct ScriptPiecePoints {
    int32_t origin_x{};
    int32_t origin_y{};
    int32_t origin_z{};
    int32_t second_x{};
    int32_t second_y{};
    int32_t second_z{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ScriptPiecePoints, 0x18);
OA_ASSERT_OFFSET(ScriptPiecePoints, origin_x, 0x0);
OA_ASSERT_OFFSET(ScriptPiecePoints, second_z, 0x14);

/// One piece in the script machine, at `script_piece_array_offset` plus the index times the size.
#pragma pack(push, 1)

struct ScriptPiece {
    /// Bytes before the angles.
    uint8_t carried_before_angles[0x10]{};
    /// Piece pitch, added to the unit pitch.
    int16_t pitch{};
    /// Piece heading, added to the unit heading.
    int16_t heading{};
    /// Piece bank, added to the unit bank.
    int16_t bank{};
    /// Bytes between the angles and the points reference.
    uint8_t carried_after_angles[0x0e]{};
    /// Slot of this piece's `ScriptPiecePoints` in the table passed with the query.
    uint32_t points_slot{};
    /// Bytes after the points reference.
    uint8_t carried_tail[0x10]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ScriptPiece, 0x38);
OA_ASSERT_OFFSET(ScriptPiece, pitch, 0x10);
OA_ASSERT_OFFSET(ScriptPiece, heading, 0x12);
OA_ASSERT_OFFSET(ScriptPiece, bank, 0x14);
OA_ASSERT_OFFSET(ScriptPiece, points_slot, 0x24);

/// Piece angles after the unit's own angles are added. Each sum keeps sixteen bits.
#pragma pack(push, 1)

struct PackedPieceAngles {
    /// Piece bank plus the unit bank.
    int16_t bank{};
    /// Piece heading plus the unit heading.
    int16_t heading{};
    /// Piece pitch plus the unit pitch.
    int16_t pitch{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PackedPieceAngles, 0x6);
OA_ASSERT_OFFSET(PackedPieceAngles, bank, 0x0);
OA_ASSERT_OFFSET(PackedPieceAngles, heading, 0x2);
OA_ASSERT_OFFSET(PackedPieceAngles, pitch, 0x4);

/// A point in the world, three 16.16 coordinates.
struct WorldVec {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// Calls a turn and a blood query make into the script machine and the piece refresh.
///
/// A function that is used must be set. A call through an unset one ends the
/// program and names the hook. The program has no path that skips the call.
///
/// `start_named_script` is the script machine's start of a named script, on the
/// unit's script reference. The return is ignored. Bind it when that start
/// serves both games.
///
/// `query_script` is the script machine's synchronous query, on the same script
/// reference. It writes the piece index through `first`. The return is ignored.
/// QueryBlood passes -1 in `first` and zero in the other three. Leaving -1 means
/// the unit has no blood piece.
///
/// `refresh_piece_transforms` rebuilds a unit's stale piece points before they
/// are read. The unit is the only argument. The return is ignored. Bind it from
/// the piece-transform refresh; no ticket owns that call yet.
struct ScriptCallHooks {
    void* context{};

    /// Starts `name` on `script` with the seven values that follow the name.
    void (*start_named_script)(
        void* context,
        uint32_t script,
        const char* name,
        int32_t arg0,
        int32_t arg1,
        int32_t arg2,
        int32_t arg3,
        int32_t arg4,
        int32_t arg5,
        int32_t arg6
    ){};

    /// Runs `name` on `script`. Writes the first result through `first`.
    void (*query_script)(
        void* context,
        uint32_t script,
        const char* name,
        int32_t* first,
        int32_t second,
        int32_t third,
        int32_t fourth
    ){};

    /// Rebuilds piece points for `unit` when they are stale.
    void (*refresh_piece_transforms)(void* context, KingdomsUnit* unit){};
};

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

/// Clamps a requested turn, adds it to the heading, and starts TurnDirection when
/// the degree count changes sign.
///
/// A request of zero stores a clamped step of zero and leaves the heading and
/// `heading_changed_bit` as they were. Any other request is limited by the
/// definition's turn rate, or by the standing turn rate when `in_place` is not
/// zero. `steering` is the motion record's steering word: `road_turn_scale`
/// multiplies the rate by the road multiplier, and `water_turn_scale` multiplies
/// it by the water multiplier when the road bit is clear. The product is divided
/// by 65536 and truncated toward zero, and the low sixteen bits are the limit.
/// The limited step is then added to the heading, and `heading_changed_bit` is set.
///
/// TurnDirection is started when the new degree count and the stored one have
/// opposite signs, or when their product is zero and their sum is not. The degree
/// count is the requested step divided by `angle_units_per_degree`, toward zero,
/// including a request of zero. The seven values are 0, 1, 1, that count, 0, 0, 0.
/// The stored degree count is updated only after the start returns.
///
/// @param[in,out] turn step and the degree count last started
/// @param[in,out] unit unit whose heading and flags change
/// @param definition definition whose turn rates and multipliers limit the step
/// @param steering motion steering word, `road_turn_scale` and `water_turn_scale`
/// @param step requested change of heading, in angle units
/// @param in_place nonzero selects the standing turn rate
/// @param hooks start of a named script; required when TurnDirection starts
/// @quirk A zero request can still start TurnDirection, with a degree count of zero,
///        when the stored degree count is not zero.
/// @quirk TurnDirection receives the requested step in degrees, not the clamped step.
/// @quirk The road bit is used instead of the water bit when both are set.
/// @quirk The limit is the low sixteen bits of the truncated scale, read as unsigned.
///        Zero stores a step of zero for every nonzero request. A limit above 32767
///        leaves every signed sixteen-bit request unchanged, which includes a negative
///        scale whose truncated value is -1. An unscaled rate of 32767 changes a
///        request of -32768 to -32767.
void turn_direction(
    TurnStep& turn,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint16_t steering,
    int16_t step,
    int32_t in_place,
    const ScriptCallHooks& hooks
) noexcept;

/// Adds a piece's pitch, heading and bank to the unit's, and packs the three sums.
///
/// `pieces` is the array that begins `script_piece_array_offset` bytes into the
/// script machine. Each sum keeps the low sixteen bits.
///
/// @param[out] out packed sums, bank then heading then pitch
/// @param unit unit whose pitch, heading and bank are added
/// @param pieces piece array
/// @param piece_index index of the piece in `pieces`
void pack_piece_angles(
    PackedPieceAngles& out, const KingdomsUnit& unit, const ScriptPiece* pieces, int32_t piece_index
) noexcept;

/// Asks QueryBlood and, when a piece is named, returns that piece's world point
/// and direction.
///
/// A null unit returns false and writes nothing. The query starts its first value
/// at -1. A result of -1 returns false and does not refresh. Otherwise the piece
/// transforms are refreshed, and the piece's points are read after that returns.
/// The world point is the unit position plus the origin, with z subtracted. The
/// direction is the same move of the second point, minus the world point.
///
/// The result is the low byte: 0 or 1.
///
/// @param[in,out] unit unit that is asked, or null
/// @param pieces piece array, required when a piece is named
/// @param points table `ScriptPiece::points_slot` selects from, required when a piece is named
/// @param[out] point world point, written only on success
/// @param[out] direction direction, written only on success
/// @param hooks query and piece refresh; each is required on the path that calls it
/// @return true when a blood piece was named
[[nodiscard]] bool query_blood_point(
    KingdomsUnit* unit,
    const ScriptPiece* pieces,
    const ScriptPiecePoints* points,
    WorldVec& point,
    WorldVec& direction,
    const ScriptCallHooks& hooks
) noexcept;

/// Stores the occupy code for where the unit sits in the sea, and starts
/// setSFXoccupy when that code changes.
///
/// The layer is the low two bits of the unit flags. A ground unit above the
/// sea is 4. Below the sea the last band that holds is kept: 1 when the unit
/// is less than five world units down, 2 when the waterline plus the height
/// is exactly the sea, and 3 when the model top is below the sea. When none
/// of those holds, the stored code stays and the script is not started. An
/// air unit is `air_occupy_code` and the bands are not read. Any other layer
/// is 0.
///
/// Height is the high word of the unit's vertical position. The model top is
/// the high word of the definition's model extent. The waterline and the sea
/// level are unsigned bytes. setSFXoccupy is started with 0, 1, 1, the new
/// code, 0, 0, 0, and the code is stored after that start returns.
///
/// @param[in,out] unit unit whose occupy code may change
/// @param definition definition, for its waterline and model extent
/// @param sea_level map sea level, one unsigned byte of whole world units
/// @param hooks start of a named script; required when the code changes
/// @quirk A waterline that sits below the sea does not match. Only a waterline
///        that lands exactly on the sea does, and it wins over the surface band.
/// @quirk The script sees the previous occupy code. The new code is stored
///        after the start returns.
void update_sfx_occupy(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint8_t sea_level,
    const ScriptCallHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::script::calls
