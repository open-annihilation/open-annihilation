// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The walk, the box and the facing on two record shapes, and the query
// choices. Neither shape is a model-instance piece: the fields sit at
// different offsets, and the records have different sizes.
#include "oa/sim/piece_query.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace {

namespace query = oa::sim::piece_query;

// Packed. The parent is the first word.
struct NarrowPiece {
    int32_t parent{};
    int32_t offset_x{};
    int32_t offset_y{};
    int32_t offset_z{};
    int32_t translation_x{};
    int32_t translation_y{};
    int32_t translation_z{};
    int16_t turn_xy{};
    int16_t turn_xz{};
    int16_t turn_yz{};
    int16_t spare{};
};

// The same words, after a lead-in and with gaps between them. Longer than
// the packed record, and no field shares the packed record's offset.
struct WidePiece {
    uint8_t lead[25]{};
    int32_t offset_z{};
    uint8_t gap_after_offset_z[5]{};
    int32_t translation_y{};
    int16_t turn_yz{};
    uint8_t gap_after_turn[7]{};
    int32_t parent{};
    int32_t offset_x{};
    uint8_t gap_after_offset_x[3]{};
    int32_t translation_x{};
    int16_t turn_xy{};
    int32_t offset_y{};
    int32_t translation_z{};
    int16_t turn_xz{};
    uint8_t tail[9]{};
};

static_assert(sizeof(NarrowPiece) != sizeof(WidePiece));
static_assert(sizeof(WidePiece) > sizeof(NarrowPiece));
static_assert(offsetof(NarrowPiece, parent) != offsetof(WidePiece, parent));
static_assert(offsetof(NarrowPiece, offset_x) != offsetof(WidePiece, offset_x));
static_assert(offsetof(NarrowPiece, offset_y) != offsetof(WidePiece, offset_y));
static_assert(offsetof(NarrowPiece, offset_z) != offsetof(WidePiece, offset_z));
static_assert(offsetof(NarrowPiece, translation_x) != offsetof(WidePiece, translation_x));
static_assert(offsetof(NarrowPiece, turn_xy) != offsetof(WidePiece, turn_xy));
static_assert(offsetof(NarrowPiece, turn_xz) != offsetof(WidePiece, turn_xz));
static_assert(offsetof(NarrowPiece, turn_yz) != offsetof(WidePiece, turn_yz));
static_assert(offsetof(WidePiece, parent) != 0);
static_assert(offsetof(WidePiece, offset_x) != 4);

template <class Piece>
struct FieldTable {
    const Piece* pieces{};
    int32_t count{};

    [[nodiscard]] int32_t piece_count() const { return count; }

    [[nodiscard]] int32_t parent_of(int32_t piece) const { return pieces[piece].parent; }

    [[nodiscard]] int32_t offset_x(int32_t piece) const { return pieces[piece].offset_x; }

    [[nodiscard]] int32_t offset_y(int32_t piece) const { return pieces[piece].offset_y; }

    [[nodiscard]] int32_t offset_z(int32_t piece) const { return pieces[piece].offset_z; }

    [[nodiscard]] int32_t translation_x(int32_t piece) const { return pieces[piece].translation_x; }

    [[nodiscard]] int32_t translation_y(int32_t piece) const { return pieces[piece].translation_y; }

    [[nodiscard]] int32_t translation_z(int32_t piece) const { return pieces[piece].translation_z; }

    [[nodiscard]] int16_t turn_xy(int32_t piece) const { return pieces[piece].turn_xy; }

    [[nodiscard]] int16_t turn_xz(int32_t piece) const { return pieces[piece].turn_xz; }

    [[nodiscard]] int16_t turn_yz(int32_t piece) const { return pieces[piece].turn_yz; }
};

// Angle words after different lead-ins, so a piece record and a unit record
// are not the same shape.
struct PieceAngles {
    uint8_t lead[4]{};
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
};

struct UnitAngles {
    uint8_t lead[13]{};
    int16_t yz{};
    uint8_t gap[6]{};
    int16_t xy{};
    int16_t xz{};
    uint8_t tail[8]{};
};

static_assert(sizeof(PieceAngles) != sizeof(UnitAngles));
static_assert(offsetof(PieceAngles, xy) != offsetof(UnitAngles, xy));
static_assert(offsetof(PieceAngles, xz) != offsetof(UnitAngles, xz));
static_assert(offsetof(PieceAngles, yz) != offsetof(UnitAngles, yz));

// A vertex longer than three words, with Z first.
struct WideVertex {
    uint8_t lead[9]{};
    int32_t z{};
    uint8_t gap[3]{};
    int32_t x{};
    int16_t unused{};
    int32_t y{};
    uint8_t tail[4]{};
};

struct PackedVertex {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

static_assert(sizeof(WideVertex) != sizeof(PackedVertex));
static_assert(offsetof(WideVertex, x) != offsetof(PackedVertex, x));
static_assert(offsetof(WideVertex, y) != offsetof(PackedVertex, y));
static_assert(offsetof(WideVertex, z) != offsetof(PackedVertex, z));
static_assert(offsetof(WideVertex, x) != 0);

void fill_chain(auto& root, auto& child, auto& grandchild) {
    root.parent = -1;
    root.offset_x = 10;
    root.offset_y = 20;
    root.offset_z = 30;
    root.translation_x = 1;
    root.translation_y = 2;
    root.translation_z = 3;
    child.parent = 0;
    child.offset_x = 100;
    child.offset_y = 0;
    child.offset_z = 0;
    child.translation_x = 5;
    child.translation_y = 0;
    child.translation_z = 0;
    grandchild.parent = 1;
    grandchild.offset_x = 0;
    grandchild.offset_y = 7;
    grandchild.offset_z = 0;
}

// One pair turn, matching turn_pair, so the expected point is not the walk.
void turn_pair(int32_t& a, int32_t& b, int16_t angle) {
    if (angle == 0 || (a == 0 && b == 0))
        return;
    const auto rotated = oa::base::game_math::rotate_pair(a, b, angle);
    a = query::low32(std::llrint(rotated.first));
    b = query::low32(std::llrint(rotated.second));
}

void same_point(query::Vec3 point, int32_t x, int32_t y, int32_t z) {
    OA_CHECK(point.x == x);
    OA_CHECK(point.y == y);
    OA_CHECK(point.z == z);
}

template <class Piece>
void walk_one_shape(const Piece& root, const Piece& child, const Piece& grandchild) {
    const Piece pieces[]{root, child, grandchild};
    FieldTable<Piece> table{pieces, 3};

    // No ancestor, so the root's own turn and the unit's angles do nothing.
    Piece rooted = root;
    rooted.turn_xy = 16384;
    const Piece rooted_pieces[]{rooted};
    FieldTable<Piece> rooted_table{rooted_pieces, 1};
    const query::Vec3 at_root =
        query::model_position(rooted_table, 0, query::Turns{1000, 2000, 3000});
    same_point(at_root, 11, 22, -33);

    // Child offset and translation, then the root's, and Z negated.
    same_point(query::model_position(table, 1, {}), 116, 22, -33);
    const query::Vec3 at_grandchild = query::model_position(table, 2, {});
    same_point(at_grandchild, 116, 29, -33);

    const query::Vec3 missing = query::model_position(table, -1, {});
    same_point(missing, 0, 0, 0);
    const query::Vec3 past = query::model_position(table, 3, {});
    same_point(past, 0, 0, 0);

    const query::WorldPoint on_map = query::world_point(at_grandchild, 1000, 2000, 3000);
    OA_CHECK(on_map.x == 1116U);
    OA_CHECK(on_map.y == 2029U);
    OA_CHECK(on_map.z == 2967U);
    const query::WorldPoint absent = query::world_point(missing, 0xffffffffU, 7, 8);
    OA_CHECK(absent.x == 0xffffffffU);
    OA_CHECK(absent.y == 7U);
    OA_CHECK(absent.z == 8U);

    // A piece's own turn is not applied. An ancestor's turn is.
    Piece spun_child = child;
    Piece spun_grandchild = grandchild;
    spun_child.turn_xy = 4000;
    spun_grandchild.turn_xy = 9000;
    const Piece spun[]{root, spun_child, spun_grandchild};
    FieldTable<Piece> spun_table{spun, 3};
    same_point(query::model_position(spun_table, 1, {}), 116, 22, -33);
    int32_t spun_x = 0;
    int32_t spun_y = 7;
    turn_pair(spun_x, spun_y, spun_child.turn_xy);
    const query::Vec3 at_spun = query::model_position(spun_table, 2, {});
    same_point(at_spun, spun_x + 116, spun_y + 22, -33);
    OA_CHECK(at_spun.x != 116 || at_spun.y != 29);
}

void both_shapes_agree() {
    NarrowPiece narrow_root{};
    NarrowPiece narrow_child{};
    NarrowPiece narrow_grandchild{};
    WidePiece wide_root{};
    WidePiece wide_child{};
    WidePiece wide_grandchild{};
    fill_chain(narrow_root, narrow_child, narrow_grandchild);
    fill_chain(wide_root, wide_child, wide_grandchild);
    walk_one_shape(narrow_root, narrow_child, narrow_grandchild);
    walk_one_shape(wide_root, wide_child, wide_grandchild);

    const NarrowPiece narrow_pieces[]{narrow_root, narrow_child, narrow_grandchild};
    const WidePiece wide_pieces[]{wide_root, wide_child, wide_grandchild};
    const query::Vec3 narrow_at =
        query::model_position(FieldTable<NarrowPiece>{narrow_pieces, 3}, 2, {});
    const query::Vec3 wide_at = query::model_position(FieldTable<WidePiece>{wide_pieces, 3}, 2, {});
    same_point(wide_at, narrow_at.x, narrow_at.y, narrow_at.z);
}

void root_attitude_turns_only_the_root() {
    constexpr int16_t attitude = 1000;
    NarrowPiece root{};
    root.parent = -1;
    NarrowPiece parent{};
    parent.parent = 0;
    NarrowPiece child{};
    child.parent = 1;
    child.offset_y = 500;
    const NarrowPiece pieces[]{root, parent, child};
    FieldTable<NarrowPiece> table{pieces, 3};
    const query::Vec3 once = query::model_position(table, 2, query::Turns{attitude, 0, 0});

    int32_t x = 0;
    int32_t y = 500;
    turn_pair(x, y, attitude);
    same_point(once, x, y, 0);

    int32_t twice_x = x;
    int32_t twice_y = y;
    turn_pair(twice_x, twice_y, attitude);
    OA_CHECK(once.x != twice_x || once.y != twice_y);

    // The same attitude does not turn the root piece itself.
    root.offset_x = 8;
    const NarrowPiece roots[]{root};
    const query::Vec3 unturned =
        query::model_position(FieldTable<NarrowPiece>{roots, 1}, 0, query::Turns{attitude, 0, 0});
    same_point(unturned, 8, 0, 0);
}

void coordinates_keep_their_low_bits() {
    NarrowPiece root{};
    root.parent = -5; // any negative parent ends the walk
    root.offset_x = 2147483647;
    root.translation_x = 2;
    root.offset_z = -2147483647 - 1; // negation leaves this value
    const NarrowPiece pieces[]{root};
    const query::Vec3 at = query::model_position(FieldTable<NarrowPiece>{pieces, 1}, 0, {});
    same_point(at, -2147483647, 0, -2147483647 - 1);

    const query::WorldPoint wrapped = query::world_point(query::Vec3{1, -1, 0}, 0xffffffffU, 0, 5);
    OA_CHECK(wrapped.x == 0U);
    OA_CHECK(wrapped.y == 0xffffffffU);
    OA_CHECK(wrapped.z == 5U);
}

void direction_wraps_on_both_shapes() {
    PieceAngles piece{};
    piece.xy = 0x7fff;
    piece.xz = -1;
    piece.yz = 3;
    UnitAngles unit{};
    unit.xy = 1;
    unit.xz = 1;
    unit.yz = -5;
    const query::Turns sum = query::piece_direction(piece, unit);
    OA_CHECK(sum.xy == static_cast<int16_t>(0x8000));
    OA_CHECK(sum.xz == 0);
    OA_CHECK(sum.yz == -2);

    struct PackedAngles {
        int16_t xy{};
        int16_t xz{};
        int16_t yz{};
    };

    static_assert(sizeof(PackedAngles) != sizeof(PieceAngles));
    static_assert(offsetof(PackedAngles, xy) != offsetof(PieceAngles, xy));
    const PackedAngles packed{piece.xy, piece.xz, piece.yz};
    const PackedAngles packed_unit{unit.xy, unit.xz, unit.yz};
    const query::Turns again = query::piece_direction(packed, packed_unit);
    OA_CHECK(again.xy == sum.xy && again.xz == sum.xz && again.yz == sum.yz);
}

void box_uses_the_vertex_record() {
    const WideVertex wide[]{
        WideVertex{.z = 8, .x = 4, .y = -2},
        WideVertex{.z = 0, .x = -6, .y = 1},
    };
    const PackedVertex packed[]{
        PackedVertex{4, -2, 8},
        PackedVertex{-6, 1, 0},
    };
    const query::WorldPoint from_wide = query::vertex_box_center(
        wide, 2, &WideVertex::x, &WideVertex::y, &WideVertex::z, 10, 20, 30
    );
    const query::WorldPoint from_packed = query::vertex_box_center(
        packed, 2, &PackedVertex::x, &PackedVertex::y, &PackedVertex::z, 10, 20, 30
    );
    // Min and max start at the origin, so Z's low corner stays 0. Y's centre
    // is (-2 + 1) / 2, which is 0 toward zero.
    OA_CHECK(from_wide.x == 9U);
    OA_CHECK(from_wide.y == 20U);
    OA_CHECK(from_wide.z == 34U);
    OA_CHECK(from_packed.x == from_wide.x);
    OA_CHECK(from_packed.y == from_wide.y);
    OA_CHECK(from_packed.z == from_wide.z);

    const query::WorldPoint empty =
        query::vertex_box_center(wide, 0, &WideVertex::x, &WideVertex::y, &WideVertex::z, 4, 5, 6);
    OA_CHECK(empty.x == 4U && empty.y == 5U && empty.z == 6U);

    const query::WorldPoint corners = query::box_center(-3, -1, 0, 5, 3, 2, 10, 20, 30);
    OA_CHECK(corners.x == 11U);
    OA_CHECK(corners.y == 21U);
    OA_CHECK(corners.z == 31U);
}

void queries_follow_the_caller() {
    int asks = 0;
    const auto ask_weapon = [&](uint8_t slot, std::array<int32_t, 4>& args) {
        ++asks;
        args[0] = static_cast<int32_t>(slot) + 7;
    };
    int placed = -1;
    const auto place = [&](uint32_t piece) {
        placed = static_cast<int>(piece);
        return piece;
    };
    OA_CHECK(query::weapon_piece(false, 0, 3, 99, ask_weapon) == 99U);
    OA_CHECK(asks == 0);
    OA_CHECK(query::weapon_world(true, 3, 3, 99, ask_weapon, place) == 99U);
    OA_CHECK(asks == 0 && placed == 99);
    OA_CHECK(query::weapon_world(true, 1, 3, 99, ask_weapon, place) == 8U);
    OA_CHECK(asks == 1 && placed == 8);

    int weapon_calls = 0;
    const auto weapon = [&](uint8_t slot) {
        ++weapon_calls;
        return static_cast<uint32_t>(slot) + 20U;
    };
    const auto ask_aim = [&](uint8_t, std::array<int32_t, 4>& args) { args[0] = args[0]; };
    OA_CHECK(query::aim_from_world(false, 0, 3, -1, 50, ask_aim, weapon, place) == 50U);
    OA_CHECK(weapon_calls == 0 && placed == 50);
    OA_CHECK(query::aim_from_world(true, 2, 3, -1, 50, ask_aim, weapon, place) == 22U);
    OA_CHECK(weapon_calls == 1 && placed == 22);
    const auto ask_set = [&](uint8_t, std::array<int32_t, 4>& args) { args[0] = 4; };
    OA_CHECK(query::aim_from_world(true, 2, 3, -1, 50, ask_set, weapon, place) == 4U);
    OA_CHECK(weapon_calls == 1 && placed == 4);

    int named = 0;
    const auto ask_named = [&](std::array<int32_t, 4>& args) {
        ++named;
        args[0] = 9;
    };
    OA_CHECK(query::placed_piece(false, 0, ask_named, place) == 0U);
    OA_CHECK(named == 0 && placed == 0);
    OA_CHECK(query::placed_piece(true, 0, ask_named, place) == 9U);
    OA_CHECK(named == 1 && placed == 9);
}

} // namespace

int main() {
    both_shapes_agree();
    root_attitude_turns_only_the_root();
    coordinates_keep_their_low_bits();
    direction_wraps_on_both_shapes();
    box_uses_the_vertex_record();
    queries_follow_the_caller();
    return oa::test::check_exit_status();
}
