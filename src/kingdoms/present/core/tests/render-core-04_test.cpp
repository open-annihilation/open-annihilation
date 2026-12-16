// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved picture rows, model packing and bounds, display colours and shared draws.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/geometry.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/test/check.hpp"
#include "picture_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <vector>

namespace {
using namespace oa::kingdoms::present::core;
using oa::kingdoms::oa_ref32;
namespace bank = oa::data::save_bank;
namespace tables = oa::formats::palette_sets;

// Reference cases, generated: set tgswzhyrtw, 5 cases. Do not edit by hand.
enum NodeSizeBuffer : int8_t { node_size_tree };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NodeSizeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NodeSizeCase {
    NodeSizeRef tree_arg{};
    int32_t tree_vertex_count{};
    int32_t tree_faces{};
    NodeSizeRef tree_name{};
    NodeSizeRef tree_extra{};
    NodeSizeRef tree_vertices{};
    NodeSizeRef tree_primitives{};
    NodeSizeRef tree_sibling{};
    NodeSizeRef tree_child{};
    NodeSizeRef tree_data{};
    NodeSizeRef tree_indices{};
    NodeSizeRef tree_texture{};
    NodeSizeRef tree_pair{};
    uint32_t result{};
};

inline constexpr NodeSizeCase node_size_cases[] = {
    {{node_size_tree, 0},
     3,
     2,
     {node_size_tree, 156},
     {node_size_tree, 161},
     {node_size_tree, 272},
     {node_size_tree, 180},
     {node_size_tree, 52},
     {node_size_tree, 104},
     {node_size_tree, 244},
     {node_size_tree, 256},
     {node_size_tree, 266},
     {node_size_tree, 262},
     300u},
    {{node_size_tree, 0},
     3,
     1,
     {node_size_tree, 156},
     {node_size_tree, 161},
     {node_size_tree, 272},
     {node_size_tree, 180},
     {node_size_tree, 52},
     {node_size_tree, 104},
     {node_size_tree, 244},
     {node_size_tree, 256},
     {node_size_tree, 266},
     {node_size_tree, 262},
     264u},
    {{node_size_tree, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     52u},
    {{node_size_tree, 0},
     0,
     0,
     {-1, 0},
     {node_size_tree, 160},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {node_size_tree, 104},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     108u},
    {{node_size_tree, 0},
     1073741825,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     64u},
};
// End of reference cases tgswzhyrtw.

// Reference cases, generated: set pzvqzygkmw, 4 cases. Do not edit by hand.
enum PackNodeBuffer : int8_t { pack_node_packed, pack_node_tree };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PackNodeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PackNodeCase {
    PackNodeRef packed_arg{};
    PackNodeRef tree_arg{};
    int32_t tree_vertex_count{};
    int32_t tree_faces{};
    PackNodeRef tree_name{};
    PackNodeRef tree_extra{};
    PackNodeRef tree_vertices{};
    PackNodeRef tree_primitives{};
    PackNodeRef tree_sibling{};
    PackNodeRef tree_child{};
    PackNodeRef tree_data{};
    PackNodeRef tree_indices{};
    PackNodeRef tree_texture{};
    PackNodeRef tree_pair{};
    PackNodeRef result{};
    /// Index into pack_node_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PackNodeCase pack_node_cases[] = {
    {{pack_node_packed, 0},
     {pack_node_tree, 0},
     3,
     2,
     {pack_node_tree, 156},
     {pack_node_tree, 161},
     {pack_node_tree, 272},
     {pack_node_tree, 180},
     {pack_node_tree, 52},
     {pack_node_tree, 104},
     {pack_node_tree, 244},
     {pack_node_tree, 256},
     {pack_node_tree, 266},
     {pack_node_tree, 262},
     {pack_node_packed, 300},
     0,
     293},
    {{pack_node_packed, 0},
     {pack_node_tree, 0},
     3,
     1,
     {pack_node_tree, 156},
     {pack_node_tree, 161},
     {pack_node_tree, 272},
     {pack_node_tree, 180},
     {pack_node_tree, 52},
     {pack_node_tree, 104},
     {pack_node_tree, 244},
     {pack_node_tree, 256},
     {pack_node_tree, 266},
     {pack_node_tree, 262},
     {pack_node_packed, 264},
     293,
     257},
    {{pack_node_packed, 0},
     {pack_node_tree, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {pack_node_packed, 52},
     550,
     52},
    {{pack_node_packed, 0},
     {pack_node_tree, 0},
     0,
     0,
     {-1, 0},
     {pack_node_tree, 160},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {pack_node_tree, 104},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {pack_node_packed, 108},
     602,
     105},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PackNodeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PackNodeChange pack_node_changes[] = {
    {pack_node_packed, 0, 0x01},   {pack_node_packed, 1, 0x00},   {pack_node_packed, 2, 0x00},
    {pack_node_packed, 3, 0x00},   {pack_node_packed, 4, 0x03},   {pack_node_packed, 5, 0x00},
    {pack_node_packed, 6, 0x00},   {pack_node_packed, 7, 0x00},   {pack_node_packed, 8, 0x02},
    {pack_node_packed, 9, 0x00},   {pack_node_packed, 10, 0x00},  {pack_node_packed, 11, 0x00},
    {pack_node_packed, 12, 0xff},  {pack_node_packed, 13, 0xff},  {pack_node_packed, 14, 0xff},
    {pack_node_packed, 15, 0xff},  {pack_node_packed, 16, 0x02},  {pack_node_packed, 17, 0x00},
    {pack_node_packed, 18, 0x00},  {pack_node_packed, 19, 0x00},  {pack_node_packed, 20, 0xf7},
    {pack_node_packed, 21, 0xff},  {pack_node_packed, 22, 0xff},  {pack_node_packed, 23, 0xff},
    {pack_node_packed, 24, 0x07},  {pack_node_packed, 25, 0x00},  {pack_node_packed, 26, 0x00},
    {pack_node_packed, 27, 0x00},  {pack_node_packed, 28, 0x34},  {pack_node_packed, 29, 0x10},
    {pack_node_packed, 30, 0x00},  {pack_node_packed, 31, 0x38},  {pack_node_packed, 32, 0x3c},
    {pack_node_packed, 33, 0x10},  {pack_node_packed, 34, 0x00},  {pack_node_packed, 35, 0x38},
    {pack_node_packed, 36, 0x40},  {pack_node_packed, 37, 0x10},  {pack_node_packed, 38, 0x00},
    {pack_node_packed, 39, 0x38},  {pack_node_packed, 40, 0x64},  {pack_node_packed, 41, 0x10},
    {pack_node_packed, 42, 0x00},  {pack_node_packed, 43, 0x38},  {pack_node_packed, 44, 0xc4},
    {pack_node_packed, 45, 0x10},  {pack_node_packed, 46, 0x00},  {pack_node_packed, 47, 0x38},
    {pack_node_packed, 48, 0xf8},  {pack_node_packed, 49, 0x10},  {pack_node_packed, 50, 0x00},
    {pack_node_packed, 51, 0x38},  {pack_node_packed, 52, 0x71},  {pack_node_packed, 53, 0x75},
    {pack_node_packed, 54, 0x61},  {pack_node_packed, 55, 0x64},  {pack_node_packed, 56, 0x00},
    {pack_node_packed, 60, 0x61},  {pack_node_packed, 61, 0x62},  {pack_node_packed, 62, 0x63},
    {pack_node_packed, 63, 0x00},  {pack_node_packed, 64, 0x05},  {pack_node_packed, 65, 0x00},
    {pack_node_packed, 66, 0x00},  {pack_node_packed, 67, 0x00},  {pack_node_packed, 68, 0xe2},
    {pack_node_packed, 69, 0xff},  {pack_node_packed, 70, 0xff},  {pack_node_packed, 71, 0xff},
    {pack_node_packed, 72, 0x0b},  {pack_node_packed, 73, 0x00},  {pack_node_packed, 74, 0x00},
    {pack_node_packed, 75, 0x00},  {pack_node_packed, 76, 0xfd},  {pack_node_packed, 77, 0xff},
    {pack_node_packed, 78, 0xff},  {pack_node_packed, 79, 0xff},  {pack_node_packed, 80, 0x08},
    {pack_node_packed, 81, 0x00},  {pack_node_packed, 82, 0x00},  {pack_node_packed, 83, 0x00},
    {pack_node_packed, 84, 0x16},  {pack_node_packed, 85, 0x00},  {pack_node_packed, 86, 0x00},
    {pack_node_packed, 87, 0x00},  {pack_node_packed, 88, 0x20},  {pack_node_packed, 89, 0x00},
    {pack_node_packed, 90, 0x00},  {pack_node_packed, 91, 0x00},  {pack_node_packed, 92, 0x01},
    {pack_node_packed, 93, 0x00},  {pack_node_packed, 94, 0x00},  {pack_node_packed, 95, 0x00},
    {pack_node_packed, 96, 0xfc},  {pack_node_packed, 97, 0xff},  {pack_node_packed, 98, 0xff},
    {pack_node_packed, 99, 0xff},  {pack_node_packed, 100, 0x35}, {pack_node_packed, 101, 0x00},
    {pack_node_packed, 102, 0x00}, {pack_node_packed, 103, 0x00}, {pack_node_packed, 104, 0x03},
    {pack_node_packed, 105, 0x00}, {pack_node_packed, 106, 0x00}, {pack_node_packed, 107, 0x00},
    {pack_node_packed, 108, 0xa4}, {pack_node_packed, 109, 0x10}, {pack_node_packed, 110, 0x00},
    {pack_node_packed, 111, 0x38}, {pack_node_packed, 112, 0xb0}, {pack_node_packed, 113, 0x10},
    {pack_node_packed, 114, 0x00}, {pack_node_packed, 115, 0x38}, {pack_node_packed, 116, 0xb8},
    {pack_node_packed, 117, 0x10}, {pack_node_packed, 118, 0x00}, {pack_node_packed, 119, 0x38},
    {pack_node_packed, 120, 0x7b}, {pack_node_packed, 121, 0x00}, {pack_node_packed, 122, 0x00},
    {pack_node_packed, 123, 0x00}, {pack_node_packed, 124, 0xea}, {pack_node_packed, 125, 0x00},
    {pack_node_packed, 126, 0x00}, {pack_node_packed, 127, 0x00}, {pack_node_packed, 128, 0x01},
    {pack_node_packed, 129, 0x00}, {pack_node_packed, 130, 0x00}, {pack_node_packed, 131, 0x00},
    {pack_node_packed, 132, 0x2d}, {pack_node_packed, 133, 0x00}, {pack_node_packed, 134, 0x00},
    {pack_node_packed, 135, 0x00}, {pack_node_packed, 136, 0x02}, {pack_node_packed, 137, 0x00},
    {pack_node_packed, 138, 0x00}, {pack_node_packed, 139, 0x00}, {pack_node_packed, 140, 0x00},
    {pack_node_packed, 141, 0x00}, {pack_node_packed, 142, 0x00}, {pack_node_packed, 143, 0x00},
    {pack_node_packed, 144, 0xc0}, {pack_node_packed, 145, 0x10}, {pack_node_packed, 146, 0x00},
    {pack_node_packed, 147, 0x38}, {pack_node_packed, 148, 0x00}, {pack_node_packed, 149, 0x00},
    {pack_node_packed, 150, 0x00}, {pack_node_packed, 151, 0x00}, {pack_node_packed, 152, 0x00},
    {pack_node_packed, 153, 0x00}, {pack_node_packed, 154, 0x00}, {pack_node_packed, 155, 0x00},
    {pack_node_packed, 156, 0x00}, {pack_node_packed, 157, 0x00}, {pack_node_packed, 158, 0x00},
    {pack_node_packed, 159, 0x00}, {pack_node_packed, 160, 0x00}, {pack_node_packed, 161, 0x00},
    {pack_node_packed, 162, 0x00}, {pack_node_packed, 163, 0x00}, {pack_node_packed, 164, 0x04},
    {pack_node_packed, 165, 0x00}, {pack_node_packed, 166, 0x00}, {pack_node_packed, 167, 0x00},
    {pack_node_packed, 168, 0x16}, {pack_node_packed, 169, 0x00}, {pack_node_packed, 170, 0x00},
    {pack_node_packed, 171, 0x00}, {pack_node_packed, 172, 0x23}, {pack_node_packed, 173, 0x00},
    {pack_node_packed, 174, 0x00}, {pack_node_packed, 175, 0x00}, {pack_node_packed, 176, 0x01},
    {pack_node_packed, 177, 0x00}, {pack_node_packed, 178, 0x02}, {pack_node_packed, 179, 0x00},
    {pack_node_packed, 180, 0x03}, {pack_node_packed, 181, 0x00}, {pack_node_packed, 184, 0x62},
    {pack_node_packed, 185, 0x72}, {pack_node_packed, 186, 0x69}, {pack_node_packed, 187, 0x63},
    {pack_node_packed, 188, 0x6b}, {pack_node_packed, 189, 0x00}, {pack_node_packed, 192, 0x05},
    {pack_node_packed, 193, 0x00}, {pack_node_packed, 194, 0x04}, {pack_node_packed, 195, 0x00},
    {pack_node_packed, 196, 0x07}, {pack_node_packed, 197, 0x00}, {pack_node_packed, 198, 0x00},
    {pack_node_packed, 199, 0x00}, {pack_node_packed, 200, 0x00}, {pack_node_packed, 201, 0x00},
    {pack_node_packed, 202, 0x00}, {pack_node_packed, 203, 0x00}, {pack_node_packed, 204, 0x00},
    {pack_node_packed, 205, 0x00}, {pack_node_packed, 206, 0x00}, {pack_node_packed, 207, 0x00},
    {pack_node_packed, 208, 0x09}, {pack_node_packed, 209, 0x00}, {pack_node_packed, 210, 0x00},
    {pack_node_packed, 211, 0x00}, {pack_node_packed, 212, 0x00}, {pack_node_packed, 213, 0x00},
    {pack_node_packed, 214, 0x00}, {pack_node_packed, 215, 0x00}, {pack_node_packed, 216, 0x00},
    {pack_node_packed, 217, 0x00}, {pack_node_packed, 218, 0x00}, {pack_node_packed, 219, 0x00},
    {pack_node_packed, 220, 0x00}, {pack_node_packed, 221, 0x00}, {pack_node_packed, 222, 0x00},
    {pack_node_packed, 223, 0x00}, {pack_node_packed, 224, 0x00}, {pack_node_packed, 225, 0x00},
    {pack_node_packed, 226, 0x00}, {pack_node_packed, 227, 0x00}, {pack_node_packed, 228, 0x00},
    {pack_node_packed, 229, 0x00}, {pack_node_packed, 230, 0x00}, {pack_node_packed, 231, 0x00},
    {pack_node_packed, 232, 0xf8}, {pack_node_packed, 233, 0x10}, {pack_node_packed, 234, 0x00},
    {pack_node_packed, 235, 0x38}, {pack_node_packed, 236, 0xf8}, {pack_node_packed, 237, 0x10},
    {pack_node_packed, 238, 0x00}, {pack_node_packed, 239, 0x38}, {pack_node_packed, 240, 0x00},
    {pack_node_packed, 241, 0x00}, {pack_node_packed, 242, 0x00}, {pack_node_packed, 243, 0x00},
    {pack_node_packed, 244, 0x00}, {pack_node_packed, 245, 0x00}, {pack_node_packed, 246, 0x00},
    {pack_node_packed, 247, 0x00}, {pack_node_packed, 248, 0x63}, {pack_node_packed, 249, 0x00},
    {pack_node_packed, 250, 0x00}, {pack_node_packed, 251, 0x00}, {pack_node_packed, 252, 0x00},
    {pack_node_packed, 253, 0x00}, {pack_node_packed, 254, 0x00}, {pack_node_packed, 255, 0x00},
    {pack_node_packed, 256, 0x00}, {pack_node_packed, 257, 0x00}, {pack_node_packed, 258, 0x00},
    {pack_node_packed, 259, 0x00}, {pack_node_packed, 260, 0x15}, {pack_node_packed, 261, 0x00},
    {pack_node_packed, 262, 0x00}, {pack_node_packed, 263, 0x00}, {pack_node_packed, 264, 0x00},
    {pack_node_packed, 265, 0x00}, {pack_node_packed, 266, 0x00}, {pack_node_packed, 267, 0x00},
    {pack_node_packed, 268, 0x00}, {pack_node_packed, 269, 0x00}, {pack_node_packed, 270, 0x00},
    {pack_node_packed, 271, 0x00}, {pack_node_packed, 272, 0x00}, {pack_node_packed, 273, 0x00},
    {pack_node_packed, 274, 0x00}, {pack_node_packed, 275, 0x00}, {pack_node_packed, 276, 0x00},
    {pack_node_packed, 277, 0x00}, {pack_node_packed, 278, 0x00}, {pack_node_packed, 279, 0x00},
    {pack_node_packed, 280, 0x00}, {pack_node_packed, 281, 0x00}, {pack_node_packed, 282, 0x00},
    {pack_node_packed, 283, 0x00}, {pack_node_packed, 284, 0x2c}, {pack_node_packed, 285, 0x11},
    {pack_node_packed, 286, 0x00}, {pack_node_packed, 287, 0x38}, {pack_node_packed, 288, 0x2c},
    {pack_node_packed, 289, 0x11}, {pack_node_packed, 290, 0x00}, {pack_node_packed, 291, 0x38},
    {pack_node_packed, 292, 0x00}, {pack_node_packed, 293, 0x00}, {pack_node_packed, 294, 0x00},
    {pack_node_packed, 295, 0x00}, {pack_node_packed, 296, 0x00}, {pack_node_packed, 297, 0x00},
    {pack_node_packed, 298, 0x00}, {pack_node_packed, 299, 0x00}, {pack_node_packed, 0, 0x01},
    {pack_node_packed, 1, 0x00},   {pack_node_packed, 2, 0x00},   {pack_node_packed, 3, 0x00},
    {pack_node_packed, 4, 0x03},   {pack_node_packed, 5, 0x00},   {pack_node_packed, 6, 0x00},
    {pack_node_packed, 7, 0x00},   {pack_node_packed, 8, 0x01},   {pack_node_packed, 9, 0x00},
    {pack_node_packed, 10, 0x00},  {pack_node_packed, 11, 0x00},  {pack_node_packed, 12, 0xff},
    {pack_node_packed, 13, 0xff},  {pack_node_packed, 14, 0xff},  {pack_node_packed, 15, 0xff},
    {pack_node_packed, 16, 0x02},  {pack_node_packed, 17, 0x00},  {pack_node_packed, 18, 0x00},
    {pack_node_packed, 19, 0x00},  {pack_node_packed, 20, 0xf7},  {pack_node_packed, 21, 0xff},
    {pack_node_packed, 22, 0xff},  {pack_node_packed, 23, 0xff},  {pack_node_packed, 24, 0x07},
    {pack_node_packed, 25, 0x00},  {pack_node_packed, 26, 0x00},  {pack_node_packed, 27, 0x00},
    {pack_node_packed, 28, 0x34},  {pack_node_packed, 29, 0x10},  {pack_node_packed, 30, 0x00},
    {pack_node_packed, 31, 0x38},  {pack_node_packed, 32, 0x3c},  {pack_node_packed, 33, 0x10},
    {pack_node_packed, 34, 0x00},  {pack_node_packed, 35, 0x38},  {pack_node_packed, 36, 0x40},
    {pack_node_packed, 37, 0x10},  {pack_node_packed, 38, 0x00},  {pack_node_packed, 39, 0x38},
    {pack_node_packed, 40, 0x64},  {pack_node_packed, 41, 0x10},  {pack_node_packed, 42, 0x00},
    {pack_node_packed, 43, 0x38},  {pack_node_packed, 44, 0xa0},  {pack_node_packed, 45, 0x10},
    {pack_node_packed, 46, 0x00},  {pack_node_packed, 47, 0x38},  {pack_node_packed, 48, 0xd4},
    {pack_node_packed, 49, 0x10},  {pack_node_packed, 50, 0x00},  {pack_node_packed, 51, 0x38},
    {pack_node_packed, 52, 0x71},  {pack_node_packed, 53, 0x75},  {pack_node_packed, 54, 0x61},
    {pack_node_packed, 55, 0x64},  {pack_node_packed, 56, 0x00},  {pack_node_packed, 60, 0x61},
    {pack_node_packed, 61, 0x62},  {pack_node_packed, 62, 0x63},  {pack_node_packed, 63, 0x00},
    {pack_node_packed, 64, 0x05},  {pack_node_packed, 65, 0x00},  {pack_node_packed, 66, 0x00},
    {pack_node_packed, 67, 0x00},  {pack_node_packed, 68, 0xe2},  {pack_node_packed, 69, 0xff},
    {pack_node_packed, 70, 0xff},  {pack_node_packed, 71, 0xff},  {pack_node_packed, 72, 0x0b},
    {pack_node_packed, 73, 0x00},  {pack_node_packed, 74, 0x00},  {pack_node_packed, 75, 0x00},
    {pack_node_packed, 76, 0xfd},  {pack_node_packed, 77, 0xff},  {pack_node_packed, 78, 0xff},
    {pack_node_packed, 79, 0xff},  {pack_node_packed, 80, 0x08},  {pack_node_packed, 81, 0x00},
    {pack_node_packed, 82, 0x00},  {pack_node_packed, 83, 0x00},  {pack_node_packed, 84, 0x16},
    {pack_node_packed, 85, 0x00},  {pack_node_packed, 86, 0x00},  {pack_node_packed, 87, 0x00},
    {pack_node_packed, 88, 0x20},  {pack_node_packed, 89, 0x00},  {pack_node_packed, 90, 0x00},
    {pack_node_packed, 91, 0x00},  {pack_node_packed, 92, 0x01},  {pack_node_packed, 93, 0x00},
    {pack_node_packed, 94, 0x00},  {pack_node_packed, 95, 0x00},  {pack_node_packed, 96, 0xfc},
    {pack_node_packed, 97, 0xff},  {pack_node_packed, 98, 0xff},  {pack_node_packed, 99, 0xff},
    {pack_node_packed, 100, 0x35}, {pack_node_packed, 101, 0x00}, {pack_node_packed, 102, 0x00},
    {pack_node_packed, 103, 0x00}, {pack_node_packed, 104, 0x03}, {pack_node_packed, 105, 0x00},
    {pack_node_packed, 106, 0x00}, {pack_node_packed, 107, 0x00}, {pack_node_packed, 108, 0x84},
    {pack_node_packed, 109, 0x10}, {pack_node_packed, 110, 0x00}, {pack_node_packed, 111, 0x38},
    {pack_node_packed, 112, 0x90}, {pack_node_packed, 113, 0x10}, {pack_node_packed, 114, 0x00},
    {pack_node_packed, 115, 0x38}, {pack_node_packed, 116, 0x98}, {pack_node_packed, 117, 0x10},
    {pack_node_packed, 118, 0x00}, {pack_node_packed, 119, 0x38}, {pack_node_packed, 120, 0x7b},
    {pack_node_packed, 121, 0x00}, {pack_node_packed, 122, 0x00}, {pack_node_packed, 123, 0x00},
    {pack_node_packed, 124, 0xea}, {pack_node_packed, 125, 0x00}, {pack_node_packed, 126, 0x00},
    {pack_node_packed, 127, 0x00}, {pack_node_packed, 128, 0x01}, {pack_node_packed, 129, 0x00},
    {pack_node_packed, 130, 0x00}, {pack_node_packed, 131, 0x00}, {pack_node_packed, 132, 0x04},
    {pack_node_packed, 133, 0x00}, {pack_node_packed, 134, 0x00}, {pack_node_packed, 135, 0x00},
    {pack_node_packed, 136, 0x16}, {pack_node_packed, 137, 0x00}, {pack_node_packed, 138, 0x00},
    {pack_node_packed, 139, 0x00}, {pack_node_packed, 140, 0x23}, {pack_node_packed, 141, 0x00},
    {pack_node_packed, 142, 0x00}, {pack_node_packed, 143, 0x00}, {pack_node_packed, 144, 0x01},
    {pack_node_packed, 145, 0x00}, {pack_node_packed, 146, 0x02}, {pack_node_packed, 147, 0x00},
    {pack_node_packed, 148, 0x03}, {pack_node_packed, 149, 0x00}, {pack_node_packed, 152, 0x62},
    {pack_node_packed, 153, 0x72}, {pack_node_packed, 154, 0x69}, {pack_node_packed, 155, 0x63},
    {pack_node_packed, 156, 0x6b}, {pack_node_packed, 157, 0x00}, {pack_node_packed, 160, 0x07},
    {pack_node_packed, 161, 0x00}, {pack_node_packed, 162, 0x00}, {pack_node_packed, 163, 0x00},
    {pack_node_packed, 164, 0x00}, {pack_node_packed, 165, 0x00}, {pack_node_packed, 166, 0x00},
    {pack_node_packed, 167, 0x00}, {pack_node_packed, 168, 0x00}, {pack_node_packed, 169, 0x00},
    {pack_node_packed, 170, 0x00}, {pack_node_packed, 171, 0x00}, {pack_node_packed, 172, 0x09},
    {pack_node_packed, 173, 0x00}, {pack_node_packed, 174, 0x00}, {pack_node_packed, 175, 0x00},
    {pack_node_packed, 176, 0x00}, {pack_node_packed, 177, 0x00}, {pack_node_packed, 178, 0x00},
    {pack_node_packed, 179, 0x00}, {pack_node_packed, 180, 0x00}, {pack_node_packed, 181, 0x00},
    {pack_node_packed, 182, 0x00}, {pack_node_packed, 183, 0x00}, {pack_node_packed, 184, 0x00},
    {pack_node_packed, 185, 0x00}, {pack_node_packed, 186, 0x00}, {pack_node_packed, 187, 0x00},
    {pack_node_packed, 188, 0x00}, {pack_node_packed, 189, 0x00}, {pack_node_packed, 190, 0x00},
    {pack_node_packed, 191, 0x00}, {pack_node_packed, 192, 0x00}, {pack_node_packed, 193, 0x00},
    {pack_node_packed, 194, 0x00}, {pack_node_packed, 195, 0x00}, {pack_node_packed, 196, 0xd4},
    {pack_node_packed, 197, 0x10}, {pack_node_packed, 198, 0x00}, {pack_node_packed, 199, 0x38},
    {pack_node_packed, 200, 0xd4}, {pack_node_packed, 201, 0x10}, {pack_node_packed, 202, 0x00},
    {pack_node_packed, 203, 0x38}, {pack_node_packed, 204, 0x00}, {pack_node_packed, 205, 0x00},
    {pack_node_packed, 206, 0x00}, {pack_node_packed, 207, 0x00}, {pack_node_packed, 208, 0x00},
    {pack_node_packed, 209, 0x00}, {pack_node_packed, 210, 0x00}, {pack_node_packed, 211, 0x00},
    {pack_node_packed, 212, 0x63}, {pack_node_packed, 213, 0x00}, {pack_node_packed, 214, 0x00},
    {pack_node_packed, 215, 0x00}, {pack_node_packed, 216, 0x00}, {pack_node_packed, 217, 0x00},
    {pack_node_packed, 218, 0x00}, {pack_node_packed, 219, 0x00}, {pack_node_packed, 220, 0x00},
    {pack_node_packed, 221, 0x00}, {pack_node_packed, 222, 0x00}, {pack_node_packed, 223, 0x00},
    {pack_node_packed, 224, 0x15}, {pack_node_packed, 225, 0x00}, {pack_node_packed, 226, 0x00},
    {pack_node_packed, 227, 0x00}, {pack_node_packed, 228, 0x00}, {pack_node_packed, 229, 0x00},
    {pack_node_packed, 230, 0x00}, {pack_node_packed, 231, 0x00}, {pack_node_packed, 232, 0x00},
    {pack_node_packed, 233, 0x00}, {pack_node_packed, 234, 0x00}, {pack_node_packed, 235, 0x00},
    {pack_node_packed, 236, 0x00}, {pack_node_packed, 237, 0x00}, {pack_node_packed, 238, 0x00},
    {pack_node_packed, 239, 0x00}, {pack_node_packed, 240, 0x00}, {pack_node_packed, 241, 0x00},
    {pack_node_packed, 242, 0x00}, {pack_node_packed, 243, 0x00}, {pack_node_packed, 244, 0x00},
    {pack_node_packed, 245, 0x00}, {pack_node_packed, 246, 0x00}, {pack_node_packed, 247, 0x00},
    {pack_node_packed, 248, 0x08}, {pack_node_packed, 249, 0x11}, {pack_node_packed, 250, 0x00},
    {pack_node_packed, 251, 0x38}, {pack_node_packed, 252, 0x08}, {pack_node_packed, 253, 0x11},
    {pack_node_packed, 254, 0x00}, {pack_node_packed, 255, 0x38}, {pack_node_packed, 256, 0x00},
    {pack_node_packed, 257, 0x00}, {pack_node_packed, 258, 0x00}, {pack_node_packed, 259, 0x00},
    {pack_node_packed, 260, 0x00}, {pack_node_packed, 261, 0x00}, {pack_node_packed, 262, 0x00},
    {pack_node_packed, 263, 0x00}, {pack_node_packed, 0, 0x00},   {pack_node_packed, 1, 0x00},
    {pack_node_packed, 2, 0x00},   {pack_node_packed, 3, 0x00},   {pack_node_packed, 4, 0x00},
    {pack_node_packed, 5, 0x00},   {pack_node_packed, 6, 0x00},   {pack_node_packed, 7, 0x00},
    {pack_node_packed, 8, 0x00},   {pack_node_packed, 9, 0x00},   {pack_node_packed, 10, 0x00},
    {pack_node_packed, 11, 0x00},  {pack_node_packed, 12, 0x00},  {pack_node_packed, 13, 0x00},
    {pack_node_packed, 14, 0x00},  {pack_node_packed, 15, 0x00},  {pack_node_packed, 16, 0x00},
    {pack_node_packed, 17, 0x00},  {pack_node_packed, 18, 0x00},  {pack_node_packed, 19, 0x00},
    {pack_node_packed, 20, 0x00},  {pack_node_packed, 21, 0x00},  {pack_node_packed, 22, 0x00},
    {pack_node_packed, 23, 0x00},  {pack_node_packed, 24, 0x00},  {pack_node_packed, 25, 0x00},
    {pack_node_packed, 26, 0x00},  {pack_node_packed, 27, 0x00},  {pack_node_packed, 28, 0x00},
    {pack_node_packed, 29, 0x00},  {pack_node_packed, 30, 0x00},  {pack_node_packed, 31, 0x00},
    {pack_node_packed, 32, 0x00},  {pack_node_packed, 33, 0x00},  {pack_node_packed, 34, 0x00},
    {pack_node_packed, 35, 0x00},  {pack_node_packed, 36, 0x34},  {pack_node_packed, 37, 0x10},
    {pack_node_packed, 38, 0x00},  {pack_node_packed, 39, 0x38},  {pack_node_packed, 40, 0x34},
    {pack_node_packed, 41, 0x10},  {pack_node_packed, 42, 0x00},  {pack_node_packed, 43, 0x38},
    {pack_node_packed, 44, 0x00},  {pack_node_packed, 45, 0x00},  {pack_node_packed, 46, 0x00},
    {pack_node_packed, 47, 0x00},  {pack_node_packed, 48, 0x00},  {pack_node_packed, 49, 0x00},
    {pack_node_packed, 50, 0x00},  {pack_node_packed, 51, 0x00},  {pack_node_packed, 0, 0x01},
    {pack_node_packed, 1, 0x00},   {pack_node_packed, 2, 0x00},   {pack_node_packed, 3, 0x00},
    {pack_node_packed, 4, 0x00},   {pack_node_packed, 5, 0x00},   {pack_node_packed, 6, 0x00},
    {pack_node_packed, 7, 0x00},   {pack_node_packed, 8, 0x00},   {pack_node_packed, 9, 0x00},
    {pack_node_packed, 10, 0x00},  {pack_node_packed, 11, 0x00},  {pack_node_packed, 12, 0xff},
    {pack_node_packed, 13, 0xff},  {pack_node_packed, 14, 0xff},  {pack_node_packed, 15, 0xff},
    {pack_node_packed, 16, 0x02},  {pack_node_packed, 17, 0x00},  {pack_node_packed, 18, 0x00},
    {pack_node_packed, 19, 0x00},  {pack_node_packed, 20, 0xf7},  {pack_node_packed, 21, 0xff},
    {pack_node_packed, 22, 0xff},  {pack_node_packed, 23, 0xff},  {pack_node_packed, 24, 0x07},
    {pack_node_packed, 25, 0x00},  {pack_node_packed, 26, 0x00},  {pack_node_packed, 27, 0x00},
    {pack_node_packed, 28, 0x00},  {pack_node_packed, 29, 0x00},  {pack_node_packed, 30, 0x00},
    {pack_node_packed, 31, 0x00},  {pack_node_packed, 32, 0x34},  {pack_node_packed, 33, 0x10},
    {pack_node_packed, 34, 0x00},  {pack_node_packed, 35, 0x38},  {pack_node_packed, 36, 0x38},
    {pack_node_packed, 37, 0x10},  {pack_node_packed, 38, 0x00},  {pack_node_packed, 39, 0x38},
    {pack_node_packed, 40, 0x38},  {pack_node_packed, 41, 0x10},  {pack_node_packed, 42, 0x00},
    {pack_node_packed, 43, 0x38},  {pack_node_packed, 44, 0x00},  {pack_node_packed, 45, 0x00},
    {pack_node_packed, 46, 0x00},  {pack_node_packed, 47, 0x00},  {pack_node_packed, 48, 0x38},
    {pack_node_packed, 49, 0x10},  {pack_node_packed, 50, 0x00},  {pack_node_packed, 51, 0x38},
    {pack_node_packed, 52, 0x00},  {pack_node_packed, 56, 0x63},  {pack_node_packed, 57, 0x00},
    {pack_node_packed, 58, 0x00},  {pack_node_packed, 59, 0x00},  {pack_node_packed, 60, 0x00},
    {pack_node_packed, 61, 0x00},  {pack_node_packed, 62, 0x00},  {pack_node_packed, 63, 0x00},
    {pack_node_packed, 64, 0x00},  {pack_node_packed, 65, 0x00},  {pack_node_packed, 66, 0x00},
    {pack_node_packed, 67, 0x00},  {pack_node_packed, 68, 0x15},  {pack_node_packed, 69, 0x00},
    {pack_node_packed, 70, 0x00},  {pack_node_packed, 71, 0x00},  {pack_node_packed, 72, 0x00},
    {pack_node_packed, 73, 0x00},  {pack_node_packed, 74, 0x00},  {pack_node_packed, 75, 0x00},
    {pack_node_packed, 76, 0x00},  {pack_node_packed, 77, 0x00},  {pack_node_packed, 78, 0x00},
    {pack_node_packed, 79, 0x00},  {pack_node_packed, 80, 0x00},  {pack_node_packed, 81, 0x00},
    {pack_node_packed, 82, 0x00},  {pack_node_packed, 83, 0x00},  {pack_node_packed, 84, 0x00},
    {pack_node_packed, 85, 0x00},  {pack_node_packed, 86, 0x00},  {pack_node_packed, 87, 0x00},
    {pack_node_packed, 88, 0x00},  {pack_node_packed, 89, 0x00},  {pack_node_packed, 90, 0x00},
    {pack_node_packed, 91, 0x00},  {pack_node_packed, 92, 0x6c},  {pack_node_packed, 93, 0x10},
    {pack_node_packed, 94, 0x00},  {pack_node_packed, 95, 0x38},  {pack_node_packed, 96, 0x6c},
    {pack_node_packed, 97, 0x10},  {pack_node_packed, 98, 0x00},  {pack_node_packed, 99, 0x38},
    {pack_node_packed, 100, 0x00}, {pack_node_packed, 101, 0x00}, {pack_node_packed, 102, 0x00},
    {pack_node_packed, 103, 0x00}, {pack_node_packed, 104, 0x00}, {pack_node_packed, 105, 0x00},
    {pack_node_packed, 106, 0x00}, {pack_node_packed, 107, 0x00},
};
// End of reference cases pzvqzygkmw.

// Reference cases, generated: set xkwghpsyjm, 5 cases. Do not edit by hand.
enum BoundsBuffer : int8_t { bounds_tree, bounds_points };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoundsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoundsCase {
    BoundsRef tree_arg{};
    BoundsRef points_arg{};
    BoundsRef minimum{};
    BoundsRef maximum{};
    int32_t recurse{};
    int32_t tree_count{};
    int32_t tree_delta[3]{};
    BoundsRef tree_vertices{};
    BoundsRef tree_sibling{};
    BoundsRef tree_child{};
    BoundsRef tree_left{};
    BoundsRef tree_below{};
    int32_t points_origin[3]{};
    int32_t points_low[3]{};
    int32_t points_high[3]{};
    /// Index into bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BoundsCase bounds_cases[] = {
    {{bounds_tree, 0},
     {bounds_points, 0},
     {bounds_points, 12},
     {bounds_points, 24},
     0,
     2,
     {2, -4, 8},
     {bounds_tree, 156},
     {bounds_tree, 52},
     {bounds_tree, 104},
     {bounds_tree, 192},
     {bounds_tree, 228},
     {1, 2, -3},
     {-1, -1, -1},
     {1, 1, 1},
     0,
     0},
    {{bounds_tree, 0},
     {bounds_points, 0},
     {bounds_points, 12},
     {bounds_points, 24},
     0,
     3,
     {2, -4, 8},
     {bounds_tree, 156},
     {bounds_tree, 52},
     {bounds_tree, 104},
     {bounds_tree, 192},
     {bounds_tree, 228},
     {1, 2, -3},
     {-1, -1, -1},
     {1, 1, 1},
     0,
     5},
    {{bounds_tree, 0},
     {bounds_points, 0},
     {bounds_points, 12},
     {bounds_points, 24},
     2,
     3,
     {2, -4, 8},
     {bounds_tree, 156},
     {bounds_tree, 52},
     {bounds_tree, 104},
     {bounds_tree, 192},
     {bounds_tree, 228},
     {1, 2, -3},
     {-5, -5, -5},
     {5, 5, 5},
     5,
     6},
    {{bounds_tree, 0},
     {bounds_points, 0},
     {bounds_points, 12},
     {bounds_points, 24},
     1,
     3,
     {2147483647, (-2147483647 - 1), 0},
     {bounds_tree, 156},
     {bounds_tree, 52},
     {bounds_tree, 104},
     {bounds_tree, 192},
     {bounds_tree, 228},
     {1, -2, 2147483640},
     {0, 0, 0},
     {0, 0, 0},
     11,
     18},
    {{bounds_tree, 0},
     {bounds_points, 0},
     {bounds_points, 12},
     {bounds_points, 24},
     0,
     3,
     {2, 3, 4},
     {bounds_tree, 156},
     {bounds_tree, 52},
     {bounds_tree, 104},
     {bounds_tree, 192},
     {bounds_tree, 228},
     {1, 2, 3},
     {-88, -88, -88},
     {90, 90, 90},
     29,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoundsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoundsChange bounds_changes[] = {
    {bounds_points, 16, 0xec}, {bounds_points, 20, 0xee}, {bounds_points, 24, 0x12},
    {bounds_points, 28, 0x03}, {bounds_points, 32, 0x10}, {bounds_points, 12, 0x6d},
    {bounds_points, 16, 0x94}, {bounds_points, 20, 0x5b}, {bounds_points, 24, 0x65},
    {bounds_points, 28, 0x9e}, {bounds_points, 32, 0x75}, {bounds_points, 12, 0x07},
    {bounds_points, 15, 0x80}, {bounds_points, 16, 0x03}, {bounds_points, 19, 0x80},
    {bounds_points, 20, 0x03}, {bounds_points, 23, 0x80}, {bounds_points, 24, 0xfc},
    {bounds_points, 25, 0xff}, {bounds_points, 26, 0xff}, {bounds_points, 27, 0x7f},
    {bounds_points, 28, 0xf6}, {bounds_points, 29, 0xff}, {bounds_points, 30, 0xff},
    {bounds_points, 31, 0x7f}, {bounds_points, 32, 0xf2}, {bounds_points, 33, 0xff},
    {bounds_points, 34, 0xff}, {bounds_points, 35, 0x7f},
};

// End of reference cases xkwghpsyjm.
// Reference cases, generated: set vprvwwhtsy, 14 cases. Do not edit by hand.
enum LoadBitmapBuffer : int8_t { load_bitmap_block, load_bitmap_bank, load_bitmap_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadBitmapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadBitmapCase {
    LoadBitmapRef bank_arg{};
    LoadBitmapRef bank_accounts{};
    LoadBitmapRef bank_items{};
    LoadBitmapRef bank_blobs{};
    int32_t bank_size{};
    int32_t bank_position{};
    LoadBitmapRef bank_data{};
    int32_t file_width{};
    int32_t file_height{};
    uint8_t file_pixels[8]{};
    LoadBitmapRef result{};
    /// Index into load_bitmap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_bitmap_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadBitmapCase load_bitmap_cases[] = {
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     16,
     3,
     {load_bitmap_file, 0},
     3,
     2,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     0,
     22,
     0,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     13,
     3,
     {load_bitmap_file, 0},
     3,
     2,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {-1, 0},
     22,
     21,
     1,
     2},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     7,
     3,
     {load_bitmap_file, 0},
     3,
     2,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {-1, 0},
     43,
     1,
     3,
     0},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     5,
     0,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     44,
     18,
     3,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     14,
     3,
     {load_bitmap_file, 0},
     2,
     3,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     62,
     22,
     4,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     0,
     2,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     84,
     17,
     5,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     0,
     -1,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     101,
     23,
     6,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     2147483647,
     0,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     124,
     27,
     7,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     65536,
     65536,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {-1, 0},
     151,
     18,
     8,
     2},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     536870864,
     1,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {-1, 0},
     169,
     24,
     10,
     2},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     536870865,
     1,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {-1, 0},
     193,
     24,
     12,
     2},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     -1,
     0,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     217,
     27,
     14,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     (-2147483647 - 1),
     0,
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     244,
     21,
     15,
     1},
    {{load_bitmap_bank, 0},
     {load_bitmap_bank, 4},
     {load_bitmap_bank, 16},
     {load_bitmap_bank, 40},
     8,
     3,
     {load_bitmap_file, 0},
     0,
     (-2147483647 - 1),
     {9u, 41u, 1u, 254u, 14u, 50u, 82u, 17u},
     {load_bitmap_block, 0},
     265,
     20,
     16,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadBitmapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadBitmapChange load_bitmap_changes[] = {
    {load_bitmap_block, 0, 0x03},  {load_bitmap_block, 4, 0x02},  {load_bitmap_block, 8, 0x03},
    {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10}, {load_bitmap_block, 15, 0x38},
    {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27}, {load_bitmap_block, 20, 0xff},
    {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff}, {load_bitmap_block, 23, 0xff},
    {load_bitmap_block, 36, 0x02}, {load_bitmap_block, 40, 0x01}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_block, 48, 0x09}, {load_bitmap_block, 49, 0x29}, {load_bitmap_block, 50, 0x01},
    {load_bitmap_block, 51, 0xfe}, {load_bitmap_block, 52, 0x0e}, {load_bitmap_block, 53, 0x32},
    {load_bitmap_bank, 52, 0x0e},  {load_bitmap_block, 0, 0x03},  {load_bitmap_block, 4, 0x02},
    {load_bitmap_block, 8, 0x03},  {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10},
    {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27},
    {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff},
    {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0x02}, {load_bitmap_block, 40, 0x01},
    {load_bitmap_block, 44, 0x01}, {load_bitmap_block, 48, 0x09}, {load_bitmap_block, 49, 0x29},
    {load_bitmap_block, 50, 0x01}, {load_bitmap_block, 51, 0xfe}, {load_bitmap_block, 52, 0x0e},
    {load_bitmap_bank, 52, 0x0d},  {load_bitmap_bank, 52, 0x07},  {load_bitmap_block, 0, 0x05},
    {load_bitmap_block, 8, 0x05},  {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10},
    {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27},
    {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff},
    {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0x04}, {load_bitmap_block, 40, 0xff},
    {load_bitmap_block, 41, 0xff}, {load_bitmap_block, 42, 0xff}, {load_bitmap_block, 43, 0xff},
    {load_bitmap_block, 44, 0x01}, {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 0, 0x02},
    {load_bitmap_block, 4, 0x03},  {load_bitmap_block, 8, 0x02},  {load_bitmap_block, 12, 0x30},
    {load_bitmap_block, 13, 0x10}, {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10},
    {load_bitmap_block, 17, 0x27}, {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff},
    {load_bitmap_block, 22, 0xff}, {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0x01},
    {load_bitmap_block, 40, 0x02}, {load_bitmap_block, 44, 0x01}, {load_bitmap_block, 48, 0x09},
    {load_bitmap_block, 49, 0x29}, {load_bitmap_block, 50, 0x01}, {load_bitmap_block, 51, 0xfe},
    {load_bitmap_block, 52, 0x0e}, {load_bitmap_block, 53, 0x32}, {load_bitmap_bank, 52, 0x0e},
    {load_bitmap_block, 4, 0x02},  {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10},
    {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27},
    {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff},
    {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0xff}, {load_bitmap_block, 37, 0xff},
    {load_bitmap_block, 38, 0xff}, {load_bitmap_block, 39, 0xff}, {load_bitmap_block, 40, 0x01},
    {load_bitmap_block, 44, 0x01}, {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 4, 0xff},
    {load_bitmap_block, 5, 0xff},  {load_bitmap_block, 6, 0xff},  {load_bitmap_block, 7, 0xff},
    {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10}, {load_bitmap_block, 15, 0x38},
    {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27}, {load_bitmap_block, 20, 0xff},
    {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff}, {load_bitmap_block, 23, 0xff},
    {load_bitmap_block, 36, 0xff}, {load_bitmap_block, 37, 0xff}, {load_bitmap_block, 38, 0xff},
    {load_bitmap_block, 39, 0xff}, {load_bitmap_block, 40, 0xfe}, {load_bitmap_block, 41, 0xff},
    {load_bitmap_block, 42, 0xff}, {load_bitmap_block, 43, 0xff}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 0, 0xff},  {load_bitmap_block, 1, 0xff},
    {load_bitmap_block, 2, 0xff},  {load_bitmap_block, 3, 0x7f},  {load_bitmap_block, 8, 0xff},
    {load_bitmap_block, 9, 0xff},  {load_bitmap_block, 10, 0xff}, {load_bitmap_block, 11, 0x7f},
    {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10}, {load_bitmap_block, 15, 0x38},
    {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27}, {load_bitmap_block, 20, 0xff},
    {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff}, {load_bitmap_block, 23, 0xff},
    {load_bitmap_block, 36, 0xfe}, {load_bitmap_block, 37, 0xff}, {load_bitmap_block, 38, 0xff},
    {load_bitmap_block, 39, 0x7f}, {load_bitmap_block, 40, 0xff}, {load_bitmap_block, 41, 0xff},
    {load_bitmap_block, 42, 0xff}, {load_bitmap_block, 43, 0xff}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 2, 0x01},  {load_bitmap_block, 6, 0x01},
    {load_bitmap_block, 10, 0x01}, {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10},
    {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27},
    {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff},
    {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0xff}, {load_bitmap_block, 37, 0xff},
    {load_bitmap_block, 40, 0xff}, {load_bitmap_block, 41, 0xff}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 0, 0xd0},  {load_bitmap_block, 1, 0xff},
    {load_bitmap_block, 2, 0xff},  {load_bitmap_block, 3, 0x1f},  {load_bitmap_block, 4, 0x01},
    {load_bitmap_block, 8, 0xd0},  {load_bitmap_block, 9, 0xff},  {load_bitmap_block, 10, 0xff},
    {load_bitmap_block, 11, 0x1f}, {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10},
    {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27},
    {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff},
    {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0xcf}, {load_bitmap_block, 37, 0xff},
    {load_bitmap_block, 38, 0xff}, {load_bitmap_block, 39, 0x1f}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 0, 0xd1},  {load_bitmap_block, 1, 0xff},
    {load_bitmap_block, 2, 0xff},  {load_bitmap_block, 3, 0x1f},  {load_bitmap_block, 4, 0x01},
    {load_bitmap_block, 8, 0xd1},  {load_bitmap_block, 9, 0xff},  {load_bitmap_block, 10, 0xff},
    {load_bitmap_block, 11, 0x1f}, {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10},
    {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27},
    {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff},
    {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0xd0}, {load_bitmap_block, 37, 0xff},
    {load_bitmap_block, 38, 0xff}, {load_bitmap_block, 39, 0x1f}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 0, 0xff},  {load_bitmap_block, 1, 0xff},
    {load_bitmap_block, 2, 0xff},  {load_bitmap_block, 3, 0xff},  {load_bitmap_block, 8, 0xff},
    {load_bitmap_block, 9, 0xff},  {load_bitmap_block, 10, 0xff}, {load_bitmap_block, 11, 0xff},
    {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10}, {load_bitmap_block, 15, 0x38},
    {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27}, {load_bitmap_block, 20, 0xff},
    {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff}, {load_bitmap_block, 23, 0xff},
    {load_bitmap_block, 36, 0xfe}, {load_bitmap_block, 37, 0xff}, {load_bitmap_block, 38, 0xff},
    {load_bitmap_block, 39, 0xff}, {load_bitmap_block, 40, 0xff}, {load_bitmap_block, 41, 0xff},
    {load_bitmap_block, 42, 0xff}, {load_bitmap_block, 43, 0xff}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 3, 0x80},  {load_bitmap_block, 11, 0x80},
    {load_bitmap_block, 12, 0x30}, {load_bitmap_block, 13, 0x10}, {load_bitmap_block, 15, 0x38},
    {load_bitmap_block, 16, 0x10}, {load_bitmap_block, 17, 0x27}, {load_bitmap_block, 20, 0xff},
    {load_bitmap_block, 21, 0xff}, {load_bitmap_block, 22, 0xff}, {load_bitmap_block, 23, 0xff},
    {load_bitmap_block, 36, 0xff}, {load_bitmap_block, 37, 0xff}, {load_bitmap_block, 38, 0xff},
    {load_bitmap_block, 39, 0x7f}, {load_bitmap_block, 40, 0xff}, {load_bitmap_block, 41, 0xff},
    {load_bitmap_block, 42, 0xff}, {load_bitmap_block, 43, 0xff}, {load_bitmap_block, 44, 0x01},
    {load_bitmap_bank, 52, 0x08},  {load_bitmap_block, 7, 0x80},  {load_bitmap_block, 12, 0x30},
    {load_bitmap_block, 13, 0x10}, {load_bitmap_block, 15, 0x38}, {load_bitmap_block, 16, 0x10},
    {load_bitmap_block, 17, 0x27}, {load_bitmap_block, 20, 0xff}, {load_bitmap_block, 21, 0xff},
    {load_bitmap_block, 22, 0xff}, {load_bitmap_block, 23, 0xff}, {load_bitmap_block, 36, 0xff},
    {load_bitmap_block, 37, 0xff}, {load_bitmap_block, 38, 0xff}, {load_bitmap_block, 39, 0xff},
    {load_bitmap_block, 40, 0xff}, {load_bitmap_block, 41, 0xff}, {load_bitmap_block, 42, 0xff},
    {load_bitmap_block, 43, 0x7f}, {load_bitmap_block, 44, 0x01}, {load_bitmap_bank, 52, 0x08},
};

enum LoadBitmapCalled : uint8_t { load_bitmap_calls_allocate, load_bitmap_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadBitmapCall {
    LoadBitmapCalled called{};
    uint8_t argument_count{};
    LoadBitmapRef arguments[2]{};
    LoadBitmapRef result{};
};

inline constexpr LoadBitmapCall load_bitmap_calls[] = {
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 54}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 54}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_release, 1, {{load_bitmap_block, 0}}, {-1, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 54}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_release, 1, {{load_bitmap_block, 0}}, {-1, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 536870912}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_release, 1, {{load_bitmap_block, 0}}, {-1, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 536870913}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_release, 1, {{load_bitmap_block, 0}}, {-1, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
    {load_bitmap_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {load_bitmap_block, 0}},
};
// End of reference cases vprvwwhtsy.

// Reference cases, generated: set zmrxhwtphk, 1 case. Do not edit by hand.
enum AlphaSlotBuffer : int8_t { alpha_slot_block, alpha_slot_display };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AlphaSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AlphaSlotCase {
    AlphaSlotRef display_arg{};
    uint32_t display_old{};
    uint32_t result{};
    /// Index into alpha_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into alpha_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AlphaSlotCase alpha_slot_cases[] = {
    {{alpha_slot_display, 0}, 719u, 1u, 0, 3, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AlphaSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AlphaSlotChange alpha_slot_changes[] = {
    {alpha_slot_display, 36, 0x00},
    {alpha_slot_display, 37, 0x10},
    {alpha_slot_display, 39, 0x38},
};

enum AlphaSlotCalled : uint8_t { alpha_slot_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AlphaSlotCall {
    AlphaSlotCalled called{};
    uint8_t argument_count{};
    AlphaSlotRef arguments[2]{};
    AlphaSlotRef result{};
};

inline constexpr AlphaSlotCall alpha_slot_calls[] = {
    {alpha_slot_calls_allocate, 2, {{-3, 0}, {-1, 65536}}, {alpha_slot_block, 0}},
};

// End of reference cases zmrxhwtphk.
// Reference cases, generated: set vvsyzwhmyn, 7 cases. Do not edit by hand.
enum ScaleRunBuffer : int8_t { scale_run_display };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScaleRunRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScaleRunCase {
    /// Bit pattern.
    uint32_t setting{};
    /// Bit pattern.
    uint32_t display_scale{};
    ScaleRunRef current{};
    /// Index into scale_run_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scale_run_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScaleRunCase scale_run_cases[] = {
    {0x00000000u, 0x3e800000u, {scale_run_display, 0}, 0, 2, 0, 1},
    {0x3f800000u, 0x3e800000u, {scale_run_display, 0}, 2, 4, 1, 1},
    {0x41400000u, 0x3e800000u, {scale_run_display, 0}, 6, 1, 2, 1},
    {0x41c00000u, 0x3e800000u, {scale_run_display, 0}, 7, 2, 3, 1},
    {0x418f0000u, 0x3e800000u, {scale_run_display, 0}, 9, 4, 4, 1},
    {0xc1400000u, 0x3e800000u, {scale_run_display, 0}, 13, 1, 5, 1},
    {0x40e33333u, 0x3e800000u, {scale_run_display, 0}, 14, 4, 6, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScaleRunChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScaleRunChange scale_run_changes[] = {
    {scale_run_display, 1512, 0x00},
    {scale_run_display, 1513, 0x3f},
    {scale_run_display, 1510, 0xab},
    {scale_run_display, 1511, 0xaa},
    {scale_run_display, 1512, 0x0a},
    {scale_run_display, 1513, 0x3f},
    {scale_run_display, 1513, 0x3f},
    {scale_run_display, 1512, 0xc0},
    {scale_run_display, 1513, 0x3f},
    {scale_run_display, 1510, 0x56},
    {scale_run_display, 1511, 0x55},
    {scale_run_display, 1512, 0x9f},
    {scale_run_display, 1513, 0x3f},
    {scale_run_display, 1513, 0xb2},
    {scale_run_display, 1510, 0xbc},
    {scale_run_display, 1511, 0xbb},
    {scale_run_display, 1512, 0x4b},
    {scale_run_display, 1513, 0x3f},
};

enum ScaleRunCalled : uint8_t { scale_run_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScaleRunCall {
    ScaleRunCalled called{};
    uint8_t argument_count{};
    ScaleRunRef arguments[3]{};
    ScaleRunRef result{};
};

inline constexpr ScaleRunCall scale_run_calls[] = {
    {scale_run_calls_refresh, 3, {{scale_run_display, 486}, {-1, 0}, {-1, 256}}, {-1, 1}},
    {scale_run_calls_refresh, 3, {{scale_run_display, 486}, {-1, 0}, {-1, 256}}, {-1, 1}},
    {scale_run_calls_refresh, 3, {{scale_run_display, 486}, {-1, 0}, {-1, 256}}, {-1, 1}},
    {scale_run_calls_refresh, 3, {{scale_run_display, 486}, {-1, 0}, {-1, 256}}, {-1, 1}},
    {scale_run_calls_refresh, 3, {{scale_run_display, 486}, {-1, 0}, {-1, 256}}, {-1, 1}},
    {scale_run_calls_refresh, 3, {{scale_run_display, 486}, {-1, 0}, {-1, 256}}, {-1, 1}},
    {scale_run_calls_refresh, 3, {{scale_run_display, 486}, {-1, 0}, {-1, 256}}, {-1, 1}},
};

// End of reference cases vvsyzwhmyn.
// Reference cases, generated: set qnknhgmjwv, 7 cases. Do not edit by hand.
enum CopyRunBuffer : int8_t { copy_run_display, copy_run_source };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyRunRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyRunCase {
    CopyRunRef source_arg{};
    int32_t first{};
    int32_t count{};
    /// Bit pattern.
    uint32_t display_scale{};
    uint32_t source_entries[4]{};
    CopyRunRef current{};
    uint32_t exchange_fn{};
    uint32_t signal_fn{};
    uint32_t owner{};
    uint32_t wait_fn{};
    uint32_t result{};
    /// Index into copy_run_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_run_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyRunCase copy_run_cases[] = {
    {{copy_run_source, 0},
     1,
     3,
     0x3fc00000u,
     {840281089u, 1711308797u, 2578407776u, 223194180u},
     {copy_run_display, 0},
     131328u,
     131584u,
     0u,
     131840u,
     1u,
     0,
     11,
     0,
     3},
    {{copy_run_source, 0},
     0,
     2,
     0x3fc00000u,
     {840281089u, 1711308797u, 2578407776u, 223194180u},
     {copy_run_display, 0},
     131328u,
     131584u,
     1296124238u,
     131840u,
     1u,
     11,
     7,
     3,
     1},
    {{copy_run_source, 0},
     255,
     1,
     0x3fc00000u,
     {840281089u, 1711308797u, 2578407776u, 223194180u},
     {copy_run_display, 0},
     131328u,
     131584u,
     0u,
     131840u,
     1u,
     18,
     4,
     4,
     3},
    {{copy_run_source, 0},
     0,
     0,
     0x3fc00000u,
     {840281089u, 1711308797u, 2578407776u, 223194180u},
     {copy_run_display, 0},
     131328u,
     131584u,
     0u,
     131840u,
     1u,
     22,
     0,
     7,
     3},
    {{copy_run_source, 0},
     1,
     -1,
     0x3fc00000u,
     {840281089u, 1711308797u, 2578407776u, 223194180u},
     {copy_run_display, 0},
     131328u,
     131584u,
     0u,
     131840u,
     1u,
     22,
     0,
     10,
     3},
    {{copy_run_source, 0},
     1,
     2147483647,
     0x3fc00000u,
     {840281089u, 1711308797u, 2578407776u, 223194180u},
     {copy_run_display, 0},
     131328u,
     131584u,
     0u,
     131840u,
     1u,
     22,
     0,
     13,
     3},
    {{copy_run_source, 0},
     1,
     3,
     0x3fc00000u,
     {840281089u, 1711308797u, 2578407776u, 223194180u},
     {copy_run_display, 0},
     131328u,
     131584u,
     8u,
     131840u,
     1u,
     22,
     11,
     16,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyRunChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyRunChange copy_run_changes[] = {
    {copy_run_display, 490, 0x01},  {copy_run_display, 491, 0xac},  {copy_run_display, 492, 0x15},
    {copy_run_display, 493, 0x32},  {copy_run_display, 494, 0xfd},  {copy_run_display, 495, 0x7f},
    {copy_run_display, 497, 0x66},  {copy_run_display, 498, 0x60},  {copy_run_display, 499, 0x61},
    {copy_run_display, 500, 0xaf},  {copy_run_display, 501, 0x99},  {copy_run_display, 486, 0x01},
    {copy_run_display, 487, 0xac},  {copy_run_display, 488, 0x15},  {copy_run_display, 489, 0x32},
    {copy_run_display, 490, 0xfd},  {copy_run_display, 491, 0x7f},  {copy_run_display, 493, 0x66},
    {copy_run_display, 1506, 0x01}, {copy_run_display, 1507, 0xac}, {copy_run_display, 1508, 0x15},
    {copy_run_display, 1509, 0x32}, {copy_run_display, 490, 0x01},  {copy_run_display, 491, 0xac},
    {copy_run_display, 492, 0x15},  {copy_run_display, 493, 0x32},  {copy_run_display, 494, 0xfd},
    {copy_run_display, 495, 0x7f},  {copy_run_display, 497, 0x66},  {copy_run_display, 498, 0x60},
    {copy_run_display, 499, 0x61},  {copy_run_display, 500, 0xaf},  {copy_run_display, 501, 0x99},
};

enum CopyRunCalled : uint8_t {
    copy_run_calls_exchange,
    copy_run_calls_signal,
    copy_run_calls_wait
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyRunCall {
    CopyRunCalled called{};
    uint8_t argument_count{};
    CopyRunRef arguments[2]{};
    CopyRunRef result{};
};

inline constexpr CopyRunCall copy_run_calls[] = {
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 0}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 1296124238}},
    {copy_run_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 1296124238}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 0}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 1296124238}},
    {copy_run_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 0}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 1296124238}},
    {copy_run_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 0}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 1296124238}},
    {copy_run_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 0}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 1296124238}},
    {copy_run_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 8}},
    {copy_run_calls_wait, 2, {{-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 1296124238}}, {-1, 0}},
    {copy_run_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 1296124238}},
    {copy_run_calls_signal, 1, {{-1, 0}}, {-1, 1}},
};

// End of reference cases qnknhgmjwv.
// Reference cases, generated: set jzksktvjqw, 10 cases. Do not edit by hand.
enum InsideBuffer : int8_t { inside_inner, inside_outer };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InsideRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InsideCase {
    InsideRef inner_arg{};
    InsideRef outer_arg{};
    int32_t inner_edges[4]{};
    int32_t outer_edges[4]{};
    uint8_t result{};
};

inline constexpr InsideCase inside_cases[] = {
    {{inside_inner, 0}, {inside_outer, 0}, {-4, -3, 4, 5}, {-4, -3, 4, 5}, 1u},
    {{inside_inner, 0}, {inside_outer, 0}, {3, 4, -2, -1}, {-4, -3, 4, 5}, 1u},
    {{inside_inner, 0}, {inside_outer, 0}, {-5, 0, 2, 3}, {-4, -3, 4, 5}, 0u},
    {{inside_inner, 0}, {inside_outer, 0}, {5, 0, 1, 1}, {-4, -3, 4, 5}, 0u},
    {{inside_inner, 0}, {inside_outer, 0}, {0, -4, 1, 1}, {-4, -3, 4, 5}, 0u},
    {{inside_inner, 0}, {inside_outer, 0}, {0, 0, 1, 6}, {-4, -3, 4, 5}, 0u},
    {{inside_inner, 0}, {inside_outer, 0}, {1, 1, -6, 2}, {-4, -3, 4, 5}, 0u},
    {{inside_inner, 0}, {inside_outer, 0}, {0, 0, 6, 4}, {-4, -3, 4, 5}, 0u},
    {{inside_inner, 0}, {inside_outer, 0}, {1, 6, 2, 3}, {-4, -3, 4, 5}, 0u},
    {{inside_inner, 0}, {inside_outer, 0}, {0, 1, 2, -4}, {-4, -3, 4, 5}, 0u},
};

// End of reference cases jzksktvjqw.
// Reference cases, generated: set mztskrkkms, 1 case. Do not edit by hand.
struct UnlockCase {
    uint32_t result{};
};

inline constexpr UnlockCase unlock_cases[] = {
    {1u},
};

// End of reference cases mztskrkkms.
// Reference cases, generated: set wznwvnnmnv, 5 cases. Do not edit by hand.
enum ShiftBuffer : int8_t { shift_dst, shift_src, shift_out, shift_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShiftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShiftCase {
    ShiftRef dst_arg{};
    ShiftRef src_arg{};
    int32_t x{};
    int32_t y{};
    ShiftRef dst_pixels{};
    int32_t dst_size[3]{};
    ShiftRef src_pixels{};
    int32_t src_size[3]{};
    int16_t src_hot[2]{};
    uint8_t pixels_data[15]{};
    /// Index into shift_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ShiftCase shift_cases[] = {
    {{shift_dst, 0},
     {shift_src, 0},
     0,
     0,
     {shift_out, 0},
     {5, 4, 7},
     {shift_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     0,
     9},
    {{shift_dst, 0},
     {shift_src, 0},
     4,
     -2,
     {shift_out, 0},
     {5, 4, 7},
     {shift_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     9,
     4},
    {{shift_dst, 0},
     {shift_src, 0},
     1,
     -1,
     {shift_out, 0},
     {5, 4, 7},
     {shift_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     13,
     12},
    {{shift_dst, 0},
     {shift_src, 0},
     (-2147483647 - 1),
     -1,
     {shift_out, 0},
     {5, 4, 7},
     {shift_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     25,
     0},
    {{shift_dst, 0},
     {shift_src, 0},
     1,
     (-2147483647 - 1),
     {shift_out, 0},
     {5, 4, 7},
     {shift_pixels, 0},
     {4, 3, 5},
     {1, 1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     25,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShiftChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShiftChange shift_changes[] = {
    {shift_out, 7, 0x02},  {shift_out, 8, 0x03},  {shift_out, 9, 0x04},  {shift_out, 14, 0x07},
    {shift_out, 15, 0x06}, {shift_out, 16, 0x03}, {shift_out, 21, 0x03}, {shift_out, 22, 0x0b},
    {shift_out, 23, 0x0c}, {shift_out, 3, 0x08},  {shift_out, 4, 0x07},  {shift_out, 10, 0x09},
    {shift_out, 11, 0x03}, {shift_out, 0, 0x03},  {shift_out, 1, 0x02},  {shift_out, 2, 0x03},
    {shift_out, 3, 0x04},  {shift_out, 7, 0x08},  {shift_out, 8, 0x07},  {shift_out, 9, 0x06},
    {shift_out, 10, 0x03}, {shift_out, 14, 0x09}, {shift_out, 15, 0x03}, {shift_out, 16, 0x0b},
    {shift_out, 17, 0x0c},
};

// End of reference cases wznwvnnmnv.
// Reference cases, generated: set zzskkvrrmx, 5 cases. Do not edit by hand.
enum ShiftKeyBuffer : int8_t { shift_key_dst, shift_key_src, shift_key_out, shift_key_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShiftKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShiftKeyCase {
    ShiftKeyRef dst_arg{};
    ShiftKeyRef src_arg{};
    int32_t x{};
    int32_t y{};
    uint8_t key{};
    ShiftKeyRef dst_pixels{};
    int32_t dst_size[3]{};
    ShiftKeyRef src_pixels{};
    int32_t src_size[3]{};
    int16_t src_hot[2]{};
    uint8_t pixels_data[15]{};
    /// Index into shift_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ShiftKeyCase shift_key_cases[] = {
    {{shift_key_dst, 0},
     {shift_key_src, 0},
     0,
     0,
     3u,
     {shift_key_out, 0},
     {5, 4, 7},
     {shift_key_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     0,
     6},
    {{shift_key_dst, 0},
     {shift_key_src, 0},
     4,
     -2,
     3u,
     {shift_key_out, 0},
     {5, 4, 7},
     {shift_key_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     6,
     3},
    {{shift_key_dst, 0},
     {shift_key_src, 0},
     1,
     -1,
     3u,
     {shift_key_out, 0},
     {5, 4, 7},
     {shift_key_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     9,
     8},
    {{shift_key_dst, 0},
     {shift_key_src, 0},
     (-2147483647 - 1),
     -1,
     3u,
     {shift_key_out, 0},
     {5, 4, 7},
     {shift_key_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     17,
     0},
    {{shift_key_dst, 0},
     {shift_key_src, 0},
     1,
     (-2147483647 - 1),
     3u,
     {shift_key_out, 0},
     {5, 4, 7},
     {shift_key_pixels, 0},
     {4, 3, 5},
     {1, 1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     17,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShiftKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShiftKeyChange shift_key_changes[] = {
    {shift_key_out, 7, 0x02},
    {shift_key_out, 9, 0x04},
    {shift_key_out, 14, 0x07},
    {shift_key_out, 15, 0x06},
    {shift_key_out, 22, 0x0b},
    {shift_key_out, 23, 0x0c},
    {shift_key_out, 3, 0x08},
    {shift_key_out, 4, 0x07},
    {shift_key_out, 10, 0x09},
    {shift_key_out, 1, 0x02},
    {shift_key_out, 3, 0x04},
    {shift_key_out, 7, 0x08},
    {shift_key_out, 8, 0x07},
    {shift_key_out, 9, 0x06},
    {shift_key_out, 14, 0x09},
    {shift_key_out, 16, 0x0b},
    {shift_key_out, 17, 0x0c},
};

// End of reference cases zzskkvrrmx.
// Reference cases, generated: set tnwytrnwkh, 1 case. Do not edit by hand.
enum KeyRectBuffer : int8_t {
    key_rect_dst,
    key_rect_src,
    key_rect_out,
    key_rect_pixels,
    key_rect_part,
    key_rect_location
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeyRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct KeyRectCase {
    KeyRectRef dst_arg{};
    KeyRectRef src_arg{};
    KeyRectRef part_arg{};
    KeyRectRef location_arg{};
    uint8_t key{};
    KeyRectRef dst_pixels{};
    int32_t dst_size[3]{};
    KeyRectRef src_pixels{};
    int32_t src_size[3]{};
    int16_t src_hot[2]{};
    uint8_t pixels_data[15]{};
    int32_t part_edges[4]{};
    int32_t location_edges[4]{};
    /// Index into key_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr KeyRectCase key_rect_cases[] = {
    {{key_rect_dst, 0},
     {key_rect_src, 0},
     {key_rect_part, 0},
     {key_rect_location, 0},
     3u,
     {key_rect_out, 0},
     {5, 4, 7},
     {key_rect_pixels, 0},
     {4, 3, 5},
     {1, -1},
     {3u, 2u, 3u, 4u, 20u, 8u, 7u, 6u, 3u, 22u, 9u, 3u, 11u, 12u, 24u},
     {1, 0, 3, 2},
     {2, 1, 4, 3},
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KeyRectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr KeyRectChange key_rect_changes[] = {
    {key_rect_out, 9, 0x02},
    {key_rect_out, 11, 0x04},
    {key_rect_out, 16, 0x07},
    {key_rect_out, 17, 0x06},
    {key_rect_out, 24, 0x0b},
    {key_rect_out, 25, 0x0c},
};

// End of reference cases tnwytrnwkh.
// Reference cases, generated: set tsxthqxnxq, 1 case. Do not edit by hand.
enum TileBuffer : int8_t { tile_dst, tile_out, tile_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TileCase {
    TileRef dst_arg{};
    int32_t x{};
    int32_t y{};
    TileRef pixels_arg{};
    TileRef dst_pixels{};
    int32_t dst_size[3]{};
    uint8_t pixels_first{};
    uint8_t pixels_middle{};
    uint8_t pixels_last{};
    /// Index into tile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TileCase tile_cases[] = {
    {{tile_dst, 0}, 2, 1, {tile_pixels, 0}, {tile_out, 0}, {34, 34, 36}, 77u, 222u, 13u, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TileChange tile_changes[] = {
    {tile_out, 38, 0x4d},
    {tile_out, 619, 0xde},
    {tile_out, 1185, 0x0d},
};

// End of reference cases tsxthqxnxq.
// Reference cases, generated: set kgghywqkkg, 1 case. Do not edit by hand.
enum GrayBuffer : int8_t { gray_palette, gray_display, gray_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GrayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GrayCase {
    GrayRef palette_arg{};
    uint32_t palette_colours[6]{};
    GrayRef display_slot{};
    uint8_t display_flags{};
    GrayRef current{};
    GrayRef result{};
    /// Index into gray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr GrayCase gray_cases[] = {
    {{gray_palette, 0},
     {6316128u, 132102u, 197379u, 1644808u, 4221064u, 16777215u},
     {gray_table, 0},
     8u,
     {gray_display, 0},
     {gray_table, 0},
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GrayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GrayChange gray_changes[] = {
    {gray_table, 1, 0x02},
    {gray_table, 2, 0x02},
    {gray_table, 3, 0x03},
    {gray_table, 5, 0x05},
};

// End of reference cases kgghywqkkg.
// Reference cases, generated: set vyqvhpwpsx, 1 case. Do not edit by hand.
enum BlueBuffer : int8_t { blue_palette, blue_display, blue_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BlueCase {
    BlueRef palette_arg{};
    uint32_t palette_colours[6]{};
    BlueRef display_slot{};
    uint8_t display_flags{};
    BlueRef current{};
    BlueRef result{};
    /// Index into blue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BlueCase blue_cases[] = {
    {{blue_palette, 0},
     {6316128u, 132102u, 197379u, 1644808u, 4221064u, 16777215u},
     {blue_table, 0},
     16u,
     {blue_display, 0},
     {blue_table, 0},
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BlueChange blue_changes[] = {
    {blue_table, 1, 0x03},
    {blue_table, 2, 0x03},
    {blue_table, 3, 0x03},
    {blue_table, 5, 0x05},
};

// End of reference cases vyqvhpwpsx.
// Reference cases, generated: set psjgvkyvzn, 1 case. Do not edit by hand.
enum ShadeBuffer : int8_t { shade_palette, shade_display, shade_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShadeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShadeCase {
    ShadeRef palette_arg{};
    uint32_t palette_colours[6]{};
    ShadeRef display_slot{};
    uint8_t display_flags{};
    ShadeRef current{};
    ShadeRef result{};
    /// Index into shade_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ShadeCase shade_cases[] = {
    {{shade_palette, 0},
     {6316128u, 7364688u, 5267568u, 8935488u, 4221064u, 6316128u},
     {shade_table, 0},
     2u,
     {shade_display, 0},
     {shade_table, 0},
     0,
     272},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShadeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShadeChange shade_changes[] = {
    {shade_table, 3076, 0x02}, {shade_table, 3329, 0x01}, {shade_table, 3330, 0x02},
    {shade_table, 3331, 0x03}, {shade_table, 3332, 0x04}, {shade_table, 3585, 0x01},
    {shade_table, 3586, 0x02}, {shade_table, 3587, 0x03}, {shade_table, 3588, 0x04},
    {shade_table, 3841, 0x01}, {shade_table, 3842, 0x02}, {shade_table, 3843, 0x03},
    {shade_table, 3844, 0x04}, {shade_table, 4097, 0x01}, {shade_table, 4098, 0x02},
    {shade_table, 4099, 0x03}, {shade_table, 4100, 0x04}, {shade_table, 4352, 0x04},
    {shade_table, 4353, 0x04}, {shade_table, 4354, 0x04}, {shade_table, 4355, 0x04},
    {shade_table, 4357, 0x04}, {shade_table, 4358, 0x04}, {shade_table, 4359, 0x04},
    {shade_table, 4360, 0x04}, {shade_table, 4361, 0x04}, {shade_table, 4362, 0x04},
    {shade_table, 4363, 0x04}, {shade_table, 4364, 0x04}, {shade_table, 4365, 0x04},
    {shade_table, 4366, 0x04}, {shade_table, 4367, 0x04}, {shade_table, 4368, 0x04},
    {shade_table, 4369, 0x04}, {shade_table, 4370, 0x04}, {shade_table, 4371, 0x04},
    {shade_table, 4372, 0x04}, {shade_table, 4373, 0x04}, {shade_table, 4374, 0x04},
    {shade_table, 4375, 0x04}, {shade_table, 4376, 0x04}, {shade_table, 4377, 0x04},
    {shade_table, 4378, 0x04}, {shade_table, 4379, 0x04}, {shade_table, 4380, 0x04},
    {shade_table, 4381, 0x04}, {shade_table, 4382, 0x04}, {shade_table, 4383, 0x04},
    {shade_table, 4384, 0x04}, {shade_table, 4385, 0x04}, {shade_table, 4386, 0x04},
    {shade_table, 4387, 0x04}, {shade_table, 4388, 0x04}, {shade_table, 4389, 0x04},
    {shade_table, 4390, 0x04}, {shade_table, 4391, 0x04}, {shade_table, 4392, 0x04},
    {shade_table, 4393, 0x04}, {shade_table, 4394, 0x04}, {shade_table, 4395, 0x04},
    {shade_table, 4396, 0x04}, {shade_table, 4397, 0x04}, {shade_table, 4398, 0x04},
    {shade_table, 4399, 0x04}, {shade_table, 4400, 0x04}, {shade_table, 4401, 0x04},
    {shade_table, 4402, 0x04}, {shade_table, 4403, 0x04}, {shade_table, 4404, 0x04},
    {shade_table, 4405, 0x04}, {shade_table, 4406, 0x04}, {shade_table, 4407, 0x04},
    {shade_table, 4408, 0x04}, {shade_table, 4409, 0x04}, {shade_table, 4410, 0x04},
    {shade_table, 4411, 0x04}, {shade_table, 4412, 0x04}, {shade_table, 4413, 0x04},
    {shade_table, 4414, 0x04}, {shade_table, 4415, 0x04}, {shade_table, 4416, 0x04},
    {shade_table, 4417, 0x04}, {shade_table, 4418, 0x04}, {shade_table, 4419, 0x04},
    {shade_table, 4420, 0x04}, {shade_table, 4421, 0x04}, {shade_table, 4422, 0x04},
    {shade_table, 4423, 0x04}, {shade_table, 4424, 0x04}, {shade_table, 4425, 0x04},
    {shade_table, 4426, 0x04}, {shade_table, 4427, 0x04}, {shade_table, 4428, 0x04},
    {shade_table, 4429, 0x04}, {shade_table, 4430, 0x04}, {shade_table, 4431, 0x04},
    {shade_table, 4432, 0x04}, {shade_table, 4433, 0x04}, {shade_table, 4434, 0x04},
    {shade_table, 4435, 0x04}, {shade_table, 4436, 0x04}, {shade_table, 4437, 0x04},
    {shade_table, 4438, 0x04}, {shade_table, 4439, 0x04}, {shade_table, 4440, 0x04},
    {shade_table, 4441, 0x04}, {shade_table, 4442, 0x04}, {shade_table, 4443, 0x04},
    {shade_table, 4444, 0x04}, {shade_table, 4445, 0x04}, {shade_table, 4446, 0x04},
    {shade_table, 4447, 0x04}, {shade_table, 4448, 0x04}, {shade_table, 4449, 0x04},
    {shade_table, 4450, 0x04}, {shade_table, 4451, 0x04}, {shade_table, 4452, 0x04},
    {shade_table, 4453, 0x04}, {shade_table, 4454, 0x04}, {shade_table, 4455, 0x04},
    {shade_table, 4456, 0x04}, {shade_table, 4457, 0x04}, {shade_table, 4458, 0x04},
    {shade_table, 4459, 0x04}, {shade_table, 4460, 0x04}, {shade_table, 4461, 0x04},
    {shade_table, 4462, 0x04}, {shade_table, 4463, 0x04}, {shade_table, 4464, 0x04},
    {shade_table, 4465, 0x04}, {shade_table, 4466, 0x04}, {shade_table, 4467, 0x04},
    {shade_table, 4468, 0x04}, {shade_table, 4469, 0x04}, {shade_table, 4470, 0x04},
    {shade_table, 4471, 0x04}, {shade_table, 4472, 0x04}, {shade_table, 4473, 0x04},
    {shade_table, 4474, 0x04}, {shade_table, 4475, 0x04}, {shade_table, 4476, 0x04},
    {shade_table, 4477, 0x04}, {shade_table, 4478, 0x04}, {shade_table, 4479, 0x04},
    {shade_table, 4480, 0x04}, {shade_table, 4481, 0x04}, {shade_table, 4482, 0x04},
    {shade_table, 4483, 0x04}, {shade_table, 4484, 0x04}, {shade_table, 4485, 0x04},
    {shade_table, 4486, 0x04}, {shade_table, 4487, 0x04}, {shade_table, 4488, 0x04},
    {shade_table, 4489, 0x04}, {shade_table, 4490, 0x04}, {shade_table, 4491, 0x04},
    {shade_table, 4492, 0x04}, {shade_table, 4493, 0x04}, {shade_table, 4494, 0x04},
    {shade_table, 4495, 0x04}, {shade_table, 4496, 0x04}, {shade_table, 4497, 0x04},
    {shade_table, 4498, 0x04}, {shade_table, 4499, 0x04}, {shade_table, 4500, 0x04},
    {shade_table, 4501, 0x04}, {shade_table, 4502, 0x04}, {shade_table, 4503, 0x04},
    {shade_table, 4504, 0x04}, {shade_table, 4505, 0x04}, {shade_table, 4506, 0x04},
    {shade_table, 4507, 0x04}, {shade_table, 4508, 0x04}, {shade_table, 4509, 0x04},
    {shade_table, 4510, 0x04}, {shade_table, 4511, 0x04}, {shade_table, 4512, 0x04},
    {shade_table, 4513, 0x04}, {shade_table, 4514, 0x04}, {shade_table, 4515, 0x04},
    {shade_table, 4516, 0x04}, {shade_table, 4517, 0x04}, {shade_table, 4518, 0x04},
    {shade_table, 4519, 0x04}, {shade_table, 4520, 0x04}, {shade_table, 4521, 0x04},
    {shade_table, 4522, 0x04}, {shade_table, 4523, 0x04}, {shade_table, 4524, 0x04},
    {shade_table, 4525, 0x04}, {shade_table, 4526, 0x04}, {shade_table, 4527, 0x04},
    {shade_table, 4528, 0x04}, {shade_table, 4529, 0x04}, {shade_table, 4530, 0x04},
    {shade_table, 4531, 0x04}, {shade_table, 4532, 0x04}, {shade_table, 4533, 0x04},
    {shade_table, 4534, 0x04}, {shade_table, 4535, 0x04}, {shade_table, 4536, 0x04},
    {shade_table, 4537, 0x04}, {shade_table, 4538, 0x04}, {shade_table, 4539, 0x04},
    {shade_table, 4540, 0x04}, {shade_table, 4541, 0x04}, {shade_table, 4542, 0x04},
    {shade_table, 4543, 0x04}, {shade_table, 4544, 0x04}, {shade_table, 4545, 0x04},
    {shade_table, 4546, 0x04}, {shade_table, 4547, 0x04}, {shade_table, 4548, 0x04},
    {shade_table, 4549, 0x04}, {shade_table, 4550, 0x04}, {shade_table, 4551, 0x04},
    {shade_table, 4552, 0x04}, {shade_table, 4553, 0x04}, {shade_table, 4554, 0x04},
    {shade_table, 4555, 0x04}, {shade_table, 4556, 0x04}, {shade_table, 4557, 0x04},
    {shade_table, 4558, 0x04}, {shade_table, 4559, 0x04}, {shade_table, 4560, 0x04},
    {shade_table, 4561, 0x04}, {shade_table, 4562, 0x04}, {shade_table, 4563, 0x04},
    {shade_table, 4564, 0x04}, {shade_table, 4565, 0x04}, {shade_table, 4566, 0x04},
    {shade_table, 4567, 0x04}, {shade_table, 4568, 0x04}, {shade_table, 4569, 0x04},
    {shade_table, 4570, 0x04}, {shade_table, 4571, 0x04}, {shade_table, 4572, 0x04},
    {shade_table, 4573, 0x04}, {shade_table, 4574, 0x04}, {shade_table, 4575, 0x04},
    {shade_table, 4576, 0x04}, {shade_table, 4577, 0x04}, {shade_table, 4578, 0x04},
    {shade_table, 4579, 0x04}, {shade_table, 4580, 0x04}, {shade_table, 4581, 0x04},
    {shade_table, 4582, 0x04}, {shade_table, 4583, 0x04}, {shade_table, 4584, 0x04},
    {shade_table, 4585, 0x04}, {shade_table, 4586, 0x04}, {shade_table, 4587, 0x04},
    {shade_table, 4588, 0x04}, {shade_table, 4589, 0x04}, {shade_table, 4590, 0x04},
    {shade_table, 4591, 0x04}, {shade_table, 4592, 0x04}, {shade_table, 4593, 0x04},
    {shade_table, 4594, 0x04}, {shade_table, 4595, 0x04}, {shade_table, 4596, 0x04},
    {shade_table, 4597, 0x04}, {shade_table, 4598, 0x04}, {shade_table, 4599, 0x04},
    {shade_table, 4600, 0x04}, {shade_table, 4601, 0x04}, {shade_table, 4602, 0x04},
    {shade_table, 4603, 0x04}, {shade_table, 4604, 0x04}, {shade_table, 4605, 0x04},
    {shade_table, 4606, 0x04}, {shade_table, 4607, 0x04},
};

// End of reference cases psjgvkyvzn.
// Reference cases, generated: set vykrnnjyzj, 1 case. Do not edit by hand.
enum LightBuffer : int8_t { light_palette, light_display, light_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LightCase {
    LightRef palette_arg{};
    uint32_t palette_colours[6]{};
    LightRef display_slot{};
    uint8_t display_flags{};
    LightRef current{};
    LightRef result{};
    /// Index into light_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LightCase light_cases[] = {
    {{light_palette, 0},
     {6316128u, 7364688u, 5267568u, 8935488u, 4221064u, 6316128u},
     {light_table, 0},
     4u,
     {light_display, 0},
     {light_table, 0},
     0,
     276},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LightChange light_changes[] = {
    {light_table, 1, 0x01},    {light_table, 2, 0x02},    {light_table, 3, 0x03},
    {light_table, 4, 0x04},    {light_table, 257, 0x01},  {light_table, 258, 0x02},
    {light_table, 259, 0x03},  {light_table, 260, 0x04},  {light_table, 513, 0x01},
    {light_table, 514, 0x02},  {light_table, 515, 0x03},  {light_table, 516, 0x04},
    {light_table, 769, 0x01},  {light_table, 770, 0x02},  {light_table, 771, 0x03},
    {light_table, 772, 0x04},  {light_table, 1025, 0x01}, {light_table, 1026, 0x02},
    {light_table, 1027, 0x03}, {light_table, 1028, 0x04}, {light_table, 1280, 0x04},
    {light_table, 1281, 0x04}, {light_table, 1282, 0x04}, {light_table, 1283, 0x04},
    {light_table, 1285, 0x04}, {light_table, 1286, 0x04}, {light_table, 1287, 0x04},
    {light_table, 1288, 0x04}, {light_table, 1289, 0x04}, {light_table, 1290, 0x04},
    {light_table, 1291, 0x04}, {light_table, 1292, 0x04}, {light_table, 1293, 0x04},
    {light_table, 1294, 0x04}, {light_table, 1295, 0x04}, {light_table, 1296, 0x04},
    {light_table, 1297, 0x04}, {light_table, 1298, 0x04}, {light_table, 1299, 0x04},
    {light_table, 1300, 0x04}, {light_table, 1301, 0x04}, {light_table, 1302, 0x04},
    {light_table, 1303, 0x04}, {light_table, 1304, 0x04}, {light_table, 1305, 0x04},
    {light_table, 1306, 0x04}, {light_table, 1307, 0x04}, {light_table, 1308, 0x04},
    {light_table, 1309, 0x04}, {light_table, 1310, 0x04}, {light_table, 1311, 0x04},
    {light_table, 1312, 0x04}, {light_table, 1313, 0x04}, {light_table, 1314, 0x04},
    {light_table, 1315, 0x04}, {light_table, 1316, 0x04}, {light_table, 1317, 0x04},
    {light_table, 1318, 0x04}, {light_table, 1319, 0x04}, {light_table, 1320, 0x04},
    {light_table, 1321, 0x04}, {light_table, 1322, 0x04}, {light_table, 1323, 0x04},
    {light_table, 1324, 0x04}, {light_table, 1325, 0x04}, {light_table, 1326, 0x04},
    {light_table, 1327, 0x04}, {light_table, 1328, 0x04}, {light_table, 1329, 0x04},
    {light_table, 1330, 0x04}, {light_table, 1331, 0x04}, {light_table, 1332, 0x04},
    {light_table, 1333, 0x04}, {light_table, 1334, 0x04}, {light_table, 1335, 0x04},
    {light_table, 1336, 0x04}, {light_table, 1337, 0x04}, {light_table, 1338, 0x04},
    {light_table, 1339, 0x04}, {light_table, 1340, 0x04}, {light_table, 1341, 0x04},
    {light_table, 1342, 0x04}, {light_table, 1343, 0x04}, {light_table, 1344, 0x04},
    {light_table, 1345, 0x04}, {light_table, 1346, 0x04}, {light_table, 1347, 0x04},
    {light_table, 1348, 0x04}, {light_table, 1349, 0x04}, {light_table, 1350, 0x04},
    {light_table, 1351, 0x04}, {light_table, 1352, 0x04}, {light_table, 1353, 0x04},
    {light_table, 1354, 0x04}, {light_table, 1355, 0x04}, {light_table, 1356, 0x04},
    {light_table, 1357, 0x04}, {light_table, 1358, 0x04}, {light_table, 1359, 0x04},
    {light_table, 1360, 0x04}, {light_table, 1361, 0x04}, {light_table, 1362, 0x04},
    {light_table, 1363, 0x04}, {light_table, 1364, 0x04}, {light_table, 1365, 0x04},
    {light_table, 1366, 0x04}, {light_table, 1367, 0x04}, {light_table, 1368, 0x04},
    {light_table, 1369, 0x04}, {light_table, 1370, 0x04}, {light_table, 1371, 0x04},
    {light_table, 1372, 0x04}, {light_table, 1373, 0x04}, {light_table, 1374, 0x04},
    {light_table, 1375, 0x04}, {light_table, 1376, 0x04}, {light_table, 1377, 0x04},
    {light_table, 1378, 0x04}, {light_table, 1379, 0x04}, {light_table, 1380, 0x04},
    {light_table, 1381, 0x04}, {light_table, 1382, 0x04}, {light_table, 1383, 0x04},
    {light_table, 1384, 0x04}, {light_table, 1385, 0x04}, {light_table, 1386, 0x04},
    {light_table, 1387, 0x04}, {light_table, 1388, 0x04}, {light_table, 1389, 0x04},
    {light_table, 1390, 0x04}, {light_table, 1391, 0x04}, {light_table, 1392, 0x04},
    {light_table, 1393, 0x04}, {light_table, 1394, 0x04}, {light_table, 1395, 0x04},
    {light_table, 1396, 0x04}, {light_table, 1397, 0x04}, {light_table, 1398, 0x04},
    {light_table, 1399, 0x04}, {light_table, 1400, 0x04}, {light_table, 1401, 0x04},
    {light_table, 1402, 0x04}, {light_table, 1403, 0x04}, {light_table, 1404, 0x04},
    {light_table, 1405, 0x04}, {light_table, 1406, 0x04}, {light_table, 1407, 0x04},
    {light_table, 1408, 0x04}, {light_table, 1409, 0x04}, {light_table, 1410, 0x04},
    {light_table, 1411, 0x04}, {light_table, 1412, 0x04}, {light_table, 1413, 0x04},
    {light_table, 1414, 0x04}, {light_table, 1415, 0x04}, {light_table, 1416, 0x04},
    {light_table, 1417, 0x04}, {light_table, 1418, 0x04}, {light_table, 1419, 0x04},
    {light_table, 1420, 0x04}, {light_table, 1421, 0x04}, {light_table, 1422, 0x04},
    {light_table, 1423, 0x04}, {light_table, 1424, 0x04}, {light_table, 1425, 0x04},
    {light_table, 1426, 0x04}, {light_table, 1427, 0x04}, {light_table, 1428, 0x04},
    {light_table, 1429, 0x04}, {light_table, 1430, 0x04}, {light_table, 1431, 0x04},
    {light_table, 1432, 0x04}, {light_table, 1433, 0x04}, {light_table, 1434, 0x04},
    {light_table, 1435, 0x04}, {light_table, 1436, 0x04}, {light_table, 1437, 0x04},
    {light_table, 1438, 0x04}, {light_table, 1439, 0x04}, {light_table, 1440, 0x04},
    {light_table, 1441, 0x04}, {light_table, 1442, 0x04}, {light_table, 1443, 0x04},
    {light_table, 1444, 0x04}, {light_table, 1445, 0x04}, {light_table, 1446, 0x04},
    {light_table, 1447, 0x04}, {light_table, 1448, 0x04}, {light_table, 1449, 0x04},
    {light_table, 1450, 0x04}, {light_table, 1451, 0x04}, {light_table, 1452, 0x04},
    {light_table, 1453, 0x04}, {light_table, 1454, 0x04}, {light_table, 1455, 0x04},
    {light_table, 1456, 0x04}, {light_table, 1457, 0x04}, {light_table, 1458, 0x04},
    {light_table, 1459, 0x04}, {light_table, 1460, 0x04}, {light_table, 1461, 0x04},
    {light_table, 1462, 0x04}, {light_table, 1463, 0x04}, {light_table, 1464, 0x04},
    {light_table, 1465, 0x04}, {light_table, 1466, 0x04}, {light_table, 1467, 0x04},
    {light_table, 1468, 0x04}, {light_table, 1469, 0x04}, {light_table, 1470, 0x04},
    {light_table, 1471, 0x04}, {light_table, 1472, 0x04}, {light_table, 1473, 0x04},
    {light_table, 1474, 0x04}, {light_table, 1475, 0x04}, {light_table, 1476, 0x04},
    {light_table, 1477, 0x04}, {light_table, 1478, 0x04}, {light_table, 1479, 0x04},
    {light_table, 1480, 0x04}, {light_table, 1481, 0x04}, {light_table, 1482, 0x04},
    {light_table, 1483, 0x04}, {light_table, 1484, 0x04}, {light_table, 1485, 0x04},
    {light_table, 1486, 0x04}, {light_table, 1487, 0x04}, {light_table, 1488, 0x04},
    {light_table, 1489, 0x04}, {light_table, 1490, 0x04}, {light_table, 1491, 0x04},
    {light_table, 1492, 0x04}, {light_table, 1493, 0x04}, {light_table, 1494, 0x04},
    {light_table, 1495, 0x04}, {light_table, 1496, 0x04}, {light_table, 1497, 0x04},
    {light_table, 1498, 0x04}, {light_table, 1499, 0x04}, {light_table, 1500, 0x04},
    {light_table, 1501, 0x04}, {light_table, 1502, 0x04}, {light_table, 1503, 0x04},
    {light_table, 1504, 0x04}, {light_table, 1505, 0x04}, {light_table, 1506, 0x04},
    {light_table, 1507, 0x04}, {light_table, 1508, 0x04}, {light_table, 1509, 0x04},
    {light_table, 1510, 0x04}, {light_table, 1511, 0x04}, {light_table, 1512, 0x04},
    {light_table, 1513, 0x04}, {light_table, 1514, 0x04}, {light_table, 1515, 0x04},
    {light_table, 1516, 0x04}, {light_table, 1517, 0x04}, {light_table, 1518, 0x04},
    {light_table, 1519, 0x04}, {light_table, 1520, 0x04}, {light_table, 1521, 0x04},
    {light_table, 1522, 0x04}, {light_table, 1523, 0x04}, {light_table, 1524, 0x04},
    {light_table, 1525, 0x04}, {light_table, 1526, 0x04}, {light_table, 1527, 0x04},
    {light_table, 1528, 0x04}, {light_table, 1529, 0x04}, {light_table, 1530, 0x04},
    {light_table, 1531, 0x04}, {light_table, 1532, 0x04}, {light_table, 1533, 0x04},
    {light_table, 1534, 0x04}, {light_table, 1535, 0x04}, {light_table, 1539, 0x04},
};

// End of reference cases vykrnnjyzj.
// Reference cases, generated: set xrmrgtxmhk, 1 case. Do not edit by hand.
enum BlendBuffer : int8_t { blend_palette, blend_display, blend_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlendRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BlendCase {
    BlendRef palette_arg{};
    uint32_t palette_colours[6]{};
    BlendRef display_slot{};
    uint8_t display_flags{};
    BlendRef current{};
    BlendRef result{};
    /// Index into blend_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BlendCase blend_cases[] = {
    {{blend_palette, 0},
     {6316128u, 7364688u, 5267568u, 8935488u, 4221064u, 6316128u},
     {blend_table, 0},
     1u,
     {blend_display, 0},
     {blend_table, 0},
     0,
     1271},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlendChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BlendChange blend_changes[] = {
    {blend_table, 3, 0x01},     {blend_table, 4, 0x02},     {blend_table, 257, 0x01},
    {blend_table, 259, 0x01},   {blend_table, 260, 0x02},   {blend_table, 514, 0x02},
    {blend_table, 515, 0x01},   {blend_table, 516, 0x02},   {blend_table, 768, 0x01},
    {blend_table, 769, 0x01},   {blend_table, 770, 0x01},   {blend_table, 771, 0x03},
    {blend_table, 773, 0x01},   {blend_table, 774, 0x01},   {blend_table, 775, 0x01},
    {blend_table, 776, 0x01},   {blend_table, 777, 0x01},   {blend_table, 778, 0x01},
    {blend_table, 779, 0x01},   {blend_table, 780, 0x01},   {blend_table, 781, 0x01},
    {blend_table, 782, 0x01},   {blend_table, 783, 0x01},   {blend_table, 784, 0x01},
    {blend_table, 785, 0x01},   {blend_table, 786, 0x01},   {blend_table, 787, 0x01},
    {blend_table, 788, 0x01},   {blend_table, 789, 0x01},   {blend_table, 790, 0x01},
    {blend_table, 791, 0x01},   {blend_table, 792, 0x01},   {blend_table, 793, 0x01},
    {blend_table, 794, 0x01},   {blend_table, 795, 0x01},   {blend_table, 796, 0x01},
    {blend_table, 797, 0x01},   {blend_table, 798, 0x01},   {blend_table, 799, 0x01},
    {blend_table, 800, 0x01},   {blend_table, 801, 0x01},   {blend_table, 802, 0x01},
    {blend_table, 803, 0x01},   {blend_table, 804, 0x01},   {blend_table, 805, 0x01},
    {blend_table, 806, 0x01},   {blend_table, 807, 0x01},   {blend_table, 808, 0x01},
    {blend_table, 809, 0x01},   {blend_table, 810, 0x01},   {blend_table, 811, 0x01},
    {blend_table, 812, 0x01},   {blend_table, 813, 0x01},   {blend_table, 814, 0x01},
    {blend_table, 815, 0x01},   {blend_table, 816, 0x01},   {blend_table, 817, 0x01},
    {blend_table, 818, 0x01},   {blend_table, 819, 0x01},   {blend_table, 820, 0x01},
    {blend_table, 821, 0x01},   {blend_table, 822, 0x01},   {blend_table, 823, 0x01},
    {blend_table, 824, 0x01},   {blend_table, 825, 0x01},   {blend_table, 826, 0x01},
    {blend_table, 827, 0x01},   {blend_table, 828, 0x01},   {blend_table, 829, 0x01},
    {blend_table, 830, 0x01},   {blend_table, 831, 0x01},   {blend_table, 832, 0x01},
    {blend_table, 833, 0x01},   {blend_table, 834, 0x01},   {blend_table, 835, 0x01},
    {blend_table, 836, 0x01},   {blend_table, 837, 0x01},   {blend_table, 838, 0x01},
    {blend_table, 839, 0x01},   {blend_table, 840, 0x01},   {blend_table, 841, 0x01},
    {blend_table, 842, 0x01},   {blend_table, 843, 0x01},   {blend_table, 844, 0x01},
    {blend_table, 845, 0x01},   {blend_table, 846, 0x01},   {blend_table, 847, 0x01},
    {blend_table, 848, 0x01},   {blend_table, 849, 0x01},   {blend_table, 850, 0x01},
    {blend_table, 851, 0x01},   {blend_table, 852, 0x01},   {blend_table, 853, 0x01},
    {blend_table, 854, 0x01},   {blend_table, 855, 0x01},   {blend_table, 856, 0x01},
    {blend_table, 857, 0x01},   {blend_table, 858, 0x01},   {blend_table, 859, 0x01},
    {blend_table, 860, 0x01},   {blend_table, 861, 0x01},   {blend_table, 862, 0x01},
    {blend_table, 863, 0x01},   {blend_table, 864, 0x01},   {blend_table, 865, 0x01},
    {blend_table, 866, 0x01},   {blend_table, 867, 0x01},   {blend_table, 868, 0x01},
    {blend_table, 869, 0x01},   {blend_table, 870, 0x01},   {blend_table, 871, 0x01},
    {blend_table, 872, 0x01},   {blend_table, 873, 0x01},   {blend_table, 874, 0x01},
    {blend_table, 875, 0x01},   {blend_table, 876, 0x01},   {blend_table, 877, 0x01},
    {blend_table, 878, 0x01},   {blend_table, 879, 0x01},   {blend_table, 880, 0x01},
    {blend_table, 881, 0x01},   {blend_table, 882, 0x01},   {blend_table, 883, 0x01},
    {blend_table, 884, 0x01},   {blend_table, 885, 0x01},   {blend_table, 886, 0x01},
    {blend_table, 887, 0x01},   {blend_table, 888, 0x01},   {blend_table, 889, 0x01},
    {blend_table, 890, 0x01},   {blend_table, 891, 0x01},   {blend_table, 892, 0x01},
    {blend_table, 893, 0x01},   {blend_table, 894, 0x01},   {blend_table, 895, 0x01},
    {blend_table, 896, 0x01},   {blend_table, 897, 0x01},   {blend_table, 898, 0x01},
    {blend_table, 899, 0x01},   {blend_table, 900, 0x01},   {blend_table, 901, 0x01},
    {blend_table, 902, 0x01},   {blend_table, 903, 0x01},   {blend_table, 904, 0x01},
    {blend_table, 905, 0x01},   {blend_table, 906, 0x01},   {blend_table, 907, 0x01},
    {blend_table, 908, 0x01},   {blend_table, 909, 0x01},   {blend_table, 910, 0x01},
    {blend_table, 911, 0x01},   {blend_table, 912, 0x01},   {blend_table, 913, 0x01},
    {blend_table, 914, 0x01},   {blend_table, 915, 0x01},   {blend_table, 916, 0x01},
    {blend_table, 917, 0x01},   {blend_table, 918, 0x01},   {blend_table, 919, 0x01},
    {blend_table, 920, 0x01},   {blend_table, 921, 0x01},   {blend_table, 922, 0x01},
    {blend_table, 923, 0x01},   {blend_table, 924, 0x01},   {blend_table, 925, 0x01},
    {blend_table, 926, 0x01},   {blend_table, 927, 0x01},   {blend_table, 928, 0x01},
    {blend_table, 929, 0x01},   {blend_table, 930, 0x01},   {blend_table, 931, 0x01},
    {blend_table, 932, 0x01},   {blend_table, 933, 0x01},   {blend_table, 934, 0x01},
    {blend_table, 935, 0x01},   {blend_table, 936, 0x01},   {blend_table, 937, 0x01},
    {blend_table, 938, 0x01},   {blend_table, 939, 0x01},   {blend_table, 940, 0x01},
    {blend_table, 941, 0x01},   {blend_table, 942, 0x01},   {blend_table, 943, 0x01},
    {blend_table, 944, 0x01},   {blend_table, 945, 0x01},   {blend_table, 946, 0x01},
    {blend_table, 947, 0x01},   {blend_table, 948, 0x01},   {blend_table, 949, 0x01},
    {blend_table, 950, 0x01},   {blend_table, 951, 0x01},   {blend_table, 952, 0x01},
    {blend_table, 953, 0x01},   {blend_table, 954, 0x01},   {blend_table, 955, 0x01},
    {blend_table, 956, 0x01},   {blend_table, 957, 0x01},   {blend_table, 958, 0x01},
    {blend_table, 959, 0x01},   {blend_table, 960, 0x01},   {blend_table, 961, 0x01},
    {blend_table, 962, 0x01},   {blend_table, 963, 0x01},   {blend_table, 964, 0x01},
    {blend_table, 965, 0x01},   {blend_table, 966, 0x01},   {blend_table, 967, 0x01},
    {blend_table, 968, 0x01},   {blend_table, 969, 0x01},   {blend_table, 970, 0x01},
    {blend_table, 971, 0x01},   {blend_table, 972, 0x01},   {blend_table, 973, 0x01},
    {blend_table, 974, 0x01},   {blend_table, 975, 0x01},   {blend_table, 976, 0x01},
    {blend_table, 977, 0x01},   {blend_table, 978, 0x01},   {blend_table, 979, 0x01},
    {blend_table, 980, 0x01},   {blend_table, 981, 0x01},   {blend_table, 982, 0x01},
    {blend_table, 983, 0x01},   {blend_table, 984, 0x01},   {blend_table, 985, 0x01},
    {blend_table, 986, 0x01},   {blend_table, 987, 0x01},   {blend_table, 988, 0x01},
    {blend_table, 989, 0x01},   {blend_table, 990, 0x01},   {blend_table, 991, 0x01},
    {blend_table, 992, 0x01},   {blend_table, 993, 0x01},   {blend_table, 994, 0x01},
    {blend_table, 995, 0x01},   {blend_table, 996, 0x01},   {blend_table, 997, 0x01},
    {blend_table, 998, 0x01},   {blend_table, 999, 0x01},   {blend_table, 1000, 0x01},
    {blend_table, 1001, 0x01},  {blend_table, 1002, 0x01},  {blend_table, 1003, 0x01},
    {blend_table, 1004, 0x01},  {blend_table, 1005, 0x01},  {blend_table, 1006, 0x01},
    {blend_table, 1007, 0x01},  {blend_table, 1008, 0x01},  {blend_table, 1009, 0x01},
    {blend_table, 1010, 0x01},  {blend_table, 1011, 0x01},  {blend_table, 1012, 0x01},
    {blend_table, 1013, 0x01},  {blend_table, 1014, 0x01},  {blend_table, 1015, 0x01},
    {blend_table, 1016, 0x01},  {blend_table, 1017, 0x01},  {blend_table, 1018, 0x01},
    {blend_table, 1019, 0x01},  {blend_table, 1020, 0x01},  {blend_table, 1021, 0x01},
    {blend_table, 1022, 0x01},  {blend_table, 1023, 0x01},  {blend_table, 1024, 0x02},
    {blend_table, 1025, 0x02},  {blend_table, 1026, 0x02},  {blend_table, 1028, 0x04},
    {blend_table, 1029, 0x02},  {blend_table, 1030, 0x02},  {blend_table, 1031, 0x02},
    {blend_table, 1032, 0x02},  {blend_table, 1033, 0x02},  {blend_table, 1034, 0x02},
    {blend_table, 1035, 0x02},  {blend_table, 1036, 0x02},  {blend_table, 1037, 0x02},
    {blend_table, 1038, 0x02},  {blend_table, 1039, 0x02},  {blend_table, 1040, 0x02},
    {blend_table, 1041, 0x02},  {blend_table, 1042, 0x02},  {blend_table, 1043, 0x02},
    {blend_table, 1044, 0x02},  {blend_table, 1045, 0x02},  {blend_table, 1046, 0x02},
    {blend_table, 1047, 0x02},  {blend_table, 1048, 0x02},  {blend_table, 1049, 0x02},
    {blend_table, 1050, 0x02},  {blend_table, 1051, 0x02},  {blend_table, 1052, 0x02},
    {blend_table, 1053, 0x02},  {blend_table, 1054, 0x02},  {blend_table, 1055, 0x02},
    {blend_table, 1056, 0x02},  {blend_table, 1057, 0x02},  {blend_table, 1058, 0x02},
    {blend_table, 1059, 0x02},  {blend_table, 1060, 0x02},  {blend_table, 1061, 0x02},
    {blend_table, 1062, 0x02},  {blend_table, 1063, 0x02},  {blend_table, 1064, 0x02},
    {blend_table, 1065, 0x02},  {blend_table, 1066, 0x02},  {blend_table, 1067, 0x02},
    {blend_table, 1068, 0x02},  {blend_table, 1069, 0x02},  {blend_table, 1070, 0x02},
    {blend_table, 1071, 0x02},  {blend_table, 1072, 0x02},  {blend_table, 1073, 0x02},
    {blend_table, 1074, 0x02},  {blend_table, 1075, 0x02},  {blend_table, 1076, 0x02},
    {blend_table, 1077, 0x02},  {blend_table, 1078, 0x02},  {blend_table, 1079, 0x02},
    {blend_table, 1080, 0x02},  {blend_table, 1081, 0x02},  {blend_table, 1082, 0x02},
    {blend_table, 1083, 0x02},  {blend_table, 1084, 0x02},  {blend_table, 1085, 0x02},
    {blend_table, 1086, 0x02},  {blend_table, 1087, 0x02},  {blend_table, 1088, 0x02},
    {blend_table, 1089, 0x02},  {blend_table, 1090, 0x02},  {blend_table, 1091, 0x02},
    {blend_table, 1092, 0x02},  {blend_table, 1093, 0x02},  {blend_table, 1094, 0x02},
    {blend_table, 1095, 0x02},  {blend_table, 1096, 0x02},  {blend_table, 1097, 0x02},
    {blend_table, 1098, 0x02},  {blend_table, 1099, 0x02},  {blend_table, 1100, 0x02},
    {blend_table, 1101, 0x02},  {blend_table, 1102, 0x02},  {blend_table, 1103, 0x02},
    {blend_table, 1104, 0x02},  {blend_table, 1105, 0x02},  {blend_table, 1106, 0x02},
    {blend_table, 1107, 0x02},  {blend_table, 1108, 0x02},  {blend_table, 1109, 0x02},
    {blend_table, 1110, 0x02},  {blend_table, 1111, 0x02},  {blend_table, 1112, 0x02},
    {blend_table, 1113, 0x02},  {blend_table, 1114, 0x02},  {blend_table, 1115, 0x02},
    {blend_table, 1116, 0x02},  {blend_table, 1117, 0x02},  {blend_table, 1118, 0x02},
    {blend_table, 1119, 0x02},  {blend_table, 1120, 0x02},  {blend_table, 1121, 0x02},
    {blend_table, 1122, 0x02},  {blend_table, 1123, 0x02},  {blend_table, 1124, 0x02},
    {blend_table, 1125, 0x02},  {blend_table, 1126, 0x02},  {blend_table, 1127, 0x02},
    {blend_table, 1128, 0x02},  {blend_table, 1129, 0x02},  {blend_table, 1130, 0x02},
    {blend_table, 1131, 0x02},  {blend_table, 1132, 0x02},  {blend_table, 1133, 0x02},
    {blend_table, 1134, 0x02},  {blend_table, 1135, 0x02},  {blend_table, 1136, 0x02},
    {blend_table, 1137, 0x02},  {blend_table, 1138, 0x02},  {blend_table, 1139, 0x02},
    {blend_table, 1140, 0x02},  {blend_table, 1141, 0x02},  {blend_table, 1142, 0x02},
    {blend_table, 1143, 0x02},  {blend_table, 1144, 0x02},  {blend_table, 1145, 0x02},
    {blend_table, 1146, 0x02},  {blend_table, 1147, 0x02},  {blend_table, 1148, 0x02},
    {blend_table, 1149, 0x02},  {blend_table, 1150, 0x02},  {blend_table, 1151, 0x02},
    {blend_table, 1152, 0x02},  {blend_table, 1153, 0x02},  {blend_table, 1154, 0x02},
    {blend_table, 1155, 0x02},  {blend_table, 1156, 0x02},  {blend_table, 1157, 0x02},
    {blend_table, 1158, 0x02},  {blend_table, 1159, 0x02},  {blend_table, 1160, 0x02},
    {blend_table, 1161, 0x02},  {blend_table, 1162, 0x02},  {blend_table, 1163, 0x02},
    {blend_table, 1164, 0x02},  {blend_table, 1165, 0x02},  {blend_table, 1166, 0x02},
    {blend_table, 1167, 0x02},  {blend_table, 1168, 0x02},  {blend_table, 1169, 0x02},
    {blend_table, 1170, 0x02},  {blend_table, 1171, 0x02},  {blend_table, 1172, 0x02},
    {blend_table, 1173, 0x02},  {blend_table, 1174, 0x02},  {blend_table, 1175, 0x02},
    {blend_table, 1176, 0x02},  {blend_table, 1177, 0x02},  {blend_table, 1178, 0x02},
    {blend_table, 1179, 0x02},  {blend_table, 1180, 0x02},  {blend_table, 1181, 0x02},
    {blend_table, 1182, 0x02},  {blend_table, 1183, 0x02},  {blend_table, 1184, 0x02},
    {blend_table, 1185, 0x02},  {blend_table, 1186, 0x02},  {blend_table, 1187, 0x02},
    {blend_table, 1188, 0x02},  {blend_table, 1189, 0x02},  {blend_table, 1190, 0x02},
    {blend_table, 1191, 0x02},  {blend_table, 1192, 0x02},  {blend_table, 1193, 0x02},
    {blend_table, 1194, 0x02},  {blend_table, 1195, 0x02},  {blend_table, 1196, 0x02},
    {blend_table, 1197, 0x02},  {blend_table, 1198, 0x02},  {blend_table, 1199, 0x02},
    {blend_table, 1200, 0x02},  {blend_table, 1201, 0x02},  {blend_table, 1202, 0x02},
    {blend_table, 1203, 0x02},  {blend_table, 1204, 0x02},  {blend_table, 1205, 0x02},
    {blend_table, 1206, 0x02},  {blend_table, 1207, 0x02},  {blend_table, 1208, 0x02},
    {blend_table, 1209, 0x02},  {blend_table, 1210, 0x02},  {blend_table, 1211, 0x02},
    {blend_table, 1212, 0x02},  {blend_table, 1213, 0x02},  {blend_table, 1214, 0x02},
    {blend_table, 1215, 0x02},  {blend_table, 1216, 0x02},  {blend_table, 1217, 0x02},
    {blend_table, 1218, 0x02},  {blend_table, 1219, 0x02},  {blend_table, 1220, 0x02},
    {blend_table, 1221, 0x02},  {blend_table, 1222, 0x02},  {blend_table, 1223, 0x02},
    {blend_table, 1224, 0x02},  {blend_table, 1225, 0x02},  {blend_table, 1226, 0x02},
    {blend_table, 1227, 0x02},  {blend_table, 1228, 0x02},  {blend_table, 1229, 0x02},
    {blend_table, 1230, 0x02},  {blend_table, 1231, 0x02},  {blend_table, 1232, 0x02},
    {blend_table, 1233, 0x02},  {blend_table, 1234, 0x02},  {blend_table, 1235, 0x02},
    {blend_table, 1236, 0x02},  {blend_table, 1237, 0x02},  {blend_table, 1238, 0x02},
    {blend_table, 1239, 0x02},  {blend_table, 1240, 0x02},  {blend_table, 1241, 0x02},
    {blend_table, 1242, 0x02},  {blend_table, 1243, 0x02},  {blend_table, 1244, 0x02},
    {blend_table, 1245, 0x02},  {blend_table, 1246, 0x02},  {blend_table, 1247, 0x02},
    {blend_table, 1248, 0x02},  {blend_table, 1249, 0x02},  {blend_table, 1250, 0x02},
    {blend_table, 1251, 0x02},  {blend_table, 1252, 0x02},  {blend_table, 1253, 0x02},
    {blend_table, 1254, 0x02},  {blend_table, 1255, 0x02},  {blend_table, 1256, 0x02},
    {blend_table, 1257, 0x02},  {blend_table, 1258, 0x02},  {blend_table, 1259, 0x02},
    {blend_table, 1260, 0x02},  {blend_table, 1261, 0x02},  {blend_table, 1262, 0x02},
    {blend_table, 1263, 0x02},  {blend_table, 1264, 0x02},  {blend_table, 1265, 0x02},
    {blend_table, 1266, 0x02},  {blend_table, 1267, 0x02},  {blend_table, 1268, 0x02},
    {blend_table, 1269, 0x02},  {blend_table, 1270, 0x02},  {blend_table, 1271, 0x02},
    {blend_table, 1272, 0x02},  {blend_table, 1273, 0x02},  {blend_table, 1274, 0x02},
    {blend_table, 1275, 0x02},  {blend_table, 1276, 0x02},  {blend_table, 1277, 0x02},
    {blend_table, 1278, 0x02},  {blend_table, 1279, 0x02},  {blend_table, 1283, 0x01},
    {blend_table, 1284, 0x02},  {blend_table, 1285, 0x05},  {blend_table, 1539, 0x01},
    {blend_table, 1540, 0x02},  {blend_table, 1542, 0x06},  {blend_table, 1795, 0x01},
    {blend_table, 1796, 0x02},  {blend_table, 1799, 0x07},  {blend_table, 2051, 0x01},
    {blend_table, 2052, 0x02},  {blend_table, 2056, 0x08},  {blend_table, 2307, 0x01},
    {blend_table, 2308, 0x02},  {blend_table, 2313, 0x09},  {blend_table, 2563, 0x01},
    {blend_table, 2564, 0x02},  {blend_table, 2570, 0x0a},  {blend_table, 2819, 0x01},
    {blend_table, 2820, 0x02},  {blend_table, 2827, 0x0b},  {blend_table, 3075, 0x01},
    {blend_table, 3076, 0x02},  {blend_table, 3084, 0x0c},  {blend_table, 3331, 0x01},
    {blend_table, 3332, 0x02},  {blend_table, 3341, 0x0d},  {blend_table, 3587, 0x01},
    {blend_table, 3588, 0x02},  {blend_table, 3598, 0x0e},  {blend_table, 3843, 0x01},
    {blend_table, 3844, 0x02},  {blend_table, 3855, 0x0f},  {blend_table, 4099, 0x01},
    {blend_table, 4100, 0x02},  {blend_table, 4112, 0x10},  {blend_table, 4355, 0x01},
    {blend_table, 4356, 0x02},  {blend_table, 4369, 0x11},  {blend_table, 4611, 0x01},
    {blend_table, 4612, 0x02},  {blend_table, 4626, 0x12},  {blend_table, 4867, 0x01},
    {blend_table, 4868, 0x02},  {blend_table, 4883, 0x13},  {blend_table, 5123, 0x01},
    {blend_table, 5124, 0x02},  {blend_table, 5140, 0x14},  {blend_table, 5379, 0x01},
    {blend_table, 5380, 0x02},  {blend_table, 5397, 0x15},  {blend_table, 5635, 0x01},
    {blend_table, 5636, 0x02},  {blend_table, 5654, 0x16},  {blend_table, 5891, 0x01},
    {blend_table, 5892, 0x02},  {blend_table, 5911, 0x17},  {blend_table, 6147, 0x01},
    {blend_table, 6148, 0x02},  {blend_table, 6168, 0x18},  {blend_table, 6403, 0x01},
    {blend_table, 6404, 0x02},  {blend_table, 6425, 0x19},  {blend_table, 6659, 0x01},
    {blend_table, 6660, 0x02},  {blend_table, 6682, 0x1a},  {blend_table, 6915, 0x01},
    {blend_table, 6916, 0x02},  {blend_table, 6939, 0x1b},  {blend_table, 7171, 0x01},
    {blend_table, 7172, 0x02},  {blend_table, 7196, 0x1c},  {blend_table, 7427, 0x01},
    {blend_table, 7428, 0x02},  {blend_table, 7453, 0x1d},  {blend_table, 7683, 0x01},
    {blend_table, 7684, 0x02},  {blend_table, 7710, 0x1e},  {blend_table, 7939, 0x01},
    {blend_table, 7940, 0x02},  {blend_table, 7967, 0x1f},  {blend_table, 8195, 0x01},
    {blend_table, 8196, 0x02},  {blend_table, 8224, 0x20},  {blend_table, 8451, 0x01},
    {blend_table, 8452, 0x02},  {blend_table, 8481, 0x21},  {blend_table, 8707, 0x01},
    {blend_table, 8708, 0x02},  {blend_table, 8738, 0x22},  {blend_table, 8963, 0x01},
    {blend_table, 8964, 0x02},  {blend_table, 8995, 0x23},  {blend_table, 9219, 0x01},
    {blend_table, 9220, 0x02},  {blend_table, 9252, 0x24},  {blend_table, 9475, 0x01},
    {blend_table, 9476, 0x02},  {blend_table, 9509, 0x25},  {blend_table, 9731, 0x01},
    {blend_table, 9732, 0x02},  {blend_table, 9766, 0x26},  {blend_table, 9987, 0x01},
    {blend_table, 9988, 0x02},  {blend_table, 10023, 0x27}, {blend_table, 10243, 0x01},
    {blend_table, 10244, 0x02}, {blend_table, 10280, 0x28}, {blend_table, 10499, 0x01},
    {blend_table, 10500, 0x02}, {blend_table, 10537, 0x29}, {blend_table, 10755, 0x01},
    {blend_table, 10756, 0x02}, {blend_table, 10794, 0x2a}, {blend_table, 11011, 0x01},
    {blend_table, 11012, 0x02}, {blend_table, 11051, 0x2b}, {blend_table, 11267, 0x01},
    {blend_table, 11268, 0x02}, {blend_table, 11308, 0x2c}, {blend_table, 11523, 0x01},
    {blend_table, 11524, 0x02}, {blend_table, 11565, 0x2d}, {blend_table, 11779, 0x01},
    {blend_table, 11780, 0x02}, {blend_table, 11822, 0x2e}, {blend_table, 12035, 0x01},
    {blend_table, 12036, 0x02}, {blend_table, 12079, 0x2f}, {blend_table, 12291, 0x01},
    {blend_table, 12292, 0x02}, {blend_table, 12336, 0x30}, {blend_table, 12547, 0x01},
    {blend_table, 12548, 0x02}, {blend_table, 12593, 0x31}, {blend_table, 12803, 0x01},
    {blend_table, 12804, 0x02}, {blend_table, 12850, 0x32}, {blend_table, 13059, 0x01},
    {blend_table, 13060, 0x02}, {blend_table, 13107, 0x33}, {blend_table, 13315, 0x01},
    {blend_table, 13316, 0x02}, {blend_table, 13364, 0x34}, {blend_table, 13571, 0x01},
    {blend_table, 13572, 0x02}, {blend_table, 13621, 0x35}, {blend_table, 13827, 0x01},
    {blend_table, 13828, 0x02}, {blend_table, 13878, 0x36}, {blend_table, 14083, 0x01},
    {blend_table, 14084, 0x02}, {blend_table, 14135, 0x37}, {blend_table, 14339, 0x01},
    {blend_table, 14340, 0x02}, {blend_table, 14392, 0x38}, {blend_table, 14595, 0x01},
    {blend_table, 14596, 0x02}, {blend_table, 14649, 0x39}, {blend_table, 14851, 0x01},
    {blend_table, 14852, 0x02}, {blend_table, 14906, 0x3a}, {blend_table, 15107, 0x01},
    {blend_table, 15108, 0x02}, {blend_table, 15163, 0x3b}, {blend_table, 15363, 0x01},
    {blend_table, 15364, 0x02}, {blend_table, 15420, 0x3c}, {blend_table, 15619, 0x01},
    {blend_table, 15620, 0x02}, {blend_table, 15677, 0x3d}, {blend_table, 15875, 0x01},
    {blend_table, 15876, 0x02}, {blend_table, 15934, 0x3e}, {blend_table, 16131, 0x01},
    {blend_table, 16132, 0x02}, {blend_table, 16191, 0x3f}, {blend_table, 16387, 0x01},
    {blend_table, 16388, 0x02}, {blend_table, 16448, 0x40}, {blend_table, 16643, 0x01},
    {blend_table, 16644, 0x02}, {blend_table, 16705, 0x41}, {blend_table, 16899, 0x01},
    {blend_table, 16900, 0x02}, {blend_table, 16962, 0x42}, {blend_table, 17155, 0x01},
    {blend_table, 17156, 0x02}, {blend_table, 17219, 0x43}, {blend_table, 17411, 0x01},
    {blend_table, 17412, 0x02}, {blend_table, 17476, 0x44}, {blend_table, 17667, 0x01},
    {blend_table, 17668, 0x02}, {blend_table, 17733, 0x45}, {blend_table, 17923, 0x01},
    {blend_table, 17924, 0x02}, {blend_table, 17990, 0x46}, {blend_table, 18179, 0x01},
    {blend_table, 18180, 0x02}, {blend_table, 18247, 0x47}, {blend_table, 18435, 0x01},
    {blend_table, 18436, 0x02}, {blend_table, 18504, 0x48}, {blend_table, 18691, 0x01},
    {blend_table, 18692, 0x02}, {blend_table, 18761, 0x49}, {blend_table, 18947, 0x01},
    {blend_table, 18948, 0x02}, {blend_table, 19018, 0x4a}, {blend_table, 19203, 0x01},
    {blend_table, 19204, 0x02}, {blend_table, 19275, 0x4b}, {blend_table, 19459, 0x01},
    {blend_table, 19460, 0x02}, {blend_table, 19532, 0x4c}, {blend_table, 19715, 0x01},
    {blend_table, 19716, 0x02}, {blend_table, 19789, 0x4d}, {blend_table, 19971, 0x01},
    {blend_table, 19972, 0x02}, {blend_table, 20046, 0x4e}, {blend_table, 20227, 0x01},
    {blend_table, 20228, 0x02}, {blend_table, 20303, 0x4f}, {blend_table, 20483, 0x01},
    {blend_table, 20484, 0x02}, {blend_table, 20560, 0x50}, {blend_table, 20739, 0x01},
    {blend_table, 20740, 0x02}, {blend_table, 20817, 0x51}, {blend_table, 20995, 0x01},
    {blend_table, 20996, 0x02}, {blend_table, 21074, 0x52}, {blend_table, 21251, 0x01},
    {blend_table, 21252, 0x02}, {blend_table, 21331, 0x53}, {blend_table, 21507, 0x01},
    {blend_table, 21508, 0x02}, {blend_table, 21588, 0x54}, {blend_table, 21763, 0x01},
    {blend_table, 21764, 0x02}, {blend_table, 21845, 0x55}, {blend_table, 22019, 0x01},
    {blend_table, 22020, 0x02}, {blend_table, 22102, 0x56}, {blend_table, 22275, 0x01},
    {blend_table, 22276, 0x02}, {blend_table, 22359, 0x57}, {blend_table, 22531, 0x01},
    {blend_table, 22532, 0x02}, {blend_table, 22616, 0x58}, {blend_table, 22787, 0x01},
    {blend_table, 22788, 0x02}, {blend_table, 22873, 0x59}, {blend_table, 23043, 0x01},
    {blend_table, 23044, 0x02}, {blend_table, 23130, 0x5a}, {blend_table, 23299, 0x01},
    {blend_table, 23300, 0x02}, {blend_table, 23387, 0x5b}, {blend_table, 23555, 0x01},
    {blend_table, 23556, 0x02}, {blend_table, 23644, 0x5c}, {blend_table, 23811, 0x01},
    {blend_table, 23812, 0x02}, {blend_table, 23901, 0x5d}, {blend_table, 24067, 0x01},
    {blend_table, 24068, 0x02}, {blend_table, 24158, 0x5e}, {blend_table, 24323, 0x01},
    {blend_table, 24324, 0x02}, {blend_table, 24415, 0x5f}, {blend_table, 24579, 0x01},
    {blend_table, 24580, 0x02}, {blend_table, 24672, 0x60}, {blend_table, 24835, 0x01},
    {blend_table, 24836, 0x02}, {blend_table, 24929, 0x61}, {blend_table, 25091, 0x01},
    {blend_table, 25092, 0x02}, {blend_table, 25186, 0x62}, {blend_table, 25347, 0x01},
    {blend_table, 25348, 0x02}, {blend_table, 25443, 0x63}, {blend_table, 25603, 0x01},
    {blend_table, 25604, 0x02}, {blend_table, 25700, 0x64}, {blend_table, 25859, 0x01},
    {blend_table, 25860, 0x02}, {blend_table, 25957, 0x65}, {blend_table, 26115, 0x01},
    {blend_table, 26116, 0x02}, {blend_table, 26214, 0x66}, {blend_table, 26371, 0x01},
    {blend_table, 26372, 0x02}, {blend_table, 26471, 0x67}, {blend_table, 26627, 0x01},
    {blend_table, 26628, 0x02}, {blend_table, 26728, 0x68}, {blend_table, 26883, 0x01},
    {blend_table, 26884, 0x02}, {blend_table, 26985, 0x69}, {blend_table, 27139, 0x01},
    {blend_table, 27140, 0x02}, {blend_table, 27242, 0x6a}, {blend_table, 27395, 0x01},
    {blend_table, 27396, 0x02}, {blend_table, 27499, 0x6b}, {blend_table, 27651, 0x01},
    {blend_table, 27652, 0x02}, {blend_table, 27756, 0x6c}, {blend_table, 27907, 0x01},
    {blend_table, 27908, 0x02}, {blend_table, 28013, 0x6d}, {blend_table, 28163, 0x01},
    {blend_table, 28164, 0x02}, {blend_table, 28270, 0x6e}, {blend_table, 28419, 0x01},
    {blend_table, 28420, 0x02}, {blend_table, 28527, 0x6f}, {blend_table, 28675, 0x01},
    {blend_table, 28676, 0x02}, {blend_table, 28784, 0x70}, {blend_table, 28931, 0x01},
    {blend_table, 28932, 0x02}, {blend_table, 29041, 0x71}, {blend_table, 29187, 0x01},
    {blend_table, 29188, 0x02}, {blend_table, 29298, 0x72}, {blend_table, 29443, 0x01},
    {blend_table, 29444, 0x02}, {blend_table, 29555, 0x73}, {blend_table, 29699, 0x01},
    {blend_table, 29700, 0x02}, {blend_table, 29812, 0x74}, {blend_table, 29955, 0x01},
    {blend_table, 29956, 0x02}, {blend_table, 30069, 0x75}, {blend_table, 30211, 0x01},
    {blend_table, 30212, 0x02}, {blend_table, 30326, 0x76}, {blend_table, 30467, 0x01},
    {blend_table, 30468, 0x02}, {blend_table, 30583, 0x77}, {blend_table, 30723, 0x01},
    {blend_table, 30724, 0x02}, {blend_table, 30840, 0x78}, {blend_table, 30979, 0x01},
    {blend_table, 30980, 0x02}, {blend_table, 31097, 0x79}, {blend_table, 31235, 0x01},
    {blend_table, 31236, 0x02}, {blend_table, 31354, 0x7a}, {blend_table, 31491, 0x01},
    {blend_table, 31492, 0x02}, {blend_table, 31611, 0x7b}, {blend_table, 31747, 0x01},
    {blend_table, 31748, 0x02}, {blend_table, 31868, 0x7c}, {blend_table, 32003, 0x01},
    {blend_table, 32004, 0x02}, {blend_table, 32125, 0x7d}, {blend_table, 32259, 0x01},
    {blend_table, 32260, 0x02}, {blend_table, 32382, 0x7e}, {blend_table, 32515, 0x01},
    {blend_table, 32516, 0x02}, {blend_table, 32639, 0x7f}, {blend_table, 32771, 0x01},
    {blend_table, 32772, 0x02}, {blend_table, 32896, 0x80}, {blend_table, 33027, 0x01},
    {blend_table, 33028, 0x02}, {blend_table, 33153, 0x81}, {blend_table, 33283, 0x01},
    {blend_table, 33284, 0x02}, {blend_table, 33410, 0x82}, {blend_table, 33539, 0x01},
    {blend_table, 33540, 0x02}, {blend_table, 33667, 0x83}, {blend_table, 33795, 0x01},
    {blend_table, 33796, 0x02}, {blend_table, 33924, 0x84}, {blend_table, 34051, 0x01},
    {blend_table, 34052, 0x02}, {blend_table, 34181, 0x85}, {blend_table, 34307, 0x01},
    {blend_table, 34308, 0x02}, {blend_table, 34438, 0x86}, {blend_table, 34563, 0x01},
    {blend_table, 34564, 0x02}, {blend_table, 34695, 0x87}, {blend_table, 34819, 0x01},
    {blend_table, 34820, 0x02}, {blend_table, 34952, 0x88}, {blend_table, 35075, 0x01},
    {blend_table, 35076, 0x02}, {blend_table, 35209, 0x89}, {blend_table, 35331, 0x01},
    {blend_table, 35332, 0x02}, {blend_table, 35466, 0x8a}, {blend_table, 35587, 0x01},
    {blend_table, 35588, 0x02}, {blend_table, 35723, 0x8b}, {blend_table, 35843, 0x01},
    {blend_table, 35844, 0x02}, {blend_table, 35980, 0x8c}, {blend_table, 36099, 0x01},
    {blend_table, 36100, 0x02}, {blend_table, 36237, 0x8d}, {blend_table, 36355, 0x01},
    {blend_table, 36356, 0x02}, {blend_table, 36494, 0x8e}, {blend_table, 36611, 0x01},
    {blend_table, 36612, 0x02}, {blend_table, 36751, 0x8f}, {blend_table, 36867, 0x01},
    {blend_table, 36868, 0x02}, {blend_table, 37008, 0x90}, {blend_table, 37123, 0x01},
    {blend_table, 37124, 0x02}, {blend_table, 37265, 0x91}, {blend_table, 37379, 0x01},
    {blend_table, 37380, 0x02}, {blend_table, 37522, 0x92}, {blend_table, 37635, 0x01},
    {blend_table, 37636, 0x02}, {blend_table, 37779, 0x93}, {blend_table, 37891, 0x01},
    {blend_table, 37892, 0x02}, {blend_table, 38036, 0x94}, {blend_table, 38147, 0x01},
    {blend_table, 38148, 0x02}, {blend_table, 38293, 0x95}, {blend_table, 38403, 0x01},
    {blend_table, 38404, 0x02}, {blend_table, 38550, 0x96}, {blend_table, 38659, 0x01},
    {blend_table, 38660, 0x02}, {blend_table, 38807, 0x97}, {blend_table, 38915, 0x01},
    {blend_table, 38916, 0x02}, {blend_table, 39064, 0x98}, {blend_table, 39171, 0x01},
    {blend_table, 39172, 0x02}, {blend_table, 39321, 0x99}, {blend_table, 39427, 0x01},
    {blend_table, 39428, 0x02}, {blend_table, 39578, 0x9a}, {blend_table, 39683, 0x01},
    {blend_table, 39684, 0x02}, {blend_table, 39835, 0x9b}, {blend_table, 39939, 0x01},
    {blend_table, 39940, 0x02}, {blend_table, 40092, 0x9c}, {blend_table, 40195, 0x01},
    {blend_table, 40196, 0x02}, {blend_table, 40349, 0x9d}, {blend_table, 40451, 0x01},
    {blend_table, 40452, 0x02}, {blend_table, 40606, 0x9e}, {blend_table, 40707, 0x01},
    {blend_table, 40708, 0x02}, {blend_table, 40863, 0x9f}, {blend_table, 40963, 0x01},
    {blend_table, 40964, 0x02}, {blend_table, 41120, 0xa0}, {blend_table, 41219, 0x01},
    {blend_table, 41220, 0x02}, {blend_table, 41377, 0xa1}, {blend_table, 41475, 0x01},
    {blend_table, 41476, 0x02}, {blend_table, 41634, 0xa2}, {blend_table, 41731, 0x01},
    {blend_table, 41732, 0x02}, {blend_table, 41891, 0xa3}, {blend_table, 41987, 0x01},
    {blend_table, 41988, 0x02}, {blend_table, 42148, 0xa4}, {blend_table, 42243, 0x01},
    {blend_table, 42244, 0x02}, {blend_table, 42405, 0xa5}, {blend_table, 42499, 0x01},
    {blend_table, 42500, 0x02}, {blend_table, 42662, 0xa6}, {blend_table, 42755, 0x01},
    {blend_table, 42756, 0x02}, {blend_table, 42919, 0xa7}, {blend_table, 43011, 0x01},
    {blend_table, 43012, 0x02}, {blend_table, 43176, 0xa8}, {blend_table, 43267, 0x01},
    {blend_table, 43268, 0x02}, {blend_table, 43433, 0xa9}, {blend_table, 43523, 0x01},
    {blend_table, 43524, 0x02}, {blend_table, 43690, 0xaa}, {blend_table, 43779, 0x01},
    {blend_table, 43780, 0x02}, {blend_table, 43947, 0xab}, {blend_table, 44035, 0x01},
    {blend_table, 44036, 0x02}, {blend_table, 44204, 0xac}, {blend_table, 44291, 0x01},
    {blend_table, 44292, 0x02}, {blend_table, 44461, 0xad}, {blend_table, 44547, 0x01},
    {blend_table, 44548, 0x02}, {blend_table, 44718, 0xae}, {blend_table, 44803, 0x01},
    {blend_table, 44804, 0x02}, {blend_table, 44975, 0xaf}, {blend_table, 45059, 0x01},
    {blend_table, 45060, 0x02}, {blend_table, 45232, 0xb0}, {blend_table, 45315, 0x01},
    {blend_table, 45316, 0x02}, {blend_table, 45489, 0xb1}, {blend_table, 45571, 0x01},
    {blend_table, 45572, 0x02}, {blend_table, 45746, 0xb2}, {blend_table, 45827, 0x01},
    {blend_table, 45828, 0x02}, {blend_table, 46003, 0xb3}, {blend_table, 46083, 0x01},
    {blend_table, 46084, 0x02}, {blend_table, 46260, 0xb4}, {blend_table, 46339, 0x01},
    {blend_table, 46340, 0x02}, {blend_table, 46517, 0xb5}, {blend_table, 46595, 0x01},
    {blend_table, 46596, 0x02}, {blend_table, 46774, 0xb6}, {blend_table, 46851, 0x01},
    {blend_table, 46852, 0x02}, {blend_table, 47031, 0xb7}, {blend_table, 47107, 0x01},
    {blend_table, 47108, 0x02}, {blend_table, 47288, 0xb8}, {blend_table, 47363, 0x01},
    {blend_table, 47364, 0x02}, {blend_table, 47545, 0xb9}, {blend_table, 47619, 0x01},
    {blend_table, 47620, 0x02}, {blend_table, 47802, 0xba}, {blend_table, 47875, 0x01},
    {blend_table, 47876, 0x02}, {blend_table, 48059, 0xbb}, {blend_table, 48131, 0x01},
    {blend_table, 48132, 0x02}, {blend_table, 48316, 0xbc}, {blend_table, 48387, 0x01},
    {blend_table, 48388, 0x02}, {blend_table, 48573, 0xbd}, {blend_table, 48643, 0x01},
    {blend_table, 48644, 0x02}, {blend_table, 48830, 0xbe}, {blend_table, 48899, 0x01},
    {blend_table, 48900, 0x02}, {blend_table, 49087, 0xbf}, {blend_table, 49155, 0x01},
    {blend_table, 49156, 0x02}, {blend_table, 49344, 0xc0}, {blend_table, 49411, 0x01},
    {blend_table, 49412, 0x02}, {blend_table, 49601, 0xc1}, {blend_table, 49667, 0x01},
    {blend_table, 49668, 0x02}, {blend_table, 49858, 0xc2}, {blend_table, 49923, 0x01},
    {blend_table, 49924, 0x02}, {blend_table, 50115, 0xc3}, {blend_table, 50179, 0x01},
    {blend_table, 50180, 0x02}, {blend_table, 50372, 0xc4}, {blend_table, 50435, 0x01},
    {blend_table, 50436, 0x02}, {blend_table, 50629, 0xc5}, {blend_table, 50691, 0x01},
    {blend_table, 50692, 0x02}, {blend_table, 50886, 0xc6}, {blend_table, 50947, 0x01},
    {blend_table, 50948, 0x02}, {blend_table, 51143, 0xc7}, {blend_table, 51203, 0x01},
    {blend_table, 51204, 0x02}, {blend_table, 51400, 0xc8}, {blend_table, 51459, 0x01},
    {blend_table, 51460, 0x02}, {blend_table, 51657, 0xc9}, {blend_table, 51715, 0x01},
    {blend_table, 51716, 0x02}, {blend_table, 51914, 0xca}, {blend_table, 51971, 0x01},
    {blend_table, 51972, 0x02}, {blend_table, 52171, 0xcb}, {blend_table, 52227, 0x01},
    {blend_table, 52228, 0x02}, {blend_table, 52428, 0xcc}, {blend_table, 52483, 0x01},
    {blend_table, 52484, 0x02}, {blend_table, 52685, 0xcd}, {blend_table, 52739, 0x01},
    {blend_table, 52740, 0x02}, {blend_table, 52942, 0xce}, {blend_table, 52995, 0x01},
    {blend_table, 52996, 0x02}, {blend_table, 53199, 0xcf}, {blend_table, 53251, 0x01},
    {blend_table, 53252, 0x02}, {blend_table, 53456, 0xd0}, {blend_table, 53507, 0x01},
    {blend_table, 53508, 0x02}, {blend_table, 53713, 0xd1}, {blend_table, 53763, 0x01},
    {blend_table, 53764, 0x02}, {blend_table, 53970, 0xd2}, {blend_table, 54019, 0x01},
    {blend_table, 54020, 0x02}, {blend_table, 54227, 0xd3}, {blend_table, 54275, 0x01},
    {blend_table, 54276, 0x02}, {blend_table, 54484, 0xd4}, {blend_table, 54531, 0x01},
    {blend_table, 54532, 0x02}, {blend_table, 54741, 0xd5}, {blend_table, 54787, 0x01},
    {blend_table, 54788, 0x02}, {blend_table, 54998, 0xd6}, {blend_table, 55043, 0x01},
    {blend_table, 55044, 0x02}, {blend_table, 55255, 0xd7}, {blend_table, 55299, 0x01},
    {blend_table, 55300, 0x02}, {blend_table, 55512, 0xd8}, {blend_table, 55555, 0x01},
    {blend_table, 55556, 0x02}, {blend_table, 55769, 0xd9}, {blend_table, 55811, 0x01},
    {blend_table, 55812, 0x02}, {blend_table, 56026, 0xda}, {blend_table, 56067, 0x01},
    {blend_table, 56068, 0x02}, {blend_table, 56283, 0xdb}, {blend_table, 56323, 0x01},
    {blend_table, 56324, 0x02}, {blend_table, 56540, 0xdc}, {blend_table, 56579, 0x01},
    {blend_table, 56580, 0x02}, {blend_table, 56797, 0xdd}, {blend_table, 56835, 0x01},
    {blend_table, 56836, 0x02}, {blend_table, 57054, 0xde}, {blend_table, 57091, 0x01},
    {blend_table, 57092, 0x02}, {blend_table, 57311, 0xdf}, {blend_table, 57347, 0x01},
    {blend_table, 57348, 0x02}, {blend_table, 57568, 0xe0}, {blend_table, 57603, 0x01},
    {blend_table, 57604, 0x02}, {blend_table, 57825, 0xe1}, {blend_table, 57859, 0x01},
    {blend_table, 57860, 0x02}, {blend_table, 58082, 0xe2}, {blend_table, 58115, 0x01},
    {blend_table, 58116, 0x02}, {blend_table, 58339, 0xe3}, {blend_table, 58371, 0x01},
    {blend_table, 58372, 0x02}, {blend_table, 58596, 0xe4}, {blend_table, 58627, 0x01},
    {blend_table, 58628, 0x02}, {blend_table, 58853, 0xe5}, {blend_table, 58883, 0x01},
    {blend_table, 58884, 0x02}, {blend_table, 59110, 0xe6}, {blend_table, 59139, 0x01},
    {blend_table, 59140, 0x02}, {blend_table, 59367, 0xe7}, {blend_table, 59395, 0x01},
    {blend_table, 59396, 0x02}, {blend_table, 59624, 0xe8}, {blend_table, 59651, 0x01},
    {blend_table, 59652, 0x02}, {blend_table, 59881, 0xe9}, {blend_table, 59907, 0x01},
    {blend_table, 59908, 0x02}, {blend_table, 60138, 0xea}, {blend_table, 60163, 0x01},
    {blend_table, 60164, 0x02}, {blend_table, 60395, 0xeb}, {blend_table, 60419, 0x01},
    {blend_table, 60420, 0x02}, {blend_table, 60652, 0xec}, {blend_table, 60675, 0x01},
    {blend_table, 60676, 0x02}, {blend_table, 60909, 0xed}, {blend_table, 60931, 0x01},
    {blend_table, 60932, 0x02}, {blend_table, 61166, 0xee}, {blend_table, 61187, 0x01},
    {blend_table, 61188, 0x02}, {blend_table, 61423, 0xef}, {blend_table, 61443, 0x01},
    {blend_table, 61444, 0x02}, {blend_table, 61680, 0xf0}, {blend_table, 61699, 0x01},
    {blend_table, 61700, 0x02}, {blend_table, 61937, 0xf1}, {blend_table, 61955, 0x01},
    {blend_table, 61956, 0x02}, {blend_table, 62194, 0xf2}, {blend_table, 62211, 0x01},
    {blend_table, 62212, 0x02}, {blend_table, 62451, 0xf3}, {blend_table, 62467, 0x01},
    {blend_table, 62468, 0x02}, {blend_table, 62708, 0xf4}, {blend_table, 62723, 0x01},
    {blend_table, 62724, 0x02}, {blend_table, 62965, 0xf5}, {blend_table, 62979, 0x01},
    {blend_table, 62980, 0x02}, {blend_table, 63222, 0xf6}, {blend_table, 63235, 0x01},
    {blend_table, 63236, 0x02}, {blend_table, 63479, 0xf7}, {blend_table, 63491, 0x01},
    {blend_table, 63492, 0x02}, {blend_table, 63736, 0xf8}, {blend_table, 63747, 0x01},
    {blend_table, 63748, 0x02}, {blend_table, 63993, 0xf9}, {blend_table, 64003, 0x01},
    {blend_table, 64004, 0x02}, {blend_table, 64250, 0xfa}, {blend_table, 64259, 0x01},
    {blend_table, 64260, 0x02}, {blend_table, 64507, 0xfb}, {blend_table, 64515, 0x01},
    {blend_table, 64516, 0x02}, {blend_table, 64764, 0xfc}, {blend_table, 64771, 0x01},
    {blend_table, 64772, 0x02}, {blend_table, 65021, 0xfd}, {blend_table, 65027, 0x01},
    {blend_table, 65028, 0x02}, {blend_table, 65278, 0xfe}, {blend_table, 65283, 0x01},
    {blend_table, 65284, 0x02}, {blend_table, 65535, 0xff},
};
// End of reference cases xrmrgtxmhk.

// Reference cases, generated: set zwhthztjyz, 3 cases. Do not edit by hand.
enum LockDisplaySurfaceBuffer : int8_t {
    lock_display_surface_out,
    lock_display_surface_display,
    lock_display_surface_active,
    lock_display_surface_plane
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LockDisplaySurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LockDisplaySurfaceCase {
    const char* name{};
    LockDisplaySurfaceRef out_arg{};
    int32_t out_width{};
    int32_t out_height{};
    int32_t out_pitch{};
    LockDisplaySurfaceRef out_pixels{};
    int32_t out_after_pixels{};
    int32_t out_before_origin{};
    int16_t out_origin_x{};
    int16_t out_origin_y{};
    int32_t out_clip_x1{};
    int32_t out_clip_y1{};
    int32_t out_clip_x2{};
    int32_t out_clip_y2{};
    uint32_t out_flags{};
    LockDisplaySurfaceRef display_active{};
    int32_t display_use_active{};
    int32_t active_width{};
    int32_t active_height{};
    int32_t active_pitch{};
    LockDisplaySurfaceRef active_pixels{};
    int32_t active_after_pixels{};
    int32_t active_before_origin{};
    int16_t active_origin_x{};
    int16_t active_origin_y{};
    int32_t active_clip_x1{};
    int32_t active_clip_y1{};
    int32_t active_clip_x2{};
    int32_t active_clip_y2{};
    uint32_t active_flags{};
    LockDisplaySurfaceRef display_slot{};
    uint32_t result{};
    /// Index into lock_display_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LockDisplaySurfaceCase lock_display_surface_cases[] = {
    {"not drawing on the active surface",
     {lock_display_surface_out, 0},
     1515870810,
     1515870810,
     1515870810,
     {-1, 1515870810},
     1515870810,
     1515870810,
     23130,
     23130,
     1515870810,
     1515870810,
     1515870810,
     1515870810,
     1515870810u,
     {lock_display_surface_active, 0},
     0,
     4,
     3,
     4,
     {lock_display_surface_plane, 0},
     10000,
     -1,
     1,
     2,
     0,
     0,
     3,
     2,
     1u,
     {lock_display_surface_display, 0},
     1u,
     0,
     0},
    {"drawing on the active surface",
     {lock_display_surface_out, 0},
     1515870810,
     1515870810,
     1515870810,
     {-1, 1515870810},
     1515870810,
     1515870810,
     23130,
     23130,
     1515870810,
     1515870810,
     1515870810,
     1515870810,
     1515870810u,
     {lock_display_surface_active, 0},
     1,
     4,
     3,
     4,
     {lock_display_surface_plane, 0},
     10000,
     -1,
     1,
     2,
     0,
     0,
     3,
     2,
     1u,
     {lock_display_surface_display, 0},
     1u,
     0,
     48},
    {"any non-zero word",
     {lock_display_surface_out, 0},
     1515870810,
     1515870810,
     1515870810,
     {-1, 1515870810},
     1515870810,
     1515870810,
     23130,
     23130,
     1515870810,
     1515870810,
     1515870810,
     1515870810,
     1515870810u,
     {lock_display_surface_active, 0},
     -7,
     9,
     2,
     12,
     {lock_display_surface_plane, 0},
     10000,
     -1,
     0,
     0,
     1,
     0,
     5,
     1,
     6u,
     {lock_display_surface_display, 0},
     1u,
     48,
     48},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LockDisplaySurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LockDisplaySurfaceChange lock_display_surface_changes[] = {
    {lock_display_surface_out, 0, 0x04},  {lock_display_surface_out, 1, 0x00},
    {lock_display_surface_out, 2, 0x00},  {lock_display_surface_out, 3, 0x00},
    {lock_display_surface_out, 4, 0x03},  {lock_display_surface_out, 5, 0x00},
    {lock_display_surface_out, 6, 0x00},  {lock_display_surface_out, 7, 0x00},
    {lock_display_surface_out, 8, 0x04},  {lock_display_surface_out, 9, 0x00},
    {lock_display_surface_out, 10, 0x00}, {lock_display_surface_out, 11, 0x00},
    {lock_display_surface_out, 12, 0x00}, {lock_display_surface_out, 13, 0x13},
    {lock_display_surface_out, 14, 0x00}, {lock_display_surface_out, 15, 0x38},
    {lock_display_surface_out, 16, 0x10}, {lock_display_surface_out, 17, 0x27},
    {lock_display_surface_out, 18, 0x00}, {lock_display_surface_out, 19, 0x00},
    {lock_display_surface_out, 20, 0xff}, {lock_display_surface_out, 21, 0xff},
    {lock_display_surface_out, 22, 0xff}, {lock_display_surface_out, 23, 0xff},
    {lock_display_surface_out, 24, 0x01}, {lock_display_surface_out, 25, 0x00},
    {lock_display_surface_out, 26, 0x02}, {lock_display_surface_out, 27, 0x00},
    {lock_display_surface_out, 28, 0x00}, {lock_display_surface_out, 29, 0x00},
    {lock_display_surface_out, 30, 0x00}, {lock_display_surface_out, 31, 0x00},
    {lock_display_surface_out, 32, 0x00}, {lock_display_surface_out, 33, 0x00},
    {lock_display_surface_out, 34, 0x00}, {lock_display_surface_out, 35, 0x00},
    {lock_display_surface_out, 36, 0x03}, {lock_display_surface_out, 37, 0x00},
    {lock_display_surface_out, 38, 0x00}, {lock_display_surface_out, 39, 0x00},
    {lock_display_surface_out, 40, 0x02}, {lock_display_surface_out, 41, 0x00},
    {lock_display_surface_out, 42, 0x00}, {lock_display_surface_out, 43, 0x00},
    {lock_display_surface_out, 44, 0x01}, {lock_display_surface_out, 45, 0x00},
    {lock_display_surface_out, 46, 0x00}, {lock_display_surface_out, 47, 0x00},
    {lock_display_surface_out, 0, 0x09},  {lock_display_surface_out, 1, 0x00},
    {lock_display_surface_out, 2, 0x00},  {lock_display_surface_out, 3, 0x00},
    {lock_display_surface_out, 4, 0x02},  {lock_display_surface_out, 5, 0x00},
    {lock_display_surface_out, 6, 0x00},  {lock_display_surface_out, 7, 0x00},
    {lock_display_surface_out, 8, 0x0c},  {lock_display_surface_out, 9, 0x00},
    {lock_display_surface_out, 10, 0x00}, {lock_display_surface_out, 11, 0x00},
    {lock_display_surface_out, 12, 0x00}, {lock_display_surface_out, 13, 0x13},
    {lock_display_surface_out, 14, 0x00}, {lock_display_surface_out, 15, 0x38},
    {lock_display_surface_out, 16, 0x10}, {lock_display_surface_out, 17, 0x27},
    {lock_display_surface_out, 18, 0x00}, {lock_display_surface_out, 19, 0x00},
    {lock_display_surface_out, 20, 0xff}, {lock_display_surface_out, 21, 0xff},
    {lock_display_surface_out, 22, 0xff}, {lock_display_surface_out, 23, 0xff},
    {lock_display_surface_out, 24, 0x00}, {lock_display_surface_out, 25, 0x00},
    {lock_display_surface_out, 26, 0x00}, {lock_display_surface_out, 27, 0x00},
    {lock_display_surface_out, 28, 0x01}, {lock_display_surface_out, 29, 0x00},
    {lock_display_surface_out, 30, 0x00}, {lock_display_surface_out, 31, 0x00},
    {lock_display_surface_out, 32, 0x00}, {lock_display_surface_out, 33, 0x00},
    {lock_display_surface_out, 34, 0x00}, {lock_display_surface_out, 35, 0x00},
    {lock_display_surface_out, 36, 0x05}, {lock_display_surface_out, 37, 0x00},
    {lock_display_surface_out, 38, 0x00}, {lock_display_surface_out, 39, 0x00},
    {lock_display_surface_out, 40, 0x01}, {lock_display_surface_out, 41, 0x00},
    {lock_display_surface_out, 42, 0x00}, {lock_display_surface_out, 43, 0x00},
    {lock_display_surface_out, 44, 0x06}, {lock_display_surface_out, 45, 0x00},
    {lock_display_surface_out, 46, 0x00}, {lock_display_surface_out, 47, 0x00},
};
// End of reference cases zwhthztjyz.

// Reference cases, generated: set phnvqywjqp, 4 cases. Do not edit by hand.
enum ClearSurfaceBuffer : int8_t { clear_surface_surface, clear_surface_plane };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearSurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearSurfaceCase {
    const char* name{};
    ClearSurfaceRef surface_arg{};
    uint32_t color{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ClearSurfaceRef surface_pixels{};
    int32_t surface_after_pixels{};
    int32_t surface_before_origin{};
    int16_t surface_origin_x{};
    int16_t surface_origin_y{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    uint32_t surface_flags{};
    uint32_t result{};
    /// Index into clear_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearSurfaceCase clear_surface_cases[] = {
    {"in memory",
     {clear_surface_surface, 0},
     171u,
     5,
     3,
     6,
     {clear_surface_plane, 0},
     10000,
     -1,
     0,
     0,
     0,
     0,
     4,
     2,
     1u,
     1u,
     0,
     18},
    {"pitch times height, odd count",
     {clear_surface_surface, 0},
     127u,
     3,
     3,
     5,
     {clear_surface_plane, 0},
     10000,
     -1,
     0,
     0,
     0,
     0,
     2,
     2,
     3u,
     1u,
     18,
     15},
    {"not in memory",
     {clear_surface_surface, 0},
     171u,
     5,
     3,
     6,
     {clear_surface_plane, 0},
     10000,
     -1,
     0,
     0,
     0,
     0,
     4,
     2,
     4294967294u,
     0u,
     33,
     0},
    {"low colour byte",
     {clear_surface_surface, 0},
     2271587277u,
     5,
     3,
     6,
     {clear_surface_plane, 0},
     10000,
     -1,
     0,
     0,
     0,
     0,
     4,
     2,
     1u,
     1u,
     33,
     18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearSurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearSurfaceChange clear_surface_changes[] = {
    {clear_surface_plane, 0, 0xab},  {clear_surface_plane, 1, 0xab},
    {clear_surface_plane, 2, 0xab},  {clear_surface_plane, 3, 0xab},
    {clear_surface_plane, 4, 0xab},  {clear_surface_plane, 5, 0xab},
    {clear_surface_plane, 6, 0xab},  {clear_surface_plane, 7, 0xab},
    {clear_surface_plane, 8, 0xab},  {clear_surface_plane, 9, 0xab},
    {clear_surface_plane, 10, 0xab}, {clear_surface_plane, 11, 0xab},
    {clear_surface_plane, 12, 0xab}, {clear_surface_plane, 13, 0xab},
    {clear_surface_plane, 14, 0xab}, {clear_surface_plane, 15, 0xab},
    {clear_surface_plane, 16, 0xab}, {clear_surface_plane, 17, 0xab},
    {clear_surface_plane, 0, 0x7f},  {clear_surface_plane, 1, 0x7f},
    {clear_surface_plane, 2, 0x7f},  {clear_surface_plane, 3, 0x7f},
    {clear_surface_plane, 4, 0x7f},  {clear_surface_plane, 5, 0x7f},
    {clear_surface_plane, 6, 0x7f},  {clear_surface_plane, 7, 0x7f},
    {clear_surface_plane, 8, 0x7f},  {clear_surface_plane, 9, 0x7f},
    {clear_surface_plane, 10, 0x7f}, {clear_surface_plane, 11, 0x7f},
    {clear_surface_plane, 12, 0x7f}, {clear_surface_plane, 13, 0x7f},
    {clear_surface_plane, 14, 0x7f}, {clear_surface_plane, 0, 0xcd},
    {clear_surface_plane, 1, 0xcd},  {clear_surface_plane, 2, 0xcd},
    {clear_surface_plane, 3, 0xcd},  {clear_surface_plane, 4, 0xcd},
    {clear_surface_plane, 5, 0xcd},  {clear_surface_plane, 6, 0xcd},
    {clear_surface_plane, 7, 0xcd},  {clear_surface_plane, 8, 0xcd},
    {clear_surface_plane, 9, 0xcd},  {clear_surface_plane, 10, 0xcd},
    {clear_surface_plane, 11, 0xcd}, {clear_surface_plane, 12, 0xcd},
    {clear_surface_plane, 13, 0xcd}, {clear_surface_plane, 14, 0xcd},
    {clear_surface_plane, 15, 0xcd}, {clear_surface_plane, 16, 0xcd},
    {clear_surface_plane, 17, 0xcd},
};
// End of reference cases phnvqywjqp.

// Reference cases, generated: set qnmgmjrsrn, 2 cases. Do not edit by hand.
enum SetActiveSurfaceBuffer : int8_t { set_active_surface_display, set_active_surface_surface };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetActiveSurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetActiveSurfaceCase {
    const char* name{};
    SetActiveSurfaceRef surface_arg{};
    SetActiveSurfaceRef display_active{};
    int32_t display_use_active{};
    SetActiveSurfaceRef display_slot{};
    /// Index into set_active_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetActiveSurfaceCase set_active_surface_cases[] = {
    {"from idle",
     {set_active_surface_surface, 0},
     {-1, 0},
     0,
     {set_active_surface_display, 0},
     0,
     3},
    {"replaces the active surface",
     {set_active_surface_surface, 0},
     {set_active_surface_display, 0},
     5,
     {set_active_surface_display, 0},
     3,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetActiveSurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetActiveSurfaceChange set_active_surface_changes[] = {
    {set_active_surface_display, 33, 0x11},
    {set_active_surface_display, 35, 0x38},
    {set_active_surface_display, 64, 0x01},
    {set_active_surface_display, 33, 0x11},
    {set_active_surface_display, 64, 0x01},
};
// End of reference cases qnmgmjrsrn.

// Reference cases, generated: set wstkqmyqmr, 1 case. Do not edit by hand.
enum ShiftOverlapBuffer : int8_t { shift_overlap_dst, shift_overlap_src, shift_overlap_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShiftOverlapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShiftOverlapCase {
    const char* name{};
    ShiftOverlapRef dst_arg{};
    ShiftOverlapRef src_arg{};
    int32_t x{};
    int32_t y{};
    ShiftOverlapRef dst_pixels{};
    int32_t dst_size[3]{};
    ShiftOverlapRef src_pixels{};
    int32_t src_size[3]{};
    int16_t src_hot[2]{};
    uint8_t out_seed[4]{};
    /// Index into shift_overlap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ShiftOverlapCase shift_overlap_cases[] = {
    {"unaligned source and aligned overlapping output",
     {shift_overlap_dst, 0},
     {shift_overlap_src, 0},
     1,
     -1,
     {shift_overlap_out, 4},
     {5, 4, 7},
     {shift_overlap_out, 3},
     {4, 1, 5},
     {1, -1},
     {1u, 2u, 3u, 4u},
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShiftOverlapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShiftOverlapChange shift_overlap_changes[] = {
    {shift_overlap_out, 4, 0x01},
    {shift_overlap_out, 5, 0x02},
    {shift_overlap_out, 6, 0x03},
    {shift_overlap_out, 7, 0x04},
};
// End of reference cases wstkqmyqmr.

// Reference cases, generated: set zxpqgyygxn, 1 case. Do not edit by hand.
enum TileOverlapBuffer : int8_t { tile_overlap_dst, tile_overlap_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TileOverlapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TileOverlapCase {
    const char* name{};
    TileOverlapRef dst_arg{};
    int32_t x{};
    int32_t y{};
    TileOverlapRef pixels_arg{};
    TileOverlapRef dst_pixels{};
    int32_t dst_size[3]{};
    uint8_t out_seed[4]{};
    /// Index into tile_overlap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TileOverlapCase tile_overlap_cases[] = {
    {"one pixel forward in the tile",
     {tile_overlap_dst, 0},
     1,
     0,
     {tile_overlap_out, 0},
     {tile_overlap_out, 0},
     {34, 34, 36},
     {1u, 2u, 3u, 4u},
     0,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TileOverlapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TileOverlapChange tile_overlap_changes[] = {
    {tile_overlap_out, 1, 0x01},
    {tile_overlap_out, 2, 0x02},
    {tile_overlap_out, 3, 0x03},
    {tile_overlap_out, 4, 0x04},
    {tile_overlap_out, 5, 0x04},
};
// End of reference cases zxpqgyygxn.

// clang-format off
// Reference cases, generated: set kxpzvkzmky, 5 cases. Do not edit by hand.
enum NodeBoundsBuffer : int8_t { node_bounds_tree, node_bounds_points };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NodeBoundsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NodeBoundsCase {
    NodeBoundsRef tree_arg{};
    NodeBoundsRef minimum{};
    NodeBoundsRef maximum{};
    int32_t recurse{};
    int32_t tree_count{};
    int32_t tree_delta[3]{};
    NodeBoundsRef tree_vertices{};
    NodeBoundsRef tree_sibling{};
    NodeBoundsRef tree_child{};
    NodeBoundsRef tree_left{};
    NodeBoundsRef tree_below{};
    int32_t points_origin[3]{};
    int32_t points_low[3]{};
    int32_t points_high[3]{};
    /// Index into node_bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr NodeBoundsCase node_bounds_cases[] = {
    {{node_bounds_tree, 0}, {node_bounds_points, 12}, {node_bounds_points, 24}, 0, 2, {2, -4, 8}, {node_bounds_tree, 156}, {node_bounds_tree, 52}, {node_bounds_tree, 104}, {node_bounds_tree, 192}, {node_bounds_tree, 228}, {1, 2, -3}, {-1, -1, -1}, {1, 1, 1}, 0, 15},
    {{node_bounds_tree, 0}, {node_bounds_points, 12}, {node_bounds_points, 24}, 0, 3, {2, -4, 8}, {node_bounds_tree, 156}, {node_bounds_tree, 52}, {node_bounds_tree, 104}, {node_bounds_tree, 192}, {node_bounds_tree, 228}, {1, 2, -3}, {-1, -1, -1}, {1, 1, 1}, 15, 5},
    {{node_bounds_tree, 0}, {node_bounds_points, 12}, {node_bounds_points, 24}, 2, 3, {2, -4, 8}, {node_bounds_tree, 156}, {node_bounds_tree, 52}, {node_bounds_tree, 104}, {node_bounds_tree, 192}, {node_bounds_tree, 228}, {1, 2, -3}, {-5, -5, -5}, {5, 5, 5}, 20, 6},
    {{node_bounds_tree, 0}, {node_bounds_points, 12}, {node_bounds_points, 24}, 1, 3, {2147483647, (-2147483647 - 1), 0}, {node_bounds_tree, 156}, {node_bounds_tree, 52}, {node_bounds_tree, 104}, {node_bounds_tree, 192}, {node_bounds_tree, 228}, {1, -2, 2147483640}, {0, 0, 0}, {0, 0, 0}, 26, 17},
    {{node_bounds_tree, 0}, {node_bounds_points, 12}, {node_bounds_points, 24}, 0, 3, {2, 3, 4}, {node_bounds_tree, 156}, {node_bounds_tree, 52}, {node_bounds_tree, 104}, {node_bounds_tree, 192}, {node_bounds_tree, 228}, {1, 2, 3}, {-88, -88, -88}, {90, 90, 90}, 43, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NodeBoundsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr NodeBoundsChange node_bounds_changes[] = {
    {node_bounds_points, 12, 0x00},
    {node_bounds_points, 13, 0x00},
    {node_bounds_points, 14, 0x00},
    {node_bounds_points, 15, 0x00},
    {node_bounds_points, 16, 0x00},
    {node_bounds_points, 17, 0x00},
    {node_bounds_points, 18, 0x00},
    {node_bounds_points, 19, 0x00},
    {node_bounds_points, 20, 0x00},
    {node_bounds_points, 21, 0x00},
    {node_bounds_points, 22, 0x00},
    {node_bounds_points, 23, 0x00},
    {node_bounds_points, 24, 0x00},
    {node_bounds_points, 28, 0x00},
    {node_bounds_points, 32, 0x00},
    {node_bounds_points, 12, 0xfe},
    {node_bounds_points, 16, 0xea},
    {node_bounds_points, 20, 0xf1},
    {node_bounds_points, 24, 0x11},
    {node_bounds_points, 32, 0x13},
    {node_bounds_points, 12, 0x6c},
    {node_bounds_points, 16, 0x92},
    {node_bounds_points, 20, 0x5e},
    {node_bounds_points, 24, 0x64},
    {node_bounds_points, 28, 0x9c},
    {node_bounds_points, 32, 0x78},
    {node_bounds_points, 12, 0x06},
    {node_bounds_points, 15, 0x80},
    {node_bounds_points, 16, 0x05},
    {node_bounds_points, 19, 0x80},
    {node_bounds_points, 20, 0x56},
    {node_bounds_points, 21, 0xff},
    {node_bounds_points, 22, 0xff},
    {node_bounds_points, 23, 0xff},
    {node_bounds_points, 24, 0xfb},
    {node_bounds_points, 25, 0xff},
    {node_bounds_points, 26, 0xff},
    {node_bounds_points, 27, 0x7f},
    {node_bounds_points, 28, 0xf8},
    {node_bounds_points, 29, 0xff},
    {node_bounds_points, 30, 0xff},
    {node_bounds_points, 31, 0x7f},
    {node_bounds_points, 32, 0x78},
    {node_bounds_points, 12, 0xfe},
    {node_bounds_points, 16, 0xf1},
    {node_bounds_points, 20, 0xed},
    {node_bounds_points, 24, 0x11},
    {node_bounds_points, 28, 0x08},
    {node_bounds_points, 32, 0x0f},
};
// End of reference cases kxpzvkzmky.
// clang-format on

/// Applies a case's edits to a complete image, including the bytes that must stay unchanged.
template <class Case, class Change>
void apply_changes(const Case& c, const Change* changes, int buffer, void* data, size_t size) {
    auto* bytes = static_cast<uint8_t*>(data);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < size);
            if (change.offset < size)
                bytes[change.offset] = change.value;
        }
    }
}

// First block of the test's reference space. Stored references name consecutive bytes.
constexpr oa_ref32 block_base = 0x38001000;

/// Returns the offset used to name a part of the input tree.
template <class Ref>
oa_ref32 offset_of(Ref value) {
    return static_cast<oa_ref32>(value.offset);
}

/// The loaded tree is one block. A zero link means there is no such part.
PictureAccess tree_access(void* tree) {
    return {
        tree,
        [](void* p, oa_ref32 ref) {
            OA_CHECK(ref != 0);
            return static_cast<uint8_t*>(p) + ref;
        },
        nullptr
    };
}

struct Pieces {
    PackedNode root{};
    PackedNode sibling{};
    PackedNode child{};
    char names[24]{};
    PackedFace faces[2]{};
    uint32_t corners[3]{};
    uint16_t indices[5]{};
    char texture[6]{};
    ModelPoint vertices[3]{};
};

/// Builds the input tree with optional names and both forms of face.
template <class Case>
Pieces make_pieces(const Case& c) {
    Pieces pieces{};
    auto& root = pieces.root;
    root.vertex_count = c.tree_vertex_count;
    root.face_count = c.tree_faces;
    root.name = offset_of(c.tree_name);
    root.secondary_name = offset_of(c.tree_extra);
    root.vertices = offset_of(c.tree_vertices);
    root.faces = offset_of(c.tree_primitives);
    root.sibling = offset_of(c.tree_sibling);
    root.child = offset_of(c.tree_child);
    if (root.child) {
        root.signature = 1;
        root.selection_face = -1;
        root.offset = {2, -9, 7};
        pieces.child.signature = 99;
        pieces.child.selection_face = 21;
        pieces.sibling.signature = 7;
        pieces.sibling.selection_face = 9;
    }
    if (root.face_count) {
        std::memcpy(pieces.names, "quad\0abc", 9);
        pieces.faces[0] = {
            53,
            3,
            offset_of(c.tree_data),
            offset_of(c.tree_indices),
            offset_of(c.tree_texture),
            123,
            234,
            1
        };
        pieces.faces[1] = {45, 2, 0, offset_of(c.tree_pair)};
        pieces.corners[0] = 4;
        pieces.corners[1] = 22;
        pieces.corners[2] = 35;
        const uint16_t indices[]{1, 2, 3, 5, 4};
        std::copy_n(indices, 5, pieces.indices);
        std::memcpy(pieces.texture, "brick", 6);
        pieces.vertices[0] = {5, -30, 11};
        pieces.vertices[1] = {-3, 8, 22};
        pieces.vertices[2] = {32, 1, -4};
    }
    return pieces;
}

/// Checks all rewritten references, untouched padding and the first free byte.
void check_packing() {
    for (const auto& c : node_size_cases) {
        auto tree = make_pieces(c);
        OA_CHECK(render_packed_node_size(tree.root, tree_access(&tree)) == c.result);
    }
    for (const auto& c : pack_node_cases) {
        auto tree = make_pieces(c);
        const auto original = tree;
        std::array<uint8_t, 380> out{};
        out.fill(0xa5);
        auto expected = out;
        apply_changes(c, pack_node_changes, pack_node_packed, expected.data(), expected.size());
        const auto length = offset_of(c.result);
        auto destination = std::span(out).first(length);
        const auto next =
            render_relocate_packed_node(destination, block_base, tree.root, tree_access(&tree));
        OA_CHECK(next == block_base + offset_of(c.result));
        OA_CHECK(out == expected);
        bool refused = false;
        try {
            (void)render_relocate_packed_node(
                destination.first(length - 1), block_base, tree.root, tree_access(&tree)
            );
        } catch (const std::length_error&) {
            refused = true;
        }
        OA_CHECK(refused);
        OA_CHECK(std::memcmp(&original, &tree, sizeof tree) == 0);
    }
}

/// Returns one point of a bounds case.
ModelPoint point(const int32_t* values) {
    return {values[0], values[1], values[2]};
}

/// Checks the vertex threshold, offset inheritance and wrapping additions.
template <class Cases, class Changes, class Measure>
void check_bounds(const Cases& cases, const Changes& changes, int buffer, Measure measure) {
    struct Tree {
        PackedNode root{};
        PackedNode sibling{};
        PackedNode child{};
        ModelPoint vertices[10]{
            {7, -8, 11},
            {-4, 5, -6},
            {15, -18, -23},
            {90, -90, 90},
            {1, 2, 3},
            {4, 5, 6},
            {-110, 110, -110},
            {7, 8, 9},
            {10, 11, 12},
            {222, 333, 444}
        };
    };

    for (const auto& c : cases) {
        Tree tree{};
        tree.root.vertex_count = c.tree_count;
        tree.root.offset = point(c.tree_delta);
        tree.root.vertices = offset_of(c.tree_vertices);
        tree.root.sibling = offset_of(c.tree_sibling);
        tree.root.child = offset_of(c.tree_child);
        tree.sibling.vertex_count = 3;
        tree.sibling.offset = {10, -20, 30};
        tree.sibling.vertices = offset_of(c.tree_left);
        tree.child.vertex_count = 3;
        tree.child.offset = {-40, 50, -60};
        tree.child.vertices = offset_of(c.tree_below);
        std::array<ModelPoint, 3> box{
            point(c.points_origin), point(c.points_low), point(c.points_high)
        };
        auto expected = box;
        apply_changes(c, changes, buffer, expected.data(), sizeof expected);
        measure(tree.root, box, c.recurse, tree_access(&tree));
        OA_CHECK(std::memcmp(box.data(), expected.data(), sizeof box) == 0);
    }
}

/// Records the size and pixel location while the picture block is live.
struct PictureStorage {
    ImageBuffers images{};
    size_t allocated{};

    /// Names a byte in the first image block.
    static oa_ref32 refer(void* context, const void* address) {
        auto& storage = *static_cast<PictureStorage*>(context);
        const auto block = storage.images.bytes(1);
        storage.allocated = block.size();
        return block_base +
               static_cast<oa_ref32>(static_cast<const uint8_t*>(address) - block.data());
    }
};

/// Checks rewinding, header length, pixel rows, a short last row and empty pictures.
void check_load() {
    for (const auto& c : load_bitmap_cases) {
        std::array<uint8_t, 16> file{};
        oa::base::bytes::store_le32(file.data(), c.file_width);
        oa::base::bytes::store_le32(file.data() + 4, c.file_height);
        std::copy_n(c.file_pixels, 8, file.begin() + 8);
        // Check the largest allocation without reserving half a gigabyte of storage.
        SavedPictureDimensions dimensions;
        std::memcpy(&dimensions, file.data(), sizeof dimensions);
        if (c.file_width == 536870864 || c.file_width == 536870865) {
            const auto& request = load_bitmap_calls[c.first_call];
            OA_CHECK(request.called == load_bitmap_calls_allocate);
            OA_CHECK(load_bitmap_calls[c.first_call + 1].called == load_bitmap_calls_release);
            OA_CHECK(
                dimensions.allocation_size() ==
                (request.arguments[1].offset == 536870912 ? 536870912u : 0u)
            );
            continue;
        }
        bank::BankBlob blob{0, 0, nullptr, c.bank_size, c.bank_position, file.data()};
        bank::BankAccount account{nullptr, 0, 1, 0, nullptr, &blob};
        bank::BankAccounts accounts{1, &account, 0};
        bank::Bank saved{&accounts};
        PictureStorage storage{};
        const auto result = render_log_loaded_surface(
            saved, storage.images, {&storage, nullptr, PictureStorage::refer}
        );
        OA_CHECK((result != 0) == (c.result.buffer == load_bitmap_block));
        int32_t position = c.bank_position;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = load_bitmap_changes[c.first_change + i];
            if (change.buffer == load_bitmap_bank)
                position = change.value;
        }
        OA_CHECK(blob.position == position);
        // A size that wraps a full 32-bit block is rejected before allocating.
        if (!c.call_count || (c.file_width == 65536 && c.file_height == 65536)) {
            OA_CHECK(storage.allocated == 0);
            continue;
        }
        const auto& allocation = load_bitmap_calls[c.first_call];
        OA_CHECK(allocation.called == load_bitmap_calls_allocate);
        OA_CHECK(storage.allocated == static_cast<size_t>(allocation.arguments[1].offset));
        if (c.call_count == 2) {
            OA_CHECK(load_bitmap_calls[c.first_call + 1].called == load_bitmap_calls_release);
            if (storage.allocated)
                OA_CHECK(storage.images.bytes(1).empty());
        } else if (result) {
            std::vector<uint8_t> expected(storage.allocated);
            apply_changes(
                c, load_bitmap_changes, load_bitmap_block, expected.data(), expected.size()
            );
            OA_CHECK(std::ranges::equal(storage.images.bytes(result), expected));
        }
    }
}

struct LockTrace {
    uint32_t word{};
    std::vector<std::pair<CopyRunCalled, uint32_t>> events{};
    PaletteLock lock{{this, exchange, wait, signal}};

    /// Replaces the held word, returning its old value.
    static uint32_t exchange(void* context, uint32_t value) {
        auto& t = *static_cast<LockTrace*>(context);
        t.events.emplace_back(copy_run_calls_exchange, value);
        if (!value)
            OA_CHECK(t.lock.owner == 0);
        const auto old = t.word;
        t.word = value;
        return old;
    }

    /// Lets another owner finish before the next exchange.
    static void wait(void* context) {
        auto& t = *static_cast<LockTrace*>(context);
        t.events.emplace_back(copy_run_calls_wait, 0);
        t.word = 0;
        t.lock.owner = 0;
    }

    /// Records a wake after both words are clear.
    static void signal(void* context) {
        auto& t = *static_cast<LockTrace*>(context);
        OA_CHECK(!t.word && !t.lock.owner);
        t.events.emplace_back(copy_run_calls_signal, 0);
    }
};

/// Checks nested and contended updates, scale rounding, and allocation without replacement cleanup.
void check_palette() {
    for (const auto& c : copy_run_cases) {
        PaletteDisplay display{};
        display.scale = std::bit_cast<float>(c.display_scale);
        ImageColour source[256]{};
        for (size_t i = 0; i < 4; ++i)
            source[i] = std::bit_cast<ImageColour>(c.source_entries[i]);
        auto expected = display;
        apply_changes(c, copy_run_changes, copy_run_display, &expected, sizeof expected);
        LockTrace trace{};
        // Inspect the temporary entries while the display lock is still held.
        {
            LockTrace held{};
            held.lock.owner = c.owner;
            held.word = c.owner;
            auto preview = display;
            const PaletteUpdate update(preview, source, c.first, c.count, held.lock);
            OA_CHECK(held.lock.owner == 0x4d41494e);
            OA_CHECK(std::memcmp(&preview, &expected, sizeof preview) == 0);
            ImageColour scaled[256]{};
            if (c.first == 1 && c.count == 3) {
                scaled[1] = {255, 190, 0, 0};
                scaled[2] = {144, 145, 255, 0};
                scaled[3] = {102, 255, 115, 0};
            } else if (c.first == 0 && c.count == 2) {
                scaled[0] = {1, 255, 31, 0};
                scaled[1] = {255, 190, 0, 0};
            }
            OA_CHECK(std::memcmp(update.scratch, scaled, sizeof scaled) == 0);
        }
        trace.lock.owner = c.owner;
        trace.word = c.owner;
        OA_CHECK(
            render_copy_palette_run(display, source, c.first, c.count, trace.lock) ==
            static_cast<int32_t>(c.result)
        );
        OA_CHECK(std::memcmp(&display, &expected, sizeof display) == 0);
        OA_CHECK(trace.events.size() == c.call_count);
        for (size_t i = 0; i < trace.events.size() && i < c.call_count; ++i) {
            const auto& call = copy_run_calls[c.first_call + i];
            OA_CHECK(trace.events[i].first == call.called);
            if (call.called == copy_run_calls_exchange)
                OA_CHECK(trace.events[i].second == call.arguments[1].offset);
        }
        OA_CHECK(trace.lock.owner == (c.call_count == 1 ? c.owner : 0));
    }
    for (const auto& c : scale_run_cases) {
        LockTrace trace{};
        PaletteDisplay display{};
        display.scale = std::bit_cast<float>(c.display_scale);
        auto expected = display;
        apply_changes(c, scale_run_changes, scale_run_display, &expected, sizeof expected);
        render_scale_palette(display, std::bit_cast<float>(c.setting), trace.lock);
        OA_CHECK(std::memcmp(&display, &expected, sizeof display) == 0);
        OA_CHECK(trace.events.size() == 3 * c.call_count);
        const auto& refresh = scale_run_calls[c.first_call];
        OA_CHECK(refresh.arguments[0].offset == offsetof(PaletteDisplay, entries));
        OA_CHECK(refresh.arguments[2].offset == static_cast<int64_t>(std::size(display.entries)));
    }
    for (const auto& c : alpha_slot_cases) {
        ImageBuffers images;
        PaletteDisplay display{};
        display.cursor.alpha = c.display_old;
        auto expected = display;
        apply_changes(c, alpha_slot_changes, alpha_slot_display, &expected, sizeof expected);
        OA_CHECK(render_build_alpha_table(display, images) == static_cast<int32_t>(c.result));
        const auto& allocation = alpha_slot_calls[c.first_call];
        OA_CHECK(allocation.called == alpha_slot_calls_allocate);
        OA_CHECK(display.cursor.alpha == 1);
        if (display.cursor.alpha == 1) {
            OA_CHECK(
                images.bytes(display.cursor.alpha).size() ==
                static_cast<size_t>(allocation.arguments[1].offset)
            );
            // Compare the reference by the block it names in the case.
            display.cursor.alpha = block_base;
            OA_CHECK(std::memcmp(&display, &expected, sizeof display) == 0);
        }
    }
}

/// Checks the whole descriptor, including an idle lock that must leave the output alone.
void check_display() {
    using picture_cases::Buffers;
    for (const auto& c : lock_display_surface_cases) {
        Buffers memory;
        memory.add(48, 0x5a);
        memory.add(sizeof(CursorDisplay), 0);
        memory.add(48, 0);
        memory.add(16, 0);
        auto& display = memory.record<CursorDisplay>(lock_display_surface_display);
        display.active = Buffers::reference(c.display_active.buffer, c.display_active.offset);
        display.use_active = c.display_use_active;
        auto& active = memory.record<PictureSurface>(lock_display_surface_active);
        active = {
            c.active_width,
            c.active_height,
            c.active_pitch,
            Buffers::reference(c.active_pixels.buffer, c.active_pixels.offset),
            c.active_after_pixels,
            c.active_before_origin,
            c.active_origin_x,
            c.active_origin_y,
            {c.active_clip_x1, c.active_clip_y1, c.active_clip_x2, c.active_clip_y2},
            c.active_flags
        };
        auto& out = memory.record<PictureSurface>(lock_display_surface_out);
        const auto before = memory;
        // No address is needed while the display is idle.
        auto access = picture_cases::access_for(memory);
        if (!c.display_use_active)
            access.resolve = nullptr;
        OA_CHECK(lock_display_surface(access, display, out) == static_cast<int32_t>(c.result));
        OA_CHECK(
            picture_cases::matches(
                before,
                memory,
                lock_display_surface_changes,
                c.first_change,
                c.change_count,
                {{lock_display_surface_out, 12, 16}}
            )
        );
        OA_CHECK(out.pixels == (c.change_count ? active.pixels : offset_of(c.out_pixels)));
    }
    for (const auto& c : unlock_cases)
        OA_CHECK(unlock_display_surface() == static_cast<int32_t>(c.result));
    for (const auto& c : set_active_surface_cases) {
        Buffers memory;
        memory.add(sizeof(CursorDisplay), 0x5a);
        memory.add(48, 0);
        auto& display = memory.record<CursorDisplay>(set_active_surface_display);
        display.active = c.display_active.buffer < 0
                             ? 0
                             : Buffers::reference(c.display_active.buffer, c.display_active.offset);
        display.use_active = c.display_use_active;
        const auto before = memory;
        render_mark_surface_slot(
            picture_cases::access_for(memory),
            display,
            memory.record<PictureSurface>(set_active_surface_surface)
        );
        OA_CHECK(
            picture_cases::matches(
                before,
                memory,
                set_active_surface_changes,
                c.first_change,
                c.change_count,
                {{set_active_surface_display, 32, 36}}
            )
        );
        OA_CHECK(display.active == Buffers::reference(c.surface_arg.buffer, c.surface_arg.offset));
    }
    for (const auto& c : clear_surface_cases) {
        Buffers memory;
        memory.add(48, 0);
        memory.add(40, 0x11);
        auto& surface = memory.record<PictureSurface>(clear_surface_surface);
        surface = {
            c.surface_width,
            c.surface_height,
            c.surface_pitch,
            Buffers::reference(c.surface_pixels.buffer, c.surface_pixels.offset),
            c.surface_after_pixels,
            c.surface_before_origin,
            c.surface_origin_x,
            c.surface_origin_y,
            {c.surface_clip_x1, c.surface_clip_y1, c.surface_clip_x2, c.surface_clip_y2},
            c.surface_flags
        };
        const auto before = memory;
        OA_CHECK(
            render_fill_surface(picture_cases::access_for(memory), surface, c.color) ==
            static_cast<int32_t>(c.result)
        );
        OA_CHECK(
            picture_cases::matches(
                before, memory, clear_surface_changes, c.first_change, c.change_count
            )
        );
    }
}

/// Checks overlapping planes where a byte copy would repeat the first colour.
void check_overlap() {
    for (const auto& c : shift_overlap_cases) {
        picture_cases::Buffers memory;
        memory.add(32, 0xa5);
        auto& bytes = memory.bytes[0];
        std::copy_n(c.out_seed, 4, bytes.begin() + c.src_pixels.offset);
        auto expected = bytes;
        apply_changes(
            c, shift_overlap_changes, shift_overlap_out, expected.data(), expected.size()
        );
        PictureSurface dst{
            c.dst_size[0], c.dst_size[1], c.dst_size[2], memory.reference(0, c.dst_pixels.offset)
        };
        PictureSurface src{
            c.src_size[0], c.src_size[1], c.src_size[2], memory.reference(0, c.src_pixels.offset)
        };
        src.origin_x = c.src_hot[0];
        src.origin_y = c.src_hot[1];
        render_blit_origin_shifted_rect(picture_cases::access_for(memory), dst, src, c.x, c.y);
        OA_CHECK(bytes == expected);
    }
    for (const auto& c : tile_overlap_cases) {
        picture_cases::Buffers memory;
        memory.add(1260, 0);
        auto& bytes = memory.bytes[0];
        std::copy_n(c.out_seed, 4, bytes.begin());
        auto expected = bytes;
        apply_changes(c, tile_overlap_changes, tile_overlap_out, expected.data(), expected.size());
        PictureSurface dst{
            c.dst_size[0], c.dst_size[1], c.dst_size[2], memory.reference(0, c.dst_pixels.offset)
        };
        copy_tile(
            picture_cases::access_for(memory), dst, c.x, c.y, bytes.data() + c.pixels_arg.offset
        );
        OA_CHECK(bytes == expected);
    }
}

/// Runs the two origin-relative copies and the explicit keyed rectangle.
template <class Case, class Change>
void check_copy(const Case& c, const Change* changes) {
    picture_cases::Buffers memory;
    memory.add(32, 0xa5);
    memory.add(20, 0);
    std::copy_n(c.pixels_data, 15, memory.bytes[1].begin());
    auto expected = memory.bytes[0];
    apply_changes(c, changes, c.dst_pixels.buffer, expected.data(), expected.size());
    const auto access = picture_cases::access_for(memory);
    PictureSurface dst{c.dst_size[0], c.dst_size[1], c.dst_size[2], memory.reference(0, 0)};
    PictureSurface src{c.src_size[0], c.src_size[1], c.src_size[2], memory.reference(1, 0)};
    src.origin_x = c.src_hot[0];
    src.origin_y = c.src_hot[1];
    if constexpr (requires { c.part_edges; }) {
        const auto* r = c.part_edges;
        const auto* d = c.location_edges;
        copy_rect_keyed(
            access, dst, src, {r[0], r[1], r[2], r[3]}, {d[0], d[1], d[2], d[3]}, c.key
        );
    } else {
        if constexpr (requires { c.key; })
            render_shift_by_origin(access, dst, src, c.x, c.y, c.key);
        else
            render_blit_origin_shifted_rect(access, dst, src, c.x, c.y);
    }
    OA_CHECK(memory.bytes[0] == expected);
}

/// Checks the inclusive rectangle, lock result, pitched copies and a complete tile.
void check_shared_draws() {
    for (const auto& c : inside_cases) {
        const auto* a = c.inner_edges;
        const auto* b = c.outer_edges;
        const oa::Rect32 inner{a[0], a[1], a[2], a[3]}, outer{b[0], b[1], b[2], b[3]};
        OA_CHECK(oa::base::geometry::rect_contains_rect(&inner, &outer) == (c.result != 0));
    }
    check_display();
    check_overlap();
    for (const auto& c : shift_cases)
        check_copy(c, shift_changes);
    for (const auto& c : shift_key_cases)
        check_copy(c, shift_key_changes);
    for (const auto& c : key_rect_cases)
        check_copy(c, key_rect_changes);
    for (const auto& c : tile_cases) {
        picture_cases::Buffers memory;
        memory.add(1260, 0);
        auto expected = memory.bytes[0];
        apply_changes(c, tile_changes, tile_out, expected.data(), expected.size());
        PictureSurface dst{c.dst_size[0], c.dst_size[1], c.dst_size[2], memory.reference(0, 0)};
        uint8_t pixels[1024]{};
        pixels[0] = c.pixels_first;
        pixels[517] = c.pixels_middle;
        pixels[1023] = c.pixels_last;
        copy_tile(picture_cases::access_for(memory), dst, c.x, c.y, pixels);
        OA_CHECK(memory.bytes[0] == expected);
    }
}

/// Compares the entire selected table, including ties in the sorted brightness window.
template <class Case, class Change>
void check_table(
    const Case& c,
    const Change* changes,
    size_t size,
    std::vector<uint8_t> tables::TableSet::* member
) {
    std::array<uint8_t, 1024> palette;
    palette.fill(0x60);
    for (size_t i = 0; i < std::size(c.palette_colours); ++i)
        oa::base::bytes::store_le32(palette.data() + 4 * i, c.palette_colours[i]);
    const auto built = tables::build_tables(palette);
    OA_CHECK(built.value.has_value());
    std::vector<uint8_t> expected(size);
    apply_changes(c, changes, c.result.buffer, expected.data(), size);
    if (built.value)
        OA_CHECK((*built.value).*member == expected);
}

} // namespace

void check_render_core_04() {
    const auto pending = pending_render_core_04();
    OA_CHECK(pending.size() == 1);
    if (!pending.empty())
        OA_CHECK(pending.front() == "render_closest_palette_index");
    check_load();
    check_packing();
    check_bounds(
        bounds_cases,
        bounds_changes,
        bounds_points,
        [](const auto& root, auto& box, int recurse, const auto& access) {
            render_accumulate_bounds(root, box[0], box[1], box[2], recurse, access);
        }
    );
    check_bounds(
        node_bounds_cases,
        node_bounds_changes,
        node_bounds_points,
        [](const auto& root, auto& box, int recurse, const auto& access) {
            render_node_bounds(root, box[1], box[2], recurse, access);
        }
    );
    check_palette();
    check_shared_draws();
    for (const auto& c : gray_cases)
        check_table(c, gray_changes, 256, &tables::TableSet::gray);
    for (const auto& c : blue_cases)
        check_table(c, blue_changes, 256, &tables::TableSet::blue);
    for (const auto& c : shade_cases)
        check_table(c, shade_changes, 8192, &tables::TableSet::shade);
    for (const auto& c : light_cases)
        check_table(c, light_changes, 8192, &tables::TableSet::light);
    for (const auto& c : blend_cases)
        check_table(c, blend_changes, 65536, &tables::TableSet::alpha);
}
