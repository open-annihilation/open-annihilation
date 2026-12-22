// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Points and lines through the record and back onto the 16-bit device.
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/render_core_03.hpp"
#include "oa/kingdoms/present/scene.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace core = present::core;
namespace scene = present::scene;
namespace view = present::view;

// clang-format off
// Reference cases, generated: set nsxxrtssnx, 13 cases. Do not edit by hand.
enum SceneBatchBuffer : int8_t { scene_batch_self, scene_batch_frame, scene_batch_vertices };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SceneBatchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SceneBatchCase {
    const char* name{};
    SceneBatchRef device{};
    int32_t mode{};
    SceneBatchRef source{};
    int32_t count{};
    int32_t self_pitch{};
    SceneBatchRef self_pixels{};
    int32_t self_bounds[4]{};
    uint32_t vertices_records[48]{};
    /// Index into scene_batch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SceneBatchCase scene_batch_cases[] = {
    {"points edges", {scene_batch_self, 0}, 1, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1077936128u, 1073741824u, 0u, 0u, 4279433129u, 0u, 0u, 0u, 1077932032u, 1085276160u, 0u, 0u, 4294967295u, 0u, 0u, 0u, 1095760896u, 1092354048u, 0u, 0u, 2163736584u, 0u, 0u, 0u, 1089680179u, 1073709056u, 0u, 0u, 4278255360u, 0u, 0u, 0u, 1091043328u, 1086849024u, 0u, 0u, 2147483647u, 0u, 0u, 0u, 1084751872u, 1092615168u, 0u, 0u, 3241507261u, 0u, 0u, 0u}, 0, 6},
    {"pairs edges", {scene_batch_self, 0}, 2, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1077936128u, 1073741824u, 0u, 0u, 4279433129u, 0u, 0u, 0u, 1077932032u, 1085276160u, 0u, 0u, 4294967295u, 0u, 0u, 0u, 1095760896u, 1092354048u, 0u, 0u, 2163736584u, 0u, 0u, 0u, 1089680179u, 1073709056u, 0u, 0u, 4278255360u, 0u, 0u, 0u, 1091043328u, 1086849024u, 0u, 0u, 2147483647u, 0u, 0u, 0u, 1084751872u, 1092615168u, 0u, 0u, 3241507261u, 0u, 0u, 0u}, 6, 26},
    {"strip edges", {scene_batch_self, 0}, 3, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1077936128u, 1073741824u, 0u, 0u, 4279433129u, 0u, 0u, 0u, 1077932032u, 1085276160u, 0u, 0u, 4294967295u, 0u, 0u, 0u, 1095760896u, 1092354048u, 0u, 0u, 2163736584u, 0u, 0u, 0u, 1089680179u, 1073709056u, 0u, 0u, 4278255360u, 0u, 0u, 0u, 1091043328u, 1086849024u, 0u, 0u, 2147483647u, 0u, 0u, 0u, 1084751872u, 1092615168u, 0u, 0u, 3241507261u, 0u, 0u, 0u}, 32, 46},
    {"points crossing", {scene_batch_self, 0}, 1, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {3231082086u, 3226258637u, 0u, 0u, 4280303712u, 0u, 0u, 0u, 1099903795u, 1095342490u, 0u, 0u, 4292985507u, 0u, 0u, 0u, 1097334784u, 1080033280u, 0u, 0u, 16314600u, 0u, 0u, 0u, 3223322624u, 1090781184u, 0u, 0u, 1084904727u, 0u, 0u, 0u, 1088212173u, 3236115251u, 0u, 0u, 286331153u, 0u, 0u, 0u, 1086744166u, 1101371802u, 0u, 0u, 2583560576u, 0u, 0u, 0u}, 78, 0},
    {"pairs crossing", {scene_batch_self, 0}, 2, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {3231082086u, 3226258637u, 0u, 0u, 4280303712u, 0u, 0u, 0u, 1099903795u, 1095342490u, 0u, 0u, 4292985507u, 0u, 0u, 0u, 1097334784u, 1080033280u, 0u, 0u, 16314600u, 0u, 0u, 0u, 3223322624u, 1090781184u, 0u, 0u, 1084904727u, 0u, 0u, 0u, 1088212173u, 3236115251u, 0u, 0u, 286331153u, 0u, 0u, 0u, 1086744166u, 1101371802u, 0u, 0u, 2583560576u, 0u, 0u, 0u}, 78, 50},
    {"strip crossing", {scene_batch_self, 0}, 3, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {3231082086u, 3226258637u, 0u, 0u, 4280303712u, 0u, 0u, 0u, 1099903795u, 1095342490u, 0u, 0u, 4292985507u, 0u, 0u, 0u, 1097334784u, 1080033280u, 0u, 0u, 16314600u, 0u, 0u, 0u, 3223322624u, 1090781184u, 0u, 0u, 1084904727u, 0u, 0u, 0u, 1088212173u, 3236115251u, 0u, 0u, 286331153u, 0u, 0u, 0u, 1086744166u, 1101371802u, 0u, 0u, 2583560576u, 0u, 0u, 0u}, 128, 50},
    {"points inside", {scene_batch_self, 0}, 1, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1082340147u, 1081711002u, 0u, 0u, 4279176975u, 0u, 0u, 0u, 1094503629u, 1078774989u, 0u, 0u, 4294901767u, 0u, 0u, 0u, 1094084198u, 1091462758u, 0u, 0u, 2147420159u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2164260615u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2155839359u, 0u, 0u, 0u, 1092605706u, 1084248556u, 0u, 0u, 28036591u, 0u, 0u, 0u}, 178, 6},
    {"pairs inside", {scene_batch_self, 0}, 2, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1082340147u, 1081711002u, 0u, 0u, 4279176975u, 0u, 0u, 0u, 1094503629u, 1078774989u, 0u, 0u, 4294901767u, 0u, 0u, 0u, 1094084198u, 1091462758u, 0u, 0u, 2147420159u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2164260615u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2155839359u, 0u, 0u, 0u, 1092605706u, 1084248556u, 0u, 0u, 28036591u, 0u, 0u, 0u}, 184, 42},
    {"strip inside", {scene_batch_self, 0}, 3, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1082340147u, 1081711002u, 0u, 0u, 4279176975u, 0u, 0u, 0u, 1094503629u, 1078774989u, 0u, 0u, 4294901767u, 0u, 0u, 0u, 1094084198u, 1091462758u, 0u, 0u, 2147420159u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2164260615u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2155839359u, 0u, 0u, 0u, 1092605706u, 1084248556u, 0u, 0u, 28036591u, 0u, 0u, 0u}, 226, 50},
    {"points whole frame", {scene_batch_self, 0}, 1, {scene_batch_vertices, 0}, 6, 16, {scene_batch_frame, 0}, {0, 0, 16, 12}, {3204448256u, 3196059648u, 0u, 0u, 4294967295u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4294967295u, 0u, 0u, 0u, 1098383360u, 1094189056u, 0u, 0u, 4287137928u, 0u, 0u, 0u, 1098907648u, 1093664768u, 0u, 0u, 4294967295u, 0u, 0u, 0u, 1075838976u, 1094713344u, 0u, 0u, 4294967295u, 0u, 0u, 0u, 3212836864u, 1082130432u, 0u, 0u, 4294967295u, 0u, 0u, 0u}, 276, 4},
    {"strip single step", {scene_batch_self, 0}, 3, {scene_batch_vertices, 0}, 2, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1082340147u, 1081711002u, 0u, 0u, 4279176975u, 0u, 0u, 0u, 1094503629u, 1078774989u, 0u, 0u, 4294901767u, 0u, 0u, 0u, 1094084198u, 1091462758u, 0u, 0u, 2147420159u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2164260615u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2155839359u, 0u, 0u, 0u, 1092605706u, 1084248556u, 0u, 0u, 28036591u, 0u, 0u, 0u}, 280, 16},
    {"strip lone", {scene_batch_self, 0}, 3, {scene_batch_vertices, 0}, 1, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1082340147u, 1081711002u, 0u, 0u, 4279176975u, 0u, 0u, 0u, 1094503629u, 1078774989u, 0u, 0u, 4294901767u, 0u, 0u, 0u, 1094084198u, 1091462758u, 0u, 0u, 2147420159u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2164260615u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2155839359u, 0u, 0u, 0u, 1092605706u, 1084248556u, 0u, 0u, 28036591u, 0u, 0u, 0u}, 296, 0},
    {"fan", {scene_batch_self, 0}, 6, {scene_batch_vertices, 0}, 4, 16, {scene_batch_frame, 0}, {3, 2, 13, 10}, {1082340147u, 1081711002u, 0u, 0u, 4279176975u, 0u, 0u, 0u, 1094503629u, 1078774989u, 0u, 0u, 4294901767u, 0u, 0u, 0u, 1094084198u, 1091462758u, 0u, 0u, 2147420159u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2164260615u, 0u, 0u, 0u, 1083388723u, 1090623898u, 0u, 0u, 2155839359u, 0u, 0u, 0u, 1092605706u, 1084248556u, 0u, 0u, 28036591u, 0u, 0u, 0u}, 296, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SceneBatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SceneBatchChange scene_batch_changes[] = {
    {scene_batch_frame, 70, 0xd5},
    {scene_batch_frame, 71, 0x8b},
    {scene_batch_frame, 298, 0xf7},
    {scene_batch_frame, 299, 0x99},
    {scene_batch_frame, 312, 0x01},
    {scene_batch_frame, 313, 0xfc},
    {scene_batch_frame, 70, 0xff},
    {scene_batch_frame, 71, 0xff},
    {scene_batch_frame, 78, 0xe0},
    {scene_batch_frame, 79, 0x83},
    {scene_batch_frame, 112, 0xe0},
    {scene_batch_frame, 113, 0x83},
    {scene_batch_frame, 144, 0xe0},
    {scene_batch_frame, 145, 0x83},
    {scene_batch_frame, 178, 0xe0},
    {scene_batch_frame, 179, 0x83},
    {scene_batch_frame, 208, 0xf7},
    {scene_batch_frame, 209, 0x99},
    {scene_batch_frame, 212, 0xe0},
    {scene_batch_frame, 213, 0x83},
    {scene_batch_frame, 238, 0xf7},
    {scene_batch_frame, 239, 0x99},
    {scene_batch_frame, 246, 0xe0},
    {scene_batch_frame, 247, 0x83},
    {scene_batch_frame, 268, 0xf7},
    {scene_batch_frame, 269, 0x99},
    {scene_batch_frame, 278, 0xe0},
    {scene_batch_frame, 279, 0x83},
    {scene_batch_frame, 298, 0xf7},
    {scene_batch_frame, 299, 0x99},
    {scene_batch_frame, 312, 0xe0},
    {scene_batch_frame, 313, 0x83},
    {scene_batch_frame, 70, 0xff},
    {scene_batch_frame, 71, 0xff},
    {scene_batch_frame, 78, 0xff},
    {scene_batch_frame, 79, 0x7f},
    {scene_batch_frame, 110, 0xff},
    {scene_batch_frame, 111, 0x7f},
    {scene_batch_frame, 112, 0xe0},
    {scene_batch_frame, 113, 0x83},
    {scene_batch_frame, 144, 0xff},
    {scene_batch_frame, 145, 0x7f},
    {scene_batch_frame, 166, 0x01},
    {scene_batch_frame, 167, 0xfc},
    {scene_batch_frame, 168, 0x01},
    {scene_batch_frame, 169, 0xfc},
    {scene_batch_frame, 176, 0xff},
    {scene_batch_frame, 177, 0x7f},
    {scene_batch_frame, 178, 0xe0},
    {scene_batch_frame, 179, 0x83},
    {scene_batch_frame, 202, 0x01},
    {scene_batch_frame, 203, 0xfc},
    {scene_batch_frame, 204, 0x01},
    {scene_batch_frame, 205, 0xfc},
    {scene_batch_frame, 208, 0xf7},
    {scene_batch_frame, 209, 0x99},
    {scene_batch_frame, 212, 0xe0},
    {scene_batch_frame, 213, 0x83},
    {scene_batch_frame, 238, 0xf7},
    {scene_batch_frame, 239, 0x99},
    {scene_batch_frame, 240, 0x01},
    {scene_batch_frame, 241, 0xfc},
    {scene_batch_frame, 246, 0xe0},
    {scene_batch_frame, 247, 0x83},
    {scene_batch_frame, 268, 0xf7},
    {scene_batch_frame, 269, 0x99},
    {scene_batch_frame, 274, 0x01},
    {scene_batch_frame, 275, 0xfc},
    {scene_batch_frame, 276, 0x01},
    {scene_batch_frame, 277, 0xfc},
    {scene_batch_frame, 278, 0xe0},
    {scene_batch_frame, 279, 0x83},
    {scene_batch_frame, 298, 0xf7},
    {scene_batch_frame, 299, 0x99},
    {scene_batch_frame, 310, 0x01},
    {scene_batch_frame, 311, 0xfc},
    {scene_batch_frame, 312, 0xe0},
    {scene_batch_frame, 313, 0x83},
    {scene_batch_frame, 70, 0x14},
    {scene_batch_frame, 71, 0xf3},
    {scene_batch_frame, 76, 0x10},
    {scene_batch_frame, 77, 0xfc},
    {scene_batch_frame, 104, 0x14},
    {scene_batch_frame, 105, 0xf3},
    {scene_batch_frame, 106, 0x14},
    {scene_batch_frame, 107, 0xf3},
    {scene_batch_frame, 108, 0x10},
    {scene_batch_frame, 109, 0xfc},
    {scene_batch_frame, 118, 0x42},
    {scene_batch_frame, 119, 0x55},
    {scene_batch_frame, 120, 0x42},
    {scene_batch_frame, 121, 0x55},
    {scene_batch_frame, 140, 0x10},
    {scene_batch_frame, 141, 0xfc},
    {scene_batch_frame, 144, 0x42},
    {scene_batch_frame, 145, 0x55},
    {scene_batch_frame, 146, 0x42},
    {scene_batch_frame, 147, 0x55},
    {scene_batch_frame, 148, 0x42},
    {scene_batch_frame, 149, 0x55},
    {scene_batch_frame, 170, 0x42},
    {scene_batch_frame, 171, 0x55},
    {scene_batch_frame, 172, 0x10},
    {scene_batch_frame, 173, 0xfc},
    {scene_batch_frame, 174, 0x42},
    {scene_batch_frame, 175, 0x55},
    {scene_batch_frame, 176, 0x14},
    {scene_batch_frame, 177, 0xf3},
    {scene_batch_frame, 198, 0x42},
    {scene_batch_frame, 199, 0x55},
    {scene_batch_frame, 200, 0x42},
    {scene_batch_frame, 201, 0x55},
    {scene_batch_frame, 204, 0x10},
    {scene_batch_frame, 205, 0xfc},
    {scene_batch_frame, 210, 0x14},
    {scene_batch_frame, 211, 0xf3},
    {scene_batch_frame, 236, 0x10},
    {scene_batch_frame, 237, 0xfc},
    {scene_batch_frame, 244, 0x14},
    {scene_batch_frame, 245, 0xf3},
    {scene_batch_frame, 246, 0x14},
    {scene_batch_frame, 247, 0xf3},
    {scene_batch_frame, 268, 0x10},
    {scene_batch_frame, 269, 0xfc},
    {scene_batch_frame, 280, 0x14},
    {scene_batch_frame, 281, 0xf3},
    {scene_batch_frame, 300, 0x10},
    {scene_batch_frame, 301, 0xfc},
    {scene_batch_frame, 70, 0x14},
    {scene_batch_frame, 71, 0xf3},
    {scene_batch_frame, 76, 0x10},
    {scene_batch_frame, 77, 0xfc},
    {scene_batch_frame, 104, 0x14},
    {scene_batch_frame, 105, 0xf3},
    {scene_batch_frame, 106, 0x14},
    {scene_batch_frame, 107, 0xf3},
    {scene_batch_frame, 108, 0x10},
    {scene_batch_frame, 109, 0xfc},
    {scene_batch_frame, 118, 0x42},
    {scene_batch_frame, 119, 0x55},
    {scene_batch_frame, 120, 0x42},
    {scene_batch_frame, 121, 0x55},
    {scene_batch_frame, 140, 0x10},
    {scene_batch_frame, 141, 0xfc},
    {scene_batch_frame, 144, 0x42},
    {scene_batch_frame, 145, 0x55},
    {scene_batch_frame, 146, 0x42},
    {scene_batch_frame, 147, 0x55},
    {scene_batch_frame, 148, 0x42},
    {scene_batch_frame, 149, 0x55},
    {scene_batch_frame, 170, 0x42},
    {scene_batch_frame, 171, 0x55},
    {scene_batch_frame, 172, 0x10},
    {scene_batch_frame, 173, 0xfc},
    {scene_batch_frame, 174, 0x42},
    {scene_batch_frame, 175, 0x55},
    {scene_batch_frame, 176, 0x14},
    {scene_batch_frame, 177, 0xf3},
    {scene_batch_frame, 198, 0x42},
    {scene_batch_frame, 199, 0x55},
    {scene_batch_frame, 200, 0x42},
    {scene_batch_frame, 201, 0x55},
    {scene_batch_frame, 204, 0x10},
    {scene_batch_frame, 205, 0xfc},
    {scene_batch_frame, 210, 0x14},
    {scene_batch_frame, 211, 0xf3},
    {scene_batch_frame, 236, 0x10},
    {scene_batch_frame, 237, 0xfc},
    {scene_batch_frame, 244, 0x14},
    {scene_batch_frame, 245, 0xf3},
    {scene_batch_frame, 246, 0x14},
    {scene_batch_frame, 247, 0xf3},
    {scene_batch_frame, 268, 0x10},
    {scene_batch_frame, 269, 0xfc},
    {scene_batch_frame, 280, 0x14},
    {scene_batch_frame, 281, 0xf3},
    {scene_batch_frame, 300, 0x10},
    {scene_batch_frame, 301, 0xfc},
    {scene_batch_frame, 104, 0x21},
    {scene_batch_frame, 105, 0x84},
    {scene_batch_frame, 118, 0x00},
    {scene_batch_frame, 119, 0xfc},
    {scene_batch_frame, 264, 0xef},
    {scene_batch_frame, 265, 0xbd},
    {scene_batch_frame, 104, 0x00},
    {scene_batch_frame, 105, 0xfc},
    {scene_batch_frame, 106, 0x00},
    {scene_batch_frame, 107, 0xfc},
    {scene_batch_frame, 108, 0x00},
    {scene_batch_frame, 109, 0xfc},
    {scene_batch_frame, 110, 0x00},
    {scene_batch_frame, 111, 0xfc},
    {scene_batch_frame, 112, 0x00},
    {scene_batch_frame, 113, 0xfc},
    {scene_batch_frame, 114, 0x00},
    {scene_batch_frame, 115, 0xfc},
    {scene_batch_frame, 116, 0x00},
    {scene_batch_frame, 117, 0xfc},
    {scene_batch_frame, 118, 0x00},
    {scene_batch_frame, 119, 0xfc},
    {scene_batch_frame, 178, 0x3d},
    {scene_batch_frame, 179, 0x57},
    {scene_batch_frame, 206, 0x3d},
    {scene_batch_frame, 207, 0x57},
    {scene_batch_frame, 208, 0x3d},
    {scene_batch_frame, 209, 0x57},
    {scene_batch_frame, 234, 0x3d},
    {scene_batch_frame, 235, 0x57},
    {scene_batch_frame, 236, 0x3d},
    {scene_batch_frame, 237, 0x57},
    {scene_batch_frame, 264, 0x3d},
    {scene_batch_frame, 265, 0x57},
    {scene_batch_frame, 266, 0xe0},
    {scene_batch_frame, 267, 0xff},
    {scene_batch_frame, 268, 0xe0},
    {scene_batch_frame, 269, 0xff},
    {scene_batch_frame, 270, 0xe0},
    {scene_batch_frame, 271, 0xff},
    {scene_batch_frame, 272, 0xe0},
    {scene_batch_frame, 273, 0xff},
    {scene_batch_frame, 274, 0xe0},
    {scene_batch_frame, 275, 0xff},
    {scene_batch_frame, 276, 0xe0},
    {scene_batch_frame, 277, 0xff},
    {scene_batch_frame, 278, 0xe0},
    {scene_batch_frame, 279, 0xff},
    {scene_batch_frame, 104, 0x00},
    {scene_batch_frame, 105, 0xfc},
    {scene_batch_frame, 106, 0x00},
    {scene_batch_frame, 107, 0xfc},
    {scene_batch_frame, 108, 0x00},
    {scene_batch_frame, 109, 0xfc},
    {scene_batch_frame, 110, 0x00},
    {scene_batch_frame, 111, 0xfc},
    {scene_batch_frame, 112, 0x00},
    {scene_batch_frame, 113, 0xfc},
    {scene_batch_frame, 114, 0x00},
    {scene_batch_frame, 115, 0xfc},
    {scene_batch_frame, 116, 0x00},
    {scene_batch_frame, 117, 0xfc},
    {scene_batch_frame, 118, 0x1f},
    {scene_batch_frame, 119, 0x7c},
    {scene_batch_frame, 150, 0x1f},
    {scene_batch_frame, 151, 0x7c},
    {scene_batch_frame, 178, 0x3d},
    {scene_batch_frame, 179, 0x57},
    {scene_batch_frame, 182, 0x1f},
    {scene_batch_frame, 183, 0x7c},
    {scene_batch_frame, 206, 0x3d},
    {scene_batch_frame, 207, 0x57},
    {scene_batch_frame, 208, 0x3d},
    {scene_batch_frame, 209, 0x57},
    {scene_batch_frame, 214, 0x1f},
    {scene_batch_frame, 215, 0x7c},
    {scene_batch_frame, 234, 0x3d},
    {scene_batch_frame, 235, 0x57},
    {scene_batch_frame, 236, 0x3d},
    {scene_batch_frame, 237, 0x57},
    {scene_batch_frame, 246, 0x1f},
    {scene_batch_frame, 247, 0x7c},
    {scene_batch_frame, 264, 0x3d},
    {scene_batch_frame, 265, 0x57},
    {scene_batch_frame, 266, 0xe0},
    {scene_batch_frame, 267, 0xff},
    {scene_batch_frame, 268, 0xe0},
    {scene_batch_frame, 269, 0xff},
    {scene_batch_frame, 270, 0xe0},
    {scene_batch_frame, 271, 0xff},
    {scene_batch_frame, 272, 0xe0},
    {scene_batch_frame, 273, 0xff},
    {scene_batch_frame, 274, 0xe0},
    {scene_batch_frame, 275, 0xff},
    {scene_batch_frame, 276, 0xe0},
    {scene_batch_frame, 277, 0xff},
    {scene_batch_frame, 278, 0xe0},
    {scene_batch_frame, 279, 0xff},
    {scene_batch_frame, 0, 0xff},
    {scene_batch_frame, 1, 0xff},
    {scene_batch_frame, 382, 0x31},
    {scene_batch_frame, 383, 0xc6},
    {scene_batch_frame, 104, 0x00},
    {scene_batch_frame, 105, 0xfc},
    {scene_batch_frame, 106, 0x00},
    {scene_batch_frame, 107, 0xfc},
    {scene_batch_frame, 108, 0x00},
    {scene_batch_frame, 109, 0xfc},
    {scene_batch_frame, 110, 0x00},
    {scene_batch_frame, 111, 0xfc},
    {scene_batch_frame, 112, 0x00},
    {scene_batch_frame, 113, 0xfc},
    {scene_batch_frame, 114, 0x00},
    {scene_batch_frame, 115, 0xfc},
    {scene_batch_frame, 116, 0x00},
    {scene_batch_frame, 117, 0xfc},
    {scene_batch_frame, 118, 0x00},
    {scene_batch_frame, 119, 0xfc},
};
// End of reference cases nsxxrtssnx.

// Reference cases, generated: set wvkspmrxns, 7 cases. Do not edit by hand.
enum SceneOutlineBuffer : int8_t { scene_outline_game, scene_outline_view, scene_outline_order, scene_outline_owner, scene_outline_middle, scene_outline_holder, scene_outline_backend, scene_outline_unused, scene_outline_pixels };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SceneOutlineRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SceneOutlineCase {
    const char* name{};
    SceneOutlineRef view_ref{};
    SceneOutlineRef order_ref{};
    SceneOutlineRef middle_ref{};
    SceneOutlineRef unused_ref{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t view_x{};
    int32_t view_z{};
    SceneOutlineRef order_bound{};
    int32_t order_points[6]{};
    uint32_t owner_flags{};
    int32_t backend_pitch{};
    SceneOutlineRef backend_pixels{};
    int32_t backend_bounds[4]{};
    SceneOutlineRef match{};
    /// Index into scene_outline_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scene_outline_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SceneOutlineCase scene_outline_cases[] = {
    {"whole", {scene_outline_view, 0}, {scene_outline_order, 0}, {scene_outline_middle, 0}, {scene_outline_unused, 0}, 14, 10, 10, 5, {scene_outline_owner, 0}, {786432, 0, 589824, 1179648, 0, 917504}, 16u, 16, {scene_outline_pixels, 0}, {1, 1, 14, 11}, {scene_outline_game, 0}, 0, 84, 0, 5},
    {"selected across the left edge", {scene_outline_view, 0}, {scene_outline_order, 0}, {scene_outline_middle, 0}, {scene_outline_unused, 0}, 14, 10, 10, 5, {scene_outline_owner, 0}, {196608, 0, 524288, 1015808, 0, 901120}, 0u, 16, {scene_outline_pixels, 0}, {1, 1, 14, 11}, {scene_outline_game, 0}, 84, 60, 5, 5},
    {"above and right", {scene_outline_view, 0}, {scene_outline_order, 0}, {scene_outline_middle, 0}, {scene_outline_unused, 0}, 14, 10, 10, 5, {scene_outline_owner, 0}, {1114112, 262144, 196608, 2621440, 393216, 786432}, 16u, 16, {scene_outline_pixels, 0}, {1, 1, 14, 11}, {scene_outline_game, 0}, 144, 48, 10, 5},
    {"below", {scene_outline_view, 0}, {scene_outline_order, 0}, {scene_outline_middle, 0}, {scene_outline_unused, 0}, 14, 10, 10, 5, {scene_outline_owner, 0}, {720896, -393216, 786432, 1048576, -131072, 1966080}, 0u, 16, {scene_outline_pixels, 0}, {1, 1, 14, 11}, {scene_outline_game, 0}, 192, 28, 15, 5},
    {"wider than the view", {scene_outline_view, 0}, {scene_outline_order, 0}, {scene_outline_middle, 0}, {scene_outline_unused, 0}, 14, 10, 10, 5, {scene_outline_owner, 0}, {-1310720, 0, -1310720, 3932160, 0, 3932160}, 16u, 16, {scene_outline_pixels, 0}, {1, 1, 14, 11}, {scene_outline_game, 0}, 220, 12, 20, 5},
    {"turned corners", {scene_outline_view, 0}, {scene_outline_order, 0}, {scene_outline_middle, 0}, {scene_outline_unused, 0}, 14, 10, 10, 5, {scene_outline_owner, 0}, {1392640, 131072, 1015808, 835584, 393216, 475136}, 0u, 16, {scene_outline_pixels, 0}, {1, 1, 14, 11}, {scene_outline_game, 0}, 232, 108, 25, 5},
    {"thin", {scene_outline_view, 0}, {scene_outline_order, 0}, {scene_outline_middle, 0}, {scene_outline_unused, 0}, 14, 10, 10, 5, {scene_outline_owner, 0}, {917504, 0, 524288, 1048576, 0, 589824}, 16u, 16, {scene_outline_pixels, 0}, {1, 1, 14, 11}, {scene_outline_game, 0}, 340, 24, 30, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SceneOutlineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SceneOutlineChange scene_outline_changes[] = {
    {scene_outline_middle, 0, 0x00},
    {scene_outline_middle, 1, 0x00},
    {scene_outline_middle, 2, 0x0f},
    {scene_outline_middle, 3, 0x00},
    {scene_outline_middle, 4, 0x00},
    {scene_outline_middle, 5, 0x00},
    {scene_outline_middle, 6, 0x00},
    {scene_outline_middle, 7, 0x00},
    {scene_outline_middle, 8, 0x00},
    {scene_outline_middle, 9, 0x80},
    {scene_outline_middle, 10, 0x0b},
    {scene_outline_middle, 11, 0x00},
    {scene_outline_pixels, 132, 0xe0},
    {scene_outline_pixels, 133, 0xff},
    {scene_outline_pixels, 134, 0xe0},
    {scene_outline_pixels, 135, 0xff},
    {scene_outline_pixels, 136, 0xe0},
    {scene_outline_pixels, 137, 0xff},
    {scene_outline_pixels, 138, 0xe0},
    {scene_outline_pixels, 139, 0xff},
    {scene_outline_pixels, 140, 0xe0},
    {scene_outline_pixels, 141, 0xff},
    {scene_outline_pixels, 142, 0xe0},
    {scene_outline_pixels, 143, 0xff},
    {scene_outline_pixels, 144, 0xe0},
    {scene_outline_pixels, 145, 0xff},
    {scene_outline_pixels, 164, 0xe0},
    {scene_outline_pixels, 165, 0xff},
    {scene_outline_pixels, 166, 0xe0},
    {scene_outline_pixels, 167, 0xff},
    {scene_outline_pixels, 168, 0xe0},
    {scene_outline_pixels, 169, 0xff},
    {scene_outline_pixels, 170, 0xe0},
    {scene_outline_pixels, 171, 0xff},
    {scene_outline_pixels, 172, 0xe0},
    {scene_outline_pixels, 173, 0xff},
    {scene_outline_pixels, 174, 0xe0},
    {scene_outline_pixels, 175, 0xff},
    {scene_outline_pixels, 176, 0xe0},
    {scene_outline_pixels, 177, 0xff},
    {scene_outline_pixels, 196, 0xe0},
    {scene_outline_pixels, 197, 0xff},
    {scene_outline_pixels, 198, 0xe0},
    {scene_outline_pixels, 199, 0xff},
    {scene_outline_pixels, 206, 0xe0},
    {scene_outline_pixels, 207, 0xff},
    {scene_outline_pixels, 208, 0xe0},
    {scene_outline_pixels, 209, 0xff},
    {scene_outline_pixels, 228, 0xe0},
    {scene_outline_pixels, 229, 0xff},
    {scene_outline_pixels, 230, 0xe0},
    {scene_outline_pixels, 231, 0xff},
    {scene_outline_pixels, 238, 0xe0},
    {scene_outline_pixels, 239, 0xff},
    {scene_outline_pixels, 240, 0xe0},
    {scene_outline_pixels, 241, 0xff},
    {scene_outline_pixels, 260, 0xe0},
    {scene_outline_pixels, 261, 0xff},
    {scene_outline_pixels, 262, 0xe0},
    {scene_outline_pixels, 263, 0xff},
    {scene_outline_pixels, 264, 0xe0},
    {scene_outline_pixels, 265, 0xff},
    {scene_outline_pixels, 266, 0xe0},
    {scene_outline_pixels, 267, 0xff},
    {scene_outline_pixels, 268, 0xe0},
    {scene_outline_pixels, 269, 0xff},
    {scene_outline_pixels, 270, 0xe0},
    {scene_outline_pixels, 271, 0xff},
    {scene_outline_pixels, 272, 0xe0},
    {scene_outline_pixels, 273, 0xff},
    {scene_outline_pixels, 292, 0xe0},
    {scene_outline_pixels, 293, 0xff},
    {scene_outline_pixels, 294, 0xe0},
    {scene_outline_pixels, 295, 0xff},
    {scene_outline_pixels, 296, 0xe0},
    {scene_outline_pixels, 297, 0xff},
    {scene_outline_pixels, 298, 0xe0},
    {scene_outline_pixels, 299, 0xff},
    {scene_outline_pixels, 300, 0xe0},
    {scene_outline_pixels, 301, 0xff},
    {scene_outline_pixels, 302, 0xe0},
    {scene_outline_pixels, 303, 0xff},
    {scene_outline_pixels, 304, 0xe0},
    {scene_outline_pixels, 305, 0xff},
    {scene_outline_middle, 0, 0x00},
    {scene_outline_middle, 1, 0x40},
    {scene_outline_middle, 2, 0x09},
    {scene_outline_middle, 3, 0x00},
    {scene_outline_middle, 4, 0x00},
    {scene_outline_middle, 5, 0x00},
    {scene_outline_middle, 6, 0x00},
    {scene_outline_middle, 7, 0x00},
    {scene_outline_middle, 8, 0x00},
    {scene_outline_middle, 9, 0xe0},
    {scene_outline_middle, 10, 0x0a},
    {scene_outline_middle, 11, 0x00},
    {scene_outline_pixels, 98, 0xff},
    {scene_outline_pixels, 99, 0xff},
    {scene_outline_pixels, 100, 0xff},
    {scene_outline_pixels, 101, 0xff},
    {scene_outline_pixels, 102, 0xff},
    {scene_outline_pixels, 103, 0xff},
    {scene_outline_pixels, 104, 0xff},
    {scene_outline_pixels, 105, 0xff},
    {scene_outline_pixels, 106, 0xff},
    {scene_outline_pixels, 107, 0xff},
    {scene_outline_pixels, 130, 0xff},
    {scene_outline_pixels, 131, 0xff},
    {scene_outline_pixels, 132, 0xff},
    {scene_outline_pixels, 133, 0xff},
    {scene_outline_pixels, 134, 0xff},
    {scene_outline_pixels, 135, 0xff},
    {scene_outline_pixels, 136, 0xff},
    {scene_outline_pixels, 137, 0xff},
    {scene_outline_pixels, 138, 0xff},
    {scene_outline_pixels, 139, 0xff},
    {scene_outline_pixels, 168, 0xff},
    {scene_outline_pixels, 169, 0xff},
    {scene_outline_pixels, 170, 0xff},
    {scene_outline_pixels, 171, 0xff},
    {scene_outline_pixels, 200, 0xff},
    {scene_outline_pixels, 201, 0xff},
    {scene_outline_pixels, 202, 0xff},
    {scene_outline_pixels, 203, 0xff},
    {scene_outline_pixels, 226, 0xff},
    {scene_outline_pixels, 227, 0xff},
    {scene_outline_pixels, 228, 0xff},
    {scene_outline_pixels, 229, 0xff},
    {scene_outline_pixels, 230, 0xff},
    {scene_outline_pixels, 231, 0xff},
    {scene_outline_pixels, 232, 0xff},
    {scene_outline_pixels, 233, 0xff},
    {scene_outline_pixels, 234, 0xff},
    {scene_outline_pixels, 235, 0xff},
    {scene_outline_pixels, 258, 0xff},
    {scene_outline_pixels, 259, 0xff},
    {scene_outline_pixels, 260, 0xff},
    {scene_outline_pixels, 261, 0xff},
    {scene_outline_pixels, 262, 0xff},
    {scene_outline_pixels, 263, 0xff},
    {scene_outline_pixels, 264, 0xff},
    {scene_outline_pixels, 265, 0xff},
    {scene_outline_pixels, 266, 0xff},
    {scene_outline_pixels, 267, 0xff},
    {scene_outline_middle, 0, 0x00},
    {scene_outline_middle, 1, 0x80},
    {scene_outline_middle, 2, 0x1c},
    {scene_outline_middle, 3, 0x00},
    {scene_outline_middle, 4, 0x00},
    {scene_outline_middle, 5, 0x00},
    {scene_outline_middle, 6, 0x05},
    {scene_outline_middle, 7, 0x00},
    {scene_outline_middle, 8, 0x00},
    {scene_outline_middle, 9, 0x80},
    {scene_outline_middle, 10, 0x07},
    {scene_outline_middle, 11, 0x00},
    {scene_outline_pixels, 46, 0xe0},
    {scene_outline_pixels, 47, 0xff},
    {scene_outline_pixels, 48, 0xe0},
    {scene_outline_pixels, 49, 0xff},
    {scene_outline_pixels, 78, 0xe0},
    {scene_outline_pixels, 79, 0xff},
    {scene_outline_pixels, 80, 0xe0},
    {scene_outline_pixels, 81, 0xff},
    {scene_outline_pixels, 110, 0xe0},
    {scene_outline_pixels, 111, 0xff},
    {scene_outline_pixels, 112, 0xe0},
    {scene_outline_pixels, 113, 0xff},
    {scene_outline_pixels, 114, 0xe0},
    {scene_outline_pixels, 115, 0xff},
    {scene_outline_pixels, 116, 0xe0},
    {scene_outline_pixels, 117, 0xff},
    {scene_outline_pixels, 118, 0xe0},
    {scene_outline_pixels, 119, 0xff},
    {scene_outline_pixels, 120, 0xe0},
    {scene_outline_pixels, 121, 0xff},
    {scene_outline_pixels, 122, 0xe0},
    {scene_outline_pixels, 123, 0xff},
    {scene_outline_pixels, 142, 0xe0},
    {scene_outline_pixels, 143, 0xff},
    {scene_outline_pixels, 144, 0xe0},
    {scene_outline_pixels, 145, 0xff},
    {scene_outline_pixels, 146, 0xe0},
    {scene_outline_pixels, 147, 0xff},
    {scene_outline_pixels, 148, 0xe0},
    {scene_outline_pixels, 149, 0xff},
    {scene_outline_pixels, 150, 0xe0},
    {scene_outline_pixels, 151, 0xff},
    {scene_outline_pixels, 152, 0xe0},
    {scene_outline_pixels, 153, 0xff},
    {scene_outline_pixels, 154, 0xe0},
    {scene_outline_pixels, 155, 0xff},
    {scene_outline_middle, 0, 0x00},
    {scene_outline_middle, 1, 0x80},
    {scene_outline_middle, 2, 0x0d},
    {scene_outline_middle, 3, 0x00},
    {scene_outline_middle, 4, 0x00},
    {scene_outline_middle, 5, 0x00},
    {scene_outline_middle, 6, 0xfc},
    {scene_outline_middle, 7, 0xff},
    {scene_outline_middle, 8, 0x00},
    {scene_outline_middle, 9, 0x00},
    {scene_outline_middle, 10, 0x15},
    {scene_outline_middle, 11, 0x00},
    {scene_outline_pixels, 292, 0xff},
    {scene_outline_pixels, 293, 0xff},
    {scene_outline_pixels, 298, 0xff},
    {scene_outline_pixels, 299, 0xff},
    {scene_outline_pixels, 322, 0xff},
    {scene_outline_pixels, 323, 0xff},
    {scene_outline_pixels, 324, 0xff},
    {scene_outline_pixels, 325, 0xff},
    {scene_outline_pixels, 326, 0xff},
    {scene_outline_pixels, 327, 0xff},
    {scene_outline_pixels, 328, 0xff},
    {scene_outline_pixels, 329, 0xff},
    {scene_outline_pixels, 330, 0xff},
    {scene_outline_pixels, 331, 0xff},
    {scene_outline_pixels, 332, 0xff},
    {scene_outline_pixels, 333, 0xff},
    {scene_outline_middle, 0, 0x00},
    {scene_outline_middle, 1, 0x00},
    {scene_outline_middle, 2, 0x14},
    {scene_outline_middle, 3, 0x00},
    {scene_outline_middle, 4, 0x00},
    {scene_outline_middle, 5, 0x00},
    {scene_outline_middle, 6, 0x00},
    {scene_outline_middle, 7, 0x00},
    {scene_outline_middle, 8, 0x00},
    {scene_outline_middle, 9, 0x00},
    {scene_outline_middle, 10, 0x14},
    {scene_outline_middle, 11, 0x00},
    {scene_outline_middle, 0, 0x00},
    {scene_outline_middle, 1, 0x00},
    {scene_outline_middle, 2, 0x11},
    {scene_outline_middle, 3, 0x00},
    {scene_outline_middle, 4, 0x00},
    {scene_outline_middle, 5, 0x00},
    {scene_outline_middle, 6, 0x04},
    {scene_outline_middle, 7, 0x00},
    {scene_outline_middle, 8, 0x00},
    {scene_outline_middle, 9, 0x60},
    {scene_outline_middle, 10, 0x0b},
    {scene_outline_middle, 11, 0x00},
    {scene_outline_pixels, 36, 0xff},
    {scene_outline_pixels, 37, 0xff},
    {scene_outline_pixels, 38, 0xff},
    {scene_outline_pixels, 39, 0xff},
    {scene_outline_pixels, 52, 0xff},
    {scene_outline_pixels, 53, 0xff},
    {scene_outline_pixels, 54, 0xff},
    {scene_outline_pixels, 55, 0xff},
    {scene_outline_pixels, 68, 0xff},
    {scene_outline_pixels, 69, 0xff},
    {scene_outline_pixels, 70, 0xff},
    {scene_outline_pixels, 71, 0xff},
    {scene_outline_pixels, 84, 0xff},
    {scene_outline_pixels, 85, 0xff},
    {scene_outline_pixels, 86, 0xff},
    {scene_outline_pixels, 87, 0xff},
    {scene_outline_pixels, 100, 0xff},
    {scene_outline_pixels, 101, 0xff},
    {scene_outline_pixels, 102, 0xff},
    {scene_outline_pixels, 103, 0xff},
    {scene_outline_pixels, 116, 0xff},
    {scene_outline_pixels, 117, 0xff},
    {scene_outline_pixels, 118, 0xff},
    {scene_outline_pixels, 119, 0xff},
    {scene_outline_pixels, 132, 0xff},
    {scene_outline_pixels, 133, 0xff},
    {scene_outline_pixels, 134, 0xff},
    {scene_outline_pixels, 135, 0xff},
    {scene_outline_pixels, 148, 0xff},
    {scene_outline_pixels, 149, 0xff},
    {scene_outline_pixels, 150, 0xff},
    {scene_outline_pixels, 151, 0xff},
    {scene_outline_pixels, 164, 0xff},
    {scene_outline_pixels, 165, 0xff},
    {scene_outline_pixels, 166, 0xff},
    {scene_outline_pixels, 167, 0xff},
    {scene_outline_pixels, 180, 0xff},
    {scene_outline_pixels, 181, 0xff},
    {scene_outline_pixels, 182, 0xff},
    {scene_outline_pixels, 183, 0xff},
    {scene_outline_pixels, 196, 0xff},
    {scene_outline_pixels, 197, 0xff},
    {scene_outline_pixels, 198, 0xff},
    {scene_outline_pixels, 199, 0xff},
    {scene_outline_pixels, 212, 0xff},
    {scene_outline_pixels, 213, 0xff},
    {scene_outline_pixels, 214, 0xff},
    {scene_outline_pixels, 215, 0xff},
    {scene_outline_pixels, 228, 0xff},
    {scene_outline_pixels, 229, 0xff},
    {scene_outline_pixels, 230, 0xff},
    {scene_outline_pixels, 231, 0xff},
    {scene_outline_pixels, 244, 0xff},
    {scene_outline_pixels, 245, 0xff},
    {scene_outline_pixels, 246, 0xff},
    {scene_outline_pixels, 247, 0xff},
    {scene_outline_pixels, 260, 0xff},
    {scene_outline_pixels, 261, 0xff},
    {scene_outline_pixels, 262, 0xff},
    {scene_outline_pixels, 263, 0xff},
    {scene_outline_pixels, 264, 0xff},
    {scene_outline_pixels, 265, 0xff},
    {scene_outline_pixels, 266, 0xff},
    {scene_outline_pixels, 267, 0xff},
    {scene_outline_pixels, 268, 0xff},
    {scene_outline_pixels, 269, 0xff},
    {scene_outline_pixels, 270, 0xff},
    {scene_outline_pixels, 271, 0xff},
    {scene_outline_pixels, 272, 0xff},
    {scene_outline_pixels, 273, 0xff},
    {scene_outline_pixels, 274, 0xff},
    {scene_outline_pixels, 275, 0xff},
    {scene_outline_pixels, 276, 0xff},
    {scene_outline_pixels, 277, 0xff},
    {scene_outline_pixels, 278, 0xff},
    {scene_outline_pixels, 279, 0xff},
    {scene_outline_pixels, 292, 0xff},
    {scene_outline_pixels, 293, 0xff},
    {scene_outline_pixels, 294, 0xff},
    {scene_outline_pixels, 295, 0xff},
    {scene_outline_pixels, 296, 0xff},
    {scene_outline_pixels, 297, 0xff},
    {scene_outline_pixels, 298, 0xff},
    {scene_outline_pixels, 299, 0xff},
    {scene_outline_pixels, 300, 0xff},
    {scene_outline_pixels, 301, 0xff},
    {scene_outline_pixels, 302, 0xff},
    {scene_outline_pixels, 303, 0xff},
    {scene_outline_pixels, 304, 0xff},
    {scene_outline_pixels, 305, 0xff},
    {scene_outline_pixels, 306, 0xff},
    {scene_outline_pixels, 307, 0xff},
    {scene_outline_pixels, 308, 0xff},
    {scene_outline_pixels, 309, 0xff},
    {scene_outline_pixels, 310, 0xff},
    {scene_outline_pixels, 311, 0xff},
    {scene_outline_middle, 0, 0x00},
    {scene_outline_middle, 1, 0x00},
    {scene_outline_middle, 2, 0x0f},
    {scene_outline_middle, 3, 0x00},
    {scene_outline_middle, 4, 0x00},
    {scene_outline_middle, 5, 0x00},
    {scene_outline_middle, 6, 0x00},
    {scene_outline_middle, 7, 0x00},
    {scene_outline_middle, 8, 0x00},
    {scene_outline_middle, 9, 0x80},
    {scene_outline_middle, 10, 0x08},
    {scene_outline_middle, 11, 0x00},
    {scene_outline_pixels, 104, 0xe0},
    {scene_outline_pixels, 105, 0xff},
    {scene_outline_pixels, 106, 0xe0},
    {scene_outline_pixels, 107, 0xff},
    {scene_outline_pixels, 108, 0xe0},
    {scene_outline_pixels, 109, 0xff},
    {scene_outline_pixels, 136, 0xe0},
    {scene_outline_pixels, 137, 0xff},
    {scene_outline_pixels, 138, 0xe0},
    {scene_outline_pixels, 139, 0xff},
    {scene_outline_pixels, 140, 0xe0},
    {scene_outline_pixels, 141, 0xff},
};
enum SceneOutlineCalled : uint8_t { scene_outline_calls_visible, scene_outline_calls_holder, scene_outline_calls_acquire, scene_outline_calls_leave };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SceneOutlineCall {
    SceneOutlineCalled called{};
    uint8_t argument_count{};
    SceneOutlineRef arguments[1]{};
    SceneOutlineRef result{};
};
inline constexpr SceneOutlineCall scene_outline_calls[] = {
    {scene_outline_calls_visible, 1, {{scene_outline_order, 54}}, {-1, 1}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_acquire, 1, {{scene_outline_holder, 0}}, {scene_outline_backend, 0}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_leave, 1, {{scene_outline_holder, 0}}, {-1, 0}},
    {scene_outline_calls_visible, 1, {{scene_outline_order, 54}}, {-1, 1}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_acquire, 1, {{scene_outline_holder, 0}}, {scene_outline_backend, 0}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_leave, 1, {{scene_outline_holder, 0}}, {-1, 0}},
    {scene_outline_calls_visible, 1, {{scene_outline_order, 54}}, {-1, 1}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_acquire, 1, {{scene_outline_holder, 0}}, {scene_outline_backend, 0}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_leave, 1, {{scene_outline_holder, 0}}, {-1, 0}},
    {scene_outline_calls_visible, 1, {{scene_outline_order, 54}}, {-1, 1}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_acquire, 1, {{scene_outline_holder, 0}}, {scene_outline_backend, 0}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_leave, 1, {{scene_outline_holder, 0}}, {-1, 0}},
    {scene_outline_calls_visible, 1, {{scene_outline_order, 54}}, {-1, 1}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_acquire, 1, {{scene_outline_holder, 0}}, {scene_outline_backend, 0}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_leave, 1, {{scene_outline_holder, 0}}, {-1, 0}},
    {scene_outline_calls_visible, 1, {{scene_outline_order, 54}}, {-1, 1}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_acquire, 1, {{scene_outline_holder, 0}}, {scene_outline_backend, 0}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_leave, 1, {{scene_outline_holder, 0}}, {-1, 0}},
    {scene_outline_calls_visible, 1, {{scene_outline_order, 54}}, {-1, 1}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_acquire, 1, {{scene_outline_holder, 0}}, {scene_outline_backend, 0}},
    {scene_outline_calls_holder, 0, {}, {scene_outline_holder, 0}},
    {scene_outline_calls_leave, 1, {{scene_outline_holder, 0}}, {-1, 0}},
};
// End of reference cases wvkspmrxns.
// clang-format on

constexpr int32_t columns = 16;
constexpr int32_t rows = 12;
constexpr uint16_t backdrop = 0xa5a5;

/// A device over a small frame, and the pixels the program left in one.
struct Device {
    present::surface::Frame frame{columns, rows};
    core::ImageBuffers buffers{};
    core::TextureCounts counts{};
    KingdomsSoftwareBackend record{};
    core::SoftwareBackend backend{record, frame, buffers, counts};
    scene::KingdomsFrame draws{};
    std::array<uint8_t, columns * rows * 2> expected{};

    explicit Device(const int32_t (&bounds)[4]) {
        std::fill_n(frame.pixels(), frame.pixel_count(), backdrop);
        expected.fill(static_cast<uint8_t>(backdrop));
        frame.set_clip(bounds[0], bounds[1], bounds[2], bounds[3]);
        draws.view.clip = {bounds[0], bounds[1], bounds[2], bounds[3]};
    }

    bool matches() const {
        return std::memcmp(frame.pixels(), expected.data(), expected.size()) == 0;
    }

    /// Nothing reaches the frame until it is replayed, and then only once.
    void check() {
        OA_CHECK(
            std::all_of(frame.pixels(), frame.pixels() + frame.pixel_count(), [](uint16_t sample) {
                return sample == backdrop;
            })
        );
        scene::ReplayMark mark{};
        scene::replay_pending(draws, mark, backend, {});
        OA_CHECK(matches());
        OA_CHECK(mark.draws == draws.draws.size());
        frame.pixels()[0] = 0x1357;
        scene::replay_pending(draws, mark, backend, {});
        OA_CHECK(frame.pixels()[0] == 0x1357);
    }
};

void check_samples() {
    for (uint32_t sample = 0; sample < 0x8000; ++sample) {
        const auto shown = scene::widen_sample(static_cast<uint16_t>(sample));
        OA_CHECK(shown == scene::widen_sample(static_cast<uint16_t>(sample | 0x8000)));
        OA_CHECK(scene::pack_colour(shown, false) == sample);
        OA_CHECK(scene::pack_colour(shown, true) == (sample | 0x8000));
    }
}

void check_batches() {
    for (const auto& c : scene_batch_cases) {
        Device device(c.self_bounds);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = scene_batch_changes[c.first_change + i];
            OA_CHECK(change.buffer == scene_batch_frame);
            device.expected.at(change.offset) = change.value;
        }
        std::array<core::HandlerVertex, 6> vertices{};
        static_assert(sizeof(vertices) == sizeof(c.vertices_records));
        std::memcpy(vertices.data(), c.vertices_records, sizeof(vertices));
        scene::record_lines(
            device.draws, c.mode, std::span(vertices).first(static_cast<std::size_t>(c.count))
        );
        device.check();
    }
}

/// The game's selection box, from its order to the frame.
void check_outlines() {
    for (const auto& c : scene_outline_cases) {
        Device device(c.backend_bounds);
        sim::map::CellPoint middle{};
        sim::map::CellPoint expected_middle{};
        auto middle_bytes = std::as_writable_bytes(std::span(&expected_middle, 1));
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = scene_outline_changes[c.first_change + i];
            if (change.buffer == scene_outline_middle)
                middle_bytes[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == scene_outline_pixels);
                device.expected.at(change.offset) = change.value;
            }
        }
        view::OrderFrame origin{};
        origin.x = c.view_x;
        origin.z = c.view_z;
        sim::orders::KingdomsOrder order{};
        order.span_a = c.order_points[0];
        order.span_b = c.order_points[1];
        order.span_c = c.order_points[2];
        order.span_d = c.order_points[3];
        order.span_e = c.order_points[4];
        order.span_f = c.order_points[5];

        struct Run {
            Device& device;
            KingdomsUnit owner{};
            KingdomsDrawHolder holder{};
            int32_t width{};
            int32_t height{};
            std::vector<SceneOutlineCalled> calls{};
        } run{device};

        run.owner.flags = c.owner_flags;
        run.width = c.game_width;
        run.height = c.game_height;
        view::OutlineHooks hooks{};
        hooks.context = hooks.draw.context = &run;
        hooks.visible = [](void* context, const sim::map::CellPoint&) {
            static_cast<Run*>(context)->calls.push_back(scene_outline_calls_visible);
            return int32_t{1};
        };
        hooks.unit = [](void* context, oa_ref32) -> const KingdomsUnit& {
            return static_cast<Run*>(context)->owner;
        };
        hooks.outcode = [](void* context, int32_t x, int32_t y) {
            const auto& r = *static_cast<Run*>(context);
            return view::render_screen_outcode(x, y, r.width, r.height);
        };
        hooks.draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& r = *static_cast<Run*>(context);
            r.calls.push_back(scene_outline_calls_holder);
            return r.holder;
        };
        hooks.draw.acquire = [](void* context, KingdomsDrawHolder&) {
            static_cast<Run*>(context)->calls.push_back(scene_outline_calls_acquire);
            return oa_ref32{1};
        };
        hooks.draw.leave = [](void* context, KingdomsDrawHolder&) {
            static_cast<Run*>(context)->calls.push_back(scene_outline_calls_leave);
        };
        hooks.state = [](void*, oa_ref32, uint32_t, uint32_t) {};
        hooks.submit = [](void* context,
                          oa_ref32,
                          uint32_t primitive,
                          std::span<const core::HandlerVertex> vertices) {
            scene::record_lines(
                static_cast<Run*>(context)->device.draws, static_cast<int32_t>(primitive), vertices
            );
        };
        view::render_draw_clipped_beam(origin, order, middle, c.game_width, c.game_height, hooks);
        OA_CHECK(std::memcmp(&middle, &expected_middle, sizeof(middle)) == 0);
        const auto calls = std::span(scene_outline_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(std::ranges::equal(run.calls, calls, {}, {}, &SceneOutlineCall::called));
        device.check();
    }
}

/// The profile's rules that need no palette.
void check_rules() {
    using oa::present::PictureUse;
    scene::KingdomsRenderProfile profile;
    const auto& rules = profile.rules;
    OA_CHECK(rules.model.shading == oa::present::ModelShading::face_ambient);
    OA_CHECK(rules.model.ambient == 5 && rules.model.light_scale == 19.0f);
    OA_CHECK(rules.team_sequence(rules.context, "", "ARALOGOS", 10));
    OA_CHECK(!rules.team_sequence(rules.context, "", "ARALOGOS", 9));
    OA_CHECK(!rules.team_sequence(rules.context, "logos", "stone", 10));
    OA_CHECK(rules.colours(rules.context, PictureUse::feature, 0).palette.empty());
    OA_CHECK(rules.colours(rules.context, PictureUse::unit, 255).palette.empty());
    OA_CHECK(!rules.minimap && !rules.terrain);
}

} // namespace

int main() {
    check_samples();
    check_batches();
    check_outlines();
    check_rules();
    return oa::test::check_exit_status();
}
