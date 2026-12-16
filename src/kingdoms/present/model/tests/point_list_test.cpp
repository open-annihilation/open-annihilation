// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/pieces.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>

namespace {
using namespace oa::kingdoms;
namespace model = oa::kingdoms::present::model;

// clang-format off
// Reference cases, generated: set qrxgjtxsnr, 8 cases. Do not edit by hand.
enum PointListBuffer : int8_t { point_list_state, point_list_nodes, point_list_source, point_list_points };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointListRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PointListCase {
    PointListRef object{};
    PointListRef root{};
    uint32_t parent{};
    uint16_t state_stamp0{};
    uint16_t state_flags0{};
    uint16_t state_stamp1{};
    uint16_t state_flags1{};
    uint16_t state_stamp2{};
    uint16_t state_flags2{};
    uint16_t state_stamp3{};
    uint16_t state_flags3{};
    PointListRef nodes_first_child{};
    PointListRef nodes_first_sibling{};
    PointListRef nodes_other_sibling{};
    int32_t nodes_size0{};
    PointListRef nodes_vertices0{};
    int32_t nodes_size1{};
    PointListRef nodes_vertices1{};
    int32_t nodes_size2{};
    PointListRef nodes_vertices2{};
    int32_t nodes_size3{};
    PointListRef nodes_vertices3{};
    int32_t source_xyz[48]{};
    PointListRef result{};
    /// Index into point_list_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into point_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PointListCase point_list_cases[] = {
    {{point_list_state, 0}, {point_list_nodes, 0}, 0u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {-1, 0}, {-1, 0}, {-1, 0}, 0, {point_list_source, 0}, 2, {point_list_source, 48}, 3, {point_list_source, 96}, 4, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 0, 7, 0, 1},
    {{point_list_state, 0}, {point_list_nodes, 0}, 61u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {point_list_nodes, 52}, {-1, 0}, {-1, 0}, 1, {point_list_source, 0}, 2, {point_list_source, 48}, 3, {point_list_source, 96}, 4, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 7, 58, 1, 2},
    {{point_list_state, 0}, {point_list_nodes, 0}, 0u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {-1, 0}, {point_list_nodes, 156}, {-1, 0}, 2, {point_list_source, 0}, 2, {point_list_source, 48}, 3, {point_list_source, 96}, 4, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 65, 54, 3, 2},
    {{point_list_state, 0}, {point_list_nodes, 0}, 61u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {point_list_nodes, 52}, {point_list_nodes, 156}, {-1, 0}, 3, {point_list_source, 0}, 2, {point_list_source, 48}, 3, {point_list_source, 96}, 4, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 119, 106, 5, 3},
    {{point_list_state, 0}, {point_list_nodes, 0}, 61u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {point_list_nodes, 52}, {-1, 0}, {point_list_nodes, 104}, 0, {point_list_source, 0}, 2, {point_list_source, 48}, 3, {point_list_source, 96}, 4, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 225, 69, 8, 3},
    {{point_list_state, 0}, {point_list_nodes, 0}, 61u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {point_list_nodes, 52}, {point_list_nodes, 156}, {point_list_nodes, 104}, 2, {point_list_source, 0}, 2, {point_list_source, 48}, 3, {point_list_source, 96}, 4, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 294, 117, 11, 4},
    {{point_list_state, 0}, {point_list_nodes, 0}, 0u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {point_list_nodes, 52}, {point_list_nodes, 156}, {point_list_nodes, 104}, 4, {point_list_source, 0}, 3, {point_list_source, 48}, 1, {point_list_source, 96}, 0, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 411, 129, 15, 4},
    {{point_list_state, 0}, {point_list_nodes, 0}, 123u, 100u, 0u, 101u, 1u, 102u, 2u, 103u, 65281u, {point_list_nodes, 52}, {point_list_nodes, 156}, {point_list_nodes, 104}, 3, {point_list_source, 0}, 4, {point_list_source, 48}, 4, {point_list_source, 96}, 4, {point_list_source, 144}, {-20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {point_list_state, 460}, 540, 143, 19, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PointListChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PointListChange point_list_changes[] = {
    {point_list_state, 0, 0x01},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0e},
    {point_list_state, 0, 0x02},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0e},
    {point_list_state, 508, 0x04},
    {point_list_state, 509, 0x12},
    {point_list_state, 511, 0x38},
    {point_list_state, 512, 0x3d},
    {point_list_state, 516, 0x34},
    {point_list_state, 517, 0x13},
    {point_list_state, 519, 0x38},
    {point_list_state, 552, 0x30},
    {point_list_state, 553, 0x15},
    {point_list_state, 555, 0x38},
    {point_list_state, 556, 0x00},
    {point_list_state, 558, 0x0e},
    {point_list_state, 568, 0xcc},
    {point_list_state, 569, 0x11},
    {point_list_state, 571, 0x38},
    {point_list_points, 0, 0xec},
    {point_list_points, 1, 0xff},
    {point_list_points, 2, 0xff},
    {point_list_points, 3, 0xff},
    {point_list_points, 4, 0xed},
    {point_list_points, 5, 0xff},
    {point_list_points, 6, 0xff},
    {point_list_points, 7, 0xff},
    {point_list_points, 8, 0xee},
    {point_list_points, 9, 0xff},
    {point_list_points, 10, 0xff},
    {point_list_points, 11, 0xff},
    {point_list_points, 48, 0xf8},
    {point_list_points, 49, 0xff},
    {point_list_points, 50, 0xff},
    {point_list_points, 51, 0xff},
    {point_list_points, 52, 0xf9},
    {point_list_points, 53, 0xff},
    {point_list_points, 54, 0xff},
    {point_list_points, 55, 0xff},
    {point_list_points, 56, 0xfa},
    {point_list_points, 57, 0xff},
    {point_list_points, 58, 0xff},
    {point_list_points, 59, 0xff},
    {point_list_points, 60, 0xfb},
    {point_list_points, 61, 0xff},
    {point_list_points, 62, 0xff},
    {point_list_points, 63, 0xff},
    {point_list_points, 64, 0xfc},
    {point_list_points, 65, 0xff},
    {point_list_points, 66, 0xff},
    {point_list_points, 67, 0xff},
    {point_list_points, 68, 0xfd},
    {point_list_points, 69, 0xff},
    {point_list_points, 70, 0xff},
    {point_list_points, 71, 0xff},
    {point_list_state, 0, 0x02},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0e},
    {point_list_state, 504, 0x04},
    {point_list_state, 505, 0x12},
    {point_list_state, 507, 0x38},
    {point_list_state, 516, 0x9c},
    {point_list_state, 517, 0x13},
    {point_list_state, 519, 0x38},
    {point_list_state, 552, 0x30},
    {point_list_state, 553, 0x15},
    {point_list_state, 555, 0x38},
    {point_list_state, 556, 0x00},
    {point_list_state, 558, 0x0f},
    {point_list_points, 0, 0xec},
    {point_list_points, 1, 0xff},
    {point_list_points, 2, 0xff},
    {point_list_points, 3, 0xff},
    {point_list_points, 4, 0xed},
    {point_list_points, 5, 0xff},
    {point_list_points, 6, 0xff},
    {point_list_points, 7, 0xff},
    {point_list_points, 8, 0xee},
    {point_list_points, 9, 0xff},
    {point_list_points, 10, 0xff},
    {point_list_points, 11, 0xff},
    {point_list_points, 12, 0xef},
    {point_list_points, 13, 0xff},
    {point_list_points, 14, 0xff},
    {point_list_points, 15, 0xff},
    {point_list_points, 16, 0xf0},
    {point_list_points, 17, 0xff},
    {point_list_points, 18, 0xff},
    {point_list_points, 19, 0xff},
    {point_list_points, 20, 0xf1},
    {point_list_points, 21, 0xff},
    {point_list_points, 22, 0xff},
    {point_list_points, 23, 0xff},
    {point_list_points, 48, 0x10},
    {point_list_points, 52, 0x11},
    {point_list_points, 56, 0x12},
    {point_list_points, 60, 0x13},
    {point_list_points, 64, 0x14},
    {point_list_points, 68, 0x15},
    {point_list_points, 72, 0x16},
    {point_list_points, 76, 0x17},
    {point_list_points, 80, 0x18},
    {point_list_points, 84, 0x19},
    {point_list_points, 88, 0x1a},
    {point_list_points, 92, 0x1b},
    {point_list_state, 0, 0x03},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0f},
    {point_list_state, 504, 0x3c},
    {point_list_state, 505, 0x12},
    {point_list_state, 507, 0x38},
    {point_list_state, 508, 0x04},
    {point_list_state, 509, 0x12},
    {point_list_state, 511, 0x38},
    {point_list_state, 512, 0x3d},
    {point_list_state, 516, 0x34},
    {point_list_state, 517, 0x13},
    {point_list_state, 519, 0x38},
    {point_list_state, 552, 0x30},
    {point_list_state, 553, 0x15},
    {point_list_state, 555, 0x38},
    {point_list_state, 556, 0x00},
    {point_list_state, 558, 0x0e},
    {point_list_state, 568, 0xcc},
    {point_list_state, 569, 0x11},
    {point_list_state, 571, 0x38},
    {point_list_state, 572, 0x9c},
    {point_list_state, 573, 0x13},
    {point_list_state, 575, 0x38},
    {point_list_state, 608, 0x60},
    {point_list_state, 609, 0x15},
    {point_list_state, 611, 0x38},
    {point_list_state, 612, 0x00},
    {point_list_state, 614, 0x0f},
    {point_list_state, 624, 0x3d},
    {point_list_points, 0, 0xec},
    {point_list_points, 1, 0xff},
    {point_list_points, 2, 0xff},
    {point_list_points, 3, 0xff},
    {point_list_points, 4, 0xed},
    {point_list_points, 5, 0xff},
    {point_list_points, 6, 0xff},
    {point_list_points, 7, 0xff},
    {point_list_points, 8, 0xee},
    {point_list_points, 9, 0xff},
    {point_list_points, 10, 0xff},
    {point_list_points, 11, 0xff},
    {point_list_points, 12, 0xef},
    {point_list_points, 13, 0xff},
    {point_list_points, 14, 0xff},
    {point_list_points, 15, 0xff},
    {point_list_points, 16, 0xf0},
    {point_list_points, 17, 0xff},
    {point_list_points, 18, 0xff},
    {point_list_points, 19, 0xff},
    {point_list_points, 20, 0xf1},
    {point_list_points, 21, 0xff},
    {point_list_points, 22, 0xff},
    {point_list_points, 23, 0xff},
    {point_list_points, 24, 0xf2},
    {point_list_points, 25, 0xff},
    {point_list_points, 26, 0xff},
    {point_list_points, 27, 0xff},
    {point_list_points, 28, 0xf3},
    {point_list_points, 29, 0xff},
    {point_list_points, 30, 0xff},
    {point_list_points, 31, 0xff},
    {point_list_points, 32, 0xf4},
    {point_list_points, 33, 0xff},
    {point_list_points, 34, 0xff},
    {point_list_points, 35, 0xff},
    {point_list_points, 48, 0xf8},
    {point_list_points, 49, 0xff},
    {point_list_points, 50, 0xff},
    {point_list_points, 51, 0xff},
    {point_list_points, 52, 0xf9},
    {point_list_points, 53, 0xff},
    {point_list_points, 54, 0xff},
    {point_list_points, 55, 0xff},
    {point_list_points, 56, 0xfa},
    {point_list_points, 57, 0xff},
    {point_list_points, 58, 0xff},
    {point_list_points, 59, 0xff},
    {point_list_points, 60, 0xfb},
    {point_list_points, 61, 0xff},
    {point_list_points, 62, 0xff},
    {point_list_points, 63, 0xff},
    {point_list_points, 64, 0xfc},
    {point_list_points, 65, 0xff},
    {point_list_points, 66, 0xff},
    {point_list_points, 67, 0xff},
    {point_list_points, 68, 0xfd},
    {point_list_points, 69, 0xff},
    {point_list_points, 70, 0xff},
    {point_list_points, 71, 0xff},
    {point_list_points, 96, 0x10},
    {point_list_points, 100, 0x11},
    {point_list_points, 104, 0x12},
    {point_list_points, 108, 0x13},
    {point_list_points, 112, 0x14},
    {point_list_points, 116, 0x15},
    {point_list_points, 120, 0x16},
    {point_list_points, 124, 0x17},
    {point_list_points, 128, 0x18},
    {point_list_points, 132, 0x19},
    {point_list_points, 136, 0x1a},
    {point_list_points, 140, 0x1b},
    {point_list_state, 0, 0x03},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0e},
    {point_list_state, 508, 0x04},
    {point_list_state, 509, 0x12},
    {point_list_state, 511, 0x38},
    {point_list_state, 512, 0x3d},
    {point_list_state, 516, 0x34},
    {point_list_state, 517, 0x13},
    {point_list_state, 519, 0x38},
    {point_list_state, 552, 0x30},
    {point_list_state, 553, 0x15},
    {point_list_state, 555, 0x38},
    {point_list_state, 556, 0x00},
    {point_list_state, 558, 0x0e},
    {point_list_state, 560, 0x3c},
    {point_list_state, 561, 0x12},
    {point_list_state, 563, 0x38},
    {point_list_state, 568, 0xcc},
    {point_list_state, 569, 0x11},
    {point_list_state, 571, 0x38},
    {point_list_state, 572, 0x68},
    {point_list_state, 573, 0x13},
    {point_list_state, 575, 0x38},
    {point_list_state, 608, 0x60},
    {point_list_state, 609, 0x15},
    {point_list_state, 611, 0x38},
    {point_list_state, 612, 0x00},
    {point_list_state, 614, 0x0f},
    {point_list_state, 624, 0xcc},
    {point_list_state, 625, 0x11},
    {point_list_state, 627, 0x38},
    {point_list_points, 48, 0xf8},
    {point_list_points, 49, 0xff},
    {point_list_points, 50, 0xff},
    {point_list_points, 51, 0xff},
    {point_list_points, 52, 0xf9},
    {point_list_points, 53, 0xff},
    {point_list_points, 54, 0xff},
    {point_list_points, 55, 0xff},
    {point_list_points, 56, 0xfa},
    {point_list_points, 57, 0xff},
    {point_list_points, 58, 0xff},
    {point_list_points, 59, 0xff},
    {point_list_points, 60, 0xfb},
    {point_list_points, 61, 0xff},
    {point_list_points, 62, 0xff},
    {point_list_points, 63, 0xff},
    {point_list_points, 64, 0xfc},
    {point_list_points, 65, 0xff},
    {point_list_points, 66, 0xff},
    {point_list_points, 67, 0xff},
    {point_list_points, 68, 0xfd},
    {point_list_points, 69, 0xff},
    {point_list_points, 70, 0xff},
    {point_list_points, 71, 0xff},
    {point_list_points, 96, 0x04},
    {point_list_points, 100, 0x05},
    {point_list_points, 104, 0x06},
    {point_list_points, 108, 0x07},
    {point_list_points, 112, 0x08},
    {point_list_points, 116, 0x09},
    {point_list_points, 120, 0x0a},
    {point_list_points, 124, 0x0b},
    {point_list_points, 128, 0x0c},
    {point_list_state, 0, 0x04},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0e},
    {point_list_state, 504, 0x74},
    {point_list_state, 505, 0x12},
    {point_list_state, 507, 0x38},
    {point_list_state, 508, 0x04},
    {point_list_state, 509, 0x12},
    {point_list_state, 511, 0x38},
    {point_list_state, 512, 0x3d},
    {point_list_state, 516, 0x34},
    {point_list_state, 517, 0x13},
    {point_list_state, 519, 0x38},
    {point_list_state, 552, 0x30},
    {point_list_state, 553, 0x15},
    {point_list_state, 555, 0x38},
    {point_list_state, 556, 0x00},
    {point_list_state, 558, 0x0e},
    {point_list_state, 560, 0x3c},
    {point_list_state, 561, 0x12},
    {point_list_state, 563, 0x38},
    {point_list_state, 568, 0xcc},
    {point_list_state, 569, 0x11},
    {point_list_state, 571, 0x38},
    {point_list_state, 572, 0x68},
    {point_list_state, 573, 0x13},
    {point_list_state, 575, 0x38},
    {point_list_state, 608, 0x60},
    {point_list_state, 609, 0x15},
    {point_list_state, 611, 0x38},
    {point_list_state, 612, 0x00},
    {point_list_state, 614, 0x0f},
    {point_list_state, 624, 0xcc},
    {point_list_state, 625, 0x11},
    {point_list_state, 627, 0x38},
    {point_list_state, 628, 0x9c},
    {point_list_state, 629, 0x13},
    {point_list_state, 631, 0x38},
    {point_list_state, 664, 0x90},
    {point_list_state, 665, 0x15},
    {point_list_state, 667, 0x38},
    {point_list_state, 668, 0x00},
    {point_list_state, 670, 0x0f},
    {point_list_state, 680, 0x3d},
    {point_list_points, 0, 0xec},
    {point_list_points, 1, 0xff},
    {point_list_points, 2, 0xff},
    {point_list_points, 3, 0xff},
    {point_list_points, 4, 0xed},
    {point_list_points, 5, 0xff},
    {point_list_points, 6, 0xff},
    {point_list_points, 7, 0xff},
    {point_list_points, 8, 0xee},
    {point_list_points, 9, 0xff},
    {point_list_points, 10, 0xff},
    {point_list_points, 11, 0xff},
    {point_list_points, 12, 0xef},
    {point_list_points, 13, 0xff},
    {point_list_points, 14, 0xff},
    {point_list_points, 15, 0xff},
    {point_list_points, 16, 0xf0},
    {point_list_points, 17, 0xff},
    {point_list_points, 18, 0xff},
    {point_list_points, 19, 0xff},
    {point_list_points, 20, 0xf1},
    {point_list_points, 21, 0xff},
    {point_list_points, 22, 0xff},
    {point_list_points, 23, 0xff},
    {point_list_points, 48, 0xf8},
    {point_list_points, 49, 0xff},
    {point_list_points, 50, 0xff},
    {point_list_points, 51, 0xff},
    {point_list_points, 52, 0xf9},
    {point_list_points, 53, 0xff},
    {point_list_points, 54, 0xff},
    {point_list_points, 55, 0xff},
    {point_list_points, 56, 0xfa},
    {point_list_points, 57, 0xff},
    {point_list_points, 58, 0xff},
    {point_list_points, 59, 0xff},
    {point_list_points, 60, 0xfb},
    {point_list_points, 61, 0xff},
    {point_list_points, 62, 0xff},
    {point_list_points, 63, 0xff},
    {point_list_points, 64, 0xfc},
    {point_list_points, 65, 0xff},
    {point_list_points, 66, 0xff},
    {point_list_points, 67, 0xff},
    {point_list_points, 68, 0xfd},
    {point_list_points, 69, 0xff},
    {point_list_points, 70, 0xff},
    {point_list_points, 71, 0xff},
    {point_list_points, 96, 0x04},
    {point_list_points, 100, 0x05},
    {point_list_points, 104, 0x06},
    {point_list_points, 108, 0x07},
    {point_list_points, 112, 0x08},
    {point_list_points, 116, 0x09},
    {point_list_points, 120, 0x0a},
    {point_list_points, 124, 0x0b},
    {point_list_points, 128, 0x0c},
    {point_list_points, 144, 0x10},
    {point_list_points, 148, 0x11},
    {point_list_points, 152, 0x12},
    {point_list_points, 156, 0x13},
    {point_list_points, 160, 0x14},
    {point_list_points, 164, 0x15},
    {point_list_points, 168, 0x16},
    {point_list_points, 172, 0x17},
    {point_list_points, 176, 0x18},
    {point_list_points, 180, 0x19},
    {point_list_points, 184, 0x1a},
    {point_list_points, 188, 0x1b},
    {point_list_state, 0, 0x04},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0f},
    {point_list_state, 504, 0x74},
    {point_list_state, 505, 0x12},
    {point_list_state, 507, 0x38},
    {point_list_state, 508, 0x04},
    {point_list_state, 509, 0x12},
    {point_list_state, 511, 0x38},
    {point_list_state, 516, 0x34},
    {point_list_state, 517, 0x13},
    {point_list_state, 519, 0x38},
    {point_list_state, 552, 0x30},
    {point_list_state, 553, 0x15},
    {point_list_state, 555, 0x38},
    {point_list_state, 556, 0x00},
    {point_list_state, 558, 0x0f},
    {point_list_state, 560, 0x3c},
    {point_list_state, 561, 0x12},
    {point_list_state, 563, 0x38},
    {point_list_state, 568, 0xcc},
    {point_list_state, 569, 0x11},
    {point_list_state, 571, 0x38},
    {point_list_state, 572, 0x68},
    {point_list_state, 573, 0x13},
    {point_list_state, 575, 0x38},
    {point_list_state, 608, 0x60},
    {point_list_state, 609, 0x15},
    {point_list_state, 611, 0x38},
    {point_list_state, 612, 0x00},
    {point_list_state, 614, 0x0e},
    {point_list_state, 624, 0xcc},
    {point_list_state, 625, 0x11},
    {point_list_state, 627, 0x38},
    {point_list_state, 628, 0x9c},
    {point_list_state, 629, 0x13},
    {point_list_state, 631, 0x38},
    {point_list_state, 664, 0x90},
    {point_list_state, 665, 0x15},
    {point_list_state, 667, 0x38},
    {point_list_state, 668, 0x00},
    {point_list_state, 670, 0x0e},
    {point_list_points, 0, 0xec},
    {point_list_points, 1, 0xff},
    {point_list_points, 2, 0xff},
    {point_list_points, 3, 0xff},
    {point_list_points, 4, 0xed},
    {point_list_points, 5, 0xff},
    {point_list_points, 6, 0xff},
    {point_list_points, 7, 0xff},
    {point_list_points, 8, 0xee},
    {point_list_points, 9, 0xff},
    {point_list_points, 10, 0xff},
    {point_list_points, 11, 0xff},
    {point_list_points, 12, 0xef},
    {point_list_points, 13, 0xff},
    {point_list_points, 14, 0xff},
    {point_list_points, 15, 0xff},
    {point_list_points, 16, 0xf0},
    {point_list_points, 17, 0xff},
    {point_list_points, 18, 0xff},
    {point_list_points, 19, 0xff},
    {point_list_points, 20, 0xf1},
    {point_list_points, 21, 0xff},
    {point_list_points, 22, 0xff},
    {point_list_points, 23, 0xff},
    {point_list_points, 24, 0xf2},
    {point_list_points, 25, 0xff},
    {point_list_points, 26, 0xff},
    {point_list_points, 27, 0xff},
    {point_list_points, 28, 0xf3},
    {point_list_points, 29, 0xff},
    {point_list_points, 30, 0xff},
    {point_list_points, 31, 0xff},
    {point_list_points, 32, 0xf4},
    {point_list_points, 33, 0xff},
    {point_list_points, 34, 0xff},
    {point_list_points, 35, 0xff},
    {point_list_points, 36, 0xf5},
    {point_list_points, 37, 0xff},
    {point_list_points, 38, 0xff},
    {point_list_points, 39, 0xff},
    {point_list_points, 40, 0xf6},
    {point_list_points, 41, 0xff},
    {point_list_points, 42, 0xff},
    {point_list_points, 43, 0xff},
    {point_list_points, 44, 0xf7},
    {point_list_points, 45, 0xff},
    {point_list_points, 46, 0xff},
    {point_list_points, 47, 0xff},
    {point_list_points, 48, 0xf8},
    {point_list_points, 49, 0xff},
    {point_list_points, 50, 0xff},
    {point_list_points, 51, 0xff},
    {point_list_points, 52, 0xf9},
    {point_list_points, 53, 0xff},
    {point_list_points, 54, 0xff},
    {point_list_points, 55, 0xff},
    {point_list_points, 56, 0xfa},
    {point_list_points, 57, 0xff},
    {point_list_points, 58, 0xff},
    {point_list_points, 59, 0xff},
    {point_list_points, 60, 0xfb},
    {point_list_points, 61, 0xff},
    {point_list_points, 62, 0xff},
    {point_list_points, 63, 0xff},
    {point_list_points, 64, 0xfc},
    {point_list_points, 65, 0xff},
    {point_list_points, 66, 0xff},
    {point_list_points, 67, 0xff},
    {point_list_points, 68, 0xfd},
    {point_list_points, 69, 0xff},
    {point_list_points, 70, 0xff},
    {point_list_points, 71, 0xff},
    {point_list_points, 72, 0xfe},
    {point_list_points, 73, 0xff},
    {point_list_points, 74, 0xff},
    {point_list_points, 75, 0xff},
    {point_list_points, 76, 0xff},
    {point_list_points, 77, 0xff},
    {point_list_points, 78, 0xff},
    {point_list_points, 79, 0xff},
    {point_list_points, 96, 0x04},
    {point_list_points, 100, 0x05},
    {point_list_points, 104, 0x06},
    {point_list_state, 0, 0x04},
    {point_list_state, 461, 0x13},
    {point_list_state, 463, 0x38},
    {point_list_state, 497, 0x15},
    {point_list_state, 499, 0x38},
    {point_list_state, 500, 0x00},
    {point_list_state, 502, 0x0f},
    {point_list_state, 504, 0x74},
    {point_list_state, 505, 0x12},
    {point_list_state, 507, 0x38},
    {point_list_state, 508, 0x04},
    {point_list_state, 509, 0x12},
    {point_list_state, 511, 0x38},
    {point_list_state, 512, 0x7b},
    {point_list_state, 516, 0x34},
    {point_list_state, 517, 0x13},
    {point_list_state, 519, 0x38},
    {point_list_state, 552, 0x30},
    {point_list_state, 553, 0x15},
    {point_list_state, 555, 0x38},
    {point_list_state, 556, 0x00},
    {point_list_state, 558, 0x0f},
    {point_list_state, 560, 0x3c},
    {point_list_state, 561, 0x12},
    {point_list_state, 563, 0x38},
    {point_list_state, 568, 0xcc},
    {point_list_state, 569, 0x11},
    {point_list_state, 571, 0x38},
    {point_list_state, 572, 0x68},
    {point_list_state, 573, 0x13},
    {point_list_state, 575, 0x38},
    {point_list_state, 608, 0x60},
    {point_list_state, 609, 0x15},
    {point_list_state, 611, 0x38},
    {point_list_state, 612, 0x00},
    {point_list_state, 614, 0x0f},
    {point_list_state, 624, 0xcc},
    {point_list_state, 625, 0x11},
    {point_list_state, 627, 0x38},
    {point_list_state, 628, 0x9c},
    {point_list_state, 629, 0x13},
    {point_list_state, 631, 0x38},
    {point_list_state, 664, 0x90},
    {point_list_state, 665, 0x15},
    {point_list_state, 667, 0x38},
    {point_list_state, 668, 0x00},
    {point_list_state, 670, 0x0f},
    {point_list_state, 680, 0x7b},
    {point_list_points, 0, 0xec},
    {point_list_points, 1, 0xff},
    {point_list_points, 2, 0xff},
    {point_list_points, 3, 0xff},
    {point_list_points, 4, 0xed},
    {point_list_points, 5, 0xff},
    {point_list_points, 6, 0xff},
    {point_list_points, 7, 0xff},
    {point_list_points, 8, 0xee},
    {point_list_points, 9, 0xff},
    {point_list_points, 10, 0xff},
    {point_list_points, 11, 0xff},
    {point_list_points, 12, 0xef},
    {point_list_points, 13, 0xff},
    {point_list_points, 14, 0xff},
    {point_list_points, 15, 0xff},
    {point_list_points, 16, 0xf0},
    {point_list_points, 17, 0xff},
    {point_list_points, 18, 0xff},
    {point_list_points, 19, 0xff},
    {point_list_points, 20, 0xf1},
    {point_list_points, 21, 0xff},
    {point_list_points, 22, 0xff},
    {point_list_points, 23, 0xff},
    {point_list_points, 24, 0xf2},
    {point_list_points, 25, 0xff},
    {point_list_points, 26, 0xff},
    {point_list_points, 27, 0xff},
    {point_list_points, 28, 0xf3},
    {point_list_points, 29, 0xff},
    {point_list_points, 30, 0xff},
    {point_list_points, 31, 0xff},
    {point_list_points, 32, 0xf4},
    {point_list_points, 33, 0xff},
    {point_list_points, 34, 0xff},
    {point_list_points, 35, 0xff},
    {point_list_points, 48, 0xf8},
    {point_list_points, 49, 0xff},
    {point_list_points, 50, 0xff},
    {point_list_points, 51, 0xff},
    {point_list_points, 52, 0xf9},
    {point_list_points, 53, 0xff},
    {point_list_points, 54, 0xff},
    {point_list_points, 55, 0xff},
    {point_list_points, 56, 0xfa},
    {point_list_points, 57, 0xff},
    {point_list_points, 58, 0xff},
    {point_list_points, 59, 0xff},
    {point_list_points, 60, 0xfb},
    {point_list_points, 61, 0xff},
    {point_list_points, 62, 0xff},
    {point_list_points, 63, 0xff},
    {point_list_points, 64, 0xfc},
    {point_list_points, 65, 0xff},
    {point_list_points, 66, 0xff},
    {point_list_points, 67, 0xff},
    {point_list_points, 68, 0xfd},
    {point_list_points, 69, 0xff},
    {point_list_points, 70, 0xff},
    {point_list_points, 71, 0xff},
    {point_list_points, 72, 0xfe},
    {point_list_points, 73, 0xff},
    {point_list_points, 74, 0xff},
    {point_list_points, 75, 0xff},
    {point_list_points, 76, 0xff},
    {point_list_points, 77, 0xff},
    {point_list_points, 78, 0xff},
    {point_list_points, 79, 0xff},
    {point_list_points, 84, 0x01},
    {point_list_points, 88, 0x02},
    {point_list_points, 92, 0x03},
    {point_list_points, 96, 0x04},
    {point_list_points, 100, 0x05},
    {point_list_points, 104, 0x06},
    {point_list_points, 108, 0x07},
    {point_list_points, 112, 0x08},
    {point_list_points, 116, 0x09},
    {point_list_points, 120, 0x0a},
    {point_list_points, 124, 0x0b},
    {point_list_points, 128, 0x0c},
    {point_list_points, 132, 0x0d},
    {point_list_points, 136, 0x0e},
    {point_list_points, 140, 0x0f},
    {point_list_points, 144, 0x10},
    {point_list_points, 148, 0x11},
    {point_list_points, 152, 0x12},
    {point_list_points, 156, 0x13},
    {point_list_points, 160, 0x14},
    {point_list_points, 164, 0x15},
    {point_list_points, 168, 0x16},
    {point_list_points, 172, 0x17},
    {point_list_points, 176, 0x18},
    {point_list_points, 180, 0x19},
    {point_list_points, 184, 0x1a},
    {point_list_points, 188, 0x1b},
};
enum PointListCalled : uint8_t { point_list_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PointListCall {
    PointListCalled called{};
    uint8_t argument_count{};
    PointListRef arguments[2]{};
    PointListRef result{};
};
inline constexpr PointListCall point_list_calls[] = {
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 24}}, {point_list_points, 48}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 24}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {point_list_points, 48}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 36}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 24}}, {point_list_points, 48}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {point_list_points, 96}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 24}}, {point_list_points, 48}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 36}}, {point_list_points, 96}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 24}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 24}}, {point_list_points, 48}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 36}}, {point_list_points, 96}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {point_list_points, 144}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 36}}, {point_list_points, 48}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {point_list_points, 96}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {point_list_points, 144}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 36}}, {point_list_points, 0}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {point_list_points, 48}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {point_list_points, 96}},
    {point_list_calls_allocate, 2, {{-3, 0}, {-1, 48}}, {point_list_points, 144}},
};
// End of reference cases qrxgjtxsnr.
// clang-format on

// The four buffers start on successive 256-byte boundaries after the end of their predecessor.
constexpr oa_ref32 first = 0x38001000;
constexpr oa_ref32 nodes = first + 768;
constexpr oa_ref32 source = first + 1024;
constexpr oa_ref32 points = first + 1280;
constexpr size_t block = 48;
using StateBytes = std::array<uint8_t, 684>;
using PointBytes = std::array<uint8_t, 192>;

oa_ref32 link(PointListRef ref, oa_ref32 base) {
    return ref.buffer < 0 ? 0 : base + static_cast<oa_ref32>(ref.offset);
}

struct Geometry {
    std::array<KingdomsModelNode, 4> pieces{};
    std::array<KingdomsPoint, 16> vertices{};

    model::PieceHooks hooks() {
        model::PieceHooks result{};
        result.context = this;
        result.node = [](void* owner, oa_ref32 ref) -> const KingdomsModelNode& {
            return static_cast<Geometry*>(owner)->pieces.at((ref - nodes) / 52);
        };
        result.vertices = [](void* owner, oa_ref32 ref) {
            return static_cast<const Geometry*>(owner)->vertices.data() + (ref - source) / 12;
        };
        result.name = [](void*, oa_ref32 ref) -> std::string_view {
            constexpr std::string_view names[]{"base", "head", "Tip", "tip"};
            return names[ref - 1];
        };
        return result;
    }
};

StateBytes bytes(const model::ModelState& state) {
    StateBytes out{};
    std::memcpy(out.data(), &state.object, sizeof(state.object));
    std::memcpy(
        out.data() + sizeof(state.object),
        state.pieces.data(),
        state.pieces.size() * sizeof(KingdomsModelPiece)
    );
    return out;
}

void compare(const PointListCase& c) {
    Geometry g{};
    g.vertices = std::bit_cast<decltype(g.vertices)>(c.source_xyz);
    g.pieces[0].child = link(c.nodes_first_child, nodes);
    g.pieces[0].sibling = link(c.nodes_first_sibling, nodes);
    g.pieces[1].sibling = link(c.nodes_other_sibling, nodes);
    const int32_t counts[]{c.nodes_size0, c.nodes_size1, c.nodes_size2, c.nodes_size3};
    const PointListRef inputs[]{
        c.nodes_vertices0, c.nodes_vertices1, c.nodes_vertices2, c.nodes_vertices3
    };
    const uint16_t stamps[]{c.state_stamp0, c.state_stamp1, c.state_stamp2, c.state_stamp3};
    const uint16_t flags[]{c.state_flags0, c.state_flags1, c.state_flags2, c.state_flags3};
    model::ModelState state{};
    state.reference = first;
    state.pieces.resize(4);
    for (size_t i = 0; i < 4; ++i) {
        g.pieces[i].vertices = link(inputs[i], source);
        g.pieces[i].vertex_count = counts[i];
        state.pieces[i].flags = flags[i];
        state.pieces[i].transform_stamp = stamps[i];
    }
    auto expected = bytes(state);
    PointBytes expected_points{}, actual{};
    const auto changes = std::span{point_list_changes}.subspan(c.first_change, c.change_count);
    for (const auto& change : changes) {
        if (change.buffer == point_list_state)
            expected.at(change.offset) = change.value;
        else {
            OA_CHECK(change.buffer == point_list_points);
            expected_points.at(change.offset) = change.value;
        }
    }
    const auto hooks = g.hooks();
    const auto root = link(c.root, nodes);
    OA_CHECK(model::render_count_model_pieces(root, hooks) == c.call_count);
    OA_CHECK(model::render_point_list(state, root, c.parent, hooks) == link(c.result, first));
    OA_CHECK(state.points.size() == c.call_count);
    const auto calls = std::span{point_list_calls}.subspan(c.first_call, c.call_count);
    for (size_t i = 0; i < calls.size(); ++i) {
        auto& piece = state.pieces[i];
        const auto& call = calls[i];
        const auto& node = hooks.node(hooks.context, piece.model);
        OA_CHECK(call.called == point_list_calls_allocate && call.arguments[0].buffer == -3);
        OA_CHECK(call.arguments[1].offset == node.vertex_count * 12);
        OA_CHECK(call.result.buffer == point_list_points && piece.vertices == i + 1);
        const oa_ref32 key = piece.vertices;
        const auto* data = state.points.at(key).get();
        OA_CHECK(data != nullptr);
        std::memcpy(actual.data() + i * block, data, static_cast<size_t>(node.vertex_count) * 12);
        piece.vertices = link(call.result, points);
    }
    OA_CHECK(bytes(state) == expected);
    OA_CHECK(actual == expected_points);
}

void check_script() {
    Geometry g{};
    for (unsigned i = 0; i < 4; ++i) {
        auto& node = g.pieces[i];
        node.name = i + 1;
        node.vertex_count = 1;
        node.vertices = source + i * 12;
        g.vertices[i].x = static_cast<int32_t>(i + 5);
    }
    g.pieces[0].child = nodes + 52;
    g.pieces[1].sibling = nodes + 104;
    g.pieces[0].sibling = nodes + 156;
    const auto hooks = g.hooks();
    OA_CHECK(model::render_count_model_pieces(0, hooks) == 0);
    OA_CHECK(model::render_count_model_pieces(nodes + 52, hooks) == 2);
    auto plain = model::render_alloc_model_object_state(first, nodes, 71, hooks);
    OA_CHECK(plain->object.piece_count == 4 && plain->object.palette_slot == 71);
    OA_CHECK(plain->object.root_piece == first + 460);
    OA_CHECK(plain->pieces[0].child == first + 516 && plain->pieces[0].sibling == first + 628);

    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    constexpr std::string_view script[]{"TIP", "absent", "HEAD", "base", "extra"};
    const model::UnitModel owner{19, unit, definition, script};
    auto bound = model::render_build_unit_object_state(first, nodes, owner, nullptr, hooks);
    const auto& pieces = bound->pieces;
    constexpr unsigned order[]{2, 1, 0, 3};
    for (size_t i = 0; i < 4; ++i) {
        const auto selected = order[i];
        OA_CHECK(pieces[i].model == nodes + selected * 52);
        const oa_ref32 key = pieces[i].vertices;
        OA_CHECK(key == selected + 1);
        OA_CHECK(bound->points.at(key)[0].x == static_cast<int32_t>(selected + 5));
        OA_CHECK(bound->points.at(key).get() != plain->points.at(key).get());
    }
    OA_CHECK(bound->object.root_piece == first + 572);
    OA_CHECK(pieces[2].child == first + 516 && pieces[2].sibling == first + 628);
    OA_CHECK(pieces[0].parent == first + 572 && pieces[1].parent == first + 572);
    OA_CHECK(pieces[1].sibling == first + 460 && pieces[3].parent == 0);
}

} // namespace

int main() {
    for (const auto& c : point_list_cases)
        compare(c);
    check_script();
    return oa::test::check_exit_status();
}
