// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Points, lines, rings, bolts and pictures through the record and back onto
// the 16-bit device, and what the record keeps for a backend that draws on a
// card.
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/render_core_03.hpp"
#include "oa/kingdoms/present/effects.hpp"
#include "oa/kingdoms/present/scene.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/visibility.hpp"
#include "oa/present/drawing/rle.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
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

using Batch = std::array<core::HandlerVertex, 6>;

/// Gives a device the pixels the program left for a batch, and returns the batch.
Batch load_batch(const SceneBatchCase& c, Device& device) {
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = scene_batch_changes[c.first_change + i];
        OA_CHECK(change.buffer == scene_batch_frame);
        device.expected.at(change.offset) = change.value;
    }
    Batch vertices{};
    static_assert(sizeof(vertices) == sizeof(c.vertices_records));
    std::memcpy(vertices.data(), c.vertices_records, sizeof(vertices));
    return vertices;
}

void check_batches() {
    for (const auto& c : scene_batch_cases) {
        Device device(c.self_bounds);
        const auto vertices = load_batch(c, device);
        // Each vertex is given a place of its own in the world: its number in
        // the batch as whole map pixels, over a fraction.
        std::array<KingdomsPoint, 6> places{};
        for (int32_t i = 0; i < 6; ++i)
            places[static_cast<std::size_t>(i)] = {
                (i << 16) | 0x1234, (i + 40) << 16, (i + 80) << 16
            };
        const auto batch = std::span(vertices).first(static_cast<std::size_t>(c.count));
        scene::record_lines(device.draws, c.mode, batch, places);
        device.check();
        // A point the program drew has its square, and beside it the place
        // its vertex was given. The program drew no point of another batch.
        const auto& squares = device.draws.squares;
        const auto& particles = device.draws.spatial_particles;
        constexpr int32_t points = 1;
        OA_CHECK(particles.size() == squares.size());
        OA_CHECK(c.mode == points || squares.empty());
        OA_CHECK(squares.empty() == (c.mode != points || c.change_count == 0));
        if (c.mode == points) {
            // A drop covers every earlier blend at just the pixel it writes.
            scene::BlendMap mixes(columns, rows);
            for (auto& pixel : mixes.pixels)
                pixel.half = 1;
            scene::replay_draws(
                device.draws, 0, device.draws.draws.size(), device.backend, {}, &mixes
            );
            std::vector<bool> written(mixes.pixels.size());
            for (uint32_t i = 0; i < c.change_count; ++i)
                written[scene_batch_changes[c.first_change + i].offset / sizeof(uint16_t)] = true;
            for (std::size_t i = 0; i < mixes.pixels.size(); ++i)
                OA_CHECK(mixes.pixels[i].half == (written[i] ? 0 : 1));
        }
        int32_t last = -1;
        for (std::size_t i = 0; i < squares.size() && i < particles.size(); ++i) {
            const auto& place = particles[i].position;
            const auto vertex = place.x >> 16;
            OA_CHECK(vertex > last && vertex < c.count);
            if (vertex <= last || vertex >= c.count)
                break;
            last = vertex;
            OA_CHECK(place.x == ((vertex << 16) | 0x1234));
            OA_CHECK(place.y == (vertex + 40) << 16 && place.z == (vertex + 80) << 16);
            const auto& from = batch[static_cast<std::size_t>(vertex)];
            OA_CHECK(squares[i].left == static_cast<int32_t>(from.x));
            OA_CHECK(squares[i].top == static_cast<int32_t>(from.y));
            OA_CHECK(squares[i].right == squares[i].left + 1);
            OA_CHECK(squares[i].bottom == squares[i].top + 1);
            OA_CHECK(particles[i].color == squares[i].color);
            OA_CHECK(particles[i].marked && squares[i].marked && !particles[i].emissive);
        }
        // A point nobody placed lies on the map's floor under its pixel, and
        // an emptied frame keeps no place of the frame before.
        scene::clear_frame(device.draws);
        OA_CHECK(device.draws.spatial_particles.empty());
        device.draws.view.camera_x = 100;
        device.draws.view.camera_y = 200;
        scene::record_lines(device.draws, c.mode, batch);
        OA_CHECK(device.draws.spatial_particles.size() == squares.size());
        for (std::size_t i = 0; i < squares.size() && i < particles.size(); ++i) {
            const auto& place = particles[i].position;
            OA_CHECK(place.x == (squares[i].left + 100) << 16 && place.y == 0);
            OA_CHECK(place.z == (squares[i].top + 200) << 16);
        }
    }
}

/// Tells whether every draw of a frame is of one kind.
bool all_of_kind(const scene::KingdomsFrame& frame, oa::present::scene::DrawKind kind) {
    return std::ranges::all_of(frame.draws, [&](const auto& draw) { return draw.kind == kind; });
}

/// The program's batches of lines, recorded as rings: the device draws the
/// same pixels from the rings as the program drew from the batch.
void check_rings() {
    constexpr int32_t pairs = 2;
    constexpr int32_t strip = 3;
    std::size_t rings = 0;
    for (const auto& c : scene_batch_cases) {
        Device device(c.self_bounds);
        const auto vertices = load_batch(c, device);
        const auto count = static_cast<std::size_t>(c.count);
        const bool lines = c.mode == pairs || c.mode == strip;
        device.draws.view.camera_x = 100;
        device.draws.view.camera_y = 200;
        OA_CHECK(
            scene::record_ring(device.draws, c.mode, std::span(vertices).first(count)) == lines
        );
        if (!lines) {
            OA_CHECK(device.draws.draws.empty() && device.draws.path_points.empty());
            continue;
        }
        const auto& frame = device.draws;
        OA_CHECK(all_of_kind(frame, oa::present::scene::DrawKind::ring));
        OA_CHECK(frame.draws.size() == frame.rings.size() && frame.lines.empty());
        // A pair is a line, and so is every step of a strip.
        const auto drawn = c.mode == pairs ? count / 2 : count - 1;
        OA_CHECK(frame.path_points.size() == drawn * 2);
        std::size_t named = 0;
        for (const auto& ring : frame.rings) {
            OA_CHECK(ring.first == named && ring.count >= 2 && ring.count % 2 == 0);
            named += ring.count;
        }
        OA_CHECK(named == frame.path_points.size());
        // A line's two points are its two vertices, each on the map's floor
        // under its pixel.
        for (std::size_t i = 0; i < frame.path_points.size(); ++i) {
            const auto& from = vertices[c.mode == pairs ? i : (i + 1) / 2];
            const auto& point = frame.path_points[i];
            OA_CHECK(point.place.x == static_cast<int32_t>(from.x));
            OA_CHECK(point.place.y == static_cast<int32_t>(from.y));
            OA_CHECK(point.world.x == (point.place.x + 100) << 16 && point.world.y == 0);
            OA_CHECK(point.world.z == (point.place.y + 200) << 16);
        }
        rings += frame.rings.size();
        device.check();
        // For a comparison of renderers a ring's pixels are a line's: the
        // ones the program wrote, and no other.
        scene::BlendMap mixes(columns, rows);
        scene::replay_draws(frame, 0, frame.draws.size(), device.backend, {}, &mixes);
        std::vector<bool> written(mixes.pixels.size());
        for (uint32_t i = 0; i < c.change_count; ++i)
            written[scene_batch_changes[c.first_change + i].offset / sizeof(uint16_t)] = true;
        for (std::size_t i = 0; i < mixes.pixels.size(); ++i)
            OA_CHECK(mixes.pixels[i].line == written[i]);
        scene::clear_frame(device.draws);
        OA_CHECK(frame.rings.empty() && frame.path_points.empty());
    }
    OA_CHECK(rings != 0);
}

// Three colours of the recorded batches, and the samples the program wrote for them.
constexpr uint32_t bolt_inner = 0xffffffff;
constexpr uint32_t bolt_middle = 0xff00ff00;
constexpr uint32_t bolt_outer = 0xff12f7a9;
constexpr uint16_t bolt_inner_sample = 0xffff;
constexpr uint16_t bolt_middle_sample = 0x83e0;
constexpr uint16_t bolt_outer_sample = 0x8bd5;
constexpr int32_t bolt_passes = 2;

/// The game's lightning between two places of a small frame: its batches go
/// to the device as they are, or into the record as steps of a bolt.
struct BoltRun {
    static constexpr int32_t bounds[4]{3, 2, 13, 10};
    Device device{bounds};
    bool recorded{};
    KingdomsDrawHolder holder{};
    std::vector<core::HandlerVertex> first_batch{};
    std::size_t batches{};
    /// The batches that do not start where the batch before them ended.
    std::size_t starts{};
    core::HandlerVertex last_end{};

    /// Draws the bolts.
    /// @param from_x the first end's column; the bolt runs to column 14 from row 9 to row 3
    void draw(int32_t from_x) {
        const auto game = std::make_unique<KingdomsGame>();
        uint32_t seed = 7;
        sim::combat::ShotEnv match{};
        match.game = game.get();
        match.random_state = &seed;
        present::effects::LightningDraw bolt{match};
        std::array<core::PicturePoint, 32> points{};
        bolt.points = points;
        bolt.clip = {0, 0, columns - 1, rows - 1};
        bolt.width = columns;
        bolt.height = rows;
        auto& lines = bolt.lines;
        lines.context = lines.draw.context = this;
        lines.draw.holder = [](void* context) -> KingdomsDrawHolder& {
            return static_cast<BoltRun*>(context)->holder;
        };
        lines.draw.acquire = [](void*, KingdomsDrawHolder&) { return oa_ref32{1}; };
        lines.draw.leave = [](void*, KingdomsDrawHolder&) {};
        lines.draw.set_state = [](void*, oa_ref32, int32_t) {};
        lines.state = [](void*, oa_ref32, uint32_t, uint32_t) {};
        lines.submit = [](void* context,
                          oa_ref32,
                          uint32_t primitive,
                          std::span<const core::HandlerVertex> vertices) {
            auto& run = *static_cast<BoltRun*>(context);
            OA_CHECK(primitive == 2 && vertices.size() == 10);
            if (vertices.size() != 10)
                return;
            const auto& from = vertices[0];
            if (!run.batches || from.x != run.last_end.x || from.y != run.last_end.y)
                ++run.starts;
            if (!run.batches++)
                run.first_batch.assign(vertices.begin(), vertices.end());
            run.last_end = vertices[1];
            if (run.recorded)
                OA_CHECK(scene::record_bolt_step(run.device.draws, 2, vertices));
            else
                run.device.backend.draw_batch(
                    static_cast<int32_t>(primitive), vertices, static_cast<int32_t>(vertices.size())
                );
        };
        bolt.hooks.subdivide = [](void*,
                                  std::span<core::PicturePoint> path,
                                  int32_t low,
                                  int32_t high,
                                  int32_t amplitude,
                                  uint32_t& stream) {
            present::effects::render_subdivide_lightning(path, low, high, amplitude, stream);
        };
        constexpr int32_t jagginess = 3;
        constexpr int32_t unit = 65536;
        present::effects::render_draw_lightning(
            {from_x * unit, 0, 9 * unit},
            {14 * unit, 0, 3 * unit},
            {bolt_passes, jagginess, bolt_inner, bolt_middle, bolt_outer},
            bolt
        );
    }
};

/// The game's lightning, recorded as bolts: the device draws the same pixels
/// from the bolts as it drew from the game's own batches.
void check_bolts() {
    // The second bolt starts left of the frame, so the device clips it.
    for (const int32_t from_x : {1, -4}) {
        BoltRun direct;
        direct.draw(from_x);
        BoltRun through;
        through.recorded = true;
        through.draw(from_x);
        OA_CHECK(through.batches == direct.batches && direct.batches != 0);
        std::memcpy(
            through.device.expected.data(),
            direct.device.frame.pixels(),
            through.device.expected.size()
        );
        OA_CHECK(!direct.device.matches());

        const auto& frame = through.device.draws;
        OA_CHECK(all_of_kind(frame, oa::present::scene::DrawKind::bolt));
        OA_CHECK(frame.lines.empty() && frame.rings.empty());
        // A step that goes on from the step before it adds one point to its bolt.
        OA_CHECK(direct.starts >= static_cast<std::size_t>(bolt_passes));
        OA_CHECK(direct.starts < direct.batches);
        OA_CHECK(frame.bolts.size() == direct.starts);
        OA_CHECK(frame.path_points.size() == direct.batches + direct.starts);
        std::size_t named = 0;
        for (const auto& bolt : frame.bolts) {
            OA_CHECK(bolt.first == named && bolt.count >= 2);
            named += bolt.count;
            OA_CHECK(bolt.marked);
            OA_CHECK(scene::pack_colour(bolt.inner, bolt.marked) == bolt_inner_sample);
            OA_CHECK(scene::pack_colour(bolt.middle, bolt.marked) == bolt_middle_sample);
            OA_CHECK(scene::pack_colour(bolt.outer, bolt.marked) == bolt_outer_sample);
        }
        OA_CHECK(named == frame.path_points.size());
        through.device.check();
        // For a comparison of renderers a bolt's pixels are a line's: the
        // ones the device drew from the game's batches, and no other.
        scene::BlendMap mixes(columns, rows);
        scene::replay_draws(frame, 0, frame.draws.size(), through.device.backend, {}, &mixes);
        for (std::size_t i = 0; i < mixes.pixels.size(); ++i)
            OA_CHECK(mixes.pixels[i].line == (direct.device.frame.pixels()[i] != backdrop));

        // A batch that is not a step of a bolt is refused, and the frame stays as it was.
        scene::KingdomsFrame other{};
        auto batch = direct.first_batch;
        OA_CHECK(batch.size() == 10);
        OA_CHECK(!scene::record_bolt_step(other, 2, std::span(batch).first(6)));
        OA_CHECK(!scene::record_bolt_step(other, 3, batch));
        batch[2].x += 1;
        batch[2].y += 1;
        OA_CHECK(!scene::record_bolt_step(other, 2, batch));
        OA_CHECK(other.draws.empty() && other.path_points.empty() && other.bolts.empty());
        OA_CHECK(scene::record_bolt_step(other, 2, direct.first_batch));
        OA_CHECK(other.bolts.size() == 1 && other.path_points.size() == 2);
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
            std::vector<SceneOutlineCalled> calls{};
        } run{device};

        run.owner.flags = c.owner_flags;
        view::OutlineHooks hooks{};
        hooks.context = hooks.draw.context = &run;
        hooks.visible = [](void* context, const sim::map::CellPoint&) {
            static_cast<Run*>(context)->calls.push_back(scene_outline_calls_visible);
            return int32_t{1};
        };
        hooks.unit = [](void* context, oa_ref32) -> const KingdomsUnit& {
            return static_cast<Run*>(context)->owner;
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

    // What a card needs to draw as the device does.
    OA_CHECK(rules.model.image_key == uint8_t{9});
    OA_CHECK(rules.model.textured_triangles && rules.model.texture_inset == 0);
    OA_CHECK(rules.model.faced_by_first_corners);
    OA_CHECK(rules.model.unlit_texture_tie == oa::present::TextureTie::first);
    OA_CHECK(rules.fog.explored == oa::present::ExploredLook::darkened);
    OA_CHECK(rules.blend_steps == 32);
    OA_CHECK(rules.widen_sample && rules.widen_sample(0x7fff) == scene::widen_sample(0x7fff));
    // The device mixes a tile hidden all round half and half, and a corner
    // beside other ground by its colour's own weight.
    OA_CHECK(rules.fog.darkness == 0x80);
    OA_CHECK(rules.fog.corner_darkness == sim::visibility::shroud_explored >> 24);
    // The sets of the units, of the map's models and of what the sides build.
    OA_CHECK(profile.units.size() == 2 * OA_KINGDOMS_SIDE_SLOT_COUNT + 1);
    OA_CHECK(scene::build_colour_set(0) == scene::feature_colour_set + 1);
}

/// The fog's tiles cover the frame as the game's own rectangles do.
void check_shroud() {
    namespace vis = sim::visibility;
    using namespace oa::present::scene;

    struct Shown {
        std::array<vis::ShroudCorner, 4> corners{};
    };

    struct Walk {
        scene::KingdomsFrame frame{};
        KingdomsSoftwareBackend record{};
        std::vector<Shown> quads{};
    };

    vis::ShroudDevice device{};
    device.manager = [](void* context) -> void* { return context; };
    device.lock = [](void*, void* manager) -> void* { return manager; };
    device.unlock = [](void*, void*) {};
    device.set_primitive = [](void*, void*, int32_t) {};
    device.draw = [](void* context, void*, uint32_t, const vis::ShroudCorner* corners) {
        auto& walk = *static_cast<Walk*>(context);
        core::HandlerQuad quad{};
        static_assert(sizeof(quad) == 4 * sizeof(vis::ShroudCorner));
        std::memcpy(quad.data(), corners, sizeof(quad));
        std::copy_n(corners, 4, walk.quads.emplace_back().corners.begin());
        scene::record_shroud(walk.frame, quad, walk.record);
    };

    constexpr int32_t cells = 24;
    constexpr int32_t cell_pixels = vis::shroud_cell_pixels;
    constexpr int32_t view_width = 200;
    constexpr int32_t view_height = 168;
    std::mt19937 random(28); // NOLINT(cert-msc32-c,cert-msc51-cpp): the same grids every run
    const auto pick = [&](int32_t count) {
        return static_cast<int32_t>(random() % static_cast<uint32_t>(count));
    };
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = game->map_tiles_y = 2 * cells;
    game->map_x = std::bit_cast<float>(view_width);
    game->map_y = std::bit_cast<float>(view_height);
    KingdomsPlayer seat{};
    seat.los_pitch = cells;
    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    int32_t wide_left = 0;
    int32_t wide_top = 0;
    int32_t faded = 0;
    constexpr int32_t rounds = 1600;
    for (int32_t round = 0; round < rounds; ++round) {
        // Patches of ground never seen, seen before and in view.
        std::vector<uint16_t> seen(std::size_t{cells} * cells, 1);
        std::vector<uint8_t> watched(seen.size(), 1);
        for (int32_t patch = pick(9); patch >= 0; --patch) {
            const int32_t left = pick(cells);
            const int32_t upper = pick(cells);
            const bool black = pick(2) != 0;
            for (int32_t z = upper; z < std::min(upper + 1 + pick(6), cells); ++z)
                for (int32_t x = left; x < std::min(left + 1 + pick(8), cells); ++x) {
                    const auto at = static_cast<std::size_t>(z * cells + x);
                    seen[at] = black ? 0 : 1;
                    watched[at] = 0;
                }
        }
        // Every third view lies on the map's north-west corner or an edge by it.
        const bool west = round % 3 == 0;
        const bool north = round % 3 == 0 || round % 3 == 1;
        game->view_x = west ? pick(20) : pick(cells * cell_pixels - 2 * view_width);
        const int32_t row = north ? pick(20) : pick(cells * cell_pixels - 2 * view_height);
        game->view_y = row - 0x40; // the walk counts its rows from 64 pixels above
        Walk walk;
        walk.frame.view.width = view_width;
        walk.frame.view.height = view_height;
        walk.frame.view.camera_x = game->view_x;
        walk.frame.view.camera_y = row;
        walk.frame.draws.resize(3);
        device.context = &walk;
        vis::draw_shroud_cells(*game, settings, seat, seen.data(), watched.data(), {}, device);
        const auto& fog = walk.frame.fog;
        OA_CHECK(walk.frame.shroud.size() == walk.quads.size());
        if (walk.quads.empty()) {
            OA_CHECK(fog.tiles.empty());
            continue;
        }
        OA_CHECK(walk.frame.fog_start == 3);
        OA_CHECK(fog.tiles.size() == static_cast<std::size_t>(fog.width * fog.height));
        wide_left += fog.wide_left;
        wide_top += fog.wide_top;
        for (int32_t y = 0; y < view_height; y += 3)
            for (int32_t x = 0; x < view_width; x += 3) {
                const auto shown = std::ranges::find_if(walk.quads, [&](const Shown& quad) {
                    return quad.corners[0].x <= static_cast<float>(x) &&
                           static_cast<float>(x) < quad.corners[2].x &&
                           quad.corners[0].y <= static_cast<float>(y) &&
                           static_cast<float>(y) < quad.corners[2].y;
                });
                int32_t column = (x - fog.offset_x + cell_pixels) / cell_pixels - 1;
                int32_t line = (y - fog.offset_z + cell_pixels) / cell_pixels - 1;
                column = std::max(column, fog.wide_left ? 0 : column);
                line = std::max(line, fog.wide_top ? 0 : line);
                OA_CHECK(column >= 0 && line >= 0 && column < fog.width && line < fog.height);
                if (column < 0 || line < 0 || column >= fog.width || line >= fog.height)
                    return;
                const auto tile = fog.at(column, line);
                if (shown == walk.quads.end()) {
                    OA_CHECK(!tile.unmapped && !tile.unseen);
                    continue;
                }
                constexpr std::array<uint8_t, 4> corners{
                    fog_corner_top_left,
                    fog_corner_top_right,
                    fog_corner_bottom_right,
                    fog_corner_bottom_left
                };
                for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                    const auto colour = shown->corners[corner].color;
                    OA_CHECK(
                        ((tile.unmapped & corners[corner]) != 0) == (colour == vis::shroud_unseen)
                    );
                    OA_CHECK(
                        ((tile.unseen & corners[corner]) != 0) == (colour == vis::shroud_explored)
                    );
                }
                if (tile.unmapped == fog_mask_full || tile.unseen == fog_mask_full)
                    continue;
                ++faded;
                // A tile that fades spans just what the game's rectangle spans.
                const auto left =
                    fog.offset_x + (column - (fog.wide_left && column == 0 ? 1 : 0)) * cell_pixels;
                const auto upper =
                    fog.offset_z + (line - (fog.wide_top && line == 0 ? 1 : 0)) * cell_pixels;
                OA_CHECK(shown->corners[0].x == static_cast<float>(left));
                OA_CHECK(shown->corners[0].y == static_cast<float>(upper));
                const auto cell = static_cast<std::size_t>(
                    (fog.first_cell_z + line) * cells + fog.first_cell_x + column
                );
                OA_CHECK((seen[cell] == 0) == ((tile.unmapped & fog_corner_top_left) != 0));
            }
    }
    // The rounds reach the tiles that stretch, and the ones that fade across.
    OA_CHECK(wide_left > 20 && wide_top > 50 && faded > 100000);
}

/// A small picture of the match's, its rows further apart than it is wide.
struct SmallPicture {
    std::array<uint8_t, 15> pixels{7, 9, 9, 3, 0xee, 9, 9, 9, 9, 0xee, 1, 2, 9, 9, 0xee};

    [[nodiscard]] scene::LayerPicture layer(int32_t scale) const {
        return {pixels, 5, 4, 3, 1, -2, 9, scale};
    }

    [[nodiscard]] uint8_t at(int32_t x, int32_t y, int32_t scale) const {
        return pixels[static_cast<std::size_t>(y / scale * 5 + x / scale)];
    }
};

/// A unit's shadow keeps its place under the unit, and its rows decode to the
/// picture they were made from.
void check_shadows() {
    const SmallPicture small;
    for (const int32_t scale : {1, 2}) {
        scene::KingdomsFrame frame;
        const auto place = scene::record_shadow(frame, small.layer(scale), 41, uint8_t{90});
        OA_CHECK(scene::record_shadow(frame, small.layer(scale), 12, {}) == place + 1);
        scene::MeshRequest request{};
        request.id = 77;
        const auto drawn = scene::record_mesh(frame, request, 0, place);
        OA_CHECK(drawn == place && frame.meshes.size() == 2 && frame.meshes[place].id == 77);
        using oa::present::scene::DrawKind;
        OA_CHECK(frame.draws.size() == 3);
        OA_CHECK(frame.draws[0].kind == DrawKind::model_shadow && frame.draws[0].index == place);
        OA_CHECK(frame.draws[2].kind == DrawKind::model && frame.draws[2].index == place);
        const auto& shadow = frame.meshes[place].shadow;
        OA_CHECK(shadow.placed && shadow.ground == 41 && shadow.opacity == uint8_t{90});
        OA_CHECK(!frame.meshes[place + 1].shadow.opacity);
        const auto& picture = shadow.picture;
        OA_CHECK(picture.width == 4 * scale && picture.height == 3 * scale);
        OA_CHECK(picture.origin_x == scale && picture.origin_y == -2 * scale);

        struct Rect {
            int32_t x1{}, y1{}, x2{}, y2{};
        };

        const Rect all{0, 0, picture.width - 1, picture.height - 1};
        std::vector<uint8_t> pixels(static_cast<std::size_t>(picture.width * picture.height), 9);
        OA_CHECK(
            oa::present::drawing::decode_rle_rows(
                pixels.data(), picture.width, all, picture.rows, all
            )
        );
        for (int32_t y = 0; y < picture.height; ++y)
            for (int32_t x = 0; x < picture.width; ++x)
                OA_CHECK(
                    pixels[static_cast<std::size_t>(y * picture.width + x)] == small.at(x, y, scale)
                );
    }
}

/// The glow over what a side builds is a picture of its own, which the device
/// does not draw.
void check_shimmers() {
    SmallPicture small;
    scene::KingdomsFrame frame;
    const KingdomsPoint unit{3 << 16, 4 << 16, 5 << 16};
    scene::record_shimmer(frame, small.layer(2), {30, 40}, unit, 200, 12);
    scene::record_shimmer(frame, small.layer(2), {31, 40}, unit, 100, 12);
    small.pixels[0] = 8;
    scene::record_shimmer(frame, small.layer(2), {30, 40}, unit, 200, 12);
    OA_CHECK(frame.sprites.size() == 3 && frame.shimmers.size() == 3 && frame.labels.empty());
    const auto& glow = frame.sprites.front();
    OA_CHECK(glow.grounded && !glow.surface_effect);
    OA_CHECK(glow.opacity == uint8_t{200} && glow.colour_set == 12);
    OA_CHECK(glow.place.x == 30 && glow.place.y == 40);
    OA_CHECK(glow.world_position && glow.world_position->z == 5 << 16);
    OA_CHECK(glow.frame && glow.frame->width == 8 && glow.frame->height == 6);
    // One number for one picture, however often it is made, and another for another.
    OA_CHECK(glow.key == frame.sprites[1].key && glow.key != frame.sprites[2].key);
    if (glow.frame)
        for (int32_t y = 0; y < 6; ++y)
            for (int32_t x = 0; x < 8; ++x) {
                const auto at = static_cast<std::size_t>(y * 8 + x);
                const auto index = x < 2 && y < 2 ? uint8_t{7} : small.at(x, y, 2);
                OA_CHECK(glow.frame->pixels[at] == index);
                OA_CHECK((glow.frame->coverage[at] != 0) == (index != 9));
            }
    constexpr int32_t bounds[4]{0, 0, columns, rows};
    Device device(bounds);
    scene::replay_draws(frame, 0, frame.draws.size(), device.backend, {});
    OA_CHECK(device.matches());
}

/// For a view from another side the unit wears the glow over the pieces its
/// picture shows, though its body does not show yet, and the picture stands
/// aside.
void check_worn_glow() {
    using namespace oa::present::scene;
    const SmallPicture small;
    const KingdomsPoint unit{3 << 16, 4 << 16, 5 << 16};
    for (const bool glows : {false, true}) {
        scene::KingdomsFrame frame;
        frame.mesh_pieces.resize(3);
        // One in the picture, one that moves over it, and one hidden.
        frame.mesh_pieces[0].flags = piece_visible | piece_cached;
        frame.mesh_pieces[1].flags = piece_visible;
        frame.mesh_pieces[2].flags = piece_cached;
        scene::MeshRequest request{};
        request.shows_cached = false;
        request.glows = glows;
        const auto place = scene::record_mesh(frame, request, 0);
        for (std::size_t piece = 0; piece < 3; ++piece)
            OA_CHECK(
                ((frame.mesh_pieces[piece].flags & piece_glows) != 0) == (glows && piece == 0)
            );
        OA_CHECK((frame.mesh_pieces[0].flags & piece_visible) == 0);
        scene::record_shimmer(
            frame,
            small.layer(2),
            {30, 40},
            unit,
            200,
            12,
            glows ? std::optional(place) : std::nullopt
        );
        const auto& picture = frame.sprites.front();
        const auto& glow = frame.meshes[place].glow;
        OA_CHECK(picture.worn == glows && glow.has_value() == glows);
        if (!glow)
            continue;
        OA_CHECK(glow->pattern == &frame.glow_pattern);
        OA_CHECK(glow->opacity == uint8_t{200} && glow->colour_set == 12);
        // The pattern lies on the unit where the picture's colours do.
        OA_CHECK(glow->origin.x == 2 && glow->origin.y == -4);
        // Its colours are the match's, which the next frame of the tick keeps.
        frame.glow_pattern.width = 512;
        frame.glow_tick = 9;
        scene::clear_frame(frame);
        OA_CHECK(frame.meshes.empty() && frame.glow_pattern.width == 512 && frame.glow_tick == 9U);
    }
}

/// Records a light's rectangles as the match does, on a device that draws no fans.
void record_marker(
    Device& device, core::PicturePoint at, int32_t half_width, int32_t half_height, uint32_t alpha
) {
    core::PictureHooks hooks{};
    hooks.context = &device;
    hooks.lock = hooks.unlock = [](void*) {};
    hooks.query = [](void*, int32_t) { return 0; };
    hooks.mode = [](void* context, int32_t mode) {
        static_cast<Device*>(context)->backend.set_state(mode);
    };
    hooks.quad = [](void* context, oa_ref32 texture, std::span<const core::MarkerVertex, 4> quad) {
        auto& target = *static_cast<Device*>(context);
        core::HandlerQuad corners{};
        std::ranges::copy(quad, corners.begin());
        scene::record_quad(
            target.draws, scene::QuadList::layers, texture, corners, target.backend.record
        );
    };
    constexpr oa_ref32 white = 1;
    core::render_draw_alpha_marker(at.x, at.y, half_width, half_height, alpha, white, hooks);
}

/// A light is recorded once more as a flash of white, whose shares are those
/// the device mixes its rectangles by, cut off at the view's edges or not. The
/// device draws the rectangles alone.
void check_lights() {
    using oa::present::drawing::shade_ramp_base;
    using oa::present::scene::flash_white_shares;
    constexpr core::PicturePoint camera{100, 200};
    constexpr int32_t elevation = 9;

    struct Light {
        core::PicturePoint at{};
        int32_t half_width{}, half_height{};
        uint32_t alpha{};
        int32_t bounds[4]{};
    };

    constexpr Light lights[] = {
        {{8, 6}, 7, 5, 196, {0, 0, columns, rows}},
        {{8, 6}, 7, 5, 60, {0, 0, columns, rows}},
        {{2, 9}, 11, 8, 196, {0, 0, columns, rows}},
        {{9, 4}, 12, 9, 196, {3, 2, 13, 10}},
    };
    uint16_t white = 0xffff;
    core::SoftwareTexture texture{};
    texture.width = texture.height = 1;
    texture.samples = 1;
    const scene::DevicePictures pictures{
        &texture,
        [](void* context, oa_ref32) -> const core::SoftwareTexture& {
            return *static_cast<const core::SoftwareTexture*>(context);
        },
        {}
    };
    std::vector<uint64_t> keys;
    for (const Light& light : lights) {
        Device device(light.bounds);
        device.backend.hooks.pixels.context = &white;
        device.backend.hooks.pixels.resolve = [](void* context, core::PictureReference) {
            return static_cast<uint8_t*>(context);
        };
        auto& frame = device.draws;
        frame.view.camera_x = camera.x;
        frame.view.camera_y = camera.y;
        // An earlier model's rectangle is none of the light's.
        scene::record_quad(frame, scene::QuadList::layers, 1, {}, device.backend.record);
        const std::size_t first = frame.layers.size();
        record_marker(device, light.at, light.half_width, light.half_height, light.alpha);
        scene::record_light(frame, first, light.at, elevation);
        OA_CHECK(frame.sprites.size() == 1 && !frame.draws.empty());
        if (frame.sprites.size() != 1)
            continue;
        OA_CHECK(frame.draws.back().kind == oa::present::scene::DrawKind::lit_sprite);
        OA_CHECK(frame.flash_strength == oa::present::scene::FlashStrength::white);
        const auto& flash = frame.sprites.front();
        keys.push_back(flash.key);
        OA_CHECK(flash.place.x == light.at.x && flash.place.y == light.at.y);
        OA_CHECK(flash.world_position.has_value() && flash.frame != nullptr);
        if (!flash.world_position || flash.frame == nullptr)
            continue;
        OA_CHECK(flash.world_position->x >> 16 == light.at.x + camera.x);
        OA_CHECK(flash.world_position->y >> 16 == elevation);
        OA_CHECK(flash.world_position->z >> 16 == light.at.y + camera.y + elevation / 2);
        scene::replay_draws(frame, first, frame.draws.size(), device.backend, pictures);
        const auto& picture = *flash.frame;
        int32_t lit = 0, most = 0;
        for (int32_t y = 0; y < rows; ++y)
            for (int32_t x = 0; x < columns; ++x) {
                const int32_t column = x - light.at.x + picture.origin_x;
                const int32_t row = y - light.at.y + picture.origin_y;
                int32_t share = 0;
                if (column >= 0 && row >= 0 && column < picture.width && row < picture.height) {
                    const auto at = static_cast<std::size_t>(row * picture.width + column);
                    if (picture.coverage[at] != 0)
                        share = picture.pixels[at] - shade_ramp_base;
                }
                lit += share > 0;
                most = std::max(most, share);
                const int32_t shown = device.frame.pixels()[y * device.frame.stride() + x];
                for (const int32_t shift : {0, 5, 10}) {
                    const int32_t under = (backdrop >> shift) & 31;
                    OA_CHECK(
                        ((shown >> shift) & 31) ==
                        (31 * share + under * (flash_white_shares - share)) / flash_white_shares
                    );
                }
            }
        OA_CHECK(lit > 20 && most == static_cast<int32_t>(light.alpha >> 3));
    }
    OA_CHECK(keys.size() == std::size(lights));
    if (keys.size() == std::size(lights))
        OA_CHECK(keys[0] != keys[1]);
    // One with nothing in the view is not recorded.
    constexpr int32_t bounds[4]{0, 0, columns, rows};
    Device beside(bounds);
    record_marker(beside, {40, 6}, 7, 5, 196);
    scene::record_light(beside.draws, 0, {40, 6}, 0);
    OA_CHECK(beside.draws.sprites.empty() && beside.draws.draws.size() == 4);
}

/// Lines, points and flat pictures keep the map places handed over with them,
/// a point only where the device draws it. Without them a line has none, and
/// each point is counted as laid on the map's floor.
void check_places() {
    using namespace oa::present::scene;
    constexpr uint32_t marked = 0xff00ff00, unmarked = 0x0000ff00;
    const std::array<core::HandlerVertex, 4> vertices{{
        {1, 1, 0, 1, marked, 0, 0, 0},
        {2, 2, 0, 1, unmarked, 0, 0, 0},
        {90, 2, 0, 1, marked, 0, 0, 0},
        {3, 1, 0, 1, marked, 0, 0, 0},
    }};
    const std::array<KingdomsPoint, 4> places{{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {10, 11, 12}}};
    const auto same = [](const FixedPoint& a, const KingdomsPoint& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    scene::KingdomsFrame frame;
    KingdomsGame game{};
    scene::fill_view(frame, game, 8, 4, {0, 0, 8, 4}, 1.5F);
    OA_CHECK(frame.view.scale == 1.5F);
    scene::record_lines(frame, 1, vertices, places);
    OA_CHECK(frame.squares.size() == 2 && frame.spatial_particles.size() == 2);
    OA_CHECK(frame.unplaced_points == 0);
    OA_CHECK(same(frame.spatial_particles.front().position, places[0]));
    OA_CHECK(same(frame.spatial_particles.back().position, places[3]));
    OA_CHECK(frame.spatial_particles.back().color == frame.squares.back().color);
    scene::record_lines(frame, 2, vertices, places);
    OA_CHECK(frame.lines.size() == 2 && frame.lines[1].world);
    if (frame.lines.size() == 2 && frame.lines[1].world)
        OA_CHECK(
            same((*frame.lines[1].world)[0], places[2]) &&
            same((*frame.lines[1].world)[1], places[3])
        );
    scene::record_lines(frame, 3, vertices, places);
    OA_CHECK(frame.lines.size() == 5 && frame.lines[4].world);
    if (frame.lines.size() == 5 && frame.lines[4].world)
        OA_CHECK(same((*frame.lines[4].world)[0], places[2]));
    scene::clear_frame(frame);
    OA_CHECK(frame.spatial_particles.empty());
    scene::record_lines(frame, 1, vertices);
    scene::record_lines(frame, 2, vertices);
    OA_CHECK(frame.squares.size() == 2 && frame.unplaced_points == 2);
    OA_CHECK(frame.lines.size() == 2 && !frame.lines[0].world);
    // A ring's points take the places of their vertices, a strip's twice.
    scene::clear_frame(frame);
    OA_CHECK(scene::record_ring(frame, 3, vertices, places));
    OA_CHECK(frame.path_points.size() == 6 && frame.unplaced_points == 0);
    constexpr std::array<std::size_t, 6> strip{0, 1, 1, 2, 2, 3};
    for (std::size_t at = 0; at < std::min(strip.size(), frame.path_points.size()); ++at)
        OA_CHECK(same(frame.path_points[at].world, places[strip[at]]));
    // A bolt's points take the places of its centre line's ends.
    std::array<core::HandlerVertex, 10> step{};
    std::array<KingdomsPoint, 10> step_places{};
    constexpr std::array<float, 5> rows{2, 3, 1, 4, 0};
    for (std::size_t at = 0; at < step.size(); ++at) {
        step[at] = {at % 2 == 0 ? 1.0F : 7.0F, rows[at / 2], 0, 1, marked, 0, 0, 0};
        step_places[at] = {static_cast<int32_t>(at) + 20, 30, 40};
    }
    scene::clear_frame(frame);
    OA_CHECK(scene::record_bolt_step(frame, 2, step, step_places));
    OA_CHECK(frame.path_points.size() == 2 && frame.unplaced_points == 0);
    if (frame.path_points.size() == 2)
        OA_CHECK(
            same(frame.path_points[0].world, step_places[0]) &&
            same(frame.path_points[1].world, step_places[1])
        );
    OA_CHECK(scene::record_ring(frame, 2, vertices));
    OA_CHECK(frame.unplaced_points == 4);
}

/// At a view's scale a line stays in map pixels, which a backend scales, and a
/// ring's, a bolt's and a point's pixels lie inside the map pixels they show.
void check_scaled_marks() {
    using namespace oa::present::scene;
    constexpr uint32_t marked = 0xff00ff00;
    const std::array<core::HandlerVertex, 2> ends{{
        {10, 20, 0, 1, marked, 0, 0, 0},
        {31, 5, 0, 1, marked, 0, 0, 0},
    }};
    for (const float scale : {0.5F, 1.0F, 1.5F, 3.0F}) {
        const auto inside = [scale](int32_t shown, float pixel) {
            const auto at = static_cast<float>(shown) + 0.5F;
            const float room = std::max(0.0F, (1.0F - scale) / 2);
            return at >= pixel * scale - room && at <= (pixel + 1) * scale + room;
        };
        scene::KingdomsFrame frame;
        const KingdomsGame game{};
        scene::fill_view(frame, game, 64, 64, {0, 0, 64, 64}, scale);
        scene::record_lines(frame, 2, ends);
        OA_CHECK(all_of_kind(frame, DrawKind::selection_line) && frame.lines.size() == 1);
        OA_CHECK(frame.lines[0].x0 == 10 && frame.lines[0].y0 == 20);
        OA_CHECK(frame.lines[0].x1 == 31 && frame.lines[0].y1 == 5);
        OA_CHECK(scene::record_ring(frame, 2, ends) && frame.path_points.size() == 2);
        for (std::size_t at = 0; at < ends.size(); ++at) {
            const auto& place = frame.path_points[at].place;
            OA_CHECK(inside(place.x, ends[at].x) && inside(place.y, ends[at].y));
        }
        scene::record_lines(frame, 1, ends);
        OA_CHECK(frame.squares.size() == 2);
        for (std::size_t at = 0; at < std::min(ends.size(), frame.squares.size()); ++at) {
            const auto& square = frame.squares[at];
            OA_CHECK(square.left == static_cast<int32_t>(std::floor(ends[at].x * scale)));
            OA_CHECK(square.top == static_cast<int32_t>(std::floor(ends[at].y * scale)));
            OA_CHECK(square.right > square.left && square.bottom > square.top);
        }
        // Two steps, the second from where the first ends, are one bolt.
        constexpr std::array<float, 5> beside{0, 1, -1, 2, -2};
        scene::clear_frame(frame);
        for (const float from : {4.0F, 12.0F}) {
            std::array<core::HandlerVertex, 10> step{};
            for (std::size_t at = 0; at < step.size(); ++at)
                step[at] = {
                    from + (at % 2 == 0 ? 0.0F : 8.0F), 9 + beside[at / 2], 0, 1, marked, 0, 0, 0
                };
            OA_CHECK(scene::record_bolt_step(frame, 2, step));
        }
        OA_CHECK(frame.bolts.size() == 1 && frame.path_points.size() == 3);
        OA_CHECK(inside(frame.path_points.back().place.x, 20));
    }
}

/// A model shows the pieces of the layers the device draws.
void check_mesh_layers() {
    using namespace oa::present::scene;
    for (int32_t shown = 0; shown < 4; ++shown) {
        scene::KingdomsFrame frame;
        frame.mesh_pieces.resize(3);
        for (auto& piece : frame.mesh_pieces)
            piece.flags = piece_visible;
        frame.mesh_pieces[0].flags |= piece_cached;
        frame.mesh_pieces[1].flags |= piece_cached;
        scene::MeshRequest request{};
        request.shows_cached = (shown & 1) != 0;
        request.shows_moving = (shown & 2) != 0;
        request.opacity = uint8_t{64};
        request.silhouette = shown == 0;
        const auto place = scene::record_mesh(frame, request, 1);
        const auto visible = [&](std::size_t piece) {
            return (frame.mesh_pieces[piece].flags & piece_visible) != 0;
        };
        OA_CHECK(visible(0)); // another model's
        OA_CHECK(visible(1) == request.shows_cached && visible(2) == request.shows_moving);
        const auto& mesh = frame.meshes[place];
        OA_CHECK(mesh.layered && mesh.opacity == uint8_t{64});
        OA_CHECK(mesh.silhouette.has_value() == (shown == 0));
    }
}

/// What the match was asked to draw of a pack's meshes, and where it draws.
struct PackCalls {
    struct Call {
        bool body{};
        uint32_t mesh{};
        bool covers{};
    };

    std::vector<Call> calls{};

    static constexpr std::size_t shadow_pixel = 3 * columns + 5;
    static constexpr std::size_t body_pixel = 6 * columns + 5;
    static constexpr std::size_t body_alone = 9 * columns + 5;
    static constexpr uint16_t shadow_sample = 0x1111;
    static constexpr uint16_t body_sample = 0x2222;

    [[nodiscard]] scene::PackDraws draws() {
        scene::PackDraws pack{};
        pack.context = this;
        pack.shadow = [](void* context,
                         const scene::KingdomsFrame&,
                         uint32_t mesh,
                         core::SoftwareBackend& backend,
                         bool covers) {
            static_cast<PackCalls*>(context)->calls.push_back({false, mesh, covers});
            backend.frame.pixels()[shadow_pixel] = shadow_sample;
        };
        pack.body = [](void* context,
                       const scene::KingdomsFrame&,
                       uint32_t mesh,
                       core::SoftwareBackend& backend,
                       bool covers) {
            static_cast<PackCalls*>(context)->calls.push_back({true, mesh, covers});
            backend.frame.pixels()[body_pixel] = body_sample;
            backend.frame.pixels()[body_alone] = body_sample;
        };
        return pack;
    }
};

/// A mesh a graphics pack gives the model of has no rectangle. The match
/// draws its shadow and its body, each at its place among the draws, and a
/// mesh of the game's own is left to its rectangles.
void check_pack_draws() {
    using oa::present::scene::DrawKind;
    constexpr int32_t bounds[4]{0, 0, columns, rows};
    const SmallPicture small;
    oa::present::scene::MeshModel own{};
    oa::present::scene::MeshModel packs{};
    packs.from_pack = true;
    const auto line = [](scene::KingdomsFrame& frame, int32_t row) {
        frame.draws.push_back({DrawKind::line, static_cast<uint32_t>(frame.lines.size())});
        frame.lines.push_back({2, row, 9, row, {255, 255, 255}, false});
    };
    const auto record = [&](scene::KingdomsFrame& frame) {
        // The game's own mesh, then a line under the pack's shadow, the
        // pack's mesh, and a line over its body.
        scene::MeshRequest request{};
        request.model = &own;
        const auto first = scene::record_shadow(frame, small.layer(1), 0, {});
        frame.meshes[first].model = &own;
        scene::record_mesh(frame, request, 0, first);
        line(frame, 3);
        const auto place = scene::record_shadow(frame, small.layer(1), 0, {});
        frame.meshes[place].model = &packs;
        request.model = &packs;
        scene::record_mesh(frame, request, 0, place);
        line(frame, 6);
        return place;
    };

    // Without the match's operations the device draws the two lines alone.
    Device bare(bounds);
    record(bare.draws);
    scene::replay_draws(bare.draws, 0, bare.draws.draws.size(), bare.backend, {});
    const auto* plain = bare.frame.pixels();
    const uint16_t line_sample = plain[PackCalls::shadow_pixel];
    OA_CHECK(line_sample != backdrop && plain[PackCalls::body_pixel] == line_sample);
    OA_CHECK(plain[PackCalls::body_alone] == backdrop);

    Device device(bounds);
    const auto place = record(device.draws);
    PackCalls match;
    const auto pack = match.draws();
    scene::ReplayMark mark{};
    scene::replay_pending(device.draws, mark, device.backend, {}, &pack);
    OA_CHECK(match.calls.size() == 2);
    if (match.calls.size() == 2) {
        OA_CHECK(!match.calls[0].body && match.calls[0].mesh == place && !match.calls[0].covers);
        OA_CHECK(match.calls[1].body && match.calls[1].mesh == place && !match.calls[1].covers);
    }
    const auto* drawn = device.frame.pixels();
    // The shadow lies over the line recorded before it, and the body under
    // the line recorded after it.
    OA_CHECK(drawn[PackCalls::shadow_pixel] == PackCalls::shadow_sample);
    OA_CHECK(drawn[PackCalls::body_pixel] == line_sample);
    OA_CHECK(drawn[PackCalls::body_alone] == PackCalls::body_sample);
    // What is drawn is not drawn again.
    scene::replay_pending(device.draws, mark, device.backend, {}, &pack);
    OA_CHECK(match.calls.size() == 2);

    // A comparison of renderers is told which pixels the pack's mesh covers
    // or is mixed over: it is drawn twice more for that, without its mix.
    Device compared(bounds);
    record(compared.draws);
    PackCalls traced;
    const auto tracing = traced.draws();
    scene::BlendMap map(columns, rows);
    scene::replay_draws(
        compared.draws, 0, compared.draws.draws.size(), compared.backend, {}, &map, &tracing
    );
    OA_CHECK(traced.calls.size() == 6);
    OA_CHECK(std::ranges::count(traced.calls, true, &PackCalls::Call::covers) == 4);
    OA_CHECK(map.pixels[PackCalls::shadow_pixel].mesh && map.pixels[PackCalls::shadow_pixel].half);
    OA_CHECK(map.pixels[PackCalls::body_alone].mesh && !map.pixels[PackCalls::body_alone].half);
    OA_CHECK(!map.pixels[PackCalls::body_pixel].mesh && map.pixels[PackCalls::body_pixel].line);
    OA_CHECK(!map.pixels[0].mesh);
}

} // namespace

void check_model_archive() {
    // A unit's model is the object its type names, and the unit's own name
    // where the type names none.
    OA_CHECK(scene::unit_model_archive_name("tarlode", "TARLODE") == "objects3d/tarlode.3do");
    OA_CHECK(scene::unit_model_archive_name("", "ARAKING") == "objects3d/ARAKING.3do");
}

/// A team texture's frame of four indices.
oa::formats::gaf::Frame team_frame(std::array<uint8_t, 4> indices) {
    oa::formats::gaf::Frame frame;
    frame.width = frame.height = 2;
    frame.pixels.assign(indices.begin(), indices.end());
    return frame;
}

void check_team_ramps() {
    oa::present::ModelPolicy policy{};
    policy.texture_key = 250;
    policy.image_key = 251;
    // Team t of the first texture wears 100+t and 120+t, beside both keys,
    // which every frame holds. The second mixes index 200 into every team's
    // frame, so none of it is taken. The third is no team's texture.
    oa::formats::gaf::Sequence plain, mixed, other;
    for (uint8_t team = 0; team < scene::team_colour_count; ++team) {
        const auto at = [team](uint8_t first) { return static_cast<uint8_t>(first + team); };
        plain.frames.push_back(team_frame({at(100), at(120), 250, 251}));
        mixed.frames.push_back(team_frame({200, at(30), at(30), at(30)}));
        other.frames.push_back(team_frame({at(60), at(60), at(60), at(60)}));
    }
    oa::present::model_pipeline::TextureIndex textures;
    textures.sequences = {
        {&plain, true, true, 1}, {&mixed, true, true, 2}, {&other, false, true, 3}
    };
    // The 120s are the darker of each team's two.
    std::array<uint8_t, 1024> palette{};
    for (std::size_t index = 0; index < 256; ++index)
        palette[index * 4] = palette[index * 4 + 1] = palette[index * 4 + 2] =
            index >= 120 ? uint8_t{20} : uint8_t{180};
    const auto ramps = scene::team_ramps(textures, palette, policy);
    for (uint8_t team = 0; team < scene::team_colour_count; ++team)
        OA_CHECK(
            ramps[team] == (std::vector<uint8_t>{
                               static_cast<uint8_t>(120 + team), static_cast<uint8_t>(100 + team)
                           })
        );
    // A frame that is not plain indices leaves its whole texture out.
    plain.frames[4].pixels.pop_back();
    for (const auto& ramp : scene::team_ramps(textures, palette, policy))
        OA_CHECK(ramp.empty());
    // The profile has no ramp before the match gives it the textures.
    scene::KingdomsRenderProfile profile;
    OA_CHECK(profile.team_ramp(0, 0).empty());
    OA_CHECK(profile.rules.team_ramp != nullptr);
}

/// The names a graphics pack gives a map and a frame of a sequence by.
void check_picture_names() {
    OA_CHECK(scene::map_archive_name("maps/Iapur Narrows.tnt") == "maps/Iapur Narrows.tnt");
    OA_CHECK(scene::map_archive_name("C:\\Maps\\Inner Circle.TNT") == "maps/Inner Circle.tnt");
    OA_CHECK(scene::map_archive_name("St. Elsin") == "maps/St. Elsin.tnt");
    OA_CHECK(scene::map_archive_name("").empty() && scene::map_archive_name("maps/.tnt").empty());
    oa::formats::gaf::Sequence flame;
    flame.name = "flame";
    flame.frames.resize(3);
    const auto name = scene::picture_name(flame, flame.frames[2]);
    OA_CHECK(name.sequence == "flame" && name.frame == 2);
    const oa::formats::gaf::Frame stranger;
    OA_CHECK(scene::picture_name(flame, stranger).sequence.empty());
}

int main() {
    check_picture_names();
    check_model_archive();
    check_team_ramps();
    check_samples();
    check_batches();
    check_rings();
    check_bolts();
    check_outlines();
    check_rules();
    check_shroud();
    check_shadows();
    check_shimmers();
    check_worn_glow();
    check_lights();
    check_places();
    check_scaled_marks();
    check_mesh_layers();
    check_pack_draws();
    return oa::test::check_exit_status();
}
