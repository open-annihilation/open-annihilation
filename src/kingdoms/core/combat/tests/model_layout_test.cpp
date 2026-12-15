// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/core/unit.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace {
using namespace oa::kingdoms;

static_assert(alignof(KingdomsModelObject) == 1 && alignof(KingdomsModelPiece) == 1);
static_assert(alignof(KingdomsModelNode) == 1 && alignof(KingdomsModelFace) == 1);
static_assert(std::is_trivially_copyable_v<KingdomsModelObject>);
static_assert(std::is_trivially_copyable_v<KingdomsModelPiece>);
static_assert(std::is_trivially_copyable_v<KingdomsModelNode>);
static_assert(std::is_trivially_copyable_v<KingdomsModelFace>);
static_assert(offsetof(KingdomsUnit, script_machine) == 0xc0);
static_assert(offsetof(KingdomsUnitDef, model) == 0x2a0);

void check_live_model() {
    struct {
        KingdomsModelObject object;
        KingdomsModelPiece pieces[2];
    } model{};

    model.object.piece_count = 2;
    model.object.bank = 1;
    model.object.pitch = 3;
    model.object.root_piece = 0x204;
    model.object.shadow.detail_divisor = 4;
    model.object.ring.sequence = 5;
    model.object.alternate_shadow.sequence = 6;
    model.pieces[1].pitch = 7;
    model.pieces[1].bank = 8;
    model.pieces[1].vertices = 9;
    model.pieces[1].transform_stamp = 0xabcd;
    model.pieces[1].flags = 2;
    model.pieces[1].child = 0x1cc;
    const auto* bytes = reinterpret_cast<const unsigned char*>(&model);
    OA_CHECK(sizeof(model) == 0x23c);
    OA_CHECK(bytes[0xe4] == 4 && bytes[0x194] == 5 && bytes[0x1b8] == 6);
    OA_CHECK(bytes[0x1c0] == 1 && bytes[0x1c4] == 3);
    OA_CHECK(bytes[0x1c8] == 4 && bytes[0x1c9] == 2);
    OA_CHECK(bytes[0x214] == 7 && bytes[0x218] == 8);
    OA_CHECK(bytes[0x228] == 9 && bytes[0x22c] == 0xcd && bytes[0x22d] == 0xab);
    OA_CHECK(bytes[0x22e] == 2 && bytes[0x234] == 0xcc && bytes[0x235] == 1);
}

void check_geometry() {
    KingdomsModelNode node{};
    node.selection_face = -1;
    node.offset.z = -65536;
    node.vertices = 11;
    node.faces = 12;
    node.sibling = 13;
    node.child = 14;
    const auto* bytes = reinterpret_cast<const unsigned char*>(&node);
    OA_CHECK(sizeof(node) == 0x34);
    OA_CHECK(bytes[0xc] == 0xff && bytes[0x1a] == 0xff);
    OA_CHECK(bytes[0x24] == 11 && bytes[0x28] == 12);
    OA_CHECK(bytes[0x2c] == 13 && bytes[0x30] == 14);

    KingdomsModelFace faces[2]{};
    faces[0].texture.source = {15, 18, 19};
    faces[1].vertex_indices = 16;
    faces[1].texture.animation = {3, 4, 1, {}, 17};
    faces[1].flags = 2;
    bytes = reinterpret_cast<const unsigned char*>(&faces);
    OA_CHECK(sizeof(faces) == 0x40);
    OA_CHECK(bytes[0x10] == 15 && bytes[0x14] == 18 && bytes[0x18] == 19);
    OA_CHECK(bytes[0x2c] == 16);
    OA_CHECK(bytes[0x30] == 3 && bytes[0x32] == 4 && bytes[0x34] == 1);
    OA_CHECK(bytes[0x38] == 17 && bytes[0x3c] == 2);
}
} // namespace

int main() {
    check_live_model();
    check_geometry();
    return oa::test::check_exit_status();
}
