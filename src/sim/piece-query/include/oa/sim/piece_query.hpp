// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A piece's position in the model, that position on the map, the centre of a
// piece's vertex box, the piece's facing added to the unit's, and the piece a
// query script names. The unit, the piece table and the vertices are the
// caller's: nothing here names one game's record layout or one game's script
// names.
#pragma once

#include "oa/base/game_math.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

namespace oa::sim::piece_query {

/// A signed 16.16 point.
struct Vec3 {
    int32_t x{}; ///< X, 16.16
    int32_t y{}; ///< Y, 16.16
    int32_t z{}; ///< Z, 16.16
};

/// Angle words, 65536 per turn. `xy` turns X against Y, `yz` turns Y against Z,
/// and `xz` turns X against Z.
struct Turns {
    int16_t xy{}; ///< X/Y angle word
    int16_t xz{}; ///< X/Z angle word
    int16_t yz{}; ///< Y/Z angle word
};

/// A point on the map, as the unsigned bit patterns of three signed 16.16 words.
struct WorldPoint {
    uint32_t x{}; ///< X bit pattern
    uint32_t y{}; ///< Y bit pattern
    uint32_t z{}; ///< Z bit pattern
};

/// Keeps the low 32 bits of a coordinate sum.
///
/// @param value signed sum
/// @return those bits as a signed coordinate
[[nodiscard]] inline int32_t low32(int64_t value) noexcept {
    return std::bit_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(value)));
}

/// Negates a coordinate. The most negative 32-bit value stays unchanged.
///
/// @param value signed coordinate
/// @return the negation, wrapping at 32 bits
[[nodiscard]] inline int32_t negate(int32_t value) noexcept {
    return std::bit_cast<int32_t>(0U - std::bit_cast<uint32_t>(value));
}

/// Adds two angle words, wrapping at 16 bits.
///
/// @param piece the piece's word
/// @param unit the unit's word
/// @return the sum's low 16 bits
[[nodiscard]] inline int16_t add_angle(int16_t piece, int16_t unit) noexcept {
    return static_cast<int16_t>(static_cast<uint16_t>(piece) + static_cast<uint16_t>(unit));
}

/// Turns one coordinate pair. A zero angle, or a pair at the origin, is left
/// as it is. Otherwise each coordinate rounds to the nearest integer and keeps
/// its low 32 bits.
///
/// @param[in,out] a first coordinate
/// @param[in,out] b second coordinate
/// @param angle angle word, 65536 per turn
inline void turn_pair(int32_t& a, int32_t& b, int16_t angle) noexcept {
    if (angle == 0 || (a == 0 && b == 0))
        return;
    const auto rotated = base::game_math::rotate_pair(a, b, angle);
    const int64_t first = std::llrint(rotated.first), second = std::llrint(rotated.second);
    a = low32(first);
    b = low32(second);
}

/// Turns a point by the three angle words, X/Y first, then Y/Z, then X/Z.
///
/// @param[in,out] point point to turn
/// @param turn angle words, 65536 per turn
inline void turn_point(Vec3& point, Turns turn) noexcept {
    turn_pair(point.x, point.y, turn.xy);
    turn_pair(point.y, point.z, turn.yz);
    turn_pair(point.x, point.z, turn.xz);
}

/// Turns a point by an ancestor's angle words, then adds that ancestor's
/// offset and script translation.
///
/// Each sum keeps its low 32 bits. The offsets are the signs the caller adds.
///
/// @param[in,out] point point to turn and move
/// @param turn ancestor angle words, 65536 per turn
/// @param offset_x ancestor offset X
/// @param offset_y ancestor offset Y
/// @param offset_z ancestor offset Z
/// @param translation_x ancestor script translation X
/// @param translation_y ancestor script translation Y
/// @param translation_z ancestor script translation Z
inline void place_in_parent(
    Vec3& point,
    Turns turn,
    int32_t offset_x,
    int32_t offset_y,
    int32_t offset_z,
    int32_t translation_x,
    int32_t translation_y,
    int32_t translation_z
) noexcept {
    turn_point(point, turn);
    point.x = low32(static_cast<int64_t>(point.x) + offset_x + translation_x);
    point.y = low32(static_cast<int64_t>(point.y) + offset_y + translation_y);
    point.z = low32(static_cast<int64_t>(point.z) + offset_z + translation_z);
}

/// Three prepared pair rotations, made once from a `Turns` and shared by every
/// point an ancestor places. `xy` turns X against Y, `yz` turns Y against Z,
/// and `xz` turns X against Z.
struct PreparedTurns {
    base::game_math::PreparedIntegerRotation xy{}; ///< X/Y rotation
    base::game_math::PreparedIntegerRotation yz{}; ///< Y/Z rotation
    base::game_math::PreparedIntegerRotation xz{}; ///< X/Z rotation
};

/// Prepares an ancestor's three turns for repeated integer placement.
///
/// The coefficients stay unchanged until every point that uses them has been
/// placed.
///
/// @param turn angle words, 65536 per turn
/// @return the three prepared rotations, X/Y, Y/Z, then X/Z
[[nodiscard]] inline PreparedTurns prepare_turns(Turns turn) noexcept {
    return {
        base::game_math::prepare_integer_rotation(turn.xy),
        base::game_math::prepare_integer_rotation(turn.yz),
        base::game_math::prepare_integer_rotation(turn.xz)
    };
}

/// Turns one coordinate pair with a prepared rotation.
///
/// A zero angle, or a pair at the origin, is left as it is. Otherwise each
/// coordinate keeps its low 32 bits. An estimate may settle a coordinate only
/// when it proves the same rounded integer.
///
/// @param[in,out] a first coordinate
/// @param[in,out] b second coordinate
/// @param rotation prepared angle, kept unchanged
inline void turn_pair(
    int32_t& a, int32_t& b, const base::game_math::PreparedIntegerRotation& rotation
) noexcept {
    if (rotation.angle == 0 || (a == 0 && b == 0))
        return;
    const auto rotated = base::game_math::rotate_pair_rounded(a, b, rotation);
    a = low32(rotated.first);
    b = low32(rotated.second);
}

/// Turns a point by three prepared rotations, X/Y first, then Y/Z, then X/Z.
///
/// @param[in,out] point point to turn
/// @param turn prepared angle words
inline void turn_point(Vec3& point, const PreparedTurns& turn) noexcept {
    turn_pair(point.x, point.y, turn.xy);
    turn_pair(point.y, point.z, turn.yz);
    turn_pair(point.x, point.z, turn.xz);
}

/// Turns a point by an ancestor's prepared rotations, then adds that
/// ancestor's offset and script translation.
///
/// The pair order, the skipped angles, the low 32 bits and the sums match
/// `place_in_parent` of the plain angle words. The offsets are the signs the
/// caller adds.
///
/// @param[in,out] point point to turn and move
/// @param turn ancestor rotations, prepared once
/// @param offset_x ancestor offset X
/// @param offset_y ancestor offset Y
/// @param offset_z ancestor offset Z
/// @param translation_x ancestor script translation X
/// @param translation_y ancestor script translation Y
/// @param translation_z ancestor script translation Z
inline void place_in_parent(
    Vec3& point,
    const PreparedTurns& turn,
    int32_t offset_x,
    int32_t offset_y,
    int32_t offset_z,
    int32_t translation_x,
    int32_t translation_y,
    int32_t translation_z
) noexcept {
    turn_point(point, turn);
    point.x = low32(static_cast<int64_t>(point.x) + offset_x + translation_x);
    point.y = low32(static_cast<int64_t>(point.y) + offset_y + translation_y);
    point.z = low32(static_cast<int64_t>(point.z) + offset_z + translation_z);
}

/// Returns a piece's position relative to the model origin.
///
/// The piece's own offset and script translation are added first. Each
/// ancestor then turns that sum and adds its own offset and translation. The
/// ancestor's angle words gain `root` only when that ancestor itself has no
/// parent. Z is negated last. A negative piece, or one past the table, is the
/// origin, and its Z stays zero.
///
/// A sum outside 32 bits keeps its low 32 bits. The piece's own angle words
/// are not applied: only an ancestor turns the point.
///
/// `Table` provides `piece_count`, `parent_of` (a negative index when the
/// piece has no parent), `offset_x`, `offset_y`, `offset_z`, `translation_x`,
/// `translation_y`, `translation_z`, `turn_xy`, `turn_xz` and `turn_yz`. The
/// offsets are the signs the caller adds. Their positions are the record's.
///
/// @tparam Table the caller's piece table
/// @param table pieces, their parents and their offsets
/// @param piece piece to locate
/// @param root angle words added to the root piece
/// @return signed 16.16 position; Z carries the final sign inversion
template <class Table>
[[nodiscard]] Vec3 model_position(const Table& table, int32_t piece, Turns root) {
    Vec3 point{};
    if (piece < 0 || piece >= table.piece_count())
        return point;
    point.x = low32(static_cast<int64_t>(table.offset_x(piece)) + table.translation_x(piece));
    point.y = low32(static_cast<int64_t>(table.offset_y(piece)) + table.translation_y(piece));
    point.z = low32(static_cast<int64_t>(table.offset_z(piece)) + table.translation_z(piece));
    for (int32_t ancestor = table.parent_of(piece); ancestor >= 0;) {
        Turns turn{table.turn_xy(ancestor), table.turn_xz(ancestor), table.turn_yz(ancestor)};
        const int32_t above = table.parent_of(ancestor);
        if (above < 0) {
            turn.xy = static_cast<int16_t>(static_cast<int32_t>(turn.xy) + root.xy);
            turn.xz = static_cast<int16_t>(static_cast<int32_t>(turn.xz) + root.xz);
            turn.yz = static_cast<int16_t>(static_cast<int32_t>(turn.yz) + root.yz);
        }
        place_in_parent(
            point,
            turn,
            table.offset_x(ancestor),
            table.offset_y(ancestor),
            table.offset_z(ancestor),
            table.translation_x(ancestor),
            table.translation_y(ancestor),
            table.translation_z(ancestor)
        );
        ancestor = above;
    }
    point.z = negate(point.z);
    return point;
}

/// Adds a model-space point to a unit's position on the map.
///
/// Each coordinate wraps at 32 bits. The unit position is the unsigned bit
/// pattern of a signed 16.16 word.
///
/// @param model model-space point
/// @param origin_x unit X
/// @param origin_y unit Y
/// @param origin_z unit Z
/// @return the sum, as unsigned bit patterns
[[nodiscard]] inline WorldPoint
world_point(Vec3 model, uint32_t origin_x, uint32_t origin_y, uint32_t origin_z) noexcept {
    return {
        origin_x + static_cast<uint32_t>(model.x),
        origin_y + static_cast<uint32_t>(model.y),
        origin_z + static_cast<uint32_t>(model.z)
    };
}

/// Returns the centre of a box, added to a unit's position.
///
/// Each centre coordinate is the sum of the two corners divided by two, toward
/// zero, then added to the unit position. A box that starts at the origin
/// therefore holds the origin.
///
/// @param low_x low X corner
/// @param low_y low Y corner
/// @param low_z low Z corner
/// @param high_x high X corner
/// @param high_y high Y corner
/// @param high_z high Z corner
/// @param origin_x unit X
/// @param origin_y unit Y
/// @param origin_z unit Z
/// @return the centre on the map
[[nodiscard]] inline WorldPoint box_center(
    int32_t low_x,
    int32_t low_y,
    int32_t low_z,
    int32_t high_x,
    int32_t high_y,
    int32_t high_z,
    uint32_t origin_x,
    uint32_t origin_y,
    uint32_t origin_z
) noexcept {
    return world_point(
        Vec3{(high_x + low_x) / 2, (high_y + low_y) / 2, (high_z + low_z) / 2},
        origin_x,
        origin_y,
        origin_z
    );
}

/// Grows a box so that it holds one more point.
///
/// A corner moves only when the point lies outside it. Equal coordinates
/// leave the corner where it is.
///
/// @param[in,out] low_x low X corner
/// @param[in,out] low_y low Y corner
/// @param[in,out] low_z low Z corner
/// @param[in,out] high_x high X corner
/// @param[in,out] high_y high Y corner
/// @param[in,out] high_z high Z corner
/// @param x point X
/// @param y point Y
/// @param z point Z
inline void grow_box(
    int32_t& low_x,
    int32_t& low_y,
    int32_t& low_z,
    int32_t& high_x,
    int32_t& high_y,
    int32_t& high_z,
    int32_t x,
    int32_t y,
    int32_t z
) noexcept {
    if (x < low_x)
        low_x = x;
    if (high_x < x)
        high_x = x;
    if (y < low_y)
        low_y = y;
    if (high_y < y)
        high_y = y;
    if (z < low_z)
        low_z = z;
    if (high_z < z)
        high_z = z;
}

/// Returns the centre of a piece's vertices, added to a unit's position.
///
/// The box starts at the origin, then grows to hold each vertex. The vertices
/// are used as given: a caller that turns them does so before this call. A
/// count of zero, or a negative count, is the origin, so the result is the
/// unit position.
///
/// `x`, `y` and `z` are the vertex record's coordinate members. Their positions
/// and the record's size are that type's.
///
/// @tparam Vertex the caller's vertex record
/// @param vertices vertices to measure
/// @param count vertices to read; nothing is read when this is not positive
/// @param x member holding X
/// @param y member holding Y
/// @param z member holding Z
/// @param origin_x unit X
/// @param origin_y unit Y
/// @param origin_z unit Z
/// @return the centre on the map
template <class Vertex>
[[nodiscard]] WorldPoint vertex_box_center(
    const Vertex* vertices,
    int32_t count,
    int32_t Vertex::* x,
    int32_t Vertex::* y,
    int32_t Vertex::* z,
    uint32_t origin_x,
    uint32_t origin_y,
    uint32_t origin_z
) noexcept {
    int32_t low_x = 0;
    int32_t low_y = 0;
    int32_t low_z = 0;
    int32_t high_x = 0;
    int32_t high_y = 0;
    int32_t high_z = 0;
    for (int32_t index = 0; index < count; ++index)
        grow_box(
            low_x,
            low_y,
            low_z,
            high_x,
            high_y,
            high_z,
            vertices[index].*x,
            vertices[index].*y,
            vertices[index].*z
        );
    return box_center(low_x, low_y, low_z, high_x, high_y, high_z, origin_x, origin_y, origin_z);
}

/// Adds a unit's angle words to a piece's.
///
/// Each sum wraps at 16 bits. `PieceAngles` and `UnitAngles` each provide
/// `xy`, `xz` and `yz` as signed angle words. The two types need not match,
/// and the words may sit at any offset in either record.
///
/// @tparam PieceAngles the caller's piece angles
/// @tparam UnitAngles the caller's unit angles
/// @param piece the piece's angle words
/// @param unit the unit's angle words
/// @return the three sums
template <class PieceAngles, class UnitAngles>
[[nodiscard]] Turns piece_direction(const PieceAngles& piece, const UnitAngles& unit) noexcept {
    return {
        add_angle(piece.xy, unit.xy), add_angle(piece.xz, unit.xz), add_angle(piece.yz, unit.yz)
    };
}

/// Returns the piece a weapon query left in its first argument.
///
/// When `can_ask` is false, or `slot` is not below `slot_count`, the result is
/// `absent` and `ask` is not called. Otherwise `ask` receives the slot and
/// four arguments that start at zero, and the result is the first argument's
/// bits.
///
/// @tparam Ask called as `ask(slot, arguments)`
/// @param can_ask whether a script can be asked
/// @param slot weapon slot
/// @param slot_count slots a query accepts
/// @param absent piece returned when the script is not asked
/// @param ask runs the query and writes the arguments
/// @return the piece index
template <class Ask>
[[nodiscard]] uint32_t
weapon_piece(bool can_ask, uint8_t slot, uint8_t slot_count, uint32_t absent, Ask&& ask) {
    if (!can_ask || slot >= slot_count)
        return absent;
    std::array<int32_t, 4> args{};
    ask(slot, args);
    return std::bit_cast<uint32_t>(args[0]);
}

/// Places the piece a weapon query names.
///
/// The piece is `weapon_piece`. `place` receives it and its result is returned.
///
/// @tparam Ask called as `ask(slot, arguments)`
/// @tparam Place called as `place(piece)`
/// @param can_ask whether a script can be asked
/// @param slot weapon slot
/// @param slot_count slots a query accepts
/// @param absent piece used when the script is not asked
/// @param ask runs the query
/// @param place turns the piece into the caller's result
/// @return whatever `place` returns
template <class Ask, class Place>
[[nodiscard]] auto weapon_world(
    bool can_ask, uint8_t slot, uint8_t slot_count, uint32_t absent, Ask&& ask, Place&& place
) {
    return place(weapon_piece(can_ask, slot, slot_count, absent, ask));
}

/// Places the piece an aim query names.
///
/// When the script can be asked, four arguments start as `unset, 0, 0, 0`.
/// The piece is the first argument afterwards, unless it is still `unset`, in
/// which case `weapon` supplies the piece. When the script cannot be asked,
/// `place` receives `absent` and nothing is called.
///
/// @tparam Ask called as `ask(slot, arguments)`
/// @tparam Weapon called as `weapon(slot)`, returning the piece index
/// @tparam Place called as `place(piece)`
/// @param can_ask whether a script can be asked
/// @param slot weapon slot
/// @param slot_count slots a query accepts
/// @param unset first argument that means the weapon piece should be used
/// @param absent piece used when the script is not asked
/// @param ask runs the aim query
/// @param weapon piece used when the query leaves `unset`
/// @param place turns the piece into the caller's result
/// @return whatever `place` returns
template <class Ask, class Weapon, class Place>
[[nodiscard]] auto aim_from_world(
    bool can_ask,
    uint8_t slot,
    uint8_t slot_count,
    int32_t unset,
    uint32_t absent,
    Ask&& ask,
    Weapon&& weapon,
    Place&& place
) {
    if (!can_ask || slot >= slot_count)
        return place(absent);
    std::array<int32_t, 4> args{unset, 0, 0, 0};
    ask(slot, args);
    const uint32_t piece =
        args[0] == unset ? static_cast<uint32_t>(weapon(slot)) : std::bit_cast<uint32_t>(args[0]);
    return place(piece);
}

/// Places the piece a query left in its first argument.
///
/// The four arguments start as `initial, 0, 0, 0`. `ask` runs only when
/// `can_ask` is true. `place` receives the first argument's bits.
///
/// @tparam Ask called as `ask(arguments)`
/// @tparam Place called as `place(piece)`
/// @param can_ask whether a script can be asked
/// @param initial first argument before the query
/// @param ask runs the query
/// @param place turns the piece into the caller's result
/// @return whatever `place` returns
template <class Ask, class Place>
[[nodiscard]] auto placed_piece(bool can_ask, int32_t initial, Ask&& ask, Place&& place) {
    std::array<int32_t, 4> args{initial, 0, 0, 0};
    if (can_ask)
        ask(args);
    return place(std::bit_cast<uint32_t>(args[0]));
}

} // namespace oa::sim::piece_query
