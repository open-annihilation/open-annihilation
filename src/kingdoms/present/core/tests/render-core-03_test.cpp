// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks the cache, renderer updates, team colours, marker vertices and statistics.
#include "oa/kingdoms/present/core/render_core_03.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

// clang-format off
// Reference cases, generated: set qmtzrzhgyg, 10 cases. Do not edit by hand.
enum AverageBuffer : int8_t { average_source, average_sprite, average_data, average_colours, average_clip, average_scratch, average_pixels, average_dest, average_edges, average_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AverageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AverageCase {
    const char* name{};
    AverageRef source_arg{};
    uint32_t team{};
    AverageRef edges_arg{};
    AverageRef clip_arg{};
    AverageRef source_frame{};
    AverageRef source_palette{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_x{};
    int16_t sprite_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    AverageRef sprite_data{};
    uint8_t data_pixels[48]{};
    int32_t clip_bounds[4]{};
    int32_t scratch_size[3]{};
    AverageRef scratch_data{};
    int32_t scratch_clip[4]{};
    uint32_t scratch_flags{};
    uint32_t edges_shift{};
    uint32_t edges_split_x{};
    uint32_t edges_width{};
    uint32_t edges_split_y{};
    uint32_t edges_height{};
    AverageRef edges_planes[4]{};
    uint32_t edges_handles[4]{};
    uint8_t result{};
    /// Index into average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into average_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AverageCase average_cases[] = {
    {"case 0", {average_source, 0}, 2u, {average_edges, 0}, {-1, 0}, {average_sprite, 0}, {average_colours, 0}, 6u, 5u, 16, 17, 9u, 0u, {average_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 2u, 6u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 0, 77, 0, 23},
    {"case 1", {average_source, 0}, 2u, {average_edges, 0}, {average_clip, 0}, {average_sprite, 0}, {average_colours, 0}, 6u, 6u, 16, 17, 9u, 0u, {average_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 1, 3, 3}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 3u, 7u, 3u, 7u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 77, 71, 23, 23},
    {"case 2", {average_source, 0}, 14u, {average_edges, 0}, {average_clip, 0}, {average_sprite, 0}, {average_colours, 0}, 5u, 5u, 16, 17, 9u, 0u, {average_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 1u, 2u, 1u, 2u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 148, 66, 46, 23},
    {"case 3", {average_source, 0}, 1u, {average_edges, 0}, {-1, 0}, {average_sprite, 0}, {average_colours, 0}, 4u, 4u, 16, 17, 9u, 0u, {average_data, 0}, {0u, 10u, 15u, 16u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 2u, 6u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 214, 71, 69, 23},
    {"case 4", {average_source, 0}, 15u, {average_edges, 0}, {-1, 0}, {average_sprite, 0}, {average_colours, 0}, 6u, 6u, 16, 17, 9u, 0u, {average_data, 0}, {16u, 31u, 15u, 33u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 2u, 6u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 285, 76, 92, 23},
    {"case 5", {average_source, 0}, 0u, {average_edges, 0}, {-1, 0}, {average_sprite, 0}, {average_colours, 0}, 6u, 6u, 16, 17, 9u, 0u, {average_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 2u, 6u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 361, 76, 115, 23},
    {"case 6", {average_source, 0}, 1u, {average_edges, 0}, {-1, 0}, {average_sprite, 0}, {average_colours, 0}, 4u, 4u, 15, 16, 15u, 2u, {average_data, 0}, {4u, 1u, 2u, 16u, 31u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 5u, 2u, 5u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 437, 72, 138, 23},
    {"case 7", {average_source, 0}, 1u, {average_edges, 0}, {average_clip, 0}, {average_sprite, 0}, {average_colours, 0}, 4u, 4u, 16, 17, 13u, 0u, {average_data, 0}, {0u, 10u, 15u, 16u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 1, 2, 2}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 2u, 6u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 509, 66, 161, 23},
    {"case 8", {average_source, 0}, 1u, {average_edges, 0}, {-1, 0}, {average_sprite, 0}, {average_colours, 0}, 4u, 4u, 16, 17, 13u, 0u, {average_data, 0}, {5u, 6u, 7u, 8u, 6u, 6u, 7u, 8u, 1u, 9u, 0u, 11u, 1u, 9u, 8u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 1u, 4u, 1u, 4u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 575, 71, 184, 23},
    {"four literal pixels beyond a two-byte row", {average_source, 0}, 0u, {average_edges, 0}, {-1, 0}, {average_sprite, 0}, {average_colours, 0}, 4u, 1u, 15, 16, 9u, 1u, {average_data, 0}, {2u, 0u, 12u, 1u, 2u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 1}, {8, 8, 8}, {average_pixels, 0}, {0, 0, 7, 7}, 1u, 0u, 4u, 8u, 1u, 5u, {{average_dest, 0}, {average_dest, 128}, {average_dest, 256}, {average_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 646, 68, 207, 23},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AverageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AverageChange average_changes[] = {
    {average_pixels, 0, 0x10},
    {average_pixels, 1, 0x1f},
    {average_pixels, 2, 0x0f},
    {average_pixels, 3, 0x08},
    {average_pixels, 4, 0x09},
    {average_pixels, 5, 0x20},
    {average_pixels, 6, 0x09},
    {average_pixels, 7, 0x09},
    {average_pixels, 8, 0x0a},
    {average_pixels, 9, 0x20},
    {average_pixels, 10, 0x01},
    {average_pixels, 11, 0x11},
    {average_pixels, 12, 0x21},
    {average_pixels, 13, 0x09},
    {average_pixels, 14, 0x09},
    {average_pixels, 15, 0x09},
    {average_pixels, 16, 0x09},
    {average_pixels, 17, 0x09},
    {average_pixels, 18, 0x10},
    {average_pixels, 19, 0x1f},
    {average_pixels, 20, 0x08},
    {average_pixels, 21, 0x07},
    {average_pixels, 22, 0x09},
    {average_pixels, 23, 0x09},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x1f},
    {average_pixels, 27, 0x09},
    {average_pixels, 28, 0x11},
    {average_pixels, 30, 0x09},
    {average_pixels, 31, 0x09},
    {average_pixels, 32, 0x0f},
    {average_pixels, 33, 0x10},
    {average_pixels, 34, 0x1f},
    {average_pixels, 35, 0x20},
    {average_pixels, 36, 0x08},
    {average_pixels, 37, 0x09},
    {average_pixels, 38, 0x09},
    {average_pixels, 39, 0x09},
    {average_pixels, 40, 0x09},
    {average_pixels, 41, 0x09},
    {average_pixels, 42, 0x09},
    {average_pixels, 43, 0x09},
    {average_pixels, 44, 0x09},
    {average_pixels, 45, 0x09},
    {average_pixels, 46, 0x09},
    {average_pixels, 47, 0x09},
    {average_pixels, 48, 0x09},
    {average_pixels, 49, 0x09},
    {average_pixels, 50, 0x09},
    {average_pixels, 51, 0x09},
    {average_pixels, 52, 0x09},
    {average_pixels, 53, 0x09},
    {average_pixels, 54, 0x09},
    {average_pixels, 55, 0x09},
    {average_pixels, 56, 0x09},
    {average_pixels, 57, 0x09},
    {average_pixels, 58, 0x09},
    {average_pixels, 59, 0x09},
    {average_pixels, 60, 0x09},
    {average_pixels, 61, 0x09},
    {average_pixels, 62, 0x09},
    {average_pixels, 63, 0x09},
    {average_dest, 2, 0xd4},
    {average_dest, 3, 0xb2},
    {average_dest, 134, 0x2b},
    {average_dest, 135, 0x9e},
    {average_dest, 142, 0x4b},
    {average_dest, 143, 0x9f},
    {average_dest, 144, 0x46},
    {average_dest, 145, 0xae},
    {average_dest, 258, 0x94},
    {average_dest, 259, 0x92},
    {average_dest, 390, 0xa3},
    {average_dest, 391, 0x9f},
    {average_dest, 392, 0x6d},
    {average_dest, 393, 0xc8},
    {average_pixels, 0, 0x09},
    {average_pixels, 1, 0x09},
    {average_pixels, 2, 0x09},
    {average_pixels, 3, 0x09},
    {average_pixels, 4, 0x09},
    {average_pixels, 5, 0x09},
    {average_pixels, 6, 0x09},
    {average_pixels, 7, 0x09},
    {average_pixels, 8, 0x09},
    {average_pixels, 9, 0x09},
    {average_pixels, 10, 0x09},
    {average_pixels, 11, 0x09},
    {average_pixels, 12, 0x09},
    {average_pixels, 13, 0x09},
    {average_pixels, 14, 0x09},
    {average_pixels, 15, 0x09},
    {average_pixels, 16, 0x09},
    {average_pixels, 17, 0x09},
    {average_pixels, 18, 0x10},
    {average_pixels, 19, 0x1f},
    {average_pixels, 20, 0x08},
    {average_pixels, 21, 0x07},
    {average_pixels, 22, 0x09},
    {average_pixels, 23, 0x09},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x1f},
    {average_pixels, 27, 0x09},
    {average_pixels, 28, 0x11},
    {average_pixels, 30, 0x09},
    {average_pixels, 31, 0x09},
    {average_pixels, 32, 0x09},
    {average_pixels, 33, 0x09},
    {average_pixels, 34, 0x1f},
    {average_pixels, 35, 0x20},
    {average_pixels, 36, 0x08},
    {average_pixels, 37, 0x09},
    {average_pixels, 38, 0x09},
    {average_pixels, 39, 0x09},
    {average_pixels, 40, 0x09},
    {average_pixels, 41, 0x09},
    {average_pixels, 42, 0x20},
    {average_pixels, 43, 0x09},
    {average_pixels, 44, 0x10},
    {average_pixels, 45, 0x0f},
    {average_pixels, 46, 0x09},
    {average_pixels, 47, 0x09},
    {average_pixels, 48, 0x09},
    {average_pixels, 49, 0x09},
    {average_pixels, 50, 0x09},
    {average_pixels, 51, 0x09},
    {average_pixels, 52, 0x09},
    {average_pixels, 53, 0x09},
    {average_pixels, 54, 0x09},
    {average_pixels, 55, 0x09},
    {average_pixels, 56, 0x09},
    {average_pixels, 57, 0x09},
    {average_pixels, 58, 0x09},
    {average_pixels, 59, 0x09},
    {average_pixels, 60, 0x09},
    {average_pixels, 61, 0x09},
    {average_pixels, 62, 0x09},
    {average_pixels, 63, 0x09},
    {average_dest, 16, 0x4b},
    {average_dest, 17, 0x9f},
    {average_dest, 150, 0x46},
    {average_dest, 151, 0xae},
    {average_dest, 260, 0xa3},
    {average_dest, 261, 0x9f},
    {average_dest, 390, 0xd1},
    {average_dest, 391, 0xa1},
    {average_pixels, 0, 0x10},
    {average_pixels, 1, 0x1f},
    {average_pixels, 2, 0x09},
    {average_pixels, 3, 0x09},
    {average_pixels, 4, 0x09},
    {average_pixels, 5, 0x09},
    {average_pixels, 6, 0x09},
    {average_pixels, 7, 0x09},
    {average_pixels, 8, 0x20},
    {average_pixels, 9, 0x0a},
    {average_pixels, 10, 0x09},
    {average_pixels, 11, 0x09},
    {average_pixels, 12, 0x09},
    {average_pixels, 13, 0x09},
    {average_pixels, 14, 0x09},
    {average_pixels, 15, 0x09},
    {average_pixels, 16, 0x09},
    {average_pixels, 17, 0x09},
    {average_pixels, 18, 0x09},
    {average_pixels, 19, 0x09},
    {average_pixels, 20, 0x09},
    {average_pixels, 21, 0x09},
    {average_pixels, 22, 0x09},
    {average_pixels, 23, 0x09},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x09},
    {average_pixels, 27, 0x09},
    {average_pixels, 28, 0x09},
    {average_pixels, 29, 0x09},
    {average_pixels, 30, 0x09},
    {average_pixels, 31, 0x09},
    {average_pixels, 32, 0x09},
    {average_pixels, 33, 0x09},
    {average_pixels, 34, 0x09},
    {average_pixels, 35, 0x09},
    {average_pixels, 36, 0x09},
    {average_pixels, 37, 0x09},
    {average_pixels, 38, 0x09},
    {average_pixels, 39, 0x09},
    {average_pixels, 40, 0x09},
    {average_pixels, 41, 0x09},
    {average_pixels, 42, 0x09},
    {average_pixels, 43, 0x09},
    {average_pixels, 44, 0x09},
    {average_pixels, 45, 0x09},
    {average_pixels, 46, 0x09},
    {average_pixels, 47, 0x09},
    {average_pixels, 48, 0x09},
    {average_pixels, 49, 0x09},
    {average_pixels, 50, 0x09},
    {average_pixels, 51, 0x09},
    {average_pixels, 52, 0x09},
    {average_pixels, 53, 0x09},
    {average_pixels, 54, 0x09},
    {average_pixels, 55, 0x09},
    {average_pixels, 56, 0x09},
    {average_pixels, 57, 0x09},
    {average_pixels, 58, 0x09},
    {average_pixels, 59, 0x09},
    {average_pixels, 60, 0x09},
    {average_pixels, 61, 0x09},
    {average_pixels, 62, 0x09},
    {average_pixels, 63, 0x09},
    {average_dest, 0, 0x3a},
    {average_dest, 1, 0xf2},
    {average_pixels, 1, 0x0a},
    {average_pixels, 2, 0x0f},
    {average_pixels, 3, 0x10},
    {average_pixels, 4, 0x09},
    {average_pixels, 5, 0x09},
    {average_pixels, 6, 0x09},
    {average_pixels, 7, 0x09},
    {average_pixels, 8, 0x09},
    {average_pixels, 9, 0x20},
    {average_pixels, 10, 0x0a},
    {average_pixels, 11, 0x20},
    {average_pixels, 12, 0x09},
    {average_pixels, 13, 0x09},
    {average_pixels, 14, 0x09},
    {average_pixels, 15, 0x09},
    {average_pixels, 16, 0x01},
    {average_pixels, 17, 0x11},
    {average_pixels, 18, 0x21},
    {average_pixels, 19, 0x09},
    {average_pixels, 20, 0x09},
    {average_pixels, 21, 0x09},
    {average_pixels, 22, 0x09},
    {average_pixels, 23, 0x09},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x10},
    {average_pixels, 27, 0x1f},
    {average_pixels, 28, 0x09},
    {average_pixels, 29, 0x09},
    {average_pixels, 30, 0x09},
    {average_pixels, 31, 0x09},
    {average_pixels, 32, 0x09},
    {average_pixels, 33, 0x09},
    {average_pixels, 34, 0x09},
    {average_pixels, 35, 0x09},
    {average_pixels, 36, 0x09},
    {average_pixels, 37, 0x09},
    {average_pixels, 38, 0x09},
    {average_pixels, 39, 0x09},
    {average_pixels, 40, 0x09},
    {average_pixels, 41, 0x09},
    {average_pixels, 42, 0x09},
    {average_pixels, 43, 0x09},
    {average_pixels, 44, 0x09},
    {average_pixels, 45, 0x09},
    {average_pixels, 46, 0x09},
    {average_pixels, 47, 0x09},
    {average_pixels, 48, 0x09},
    {average_pixels, 49, 0x09},
    {average_pixels, 50, 0x09},
    {average_pixels, 51, 0x09},
    {average_pixels, 52, 0x09},
    {average_pixels, 53, 0x09},
    {average_pixels, 54, 0x09},
    {average_pixels, 55, 0x09},
    {average_pixels, 56, 0x09},
    {average_pixels, 57, 0x09},
    {average_pixels, 58, 0x09},
    {average_pixels, 59, 0x09},
    {average_pixels, 60, 0x09},
    {average_pixels, 61, 0x09},
    {average_pixels, 62, 0x09},
    {average_pixels, 63, 0x09},
    {average_dest, 0, 0xd2},
    {average_dest, 1, 0xad},
    {average_dest, 2, 0xd2},
    {average_dest, 3, 0xa5},
    {average_dest, 4, 0x2f},
    {average_dest, 5, 0x96},
    {average_dest, 6, 0x6d},
    {average_dest, 7, 0x95},
    {average_pixels, 0, 0x10},
    {average_pixels, 1, 0x1f},
    {average_pixels, 2, 0x0f},
    {average_pixels, 3, 0x21},
    {average_pixels, 4, 0x09},
    {average_pixels, 5, 0x20},
    {average_pixels, 6, 0x09},
    {average_pixels, 7, 0x09},
    {average_pixels, 8, 0x0a},
    {average_pixels, 9, 0x20},
    {average_pixels, 10, 0x01},
    {average_pixels, 11, 0x11},
    {average_pixels, 12, 0x21},
    {average_pixels, 13, 0x09},
    {average_pixels, 14, 0x09},
    {average_pixels, 15, 0x09},
    {average_pixels, 16, 0x09},
    {average_pixels, 17, 0x09},
    {average_pixels, 18, 0x10},
    {average_pixels, 19, 0x1f},
    {average_pixels, 20, 0x08},
    {average_pixels, 21, 0x07},
    {average_pixels, 22, 0x09},
    {average_pixels, 23, 0x09},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x1f},
    {average_pixels, 27, 0x09},
    {average_pixels, 28, 0x11},
    {average_pixels, 30, 0x09},
    {average_pixels, 31, 0x09},
    {average_pixels, 32, 0x0f},
    {average_pixels, 33, 0x10},
    {average_pixels, 34, 0x1f},
    {average_pixels, 35, 0x20},
    {average_pixels, 36, 0x08},
    {average_pixels, 37, 0x09},
    {average_pixels, 38, 0x09},
    {average_pixels, 39, 0x09},
    {average_pixels, 41, 0x01},
    {average_pixels, 42, 0x20},
    {average_pixels, 43, 0x09},
    {average_pixels, 44, 0x10},
    {average_pixels, 45, 0x0f},
    {average_pixels, 46, 0x09},
    {average_pixels, 47, 0x09},
    {average_pixels, 48, 0x09},
    {average_pixels, 49, 0x09},
    {average_pixels, 50, 0x09},
    {average_pixels, 51, 0x09},
    {average_pixels, 52, 0x09},
    {average_pixels, 53, 0x09},
    {average_pixels, 54, 0x09},
    {average_pixels, 55, 0x09},
    {average_pixels, 56, 0x09},
    {average_pixels, 57, 0x09},
    {average_pixels, 58, 0x09},
    {average_pixels, 59, 0x09},
    {average_pixels, 60, 0x09},
    {average_pixels, 61, 0x09},
    {average_pixels, 62, 0x09},
    {average_pixels, 63, 0x09},
    {average_dest, 6, 0x10},
    {average_dest, 7, 0xa2},
    {average_dest, 142, 0x6d},
    {average_dest, 143, 0x8a},
    {average_dest, 262, 0xe9},
    {average_dest, 263, 0x85},
    {average_dest, 390, 0x0a},
    {average_dest, 391, 0x86},
    {average_dest, 392, 0xe9},
    {average_dest, 393, 0xa5},
    {average_dest, 398, 0x6d},
    {average_dest, 399, 0x86},
    {average_dest, 400, 0x6a},
    {average_dest, 401, 0x99},
    {average_pixels, 0, 0x10},
    {average_pixels, 1, 0x1f},
    {average_pixels, 2, 0x0f},
    {average_pixels, 3, 0x08},
    {average_pixels, 4, 0x09},
    {average_pixels, 5, 0x20},
    {average_pixels, 6, 0x09},
    {average_pixels, 7, 0x09},
    {average_pixels, 8, 0x0a},
    {average_pixels, 9, 0x20},
    {average_pixels, 10, 0x01},
    {average_pixels, 11, 0x11},
    {average_pixels, 12, 0x21},
    {average_pixels, 13, 0x09},
    {average_pixels, 14, 0x09},
    {average_pixels, 15, 0x09},
    {average_pixels, 16, 0x09},
    {average_pixels, 17, 0x09},
    {average_pixels, 18, 0x10},
    {average_pixels, 19, 0x1f},
    {average_pixels, 20, 0x08},
    {average_pixels, 21, 0x07},
    {average_pixels, 22, 0x09},
    {average_pixels, 23, 0x09},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x1f},
    {average_pixels, 27, 0x09},
    {average_pixels, 28, 0x11},
    {average_pixels, 30, 0x09},
    {average_pixels, 31, 0x09},
    {average_pixels, 32, 0x0f},
    {average_pixels, 33, 0x10},
    {average_pixels, 34, 0x1f},
    {average_pixels, 35, 0x20},
    {average_pixels, 36, 0x08},
    {average_pixels, 37, 0x09},
    {average_pixels, 38, 0x09},
    {average_pixels, 39, 0x09},
    {average_pixels, 41, 0x01},
    {average_pixels, 42, 0x20},
    {average_pixels, 43, 0x09},
    {average_pixels, 44, 0x10},
    {average_pixels, 45, 0x0f},
    {average_pixels, 46, 0x09},
    {average_pixels, 47, 0x09},
    {average_pixels, 48, 0x09},
    {average_pixels, 49, 0x09},
    {average_pixels, 50, 0x09},
    {average_pixels, 51, 0x09},
    {average_pixels, 52, 0x09},
    {average_pixels, 53, 0x09},
    {average_pixels, 54, 0x09},
    {average_pixels, 55, 0x09},
    {average_pixels, 56, 0x09},
    {average_pixels, 57, 0x09},
    {average_pixels, 58, 0x09},
    {average_pixels, 59, 0x09},
    {average_pixels, 60, 0x09},
    {average_pixels, 61, 0x09},
    {average_pixels, 62, 0x09},
    {average_pixels, 63, 0x09},
    {average_dest, 6, 0xdc},
    {average_dest, 7, 0xa5},
    {average_dest, 142, 0x52},
    {average_dest, 143, 0x99},
    {average_dest, 262, 0x6d},
    {average_dest, 263, 0x8a},
    {average_dest, 390, 0x3c},
    {average_dest, 391, 0x8d},
    {average_dest, 392, 0x6d},
    {average_dest, 393, 0xa9},
    {average_dest, 398, 0x3f},
    {average_dest, 399, 0x8c},
    {average_dest, 400, 0x10},
    {average_dest, 401, 0x9e},
    {average_pixels, 0, 0x0f},
    {average_pixels, 1, 0x10},
    {average_pixels, 2, 0x1f},
    {average_pixels, 3, 0x0f},
    {average_pixels, 4, 0x0f},
    {average_pixels, 5, 0x0f},
    {average_pixels, 6, 0x0f},
    {average_pixels, 7, 0x0f},
    {average_pixels, 8, 0x0f},
    {average_pixels, 9, 0x0f},
    {average_pixels, 10, 0x0f},
    {average_pixels, 11, 0x0f},
    {average_pixels, 12, 0x0f},
    {average_pixels, 13, 0x0f},
    {average_pixels, 14, 0x0f},
    {average_pixels, 15, 0x0f},
    {average_pixels, 16, 0x0f},
    {average_pixels, 17, 0x0f},
    {average_pixels, 18, 0x0f},
    {average_pixels, 19, 0x0f},
    {average_pixels, 20, 0x0f},
    {average_pixels, 21, 0x0f},
    {average_pixels, 22, 0x0f},
    {average_pixels, 23, 0x0f},
    {average_pixels, 24, 0x0f},
    {average_pixels, 25, 0x0f},
    {average_pixels, 26, 0x0f},
    {average_pixels, 27, 0x0f},
    {average_pixels, 28, 0x0f},
    {average_pixels, 29, 0x0f},
    {average_pixels, 30, 0x0f},
    {average_pixels, 31, 0x0f},
    {average_pixels, 32, 0x0f},
    {average_pixels, 33, 0x0f},
    {average_pixels, 34, 0x0f},
    {average_pixels, 35, 0x0f},
    {average_pixels, 36, 0x0f},
    {average_pixels, 37, 0x0f},
    {average_pixels, 38, 0x0f},
    {average_pixels, 39, 0x0f},
    {average_pixels, 40, 0x0f},
    {average_pixels, 41, 0x0f},
    {average_pixels, 42, 0x0f},
    {average_pixels, 43, 0x0f},
    {average_pixels, 44, 0x0f},
    {average_pixels, 45, 0x0f},
    {average_pixels, 46, 0x0f},
    {average_pixels, 47, 0x0f},
    {average_pixels, 48, 0x0f},
    {average_pixels, 49, 0x0f},
    {average_pixels, 50, 0x0f},
    {average_pixels, 51, 0x0f},
    {average_pixels, 52, 0x0f},
    {average_pixels, 53, 0x0f},
    {average_pixels, 54, 0x0f},
    {average_pixels, 55, 0x0f},
    {average_pixels, 56, 0x0f},
    {average_pixels, 57, 0x0f},
    {average_pixels, 58, 0x0f},
    {average_pixels, 59, 0x0f},
    {average_pixels, 60, 0x0f},
    {average_pixels, 61, 0x0f},
    {average_pixels, 62, 0x0f},
    {average_pixels, 63, 0x0f},
    {average_dest, 6, 0x0c},
    {average_dest, 7, 0x8a},
    {average_dest, 140, 0x4e},
    {average_dest, 141, 0x8a},
    {average_dest, 258, 0x6d},
    {average_dest, 259, 0x86},
    {average_dest, 390, 0x6d},
    {average_dest, 391, 0x86},
    {average_pixels, 0, 0x09},
    {average_pixels, 1, 0x09},
    {average_pixels, 2, 0x09},
    {average_pixels, 3, 0x09},
    {average_pixels, 4, 0x0d},
    {average_pixels, 5, 0x0d},
    {average_pixels, 6, 0x0d},
    {average_pixels, 7, 0x0d},
    {average_pixels, 8, 0x09},
    {average_pixels, 9, 0x09},
    {average_pixels, 10, 0x09},
    {average_pixels, 11, 0x09},
    {average_pixels, 12, 0x0d},
    {average_pixels, 13, 0x0d},
    {average_pixels, 14, 0x0d},
    {average_pixels, 15, 0x0d},
    {average_pixels, 16, 0x09},
    {average_pixels, 17, 0x09},
    {average_pixels, 18, 0x21},
    {average_pixels, 19, 0x09},
    {average_pixels, 20, 0x0d},
    {average_pixels, 21, 0x0d},
    {average_pixels, 22, 0x0d},
    {average_pixels, 23, 0x0d},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x10},
    {average_pixels, 27, 0x1f},
    {average_pixels, 28, 0x0d},
    {average_pixels, 29, 0x0d},
    {average_pixels, 30, 0x0d},
    {average_pixels, 31, 0x0d},
    {average_pixels, 32, 0x0d},
    {average_pixels, 33, 0x0d},
    {average_pixels, 34, 0x0d},
    {average_pixels, 35, 0x0d},
    {average_pixels, 36, 0x0d},
    {average_pixels, 37, 0x0d},
    {average_pixels, 38, 0x0d},
    {average_pixels, 39, 0x0d},
    {average_pixels, 40, 0x0d},
    {average_pixels, 41, 0x0d},
    {average_pixels, 42, 0x0d},
    {average_pixels, 43, 0x0d},
    {average_pixels, 44, 0x0d},
    {average_pixels, 45, 0x0d},
    {average_pixels, 46, 0x0d},
    {average_pixels, 47, 0x0d},
    {average_pixels, 48, 0x0d},
    {average_pixels, 49, 0x0d},
    {average_pixels, 50, 0x0d},
    {average_pixels, 51, 0x0d},
    {average_pixels, 52, 0x0d},
    {average_pixels, 53, 0x0d},
    {average_pixels, 54, 0x0d},
    {average_pixels, 55, 0x0d},
    {average_pixels, 56, 0x0d},
    {average_pixels, 57, 0x0d},
    {average_pixels, 58, 0x0d},
    {average_pixels, 59, 0x0d},
    {average_pixels, 60, 0x0d},
    {average_pixels, 61, 0x0d},
    {average_pixels, 62, 0x0d},
    {average_pixels, 63, 0x0d},
    {average_dest, 6, 0x6d},
    {average_dest, 7, 0x95},
    {average_pixels, 0, 0x05},
    {average_pixels, 1, 0x06},
    {average_pixels, 2, 0x07},
    {average_pixels, 3, 0x08},
    {average_pixels, 4, 0x0d},
    {average_pixels, 5, 0x0d},
    {average_pixels, 6, 0x0d},
    {average_pixels, 7, 0x0d},
    {average_pixels, 8, 0x06},
    {average_pixels, 9, 0x06},
    {average_pixels, 10, 0x07},
    {average_pixels, 11, 0x08},
    {average_pixels, 12, 0x0d},
    {average_pixels, 13, 0x0d},
    {average_pixels, 14, 0x0d},
    {average_pixels, 15, 0x0d},
    {average_pixels, 16, 0x01},
    {average_pixels, 17, 0x09},
    {average_pixels, 19, 0x0b},
    {average_pixels, 20, 0x0d},
    {average_pixels, 21, 0x0d},
    {average_pixels, 22, 0x0d},
    {average_pixels, 23, 0x0d},
    {average_pixels, 24, 0x01},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x08},
    {average_pixels, 27, 0x09},
    {average_pixels, 28, 0x0d},
    {average_pixels, 29, 0x0d},
    {average_pixels, 30, 0x0d},
    {average_pixels, 31, 0x0d},
    {average_pixels, 32, 0x0d},
    {average_pixels, 33, 0x0d},
    {average_pixels, 34, 0x0d},
    {average_pixels, 35, 0x0d},
    {average_pixels, 36, 0x0d},
    {average_pixels, 37, 0x0d},
    {average_pixels, 38, 0x0d},
    {average_pixels, 39, 0x0d},
    {average_pixels, 40, 0x0d},
    {average_pixels, 41, 0x0d},
    {average_pixels, 42, 0x0d},
    {average_pixels, 43, 0x0d},
    {average_pixels, 44, 0x0d},
    {average_pixels, 45, 0x0d},
    {average_pixels, 46, 0x0d},
    {average_pixels, 47, 0x0d},
    {average_pixels, 48, 0x0d},
    {average_pixels, 49, 0x0d},
    {average_pixels, 50, 0x0d},
    {average_pixels, 51, 0x0d},
    {average_pixels, 52, 0x0d},
    {average_pixels, 53, 0x0d},
    {average_pixels, 54, 0x0d},
    {average_pixels, 55, 0x0d},
    {average_pixels, 56, 0x0d},
    {average_pixels, 57, 0x0d},
    {average_pixels, 58, 0x0d},
    {average_pixels, 59, 0x0d},
    {average_pixels, 60, 0x0d},
    {average_pixels, 61, 0x0d},
    {average_pixels, 62, 0x0d},
    {average_pixels, 63, 0x0d},
    {average_dest, 0, 0x00},
    {average_dest, 1, 0x80},
    {average_dest, 134, 0xe9},
    {average_dest, 135, 0xc5},
    {average_dest, 256, 0x6d},
    {average_dest, 257, 0x8e},
    {average_dest, 390, 0xa9},
    {average_dest, 391, 0xb9},
    {average_pixels, 0, 0x01},
    {average_pixels, 1, 0x02},
    {average_pixels, 2, 0x03},
    {average_pixels, 3, 0x04},
    {average_pixels, 4, 0x09},
    {average_pixels, 5, 0x09},
    {average_pixels, 6, 0x09},
    {average_pixels, 7, 0x09},
    {average_pixels, 8, 0x09},
    {average_pixels, 9, 0x09},
    {average_pixels, 10, 0x09},
    {average_pixels, 11, 0x09},
    {average_pixels, 12, 0x09},
    {average_pixels, 13, 0x09},
    {average_pixels, 14, 0x09},
    {average_pixels, 15, 0x09},
    {average_pixels, 16, 0x09},
    {average_pixels, 17, 0x09},
    {average_pixels, 18, 0x09},
    {average_pixels, 19, 0x09},
    {average_pixels, 20, 0x09},
    {average_pixels, 21, 0x09},
    {average_pixels, 22, 0x09},
    {average_pixels, 23, 0x09},
    {average_pixels, 24, 0x09},
    {average_pixels, 25, 0x09},
    {average_pixels, 26, 0x09},
    {average_pixels, 27, 0x09},
    {average_pixels, 28, 0x09},
    {average_pixels, 29, 0x09},
    {average_pixels, 30, 0x09},
    {average_pixels, 31, 0x09},
    {average_pixels, 32, 0x09},
    {average_pixels, 33, 0x09},
    {average_pixels, 34, 0x09},
    {average_pixels, 35, 0x09},
    {average_pixels, 36, 0x09},
    {average_pixels, 37, 0x09},
    {average_pixels, 38, 0x09},
    {average_pixels, 39, 0x09},
    {average_pixels, 40, 0x09},
    {average_pixels, 41, 0x09},
    {average_pixels, 42, 0x09},
    {average_pixels, 43, 0x09},
    {average_pixels, 44, 0x09},
    {average_pixels, 45, 0x09},
    {average_pixels, 46, 0x09},
    {average_pixels, 47, 0x09},
    {average_pixels, 48, 0x09},
    {average_pixels, 49, 0x09},
    {average_pixels, 50, 0x09},
    {average_pixels, 51, 0x09},
    {average_pixels, 52, 0x09},
    {average_pixels, 53, 0x09},
    {average_pixels, 54, 0x09},
    {average_pixels, 55, 0x09},
    {average_pixels, 56, 0x09},
    {average_pixels, 57, 0x09},
    {average_pixels, 58, 0x09},
    {average_pixels, 59, 0x09},
    {average_pixels, 60, 0x09},
    {average_pixels, 61, 0x09},
    {average_pixels, 62, 0x09},
    {average_pixels, 63, 0x09},
    {average_dest, 2, 0xd2},
    {average_dest, 3, 0x92},
    {average_dest, 4, 0x84},
    {average_dest, 5, 0xa0},
};
enum AverageCalled : uint8_t { average_calls_extent, average_calls_create, average_calls_destroy, average_calls_renderer, average_calls_lock, average_calls_unlock, average_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AverageCall {
    AverageCalled called{};
    uint8_t argument_count{};
    AverageRef arguments[4]{};
    AverageRef result{};
};
inline constexpr AverageCall average_calls[] = {
    {average_calls_extent, 4, {{-1, 6}, {-1, 5}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 5}, {-1, 5}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
    {average_calls_extent, 4, {{-1, 4}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {average_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {average_scratch, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 35}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 37}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 44}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_lock, 1, {{-1, 17}}, {average_device, 0}},
    {average_calls_refresh, 2, {{average_device, 0}, {-1, 86}}, {-1, 0}},
    {average_calls_renderer, 0, {}, {-1, 17}},
    {average_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {average_calls_destroy, 1, {{average_scratch, 0}}, {-1, 0}},
};
// End of reference cases qmtzrzhgyg.

// Reference cases, generated: set pjhpysyqhw, 3 cases. Do not edit by hand.
enum BitmapBuffer : int8_t { bitmap_name_text, bitmap_palette, bitmap_picture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BitmapRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BitmapCase {
    BitmapRef name_text_arg{};
    BitmapRef palette_arg{};
    BitmapRef result{};
    /// Index into bitmap_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BitmapCase bitmap_cases[] = {
    {{bitmap_name_text, 0}, {bitmap_palette, 0}, {bitmap_picture, 0}, 0, 1},
    {{bitmap_name_text, 0}, {-1, 0}, {bitmap_picture, 0}, 1, 1},
    {{bitmap_name_text, 0}, {-1, 0}, {-1, 0}, 2, 2},
};
enum BitmapCalled : uint8_t { bitmap_calls_load, bitmap_calls_fatal };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BitmapCall {
    BitmapCalled called{};
    uint8_t argument_count{};
    BitmapRef arguments[2]{};
    BitmapRef result{};
};
inline constexpr BitmapCall bitmap_calls[] = {
    {bitmap_calls_load, 2, {{-2, 0}, {bitmap_palette, 0}}, {bitmap_picture, 0}},
    {bitmap_calls_load, 2, {{-2, 0}, {-1, 0}}, {bitmap_picture, 0}},
    {bitmap_calls_load, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {bitmap_calls_fatal, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases pjhpysyqhw.

// Reference cases, generated: set hykzgrjrvk, 10 cases. Do not edit by hand.
enum BlitBuffer : int8_t { blit_source, blit_sprite, blit_data, blit_colours, blit_clip, blit_scratch, blit_pixels, blit_dest, blit_parts, blit_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BlitCase {
    const char* name{};
    BlitRef source_arg{};
    uint32_t team{};
    BlitRef dest_arg{};
    int32_t stride{};
    BlitRef clip_arg{};
    int32_t bias{};
    BlitRef source_frame{};
    BlitRef source_palette{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_x{};
    int16_t sprite_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_children{};
    BlitRef sprite_data{};
    uint8_t data_pixels[48]{};
    int32_t clip_bounds[4]{};
    int32_t scratch_size[3]{};
    BlitRef scratch_data{};
    int32_t scratch_clip[4]{};
    uint32_t scratch_flags{};
    BlitRef parts_first{};
    uint16_t child_width{};
    uint16_t child_height{};
    int16_t child_x{};
    int16_t child_y{};
    uint8_t child_key{};
    uint8_t child_encoding{};
    uint8_t child_children{};
    BlitRef child_data{};
    uint8_t result{};
    /// Index into blit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BlitCase blit_cases[] = {
    {"case 0", {blit_source, 0}, 2u, {blit_dest, 8}, 37, {-1, 0}, 1, {blit_sprite, 0}, {blit_colours, 0}, 6u, 5u, 15, 15, 9u, 0u, 0u, {blit_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 0, 99, 0, 3},
    {"case 1", {blit_source, 0}, 2u, {blit_dest, 8}, 37, {blit_clip, 0}, 0, {blit_sprite, 0}, {blit_colours, 0}, 6u, 6u, 15, 15, 9u, 0u, 0u, {blit_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 2, 4, 4}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 99, 78, 3, 3},
    {"case 2", {blit_source, 0}, 14u, {blit_dest, 8}, 37, {blit_clip, 0}, 1, {blit_sprite, 0}, {blit_colours, 0}, 5u, 5u, 15, 15, 9u, 0u, 0u, {blit_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 177, 76, 6, 3},
    {"case 3", {blit_source, 0}, 1u, {blit_dest, 8}, 37, {-1, 0}, 0, {blit_sprite, 0}, {blit_colours, 0}, 4u, 4u, -15, -17, 9u, 0u, 0u, {blit_data, 0}, {0u, 10u, 15u, 16u, 1u, 10u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 253, 67, 9, 3},
    {"case 4", {blit_source, 0}, 15u, {blit_dest, 8}, 37, {-1, 0}, 1, {blit_sprite, 0}, {blit_colours, 0}, 6u, 6u, 15, 15, 9u, 0u, 0u, {blit_data, 0}, {16u, 31u, 15u, 33u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 320, 84, 12, 3},
    {"case 5", {blit_source, 0}, 0u, {blit_dest, 8}, 37, {-1, 0}, 0, {blit_sprite, 0}, {blit_colours, 0}, 6u, 6u, 16, 16, 9u, 0u, 0u, {blit_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 404, 106, 15, 3},
    {"case 6", {blit_source, 0}, 1u, {blit_dest, 8}, 37, {-1, 0}, 0, {blit_sprite, 0}, {blit_colours, 0}, 4u, 4u, 15, 16, 15u, 2u, 0u, {blit_data, 0}, {4u, 1u, 2u, 16u, 31u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 510, 96, 18, 3},
    {"case 7", {blit_source, 0}, 2u, {blit_dest, 8}, 37, {-1, 0}, 1, {blit_sprite, 0}, {blit_colours, 0}, 1u, 1u, 15, 15, 9u, 0u, 0u, {blit_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {1, 1, 1}, {blit_pixels, 0}, {0, 0, 0, 0}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 606, 3, 21, 3},
    {"four literal pixels beyond a two-byte row", {blit_source, 0}, 0u, {blit_dest, 8}, 37, {-1, 0}, 0, {blit_sprite, 0}, {blit_colours, 0}, 4u, 1u, 15, 16, 9u, 1u, 0u, {blit_data, 0}, {2u, 0u, 12u, 1u, 2u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, {-1, 0}, 1u, 609, 72, 24, 3},
    {"row commands in a child picture", {blit_source, 0}, 0u, {blit_dest, 8}, 37, {-1, 0}, 0, {blit_sprite, 0}, {blit_colours, 0}, 4u, 1u, 15, 16, 9u, 0u, 1u, {blit_parts, 0}, {2u, 0u, 12u, 1u, 2u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {blit_pixels, 0}, {0, 0, 7, 7}, 1u, {blit_child, 0}, 4u, 1u, 15, 16, 9u, 1u, 0u, {blit_data, 0}, 1u, 681, 72, 27, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BlitChange blit_changes[] = {
    {blit_pixels, 0, 0x10},
    {blit_pixels, 1, 0x1f},
    {blit_pixels, 2, 0x0f},
    {blit_pixels, 3, 0x08},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x20},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x0a},
    {blit_pixels, 9, 0x20},
    {blit_pixels, 10, 0x01},
    {blit_pixels, 11, 0x11},
    {blit_pixels, 12, 0x21},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x09},
    {blit_pixels, 17, 0x09},
    {blit_pixels, 18, 0x10},
    {blit_pixels, 19, 0x1f},
    {blit_pixels, 20, 0x08},
    {blit_pixels, 21, 0x07},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x1f},
    {blit_pixels, 27, 0x09},
    {blit_pixels, 28, 0x11},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x0f},
    {blit_pixels, 33, 0x10},
    {blit_pixels, 34, 0x1f},
    {blit_pixels, 35, 0x20},
    {blit_pixels, 36, 0x08},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 40, 0x09},
    {blit_pixels, 41, 0x09},
    {blit_pixels, 42, 0x09},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x09},
    {blit_pixels, 45, 0x09},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 8, 0xda},
    {blit_dest, 9, 0x9e},
    {blit_dest, 10, 0xa3},
    {blit_dest, 11, 0x9f},
    {blit_dest, 12, 0x6d},
    {blit_dest, 13, 0x86},
    {blit_dest, 14, 0x6d},
    {blit_dest, 15, 0xc8},
    {blit_dest, 82, 0x1f},
    {blit_dest, 83, 0xda},
    {blit_dest, 86, 0x6d},
    {blit_dest, 87, 0x8e},
    {blit_dest, 88, 0xa3},
    {blit_dest, 89, 0xa7},
    {blit_dest, 160, 0xda},
    {blit_dest, 161, 0x9e},
    {blit_dest, 162, 0xa3},
    {blit_dest, 163, 0x9f},
    {blit_dest, 164, 0x6d},
    {blit_dest, 165, 0xc8},
    {blit_dest, 166, 0x84},
    {blit_dest, 167, 0xc3},
    {blit_dest, 234, 0xa3},
    {blit_dest, 235, 0x9f},
    {blit_dest, 238, 0xa3},
    {blit_dest, 239, 0xa7},
    {blit_dest, 240, 0x84},
    {blit_dest, 241, 0x85},
    {blit_dest, 304, 0x6d},
    {blit_dest, 305, 0x86},
    {blit_dest, 306, 0xda},
    {blit_dest, 307, 0x9e},
    {blit_dest, 308, 0xa3},
    {blit_dest, 309, 0x9f},
    {blit_dest, 312, 0x6d},
    {blit_dest, 313, 0xc8},
    {blit_pixels, 0, 0x09},
    {blit_pixels, 1, 0x09},
    {blit_pixels, 2, 0x09},
    {blit_pixels, 3, 0x09},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x09},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x09},
    {blit_pixels, 9, 0x20},
    {blit_pixels, 10, 0x01},
    {blit_pixels, 11, 0x11},
    {blit_pixels, 12, 0x21},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x09},
    {blit_pixels, 17, 0x09},
    {blit_pixels, 18, 0x10},
    {blit_pixels, 19, 0x1f},
    {blit_pixels, 20, 0x08},
    {blit_pixels, 21, 0x09},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x1f},
    {blit_pixels, 27, 0x09},
    {blit_pixels, 28, 0x11},
    {blit_pixels, 29, 0x09},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x09},
    {blit_pixels, 33, 0x09},
    {blit_pixels, 34, 0x09},
    {blit_pixels, 35, 0x09},
    {blit_pixels, 36, 0x09},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 40, 0x09},
    {blit_pixels, 41, 0x09},
    {blit_pixels, 42, 0x09},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x09},
    {blit_pixels, 45, 0x09},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 160, 0x6d},
    {blit_dest, 161, 0x8e},
    {blit_dest, 162, 0xa3},
    {blit_dest, 163, 0xa7},
    {blit_dest, 234, 0xda},
    {blit_dest, 235, 0x9e},
    {blit_dest, 236, 0xa3},
    {blit_dest, 237, 0x9f},
    {blit_dest, 238, 0x6d},
    {blit_dest, 239, 0xc8},
    {blit_dest, 308, 0xa3},
    {blit_dest, 309, 0x9f},
    {blit_dest, 312, 0xa3},
    {blit_dest, 313, 0xa7},
    {blit_pixels, 0, 0x10},
    {blit_pixels, 1, 0x1f},
    {blit_pixels, 2, 0x0f},
    {blit_pixels, 3, 0x08},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x09},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x20},
    {blit_pixels, 9, 0x0a},
    {blit_pixels, 10, 0x20},
    {blit_pixels, 11, 0x01},
    {blit_pixels, 12, 0x09},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x21},
    {blit_pixels, 17, 0x09},
    {blit_pixels, 18, 0x09},
    {blit_pixels, 19, 0x09},
    {blit_pixels, 20, 0x09},
    {blit_pixels, 21, 0x09},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x09},
    {blit_pixels, 27, 0x09},
    {blit_pixels, 28, 0x09},
    {blit_pixels, 29, 0x09},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x09},
    {blit_pixels, 33, 0x09},
    {blit_pixels, 34, 0x09},
    {blit_pixels, 35, 0x09},
    {blit_pixels, 36, 0x09},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 40, 0x09},
    {blit_pixels, 41, 0x09},
    {blit_pixels, 42, 0x09},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x09},
    {blit_pixels, 45, 0x09},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 8, 0xd2},
    {blit_dest, 9, 0xff},
    {blit_dest, 10, 0xbb},
    {blit_dest, 11, 0xfc},
    {blit_dest, 12, 0x6d},
    {blit_dest, 13, 0x86},
    {blit_dest, 14, 0x6d},
    {blit_dest, 15, 0xc8},
    {blit_dest, 84, 0x1f},
    {blit_dest, 85, 0xda},
    {blit_dest, 88, 0x6d},
    {blit_dest, 89, 0x8e},
    {blit_pixels, 1, 0x0a},
    {blit_pixels, 2, 0x0f},
    {blit_pixels, 3, 0x10},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x09},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x01},
    {blit_pixels, 9, 0x0a},
    {blit_pixels, 10, 0x0a},
    {blit_pixels, 11, 0x20},
    {blit_pixels, 12, 0x09},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x01},
    {blit_pixels, 17, 0x11},
    {blit_pixels, 18, 0x21},
    {blit_pixels, 19, 0x09},
    {blit_pixels, 20, 0x09},
    {blit_pixels, 21, 0x09},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x10},
    {blit_pixels, 27, 0x1f},
    {blit_pixels, 28, 0x09},
    {blit_pixels, 29, 0x09},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x09},
    {blit_pixels, 33, 0x09},
    {blit_pixels, 34, 0x09},
    {blit_pixels, 35, 0x09},
    {blit_pixels, 36, 0x09},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 40, 0x09},
    {blit_pixels, 41, 0x09},
    {blit_pixels, 42, 0x09},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x09},
    {blit_pixels, 45, 0x09},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 2510, 0x84},
    {blit_dest, 2511, 0x85},
    {blit_dest, 2512, 0x1f},
    {blit_dest, 2513, 0xda},
    {blit_pixels, 0, 0x10},
    {blit_pixels, 1, 0x1f},
    {blit_pixels, 2, 0x0f},
    {blit_pixels, 3, 0x21},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x20},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x0a},
    {blit_pixels, 9, 0x20},
    {blit_pixels, 10, 0x01},
    {blit_pixels, 11, 0x11},
    {blit_pixels, 12, 0x21},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x09},
    {blit_pixels, 17, 0x09},
    {blit_pixels, 18, 0x10},
    {blit_pixels, 19, 0x1f},
    {blit_pixels, 20, 0x08},
    {blit_pixels, 21, 0x07},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x1f},
    {blit_pixels, 27, 0x09},
    {blit_pixels, 28, 0x11},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x0f},
    {blit_pixels, 33, 0x10},
    {blit_pixels, 34, 0x1f},
    {blit_pixels, 35, 0x20},
    {blit_pixels, 36, 0x08},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 41, 0x01},
    {blit_pixels, 42, 0x20},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x10},
    {blit_pixels, 45, 0x0f},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 12, 0x6d},
    {blit_dest, 13, 0x86},
    {blit_dest, 82, 0x1f},
    {blit_dest, 83, 0xda},
    {blit_dest, 86, 0x6d},
    {blit_dest, 87, 0x8e},
    {blit_dest, 164, 0x6d},
    {blit_dest, 165, 0xc8},
    {blit_dest, 166, 0x84},
    {blit_dest, 167, 0xc3},
    {blit_dest, 240, 0x84},
    {blit_dest, 241, 0x85},
    {blit_dest, 304, 0x6d},
    {blit_dest, 305, 0x86},
    {blit_dest, 312, 0x6d},
    {blit_dest, 313, 0xc8},
    {blit_dest, 378, 0x84},
    {blit_dest, 379, 0x85},
    {blit_dest, 380, 0x6d},
    {blit_dest, 381, 0x8e},
    {blit_dest, 388, 0x6d},
    {blit_dest, 389, 0x86},
    {blit_pixels, 0, 0x10},
    {blit_pixels, 1, 0x1f},
    {blit_pixels, 2, 0x0f},
    {blit_pixels, 3, 0x08},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x20},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x0a},
    {blit_pixels, 9, 0x20},
    {blit_pixels, 10, 0x01},
    {blit_pixels, 11, 0x11},
    {blit_pixels, 12, 0x21},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x09},
    {blit_pixels, 17, 0x09},
    {blit_pixels, 18, 0x10},
    {blit_pixels, 19, 0x1f},
    {blit_pixels, 20, 0x08},
    {blit_pixels, 21, 0x07},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x1f},
    {blit_pixels, 27, 0x09},
    {blit_pixels, 28, 0x11},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x0f},
    {blit_pixels, 33, 0x10},
    {blit_pixels, 34, 0x1f},
    {blit_pixels, 35, 0x20},
    {blit_pixels, 36, 0x08},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 41, 0x01},
    {blit_pixels, 42, 0x20},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x10},
    {blit_pixels, 45, 0x0f},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 6, 0x56},
    {blit_dest, 7, 0x8f},
    {blit_dest, 8, 0x3f},
    {blit_dest, 9, 0x8c},
    {blit_dest, 10, 0x6d},
    {blit_dest, 11, 0x86},
    {blit_dest, 12, 0x6d},
    {blit_dest, 13, 0xc8},
    {blit_dest, 80, 0x1f},
    {blit_dest, 81, 0xda},
    {blit_dest, 84, 0x6d},
    {blit_dest, 85, 0x8e},
    {blit_dest, 86, 0x3f},
    {blit_dest, 87, 0x94},
    {blit_dest, 158, 0x56},
    {blit_dest, 159, 0x8f},
    {blit_dest, 160, 0x3f},
    {blit_dest, 161, 0x8c},
    {blit_dest, 162, 0x6d},
    {blit_dest, 163, 0xc8},
    {blit_dest, 164, 0x84},
    {blit_dest, 165, 0xc3},
    {blit_dest, 232, 0x3f},
    {blit_dest, 233, 0x8c},
    {blit_dest, 236, 0x3f},
    {blit_dest, 237, 0x94},
    {blit_dest, 238, 0x84},
    {blit_dest, 239, 0x85},
    {blit_dest, 302, 0x6d},
    {blit_dest, 303, 0x86},
    {blit_dest, 304, 0x56},
    {blit_dest, 305, 0x8f},
    {blit_dest, 306, 0x3f},
    {blit_dest, 307, 0x8c},
    {blit_dest, 310, 0x6d},
    {blit_dest, 311, 0xc8},
    {blit_dest, 376, 0x84},
    {blit_dest, 377, 0x85},
    {blit_dest, 378, 0x6d},
    {blit_dest, 379, 0x8e},
    {blit_dest, 384, 0x56},
    {blit_dest, 385, 0x8f},
    {blit_dest, 386, 0x6d},
    {blit_dest, 387, 0x86},
    {blit_pixels, 0, 0x0f},
    {blit_pixels, 1, 0x10},
    {blit_pixels, 2, 0x1f},
    {blit_pixels, 3, 0x0f},
    {blit_pixels, 4, 0x0f},
    {blit_pixels, 5, 0x0f},
    {blit_pixels, 6, 0x0f},
    {blit_pixels, 7, 0x0f},
    {blit_pixels, 8, 0x0f},
    {blit_pixels, 9, 0x0f},
    {blit_pixels, 10, 0x0f},
    {blit_pixels, 11, 0x0f},
    {blit_pixels, 12, 0x0f},
    {blit_pixels, 13, 0x0f},
    {blit_pixels, 14, 0x0f},
    {blit_pixels, 15, 0x0f},
    {blit_pixels, 16, 0x0f},
    {blit_pixels, 17, 0x0f},
    {blit_pixels, 18, 0x0f},
    {blit_pixels, 19, 0x0f},
    {blit_pixels, 20, 0x0f},
    {blit_pixels, 21, 0x0f},
    {blit_pixels, 22, 0x0f},
    {blit_pixels, 23, 0x0f},
    {blit_pixels, 24, 0x0f},
    {blit_pixels, 25, 0x0f},
    {blit_pixels, 26, 0x0f},
    {blit_pixels, 27, 0x0f},
    {blit_pixels, 28, 0x0f},
    {blit_pixels, 29, 0x0f},
    {blit_pixels, 30, 0x0f},
    {blit_pixels, 31, 0x0f},
    {blit_pixels, 32, 0x0f},
    {blit_pixels, 33, 0x0f},
    {blit_pixels, 34, 0x0f},
    {blit_pixels, 35, 0x0f},
    {blit_pixels, 36, 0x0f},
    {blit_pixels, 37, 0x0f},
    {blit_pixels, 38, 0x0f},
    {blit_pixels, 39, 0x0f},
    {blit_pixels, 40, 0x0f},
    {blit_pixels, 41, 0x0f},
    {blit_pixels, 42, 0x0f},
    {blit_pixels, 43, 0x0f},
    {blit_pixels, 44, 0x0f},
    {blit_pixels, 45, 0x0f},
    {blit_pixels, 46, 0x0f},
    {blit_pixels, 47, 0x0f},
    {blit_pixels, 48, 0x0f},
    {blit_pixels, 49, 0x0f},
    {blit_pixels, 50, 0x0f},
    {blit_pixels, 51, 0x0f},
    {blit_pixels, 52, 0x0f},
    {blit_pixels, 53, 0x0f},
    {blit_pixels, 54, 0x0f},
    {blit_pixels, 55, 0x0f},
    {blit_pixels, 56, 0x0f},
    {blit_pixels, 57, 0x0f},
    {blit_pixels, 58, 0x0f},
    {blit_pixels, 59, 0x0f},
    {blit_pixels, 60, 0x0f},
    {blit_pixels, 61, 0x0f},
    {blit_pixels, 62, 0x0f},
    {blit_pixels, 63, 0x0f},
    {blit_dest, 8, 0x6d},
    {blit_dest, 9, 0x86},
    {blit_dest, 10, 0x08},
    {blit_dest, 11, 0x95},
    {blit_dest, 12, 0xf1},
    {blit_dest, 13, 0x95},
    {blit_dest, 14, 0x6d},
    {blit_dest, 15, 0x86},
    {blit_dest, 82, 0x6d},
    {blit_dest, 83, 0x86},
    {blit_dest, 84, 0x6d},
    {blit_dest, 85, 0x86},
    {blit_dest, 86, 0x6d},
    {blit_dest, 87, 0x86},
    {blit_dest, 88, 0x6d},
    {blit_dest, 89, 0x86},
    {blit_dest, 156, 0x6d},
    {blit_dest, 157, 0x86},
    {blit_dest, 158, 0x6d},
    {blit_dest, 159, 0x86},
    {blit_dest, 160, 0x6d},
    {blit_dest, 161, 0x86},
    {blit_dest, 162, 0x6d},
    {blit_dest, 163, 0x86},
    {blit_dest, 230, 0x6d},
    {blit_dest, 231, 0x86},
    {blit_dest, 232, 0x6d},
    {blit_dest, 233, 0x86},
    {blit_dest, 234, 0x6d},
    {blit_dest, 235, 0x86},
    {blit_dest, 236, 0x6d},
    {blit_dest, 237, 0x86},
    {blit_pixels, 0, 0x10},
    {blit_dest, 8, 0xda},
    {blit_dest, 9, 0x9e},
    {blit_pixels, 0, 0x01},
    {blit_pixels, 1, 0x02},
    {blit_pixels, 2, 0x03},
    {blit_pixels, 3, 0x04},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x09},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x09},
    {blit_pixels, 9, 0x09},
    {blit_pixels, 10, 0x09},
    {blit_pixels, 11, 0x09},
    {blit_pixels, 12, 0x09},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x09},
    {blit_pixels, 17, 0x09},
    {blit_pixels, 18, 0x09},
    {blit_pixels, 19, 0x09},
    {blit_pixels, 20, 0x09},
    {blit_pixels, 21, 0x09},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x09},
    {blit_pixels, 27, 0x09},
    {blit_pixels, 28, 0x09},
    {blit_pixels, 29, 0x09},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x09},
    {blit_pixels, 33, 0x09},
    {blit_pixels, 34, 0x09},
    {blit_pixels, 35, 0x09},
    {blit_pixels, 36, 0x09},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 40, 0x09},
    {blit_pixels, 41, 0x09},
    {blit_pixels, 42, 0x09},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x09},
    {blit_pixels, 45, 0x09},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 8, 0x6d},
    {blit_dest, 9, 0x8e},
    {blit_dest, 10, 0x36},
    {blit_dest, 11, 0x97},
    {blit_dest, 12, 0x00},
    {blit_dest, 13, 0x9c},
    {blit_dest, 14, 0xe9},
    {blit_dest, 15, 0xa4},
    {blit_pixels, 0, 0x01},
    {blit_pixels, 1, 0x02},
    {blit_pixels, 2, 0x03},
    {blit_pixels, 3, 0x04},
    {blit_pixels, 4, 0x09},
    {blit_pixels, 5, 0x09},
    {blit_pixels, 6, 0x09},
    {blit_pixels, 7, 0x09},
    {blit_pixels, 8, 0x09},
    {blit_pixels, 9, 0x09},
    {blit_pixels, 10, 0x09},
    {blit_pixels, 11, 0x09},
    {blit_pixels, 12, 0x09},
    {blit_pixels, 13, 0x09},
    {blit_pixels, 14, 0x09},
    {blit_pixels, 15, 0x09},
    {blit_pixels, 16, 0x09},
    {blit_pixels, 17, 0x09},
    {blit_pixels, 18, 0x09},
    {blit_pixels, 19, 0x09},
    {blit_pixels, 20, 0x09},
    {blit_pixels, 21, 0x09},
    {blit_pixels, 22, 0x09},
    {blit_pixels, 23, 0x09},
    {blit_pixels, 24, 0x09},
    {blit_pixels, 25, 0x09},
    {blit_pixels, 26, 0x09},
    {blit_pixels, 27, 0x09},
    {blit_pixels, 28, 0x09},
    {blit_pixels, 29, 0x09},
    {blit_pixels, 30, 0x09},
    {blit_pixels, 31, 0x09},
    {blit_pixels, 32, 0x09},
    {blit_pixels, 33, 0x09},
    {blit_pixels, 34, 0x09},
    {blit_pixels, 35, 0x09},
    {blit_pixels, 36, 0x09},
    {blit_pixels, 37, 0x09},
    {blit_pixels, 38, 0x09},
    {blit_pixels, 39, 0x09},
    {blit_pixels, 40, 0x09},
    {blit_pixels, 41, 0x09},
    {blit_pixels, 42, 0x09},
    {blit_pixels, 43, 0x09},
    {blit_pixels, 44, 0x09},
    {blit_pixels, 45, 0x09},
    {blit_pixels, 46, 0x09},
    {blit_pixels, 47, 0x09},
    {blit_pixels, 48, 0x09},
    {blit_pixels, 49, 0x09},
    {blit_pixels, 50, 0x09},
    {blit_pixels, 51, 0x09},
    {blit_pixels, 52, 0x09},
    {blit_pixels, 53, 0x09},
    {blit_pixels, 54, 0x09},
    {blit_pixels, 55, 0x09},
    {blit_pixels, 56, 0x09},
    {blit_pixels, 57, 0x09},
    {blit_pixels, 58, 0x09},
    {blit_pixels, 59, 0x09},
    {blit_pixels, 60, 0x09},
    {blit_pixels, 61, 0x09},
    {blit_pixels, 62, 0x09},
    {blit_pixels, 63, 0x09},
    {blit_dest, 8, 0x6d},
    {blit_dest, 9, 0x8e},
    {blit_dest, 10, 0x36},
    {blit_dest, 11, 0x97},
    {blit_dest, 12, 0x00},
    {blit_dest, 13, 0x9c},
    {blit_dest, 14, 0xe9},
    {blit_dest, 15, 0xa4},
};
enum BlitCalled : uint8_t { blit_calls_extent, blit_calls_create, blit_calls_destroy };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BlitCall {
    BlitCalled called{};
    uint8_t argument_count{};
    BlitRef arguments[4]{};
    BlitRef result{};
};
inline constexpr BlitCall blit_calls[] = {
    {blit_calls_extent, 4, {{-1, 6}, {-1, 5}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 5}, {-1, 5}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 1}, {-1, 1}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 4}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
    {blit_calls_extent, 4, {{-1, 4}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {blit_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {blit_scratch, 0}},
    {blit_calls_destroy, 1, {{blit_scratch, 0}}, {-1, 0}},
};
// End of reference cases hykzgrjrvk.

// Reference cases, generated: set sprprmrtgs, 1 case. Do not edit by hand.
enum ClearBuffer : int8_t { clear_effect, clear_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearCase {
    ClearRef effect_arg{};
    uint32_t effect_start{};
    uint32_t effect_mid{};
    uint32_t effect_last{};
    uint32_t effect_handle{};
    ClearRef result{};
    /// Index into clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ClearCase clear_cases[] = {
    {{clear_effect, 0}, 4293844428u, 2882400018u, 305419896u, 704u, {clear_effect, 0}, 0, 14, 0, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearChange clear_changes[] = {
    {clear_effect, 0, 0x00},
    {clear_effect, 1, 0x00},
    {clear_effect, 2, 0x00},
    {clear_effect, 3, 0x00},
    {clear_effect, 388, 0x00},
    {clear_effect, 389, 0x00},
    {clear_effect, 390, 0x00},
    {clear_effect, 391, 0x00},
    {clear_effect, 1020, 0x00},
    {clear_effect, 1021, 0x00},
    {clear_effect, 1022, 0x00},
    {clear_effect, 1023, 0x00},
    {clear_effect, 1024, 0x2c},
    {clear_effect, 1025, 0x03},
};
enum ClearCalled : uint8_t { clear_calls_renderer, clear_calls_lock, clear_calls_unlock, clear_calls_create };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClearCall {
    ClearCalled called{};
    uint8_t argument_count{};
    ClearRef arguments[2]{};
    ClearRef result{};
};
inline constexpr ClearCall clear_calls[] = {
    {clear_calls_renderer, 0, {}, {-1, 17}},
    {clear_calls_lock, 1, {{-1, 17}}, {clear_device, 0}},
    {clear_calls_create, 2, {{clear_device, 0}, {clear_effect, 0}}, {-1, 812}},
    {clear_calls_renderer, 0, {}, {-1, 17}},
    {clear_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
};
// End of reference cases sprprmrtgs.

// Reference cases, generated: set vsmpjzxtnv, 1 case. Do not edit by hand.
enum CopyBuffer : int8_t { copy_effect, copy_source, copy_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CopyCase {
    CopyRef effect_arg{};
    CopyRef source_arg{};
    uint32_t effect_start{};
    uint32_t effect_mid{};
    uint32_t effect_last{};
    uint32_t effect_handle{};
    uint32_t source_start{};
    uint32_t source_mid{};
    uint32_t source_last{};
    CopyRef result{};
    /// Index into copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CopyCase copy_cases[] = {
    {{copy_effect, 0}, {copy_source, 0}, 4293844428u, 2882400018u, 305419896u, 704u, 17u, 675887821u, 6719641u, {copy_effect, 0}, 0, 14, 0, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CopyChange copy_changes[] = {
    {copy_effect, 0, 0x11},
    {copy_effect, 1, 0x00},
    {copy_effect, 2, 0x00},
    {copy_effect, 3, 0x00},
    {copy_effect, 388, 0xcd},
    {copy_effect, 389, 0x3a},
    {copy_effect, 390, 0x49},
    {copy_effect, 391, 0x28},
    {copy_effect, 1020, 0x99},
    {copy_effect, 1021, 0x88},
    {copy_effect, 1022, 0x66},
    {copy_effect, 1023, 0x00},
    {copy_effect, 1024, 0x2c},
    {copy_effect, 1025, 0x03},
};
enum CopyCalled : uint8_t { copy_calls_renderer, copy_calls_lock, copy_calls_unlock, copy_calls_create };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyCall {
    CopyCalled called{};
    uint8_t argument_count{};
    CopyRef arguments[2]{};
    CopyRef result{};
};
inline constexpr CopyCall copy_calls[] = {
    {copy_calls_renderer, 0, {}, {-1, 17}},
    {copy_calls_lock, 1, {{-1, 17}}, {copy_device, 0}},
    {copy_calls_create, 2, {{copy_device, 0}, {copy_effect, 0}}, {-1, 812}},
    {copy_calls_renderer, 0, {}, {-1, 17}},
    {copy_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
};
// End of reference cases vsmpjzxtnv.

// Reference cases, generated: set yjmrvzxwhn, 5 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CountsCase {
    uint8_t enabled{};
    int32_t min_x{};
    int32_t min_y{};
    int32_t max_x{};
    int32_t max_y{};
    int32_t polys{};
    int32_t shadows{};
    int32_t total_x{};
    int32_t total_y{};
    int32_t most_polys{};
    int32_t most_shadows{};
    int32_t textures{};
    int32_t most_textures{};
    int32_t bytes{};
    int32_t most_bytes{};
    int32_t changed{};
    int32_t most_changed{};
    int32_t changed_bytes{};
    int32_t most_changed_bytes{};
    bool min_x_written{};
    int32_t min_x_after{};
    bool min_y_written{};
    int32_t min_y_after{};
    bool max_x_written{};
    int32_t max_x_after{};
    bool max_y_written{};
    int32_t max_y_after{};
    bool polys_written{};
    int32_t polys_after{};
    bool shadows_written{};
    int32_t shadows_after{};
    bool total_x_written{};
    int32_t total_x_after{};
    bool total_y_written{};
    int32_t total_y_after{};
    bool most_polys_written{};
    int32_t most_polys_after{};
    bool most_shadows_written{};
    int32_t most_shadows_after{};
    bool changed_written{};
    int32_t changed_after{};
    bool most_changed_written{};
    int32_t most_changed_after{};
    bool changed_bytes_written{};
    int32_t changed_bytes_after{};
    bool most_changed_bytes_written{};
    int32_t most_changed_bytes_after{};
    /// Index into counts_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CountsCase counts_cases[] = {
    {0u, 12, -19, 48, 72, 4, 5, -50, 27, 3, 3, 65, 84, 321, 766, 12, 4, 418, 100, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 4},
    {1u, 12, -19, 48, 72, 1, 0, -50, 27, 3, 3, 65, 84, 321, 766, 3, 4, 42, 100, true, 2147483647, true, 2147483647, true, (-2147483647 - 1), true, (-2147483647 - 1), true, 0, false, 0, true, 0, true, 0, false, 0, false, 0, true, 0, false, 0, true, 0, false, 0, 4, 10},
    {1u, 12, -19, 48, 72, 0, 9, -50, 27, 3, 3, 65, 84, 321, 766, 1, 4, 7812, 100, true, 2147483647, true, 2147483647, true, (-2147483647 - 1), true, (-2147483647 - 1), false, 0, true, 0, true, 0, true, 0, false, 0, true, 9, true, 0, false, 0, true, 0, true, 7812, 14, 10},
    {2u, 12, -19, 48, 72, 7, 2, -50, 27, 3, 3, 65, 84, 321, 766, 17, 4, 34, 100, true, 2147483647, true, 2147483647, true, (-2147483647 - 1), true, (-2147483647 - 1), true, 0, true, 0, true, 0, true, 0, true, 7, false, 0, true, 0, true, 17, true, 0, false, 0, 24, 10},
    {1u, 12, -19, 48, 72, 3, 3, -50, 27, 3, 3, 65, 84, 321, 766, 4, 4, 100, 100, true, 2147483647, true, 2147483647, true, (-2147483647 - 1), true, (-2147483647 - 1), true, 0, true, 0, true, 0, true, 0, false, 0, false, 0, true, 0, false, 0, true, 0, false, 0, 34, 10},
};
enum CountsCalled : uint8_t { counts_calls_font, counts_calls_lock, counts_calls_unlock, counts_calls_line };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CountsCall {
    CountsCalled called{};
    uint8_t argument_count{};
    CountsRef arguments[6]{};
    CountsRef result{};
};
inline constexpr CountsCall counts_calls[] = {
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_lock, 1, {{-1, 20}}, {-1, 21}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_unlock, 1, {{-1, 20}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_lock, 1, {{-1, 20}}, {-1, 21}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 310}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 320}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 330}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 340}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 350}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 360}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_unlock, 1, {{-1, 20}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_lock, 1, {{-1, 20}}, {-1, 21}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 310}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 320}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 330}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 340}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 350}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 360}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_unlock, 1, {{-1, 20}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_lock, 1, {{-1, 20}}, {-1, 21}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 310}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 320}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 330}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 340}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 350}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 360}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_unlock, 1, {{-1, 20}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_lock, 1, {{-1, 20}}, {-1, 21}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 310}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 320}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 330}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 340}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 350}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_line, 6, {{-1, 21}, {-1, 5}, {-1, 360}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {counts_calls_font, 0, {}, {-1, 20}},
    {counts_calls_unlock, 1, {{-1, 20}}, {-1, 0}},
};
// End of reference cases yjmrvzxwhn.

// Reference cases, generated: set tnpnqsrzjs, 11 cases. Do not edit by hand.
enum EdgesBuffer : int8_t { edges_source, edges_sprite, edges_data, edges_colours, edges_clip, edges_scratch, edges_pixels, edges_dest, edges_edges, edges_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EdgesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EdgesCase {
    const char* name{};
    EdgesRef source_arg{};
    uint32_t team{};
    EdgesRef edges_arg{};
    EdgesRef clip_arg{};
    int32_t bias{};
    EdgesRef source_frame{};
    EdgesRef source_palette{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_x{};
    int16_t sprite_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    EdgesRef sprite_data{};
    uint8_t data_pixels[48]{};
    int32_t clip_bounds[4]{};
    int32_t scratch_size[3]{};
    EdgesRef scratch_data{};
    int32_t scratch_clip[4]{};
    uint32_t scratch_flags{};
    uint32_t edges_shift{};
    uint32_t edges_split_x{};
    uint32_t edges_width{};
    uint32_t edges_split_y{};
    uint32_t edges_height{};
    EdgesRef edges_planes[4]{};
    uint32_t edges_handles[4]{};
    uint8_t result{};
    /// Index into edges_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edges_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EdgesCase edges_cases[] = {
    {"case 0", {edges_source, 0}, 2u, {edges_edges, 0}, {-1, 0}, 1, {edges_sprite, 0}, {edges_colours, 0}, 6u, 5u, 15, 15, 9u, 0u, {edges_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 3u, 7u, 2u, 6u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 0, 99, 0, 23},
    {"case 1", {edges_source, 0}, 2u, {edges_edges, 0}, {edges_clip, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 6u, 6u, 15, 15, 9u, 0u, {edges_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 2, 4, 4}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 4u, 8u, 4u, 8u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 99, 78, 23, 23},
    {"case 2", {edges_source, 0}, 14u, {edges_edges, 0}, {edges_clip, 0}, 1, {edges_sprite, 0}, {edges_colours, 0}, 5u, 5u, 15, 15, 9u, 0u, {edges_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 3u, 3u, 4u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 177, 72, 46, 23},
    {"case 3", {edges_source, 0}, 1u, {edges_edges, 0}, {-1, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 4u, 4u, 15, 15, 9u, 0u, {edges_data, 0}, {0u, 10u, 15u, 16u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 2u, 6u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 249, 81, 69, 23},
    {"case 4", {edges_source, 0}, 15u, {edges_edges, 0}, {-1, 0}, 1, {edges_sprite, 0}, {edges_colours, 0}, 6u, 6u, 15, 15, 9u, 0u, {edges_data, 0}, {16u, 31u, 15u, 33u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 3u, 7u, 3u, 7u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 330, 104, 92, 23},
    {"case 5", {edges_source, 0}, 0u, {edges_edges, 0}, {-1, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 6u, 6u, 15, 15, 9u, 0u, {edges_data, 0}, {16u, 31u, 15u, 8u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 3u, 7u, 3u, 7u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 434, 106, 115, 23},
    {"case 6", {edges_source, 0}, 1u, {edges_edges, 0}, {-1, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 4u, 4u, 15, 16, 15u, 2u, {edges_data, 0}, {4u, 1u, 2u, 16u, 31u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 5u, 2u, 5u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 540, 96, 138, 23},
    {"case 7", {edges_source, 0}, 1u, {edges_edges, 0}, {-1, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 4u, 4u, 15, 16, 1u, 0u, {edges_data, 0}, {0u, 10u, 15u, 16u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 9u, 10u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 636, 113, 161, 23},
    {"case 8", {edges_source, 0}, 1u, {edges_edges, 0}, {edges_clip, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 4u, 4u, 15, 15, 13u, 0u, {edges_data, 0}, {0u, 10u, 15u, 16u, 9u, 32u, 10u, 32u, 1u, 17u, 33u, 9u, 9u, 9u, 16u, 31u, 8u, 7u, 9u, 9u, 31u, 9u, 17u, 0u, 15u, 16u, 31u, 32u, 8u, 9u, 0u, 1u, 32u, 9u, 16u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 1, 2, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 2u, 6u, 2u, 6u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 749, 70, 184, 23},
    {"case 9", {edges_source, 0}, 1u, {edges_edges, 0}, {-1, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 4u, 4u, 15, 15, 9u, 0u, {edges_data, 0}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 3u, 3u, 3u, 4u, 4u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 819, 82, 207, 23},
    {"four literal pixels beyond a two-byte row", {edges_source, 0}, 0u, {edges_edges, 0}, {-1, 0}, 0, {edges_sprite, 0}, {edges_colours, 0}, 4u, 1u, 15, 16, 9u, 1u, {edges_data, 0}, {2u, 0u, 12u, 1u, 2u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 2}, {8, 8, 8}, {edges_pixels, 0}, {0, 0, 7, 7}, 1u, 0u, 4u, 8u, 1u, 5u, {{edges_dest, 0}, {edges_dest, 128}, {edges_dest, 256}, {edges_dest, 384}}, {35u, 37u, 44u, 86u}, 1u, 901, 72, 230, 23},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EdgesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EdgesChange edges_changes[] = {
    {edges_pixels, 0, 0x10},
    {edges_pixels, 1, 0x1f},
    {edges_pixels, 2, 0x0f},
    {edges_pixels, 3, 0x08},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x20},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x0a},
    {edges_pixels, 9, 0x20},
    {edges_pixels, 10, 0x01},
    {edges_pixels, 11, 0x11},
    {edges_pixels, 12, 0x21},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x09},
    {edges_pixels, 17, 0x09},
    {edges_pixels, 18, 0x10},
    {edges_pixels, 19, 0x1f},
    {edges_pixels, 20, 0x08},
    {edges_pixels, 21, 0x07},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x1f},
    {edges_pixels, 27, 0x09},
    {edges_pixels, 28, 0x11},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x0f},
    {edges_pixels, 33, 0x10},
    {edges_pixels, 34, 0x1f},
    {edges_pixels, 35, 0x20},
    {edges_pixels, 36, 0x08},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 40, 0x09},
    {edges_pixels, 41, 0x09},
    {edges_pixels, 42, 0x09},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x09},
    {edges_pixels, 45, 0x09},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 0, 0xda},
    {edges_dest, 1, 0x9e},
    {edges_dest, 2, 0xa3},
    {edges_dest, 3, 0x9f},
    {edges_dest, 4, 0x6d},
    {edges_dest, 5, 0x86},
    {edges_dest, 6, 0x1f},
    {edges_dest, 7, 0xda},
    {edges_dest, 10, 0x6d},
    {edges_dest, 11, 0x8e},
    {edges_dest, 134, 0x6d},
    {edges_dest, 135, 0xc8},
    {edges_dest, 142, 0xa3},
    {edges_dest, 143, 0xa7},
    {edges_dest, 260, 0xda},
    {edges_dest, 261, 0x9e},
    {edges_dest, 266, 0xa3},
    {edges_dest, 267, 0x9f},
    {edges_dest, 268, 0x6d},
    {edges_dest, 269, 0x86},
    {edges_dest, 270, 0xda},
    {edges_dest, 271, 0x9e},
    {edges_dest, 272, 0xa3},
    {edges_dest, 273, 0x9f},
    {edges_dest, 390, 0xa3},
    {edges_dest, 391, 0x9f},
    {edges_dest, 392, 0x6d},
    {edges_dest, 393, 0xc8},
    {edges_dest, 394, 0x84},
    {edges_dest, 395, 0xc3},
    {edges_dest, 400, 0xa3},
    {edges_dest, 401, 0xa7},
    {edges_dest, 402, 0x84},
    {edges_dest, 403, 0x85},
    {edges_dest, 408, 0x6d},
    {edges_dest, 409, 0xc8},
    {edges_pixels, 0, 0x09},
    {edges_pixels, 1, 0x09},
    {edges_pixels, 2, 0x09},
    {edges_pixels, 3, 0x09},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x09},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x09},
    {edges_pixels, 9, 0x20},
    {edges_pixels, 10, 0x01},
    {edges_pixels, 11, 0x11},
    {edges_pixels, 12, 0x21},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x09},
    {edges_pixels, 17, 0x09},
    {edges_pixels, 18, 0x10},
    {edges_pixels, 19, 0x1f},
    {edges_pixels, 20, 0x08},
    {edges_pixels, 21, 0x09},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x1f},
    {edges_pixels, 27, 0x09},
    {edges_pixels, 28, 0x11},
    {edges_pixels, 29, 0x09},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x09},
    {edges_pixels, 33, 0x09},
    {edges_pixels, 34, 0x09},
    {edges_pixels, 35, 0x09},
    {edges_pixels, 36, 0x09},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 40, 0x09},
    {edges_pixels, 41, 0x09},
    {edges_pixels, 42, 0x09},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x09},
    {edges_pixels, 45, 0x09},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 20, 0x6d},
    {edges_dest, 21, 0x8e},
    {edges_dest, 22, 0xa3},
    {edges_dest, 23, 0xa7},
    {edges_dest, 28, 0xda},
    {edges_dest, 29, 0x9e},
    {edges_dest, 30, 0xa3},
    {edges_dest, 31, 0x9f},
    {edges_dest, 158, 0x6d},
    {edges_dest, 159, 0xc8},
    {edges_dest, 260, 0xa3},
    {edges_dest, 261, 0x9f},
    {edges_dest, 390, 0xa3},
    {edges_dest, 391, 0xa7},
    {edges_pixels, 0, 0x10},
    {edges_pixels, 1, 0x1f},
    {edges_pixels, 2, 0x0f},
    {edges_pixels, 3, 0x08},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x09},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x20},
    {edges_pixels, 9, 0x0a},
    {edges_pixels, 10, 0x20},
    {edges_pixels, 11, 0x01},
    {edges_pixels, 12, 0x09},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x21},
    {edges_pixels, 17, 0x09},
    {edges_pixels, 18, 0x09},
    {edges_pixels, 19, 0x09},
    {edges_pixels, 20, 0x09},
    {edges_pixels, 21, 0x09},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x09},
    {edges_pixels, 27, 0x09},
    {edges_pixels, 28, 0x09},
    {edges_pixels, 29, 0x09},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x09},
    {edges_pixels, 33, 0x09},
    {edges_pixels, 34, 0x09},
    {edges_pixels, 35, 0x09},
    {edges_pixels, 36, 0x09},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 40, 0x09},
    {edges_pixels, 41, 0x09},
    {edges_pixels, 42, 0x09},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x09},
    {edges_pixels, 45, 0x09},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 0, 0xd2},
    {edges_dest, 1, 0xff},
    {edges_dest, 2, 0xbb},
    {edges_dest, 3, 0xfc},
    {edges_dest, 6, 0x1f},
    {edges_dest, 7, 0xda},
    {edges_dest, 134, 0x6d},
    {edges_dest, 135, 0x86},
    {edges_pixels, 1, 0x0a},
    {edges_pixels, 2, 0x0f},
    {edges_pixels, 3, 0x10},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x09},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x09},
    {edges_pixels, 9, 0x20},
    {edges_pixels, 10, 0x0a},
    {edges_pixels, 11, 0x20},
    {edges_pixels, 12, 0x09},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x01},
    {edges_pixels, 17, 0x11},
    {edges_pixels, 18, 0x21},
    {edges_pixels, 19, 0x09},
    {edges_pixels, 20, 0x09},
    {edges_pixels, 21, 0x09},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x10},
    {edges_pixels, 27, 0x1f},
    {edges_pixels, 28, 0x09},
    {edges_pixels, 29, 0x09},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x09},
    {edges_pixels, 33, 0x09},
    {edges_pixels, 34, 0x09},
    {edges_pixels, 35, 0x09},
    {edges_pixels, 36, 0x09},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 40, 0x09},
    {edges_pixels, 41, 0x09},
    {edges_pixels, 42, 0x09},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x09},
    {edges_pixels, 45, 0x09},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 4, 0x84},
    {edges_dest, 5, 0x85},
    {edges_dest, 6, 0x1f},
    {edges_dest, 7, 0xda},
    {edges_dest, 142, 0x6d},
    {edges_dest, 143, 0x86},
    {edges_dest, 144, 0x08},
    {edges_dest, 145, 0x95},
    {edges_dest, 260, 0x6d},
    {edges_dest, 261, 0x8e},
    {edges_dest, 262, 0xf1},
    {edges_dest, 263, 0x9d},
    {edges_dest, 390, 0x1f},
    {edges_dest, 391, 0xda},
    {edges_dest, 406, 0x08},
    {edges_dest, 407, 0x95},
    {edges_dest, 408, 0xf1},
    {edges_dest, 409, 0x95},
    {edges_pixels, 0, 0x10},
    {edges_pixels, 1, 0x1f},
    {edges_pixels, 2, 0x0f},
    {edges_pixels, 3, 0x21},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x20},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x0a},
    {edges_pixels, 9, 0x20},
    {edges_pixels, 10, 0x01},
    {edges_pixels, 11, 0x11},
    {edges_pixels, 12, 0x21},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x09},
    {edges_pixels, 17, 0x09},
    {edges_pixels, 18, 0x10},
    {edges_pixels, 19, 0x1f},
    {edges_pixels, 20, 0x08},
    {edges_pixels, 21, 0x07},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x1f},
    {edges_pixels, 27, 0x09},
    {edges_pixels, 28, 0x11},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x0f},
    {edges_pixels, 33, 0x10},
    {edges_pixels, 34, 0x1f},
    {edges_pixels, 35, 0x20},
    {edges_pixels, 36, 0x08},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 41, 0x01},
    {edges_pixels, 42, 0x20},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x10},
    {edges_pixels, 45, 0x0f},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 0, 0x84},
    {edges_dest, 1, 0x85},
    {edges_dest, 2, 0x6d},
    {edges_dest, 3, 0x86},
    {edges_dest, 4, 0x6d},
    {edges_dest, 5, 0x86},
    {edges_dest, 6, 0x1f},
    {edges_dest, 7, 0xda},
    {edges_dest, 10, 0x6d},
    {edges_dest, 11, 0x8e},
    {edges_dest, 16, 0x84},
    {edges_dest, 17, 0x85},
    {edges_dest, 142, 0x6d},
    {edges_dest, 143, 0x8e},
    {edges_dest, 150, 0x6d},
    {edges_dest, 151, 0x86},
    {edges_dest, 152, 0x6d},
    {edges_dest, 153, 0xc8},
    {edges_dest, 154, 0x84},
    {edges_dest, 155, 0xc3},
    {edges_dest, 260, 0x6d},
    {edges_dest, 261, 0x86},
    {edges_dest, 262, 0x6d},
    {edges_dest, 263, 0x86},
    {edges_dest, 264, 0x84},
    {edges_dest, 265, 0x85},
    {edges_dest, 266, 0x6d},
    {edges_dest, 267, 0x86},
    {edges_dest, 268, 0x84},
    {edges_dest, 269, 0x85},
    {edges_dest, 270, 0x6d},
    {edges_dest, 271, 0x8e},
    {edges_dest, 392, 0x6d},
    {edges_dest, 393, 0x8e},
    {edges_dest, 394, 0x84},
    {edges_dest, 395, 0x85},
    {edges_dest, 400, 0x6d},
    {edges_dest, 401, 0xc8},
    {edges_dest, 408, 0x84},
    {edges_dest, 409, 0x85},
    {edges_dest, 410, 0x6d},
    {edges_dest, 411, 0x86},
    {edges_pixels, 0, 0x10},
    {edges_pixels, 1, 0x1f},
    {edges_pixels, 2, 0x0f},
    {edges_pixels, 3, 0x08},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x20},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x0a},
    {edges_pixels, 9, 0x20},
    {edges_pixels, 10, 0x01},
    {edges_pixels, 11, 0x11},
    {edges_pixels, 12, 0x21},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x09},
    {edges_pixels, 17, 0x09},
    {edges_pixels, 18, 0x10},
    {edges_pixels, 19, 0x1f},
    {edges_pixels, 20, 0x08},
    {edges_pixels, 21, 0x07},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x1f},
    {edges_pixels, 27, 0x09},
    {edges_pixels, 28, 0x11},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x0f},
    {edges_pixels, 33, 0x10},
    {edges_pixels, 34, 0x1f},
    {edges_pixels, 35, 0x20},
    {edges_pixels, 36, 0x08},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 41, 0x01},
    {edges_pixels, 42, 0x20},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x10},
    {edges_pixels, 45, 0x0f},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 6, 0x56},
    {edges_dest, 7, 0x8f},
    {edges_dest, 8, 0x3f},
    {edges_dest, 9, 0x8c},
    {edges_dest, 10, 0x6d},
    {edges_dest, 11, 0x86},
    {edges_dest, 12, 0x1f},
    {edges_dest, 13, 0xda},
    {edges_dest, 16, 0x6d},
    {edges_dest, 17, 0x8e},
    {edges_dest, 142, 0x6d},
    {edges_dest, 143, 0xc8},
    {edges_dest, 150, 0x3f},
    {edges_dest, 151, 0x94},
    {edges_dest, 260, 0x56},
    {edges_dest, 261, 0x8f},
    {edges_dest, 266, 0x3f},
    {edges_dest, 267, 0x8c},
    {edges_dest, 268, 0x6d},
    {edges_dest, 269, 0x86},
    {edges_dest, 270, 0x56},
    {edges_dest, 271, 0x8f},
    {edges_dest, 272, 0x3f},
    {edges_dest, 273, 0x8c},
    {edges_dest, 274, 0x84},
    {edges_dest, 275, 0x85},
    {edges_dest, 276, 0x6d},
    {edges_dest, 277, 0x8e},
    {edges_dest, 390, 0x3f},
    {edges_dest, 391, 0x8c},
    {edges_dest, 392, 0x6d},
    {edges_dest, 393, 0xc8},
    {edges_dest, 394, 0x84},
    {edges_dest, 395, 0xc3},
    {edges_dest, 400, 0x3f},
    {edges_dest, 401, 0x94},
    {edges_dest, 402, 0x84},
    {edges_dest, 403, 0x85},
    {edges_dest, 408, 0x6d},
    {edges_dest, 409, 0xc8},
    {edges_dest, 416, 0x56},
    {edges_dest, 417, 0x8f},
    {edges_dest, 418, 0x6d},
    {edges_dest, 419, 0x86},
    {edges_pixels, 0, 0x0f},
    {edges_pixels, 1, 0x10},
    {edges_pixels, 2, 0x1f},
    {edges_pixels, 3, 0x0f},
    {edges_pixels, 4, 0x0f},
    {edges_pixels, 5, 0x0f},
    {edges_pixels, 6, 0x0f},
    {edges_pixels, 7, 0x0f},
    {edges_pixels, 8, 0x0f},
    {edges_pixels, 9, 0x0f},
    {edges_pixels, 10, 0x0f},
    {edges_pixels, 11, 0x0f},
    {edges_pixels, 12, 0x0f},
    {edges_pixels, 13, 0x0f},
    {edges_pixels, 14, 0x0f},
    {edges_pixels, 15, 0x0f},
    {edges_pixels, 16, 0x0f},
    {edges_pixels, 17, 0x0f},
    {edges_pixels, 18, 0x0f},
    {edges_pixels, 19, 0x0f},
    {edges_pixels, 20, 0x0f},
    {edges_pixels, 21, 0x0f},
    {edges_pixels, 22, 0x0f},
    {edges_pixels, 23, 0x0f},
    {edges_pixels, 24, 0x0f},
    {edges_pixels, 25, 0x0f},
    {edges_pixels, 26, 0x0f},
    {edges_pixels, 27, 0x0f},
    {edges_pixels, 28, 0x0f},
    {edges_pixels, 29, 0x0f},
    {edges_pixels, 30, 0x0f},
    {edges_pixels, 31, 0x0f},
    {edges_pixels, 32, 0x0f},
    {edges_pixels, 33, 0x0f},
    {edges_pixels, 34, 0x0f},
    {edges_pixels, 35, 0x0f},
    {edges_pixels, 36, 0x0f},
    {edges_pixels, 37, 0x0f},
    {edges_pixels, 38, 0x0f},
    {edges_pixels, 39, 0x0f},
    {edges_pixels, 40, 0x0f},
    {edges_pixels, 41, 0x0f},
    {edges_pixels, 42, 0x0f},
    {edges_pixels, 43, 0x0f},
    {edges_pixels, 44, 0x0f},
    {edges_pixels, 45, 0x0f},
    {edges_pixels, 46, 0x0f},
    {edges_pixels, 47, 0x0f},
    {edges_pixels, 48, 0x0f},
    {edges_pixels, 49, 0x0f},
    {edges_pixels, 50, 0x0f},
    {edges_pixels, 51, 0x0f},
    {edges_pixels, 52, 0x0f},
    {edges_pixels, 53, 0x0f},
    {edges_pixels, 54, 0x0f},
    {edges_pixels, 55, 0x0f},
    {edges_pixels, 56, 0x0f},
    {edges_pixels, 57, 0x0f},
    {edges_pixels, 58, 0x0f},
    {edges_pixels, 59, 0x0f},
    {edges_pixels, 60, 0x0f},
    {edges_pixels, 61, 0x0f},
    {edges_pixels, 62, 0x0f},
    {edges_pixels, 63, 0x0f},
    {edges_dest, 0, 0x6d},
    {edges_dest, 1, 0x86},
    {edges_dest, 2, 0x08},
    {edges_dest, 3, 0x95},
    {edges_dest, 4, 0x6d},
    {edges_dest, 5, 0x86},
    {edges_dest, 6, 0x6d},
    {edges_dest, 7, 0x86},
    {edges_dest, 134, 0xf1},
    {edges_dest, 135, 0x95},
    {edges_dest, 136, 0x6d},
    {edges_dest, 137, 0x86},
    {edges_dest, 140, 0x6d},
    {edges_dest, 141, 0x86},
    {edges_dest, 142, 0x6d},
    {edges_dest, 143, 0x86},
    {edges_dest, 256, 0x6d},
    {edges_dest, 257, 0x86},
    {edges_dest, 258, 0x6d},
    {edges_dest, 259, 0x86},
    {edges_dest, 260, 0x6d},
    {edges_dest, 261, 0x86},
    {edges_dest, 262, 0x6d},
    {edges_dest, 263, 0x86},
    {edges_dest, 390, 0x6d},
    {edges_dest, 391, 0x86},
    {edges_dest, 392, 0x6d},
    {edges_dest, 393, 0x86},
    {edges_dest, 396, 0x6d},
    {edges_dest, 397, 0x86},
    {edges_dest, 398, 0x6d},
    {edges_dest, 399, 0x86},
    {edges_pixels, 1, 0x0a},
    {edges_pixels, 2, 0x0f},
    {edges_pixels, 3, 0x10},
    {edges_pixels, 4, 0x01},
    {edges_pixels, 5, 0x01},
    {edges_pixels, 6, 0x01},
    {edges_pixels, 7, 0x01},
    {edges_pixels, 8, 0x09},
    {edges_pixels, 9, 0x20},
    {edges_pixels, 10, 0x0a},
    {edges_pixels, 11, 0x20},
    {edges_pixels, 12, 0x01},
    {edges_pixels, 13, 0x01},
    {edges_pixels, 14, 0x01},
    {edges_pixels, 15, 0x01},
    {edges_pixels, 16, 0x01},
    {edges_pixels, 17, 0x11},
    {edges_pixels, 18, 0x21},
    {edges_pixels, 19, 0x09},
    {edges_pixels, 20, 0x01},
    {edges_pixels, 21, 0x01},
    {edges_pixels, 22, 0x01},
    {edges_pixels, 23, 0x01},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x10},
    {edges_pixels, 27, 0x1f},
    {edges_pixels, 28, 0x01},
    {edges_pixels, 29, 0x01},
    {edges_pixels, 30, 0x01},
    {edges_pixels, 31, 0x01},
    {edges_pixels, 32, 0x01},
    {edges_pixels, 33, 0x01},
    {edges_pixels, 34, 0x01},
    {edges_pixels, 35, 0x01},
    {edges_pixels, 36, 0x01},
    {edges_pixels, 37, 0x01},
    {edges_pixels, 38, 0x01},
    {edges_pixels, 39, 0x01},
    {edges_pixels, 40, 0x01},
    {edges_pixels, 41, 0x01},
    {edges_pixels, 42, 0x01},
    {edges_pixels, 43, 0x01},
    {edges_pixels, 44, 0x01},
    {edges_pixels, 45, 0x01},
    {edges_pixels, 46, 0x01},
    {edges_pixels, 47, 0x01},
    {edges_pixels, 48, 0x01},
    {edges_pixels, 49, 0x01},
    {edges_pixels, 50, 0x01},
    {edges_pixels, 51, 0x01},
    {edges_pixels, 52, 0x01},
    {edges_pixels, 53, 0x01},
    {edges_pixels, 54, 0x01},
    {edges_pixels, 55, 0x01},
    {edges_pixels, 56, 0x01},
    {edges_pixels, 57, 0x01},
    {edges_pixels, 58, 0x01},
    {edges_pixels, 59, 0x01},
    {edges_pixels, 60, 0x01},
    {edges_pixels, 61, 0x01},
    {edges_pixels, 62, 0x01},
    {edges_pixels, 63, 0x01},
    {edges_dest, 0, 0x84},
    {edges_dest, 1, 0x85},
    {edges_dest, 2, 0x1f},
    {edges_dest, 3, 0xda},
    {edges_dest, 8, 0x6d},
    {edges_dest, 9, 0x8e},
    {edges_dest, 10, 0xf1},
    {edges_dest, 11, 0x9d},
    {edges_dest, 16, 0x6d},
    {edges_dest, 17, 0x8e},
    {edges_dest, 18, 0x6d},
    {edges_dest, 19, 0x8e},
    {edges_dest, 20, 0x6d},
    {edges_dest, 21, 0x8e},
    {edges_dest, 22, 0x6d},
    {edges_dest, 23, 0x8e},
    {edges_dest, 24, 0x6d},
    {edges_dest, 25, 0x8e},
    {edges_dest, 26, 0x6d},
    {edges_dest, 27, 0x8e},
    {edges_dest, 28, 0x6d},
    {edges_dest, 29, 0x8e},
    {edges_dest, 30, 0x6d},
    {edges_dest, 31, 0x8e},
    {edges_dest, 134, 0x6d},
    {edges_dest, 135, 0x86},
    {edges_dest, 136, 0x08},
    {edges_dest, 137, 0x95},
    {edges_dest, 142, 0x1f},
    {edges_dest, 143, 0xda},
    {edges_dest, 158, 0x08},
    {edges_dest, 159, 0x95},
    {edges_dest, 160, 0xf1},
    {edges_dest, 161, 0x95},
    {edges_dest, 166, 0x6d},
    {edges_dest, 167, 0x8e},
    {edges_dest, 168, 0x6d},
    {edges_dest, 169, 0x8e},
    {edges_dest, 174, 0x6d},
    {edges_dest, 175, 0x8e},
    {edges_dest, 176, 0x6d},
    {edges_dest, 177, 0x8e},
    {edges_dest, 182, 0x6d},
    {edges_dest, 183, 0x8e},
    {edges_dest, 184, 0x6d},
    {edges_dest, 185, 0x8e},
    {edges_dest, 190, 0x6d},
    {edges_dest, 191, 0x8e},
    {edges_dest, 192, 0x6d},
    {edges_dest, 193, 0x8e},
    {edges_pixels, 0, 0x09},
    {edges_pixels, 1, 0x0a},
    {edges_pixels, 2, 0x0f},
    {edges_pixels, 3, 0x09},
    {edges_pixels, 4, 0x0d},
    {edges_pixels, 5, 0x0d},
    {edges_pixels, 6, 0x0d},
    {edges_pixels, 7, 0x0d},
    {edges_pixels, 8, 0x09},
    {edges_pixels, 9, 0x20},
    {edges_pixels, 10, 0x0a},
    {edges_pixels, 11, 0x09},
    {edges_pixels, 12, 0x0d},
    {edges_pixels, 13, 0x0d},
    {edges_pixels, 14, 0x0d},
    {edges_pixels, 15, 0x0d},
    {edges_pixels, 16, 0x09},
    {edges_pixels, 17, 0x09},
    {edges_pixels, 18, 0x09},
    {edges_pixels, 19, 0x09},
    {edges_pixels, 20, 0x0d},
    {edges_pixels, 21, 0x0d},
    {edges_pixels, 22, 0x0d},
    {edges_pixels, 23, 0x0d},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x09},
    {edges_pixels, 27, 0x09},
    {edges_pixels, 28, 0x0d},
    {edges_pixels, 29, 0x0d},
    {edges_pixels, 30, 0x0d},
    {edges_pixels, 31, 0x0d},
    {edges_pixels, 32, 0x0d},
    {edges_pixels, 33, 0x0d},
    {edges_pixels, 34, 0x0d},
    {edges_pixels, 35, 0x0d},
    {edges_pixels, 36, 0x0d},
    {edges_pixels, 37, 0x0d},
    {edges_pixels, 38, 0x0d},
    {edges_pixels, 39, 0x0d},
    {edges_pixels, 40, 0x0d},
    {edges_pixels, 41, 0x0d},
    {edges_pixels, 42, 0x0d},
    {edges_pixels, 43, 0x0d},
    {edges_pixels, 44, 0x0d},
    {edges_pixels, 45, 0x0d},
    {edges_pixels, 46, 0x0d},
    {edges_pixels, 47, 0x0d},
    {edges_pixels, 48, 0x0d},
    {edges_pixels, 49, 0x0d},
    {edges_pixels, 50, 0x0d},
    {edges_pixels, 51, 0x0d},
    {edges_pixels, 52, 0x0d},
    {edges_pixels, 53, 0x0d},
    {edges_pixels, 54, 0x0d},
    {edges_pixels, 55, 0x0d},
    {edges_pixels, 56, 0x0d},
    {edges_pixels, 57, 0x0d},
    {edges_pixels, 58, 0x0d},
    {edges_pixels, 59, 0x0d},
    {edges_pixels, 60, 0x0d},
    {edges_pixels, 61, 0x0d},
    {edges_pixels, 62, 0x0d},
    {edges_pixels, 63, 0x0d},
    {edges_dest, 6, 0x1f},
    {edges_dest, 7, 0xda},
    {edges_dest, 142, 0x6d},
    {edges_dest, 143, 0x86},
    {edges_dest, 390, 0x1f},
    {edges_dest, 391, 0xda},
    {edges_pixels, 0, 0x01},
    {edges_pixels, 1, 0x01},
    {edges_pixels, 2, 0x01},
    {edges_pixels, 3, 0x01},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x09},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x01},
    {edges_pixels, 9, 0x01},
    {edges_pixels, 10, 0x01},
    {edges_pixels, 11, 0x01},
    {edges_pixels, 12, 0x09},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x01},
    {edges_pixels, 17, 0x01},
    {edges_pixels, 18, 0x01},
    {edges_pixels, 19, 0x01},
    {edges_pixels, 20, 0x09},
    {edges_pixels, 21, 0x09},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x01},
    {edges_pixels, 25, 0x01},
    {edges_pixels, 26, 0x01},
    {edges_pixels, 27, 0x01},
    {edges_pixels, 28, 0x09},
    {edges_pixels, 29, 0x09},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x09},
    {edges_pixels, 33, 0x09},
    {edges_pixels, 34, 0x09},
    {edges_pixels, 35, 0x09},
    {edges_pixels, 36, 0x09},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 40, 0x09},
    {edges_pixels, 41, 0x09},
    {edges_pixels, 42, 0x09},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x09},
    {edges_pixels, 45, 0x09},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 6, 0x6d},
    {edges_dest, 7, 0x8e},
    {edges_dest, 8, 0x6d},
    {edges_dest, 9, 0x8e},
    {edges_dest, 10, 0x6d},
    {edges_dest, 11, 0x8e},
    {edges_dest, 12, 0x6d},
    {edges_dest, 13, 0x8e},
    {edges_dest, 14, 0x6d},
    {edges_dest, 15, 0x8e},
    {edges_dest, 16, 0x6d},
    {edges_dest, 17, 0x8e},
    {edges_dest, 18, 0x6d},
    {edges_dest, 19, 0x8e},
    {edges_dest, 20, 0x6d},
    {edges_dest, 21, 0x8e},
    {edges_dest, 22, 0x6d},
    {edges_dest, 23, 0x8e},
    {edges_pixels, 0, 0x01},
    {edges_pixels, 1, 0x02},
    {edges_pixels, 2, 0x03},
    {edges_pixels, 3, 0x04},
    {edges_pixels, 4, 0x09},
    {edges_pixels, 5, 0x09},
    {edges_pixels, 6, 0x09},
    {edges_pixels, 7, 0x09},
    {edges_pixels, 8, 0x09},
    {edges_pixels, 9, 0x09},
    {edges_pixels, 10, 0x09},
    {edges_pixels, 11, 0x09},
    {edges_pixels, 12, 0x09},
    {edges_pixels, 13, 0x09},
    {edges_pixels, 14, 0x09},
    {edges_pixels, 15, 0x09},
    {edges_pixels, 16, 0x09},
    {edges_pixels, 17, 0x09},
    {edges_pixels, 18, 0x09},
    {edges_pixels, 19, 0x09},
    {edges_pixels, 20, 0x09},
    {edges_pixels, 21, 0x09},
    {edges_pixels, 22, 0x09},
    {edges_pixels, 23, 0x09},
    {edges_pixels, 24, 0x09},
    {edges_pixels, 25, 0x09},
    {edges_pixels, 26, 0x09},
    {edges_pixels, 27, 0x09},
    {edges_pixels, 28, 0x09},
    {edges_pixels, 29, 0x09},
    {edges_pixels, 30, 0x09},
    {edges_pixels, 31, 0x09},
    {edges_pixels, 32, 0x09},
    {edges_pixels, 33, 0x09},
    {edges_pixels, 34, 0x09},
    {edges_pixels, 35, 0x09},
    {edges_pixels, 36, 0x09},
    {edges_pixels, 37, 0x09},
    {edges_pixels, 38, 0x09},
    {edges_pixels, 39, 0x09},
    {edges_pixels, 40, 0x09},
    {edges_pixels, 41, 0x09},
    {edges_pixels, 42, 0x09},
    {edges_pixels, 43, 0x09},
    {edges_pixels, 44, 0x09},
    {edges_pixels, 45, 0x09},
    {edges_pixels, 46, 0x09},
    {edges_pixels, 47, 0x09},
    {edges_pixels, 48, 0x09},
    {edges_pixels, 49, 0x09},
    {edges_pixels, 50, 0x09},
    {edges_pixels, 51, 0x09},
    {edges_pixels, 52, 0x09},
    {edges_pixels, 53, 0x09},
    {edges_pixels, 54, 0x09},
    {edges_pixels, 55, 0x09},
    {edges_pixels, 56, 0x09},
    {edges_pixels, 57, 0x09},
    {edges_pixels, 58, 0x09},
    {edges_pixels, 59, 0x09},
    {edges_pixels, 60, 0x09},
    {edges_pixels, 61, 0x09},
    {edges_pixels, 62, 0x09},
    {edges_pixels, 63, 0x09},
    {edges_dest, 0, 0x6d},
    {edges_dest, 1, 0x8e},
    {edges_dest, 2, 0x36},
    {edges_dest, 3, 0x97},
    {edges_dest, 4, 0x00},
    {edges_dest, 5, 0x9c},
    {edges_dest, 6, 0xe9},
    {edges_dest, 7, 0xa4},
};
enum EdgesCalled : uint8_t { edges_calls_extent, edges_calls_create, edges_calls_destroy, edges_calls_renderer, edges_calls_lock, edges_calls_unlock, edges_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EdgesCall {
    EdgesCalled called{};
    uint8_t argument_count{};
    EdgesRef arguments[4]{};
    EdgesRef result{};
};
inline constexpr EdgesCall edges_calls[] = {
    {edges_calls_extent, 4, {{-1, 6}, {-1, 5}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 5}, {-1, 5}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 6}, {-1, 6}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
    {edges_calls_extent, 4, {{-1, 4}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {edges_calls_create, 3, {{-3, 0}, {-1, 8}, {-1, 8}}, {edges_scratch, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 35}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 37}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 44}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_lock, 1, {{-1, 17}}, {edges_device, 0}},
    {edges_calls_refresh, 2, {{edges_device, 0}, {-1, 86}}, {-1, 0}},
    {edges_calls_renderer, 0, {}, {-1, 17}},
    {edges_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {edges_calls_destroy, 1, {{edges_scratch, 0}}, {-1, 0}},
};
// End of reference cases tnpnqsrzjs.

// Reference cases, generated: set pkpxjyngts, 2 cases. Do not edit by hand.
enum FlushBuffer : int8_t { flush_header, flush_nil, flush_first, flush_middle, flush_last, flush_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlushRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlushCase {
    FlushRef header_links[3]{};
    uint32_t header_handle{};
    uint8_t header_nil{};
    FlushRef nil_links[3]{};
    uint32_t nil_handle{};
    uint8_t nil_nil{};
    FlushRef first_links[3]{};
    uint32_t first_handle{};
    uint8_t first_nil{};
    FlushRef middle_links[3]{};
    uint32_t middle_handle{};
    uint8_t middle_nil{};
    FlushRef last_links[3]{};
    uint32_t last_handle{};
    uint8_t last_nil{};
    FlushRef root{};
    FlushRef leaf{};
    uint32_t size{};
    bool size_written{};
    uint32_t size_after{};
    /// Index into flush_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FlushCase flush_cases[] = {
    {{{flush_first, 0}, {flush_middle, 0}, {flush_last, 0}}, 0u, 1u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 1u, {{flush_nil, 0}, {flush_middle, 0}, {flush_nil, 0}}, 44u, 0u, {{flush_first, 0}, {flush_header, 0}, {flush_last, 0}}, 59u, 0u, {{flush_nil, 0}, {flush_middle, 0}, {flush_nil, 0}}, 88u, 0u, {flush_header, 0}, {flush_nil, 0}, 3u, true, 0u, 0, 10},
    {{{flush_header, 0}, {flush_nil, 0}, {flush_header, 0}}, 0u, 1u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 1u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, {flush_header, 0}, {flush_nil, 0}, 0u, false, 0, 10, 4},
};
enum FlushCalled : uint8_t { flush_calls_dispose, flush_calls_renderer, flush_calls_lock, flush_calls_unlock, flush_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlushCall {
    FlushCalled called{};
    uint8_t argument_count{};
    FlushRef arguments[2]{};
    FlushRef result{};
};
inline constexpr FlushCall flush_calls[] = {
    {flush_calls_renderer, 0, {}, {-1, 17}},
    {flush_calls_lock, 1, {{-1, 17}}, {flush_device, 0}},
    {flush_calls_release, 2, {{flush_device, 0}, {flush_first, 28}}, {-1, 0}},
    {flush_calls_release, 2, {{flush_device, 0}, {flush_middle, 28}}, {-1, 0}},
    {flush_calls_release, 2, {{flush_device, 0}, {flush_last, 28}}, {-1, 0}},
    {flush_calls_dispose, 1, {{flush_last, 0}}, {-1, 0}},
    {flush_calls_dispose, 1, {{flush_middle, 0}}, {-1, 0}},
    {flush_calls_dispose, 1, {{flush_first, 0}}, {-1, 0}},
    {flush_calls_renderer, 0, {}, {-1, 17}},
    {flush_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {flush_calls_renderer, 0, {}, {-1, 17}},
    {flush_calls_lock, 1, {{-1, 17}}, {flush_device, 0}},
    {flush_calls_renderer, 0, {}, {-1, 17}},
    {flush_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
};
// End of reference cases pkpxjyngts.

// Reference cases, generated: set wxsxjrntwn, 5 cases. Do not edit by hand.
enum MarkerBuffer : int8_t { marker_game, marker_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MarkerCase {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    int32_t alpha{};
    uint32_t game_texture{};
    MarkerRef world{};
    /// Index into marker_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MarkerCase marker_cases[] = {
    {23, -11, 7, 17, 413, 725u, {marker_game, 0}, 0, 10},
    {23, -11, 13, 27, 127, 725u, {marker_game, 0}, 10, 10},
    {2147483640, -2147483644, 25, 34, 255, 725u, {marker_game, 0}, 20, 10},
    {0, 0, 1, 1, 0, 725u, {marker_game, 0}, 30, 10},
    {17931313, -19234567, 17456789, 19876543, 79, 725u, {marker_game, 0}, 40, 10},
};
enum MarkerCalled : uint8_t { marker_calls_renderer, marker_calls_lock, marker_calls_unlock, marker_calls_query, marker_calls_mode, marker_calls_quad, marker_calls_state, marker_calls_fan };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MarkerCall {
    MarkerCalled called{};
    uint8_t argument_count{};
    MarkerRef arguments[4]{};
    MarkerRef result{};
};
inline constexpr MarkerCall marker_calls[] = {
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_lock, 1, {{-1, 17}}, {marker_device, 0}},
    {marker_calls_query, 2, {{marker_device, 0}, {-1, 4}}, {-1, 0}},
    {marker_calls_mode, 2, {{marker_device, 0}, {-1, 6}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_lock, 1, {{-1, 17}}, {marker_device, 0}},
    {marker_calls_query, 2, {{marker_device, 0}, {-1, 4}}, {-1, 1}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {marker_calls_fan, 4, {{marker_device, 0}, {-1, 6}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_lock, 1, {{-1, 17}}, {marker_device, 0}},
    {marker_calls_query, 2, {{marker_device, 0}, {-1, 4}}, {-1, 0}},
    {marker_calls_mode, 2, {{marker_device, 0}, {-1, 6}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_quad, 3, {{marker_device, 0}, {-1, 725}, {-2, 0}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_lock, 1, {{-1, 17}}, {marker_device, 0}},
    {marker_calls_query, 2, {{marker_device, 0}, {-1, 4}}, {-1, 1}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {marker_calls_fan, 4, {{marker_device, 0}, {-1, 6}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_lock, 1, {{-1, 17}}, {marker_device, 0}},
    {marker_calls_query, 2, {{marker_device, 0}, {-1, 4}}, {-1, 1}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {marker_calls_state, 3, {{marker_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {marker_calls_fan, 4, {{marker_device, 0}, {-1, 6}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {marker_calls_renderer, 0, {}, {-1, 17}},
    {marker_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
};
// End of reference cases wxsxjrntwn.

// Reference cases, generated: set rjhsvptqss, 7 cases. Do not edit by hand.
enum RampBuffer : int8_t { ramp_effect, ramp_edit, ramp_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RampRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RampCase {
    RampRef effect_arg{};
    RampRef edit_arg{};
    uint8_t refresh{};
    uint32_t effect_start{};
    uint32_t effect_mid{};
    uint32_t effect_last{};
    uint32_t effect_handle{};
    uint32_t edit_kind{};
    uint32_t edit_first{};
    uint32_t edit_last{};
    uint32_t edit_start{};
    uint32_t edit_end{};
    /// Index into ramp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ramp_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RampCase ramp_cases[] = {
    {{ramp_effect, 0}, {ramp_edit, 0}, 1u, 4293844428u, 2882400018u, 305419896u, 999u, 0u, 255u, 0u, 2818692860u, 1110288647u, 0, 5, 0, 6},
    {{ramp_effect, 0}, {ramp_edit, 0}, 2u, 4293844428u, 2882400018u, 305419896u, 0u, 1u, 12u, 16u, 2818692860u, 1110288647u, 5, 22, 6, 5},
    {{ramp_effect, 0}, {ramp_edit, 0}, 0u, 4293844428u, 2882400018u, 305419896u, 73u, 2u, 2u, 9u, 2818692860u, 1110288647u, 27, 32, 11, 0},
    {{ramp_effect, 0}, {ramp_edit, 0}, 1u, 4293844428u, 2882400018u, 305419896u, 42u, 1u, 5u, 5u, 2818692860u, 1110288647u, 59, 0, 11, 0},
    {{ramp_effect, 0}, {ramp_edit, 0}, 1u, 4293844428u, 2882400018u, 305419896u, 42u, 1u, 17u, 16u, 2818692860u, 1110288647u, 59, 0, 11, 0},
    {{ramp_effect, 0}, {ramp_edit, 0}, 1u, 4293844428u, 2882400018u, 305419896u, 73u, 1u, 0u, 1u, 2818692860u, 1110288647u, 59, 10, 11, 6},
    {{ramp_effect, 0}, {ramp_edit, 0}, 0u, 4293844428u, 2882400018u, 305419896u, 73u, 0u, 97u, 97u, 2818692860u, 1110288647u, 69, 4, 17, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RampChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RampChange ramp_changes[] = {
    {ramp_effect, 1020, 0xfc},
    {ramp_effect, 1021, 0xd6},
    {ramp_effect, 1022, 0x01},
    {ramp_effect, 1023, 0xa8},
    {ramp_effect, 1024, 0x2c},
    {ramp_effect, 48, 0xfc},
    {ramp_effect, 49, 0xd6},
    {ramp_effect, 50, 0x01},
    {ramp_effect, 51, 0xa8},
    {ramp_effect, 52, 0xbf},
    {ramp_effect, 53, 0xcb},
    {ramp_effect, 54, 0x0c},
    {ramp_effect, 55, 0xa8},
    {ramp_effect, 56, 0x82},
    {ramp_effect, 57, 0xc0},
    {ramp_effect, 58, 0x17},
    {ramp_effect, 59, 0xa8},
    {ramp_effect, 60, 0x45},
    {ramp_effect, 61, 0xb5},
    {ramp_effect, 62, 0x22},
    {ramp_effect, 63, 0xa8},
    {ramp_effect, 64, 0x07},
    {ramp_effect, 65, 0xa9},
    {ramp_effect, 66, 0x2d},
    {ramp_effect, 67, 0x42},
    {ramp_effect, 1024, 0x2c},
    {ramp_effect, 1025, 0x03},
    {ramp_effect, 8, 0xfc},
    {ramp_effect, 9, 0xd6},
    {ramp_effect, 10, 0x01},
    {ramp_effect, 11, 0xa8},
    {ramp_effect, 12, 0xd9},
    {ramp_effect, 13, 0xd0},
    {ramp_effect, 14, 0x07},
    {ramp_effect, 15, 0xa8},
    {ramp_effect, 16, 0xb6},
    {ramp_effect, 17, 0xca},
    {ramp_effect, 18, 0x0d},
    {ramp_effect, 19, 0xa8},
    {ramp_effect, 20, 0x93},
    {ramp_effect, 21, 0xc4},
    {ramp_effect, 22, 0x13},
    {ramp_effect, 23, 0xa8},
    {ramp_effect, 24, 0x70},
    {ramp_effect, 25, 0xbe},
    {ramp_effect, 26, 0x19},
    {ramp_effect, 27, 0xa8},
    {ramp_effect, 28, 0x4d},
    {ramp_effect, 29, 0xb8},
    {ramp_effect, 30, 0x1f},
    {ramp_effect, 31, 0xa8},
    {ramp_effect, 32, 0x2a},
    {ramp_effect, 33, 0xb2},
    {ramp_effect, 34, 0x25},
    {ramp_effect, 35, 0xa8},
    {ramp_effect, 36, 0x07},
    {ramp_effect, 37, 0xa9},
    {ramp_effect, 38, 0x2d},
    {ramp_effect, 39, 0x42},
    {ramp_effect, 0, 0xfc},
    {ramp_effect, 1, 0xd6},
    {ramp_effect, 2, 0x01},
    {ramp_effect, 3, 0xa8},
    {ramp_effect, 4, 0x07},
    {ramp_effect, 5, 0xa9},
    {ramp_effect, 6, 0x2d},
    {ramp_effect, 7, 0x42},
    {ramp_effect, 1024, 0x2c},
    {ramp_effect, 1025, 0x03},
    {ramp_effect, 388, 0xfc},
    {ramp_effect, 389, 0xd6},
    {ramp_effect, 390, 0x01},
    {ramp_effect, 391, 0xa8},
};
enum RampCalled : uint8_t { ramp_calls_renderer, ramp_calls_lock, ramp_calls_unlock, ramp_calls_create, ramp_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RampCall {
    RampCalled called{};
    uint8_t argument_count{};
    RampRef arguments[2]{};
    RampRef result{};
};
inline constexpr RampCall ramp_calls[] = {
    {ramp_calls_renderer, 0, {}, {-1, 17}},
    {ramp_calls_lock, 1, {{-1, 17}}, {ramp_device, 0}},
    {ramp_calls_release, 2, {{ramp_device, 0}, {ramp_effect, 1024}}, {-1, 0}},
    {ramp_calls_create, 2, {{ramp_device, 0}, {ramp_effect, 0}}, {-1, 812}},
    {ramp_calls_renderer, 0, {}, {-1, 17}},
    {ramp_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {ramp_calls_renderer, 0, {}, {-1, 17}},
    {ramp_calls_lock, 1, {{-1, 17}}, {ramp_device, 0}},
    {ramp_calls_create, 2, {{ramp_device, 0}, {ramp_effect, 0}}, {-1, 812}},
    {ramp_calls_renderer, 0, {}, {-1, 17}},
    {ramp_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {ramp_calls_renderer, 0, {}, {-1, 17}},
    {ramp_calls_lock, 1, {{-1, 17}}, {ramp_device, 0}},
    {ramp_calls_release, 2, {{ramp_device, 0}, {ramp_effect, 1024}}, {-1, 0}},
    {ramp_calls_create, 2, {{ramp_device, 0}, {ramp_effect, 0}}, {-1, 812}},
    {ramp_calls_renderer, 0, {}, {-1, 17}},
    {ramp_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
};
// End of reference cases rjhsvptqss.

// Reference cases, generated: set qqttpsvqps, 4 cases. Do not edit by hand.
enum SettingsBuffer : int8_t { settings_display };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SettingsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SettingsCase {
    uint32_t display_key{};
    /// Index into settings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into settings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SettingsCase settings_cases[] = {
    {81u, 0, 0, 0, 1},
    {81u, 0, 0, 1, 2},
    {81u, 0, 1, 3, 4},
    {81u, 1, 1, 7, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SettingsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SettingsChange settings_changes[] = {
    {settings_display, 68, 0x05},
    {settings_display, 68, 0x24},
};
enum SettingsCalled : uint8_t { settings_calls_open, settings_calls_find, settings_calls_read, settings_calls_display };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SettingsCall {
    SettingsCalled called{};
    uint8_t argument_count{};
    SettingsRef arguments[3]{};
    SettingsRef result{};
};
inline constexpr SettingsCall settings_calls[] = {
    {settings_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {settings_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {settings_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {settings_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {settings_calls_read, 3, {{-1, 0}, {-3, 0}, {-1, 5}}, {-1, 5}},
    {settings_calls_display, 0, {}, {settings_display, 0}},
    {settings_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {settings_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {settings_calls_read, 3, {{-1, 0}, {-3, 0}, {-1, 5}}, {-1, 36}},
    {settings_calls_display, 0, {}, {settings_display, 0}},
};
// End of reference cases qqttpsvqps.

// Reference cases, generated: set kkzjsmhmvg, 4 cases. Do not edit by hand.
enum PieceReleaseBuffer : int8_t { piece_release_piece, piece_release_game, piece_release_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PieceReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PieceReleaseCase {
    PieceReleaseRef piece_arg{};
    uint32_t piece_user{};
    uint32_t piece_resource{};
    uint32_t piece_state{};
    uint32_t game_cache{};
    PieceReleaseRef world{};
    /// Index into piece_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into piece_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PieceReleaseCase piece_release_cases[] = {
    {{piece_release_piece, 0}, 538u, 173u, 43871u, 32u, {piece_release_game, 0}, 0, 5, 0, 6},
    {{piece_release_piece, 0}, 538u, 0u, 43871u, 32u, {piece_release_game, 0}, 5, 4, 6, 1},
    {{piece_release_piece, 0}, 538u, 0u, 43871u, 0u, {piece_release_game, 0}, 9, 4, 7, 0},
    {{piece_release_piece, 0}, 538u, 99u, 43871u, 0u, {piece_release_game, 0}, 13, 5, 7, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PieceReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PieceReleaseChange piece_release_changes[] = {
    {piece_release_piece, 8, 0x00},
    {piece_release_piece, 9, 0x00},
    {piece_release_piece, 28, 0x00},
    {piece_release_piece, 52, 0x00},
    {piece_release_piece, 53, 0x00},
    {piece_release_piece, 8, 0x00},
    {piece_release_piece, 9, 0x00},
    {piece_release_piece, 52, 0x00},
    {piece_release_piece, 53, 0x00},
    {piece_release_piece, 8, 0x00},
    {piece_release_piece, 9, 0x00},
    {piece_release_piece, 52, 0x00},
    {piece_release_piece, 53, 0x00},
    {piece_release_piece, 8, 0x00},
    {piece_release_piece, 9, 0x00},
    {piece_release_piece, 28, 0x00},
    {piece_release_piece, 52, 0x00},
    {piece_release_piece, 53, 0x00},
};
enum PieceReleaseCalled : uint8_t { piece_release_calls_detach, piece_release_calls_renderer, piece_release_calls_lock, piece_release_calls_unlock, piece_release_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PieceReleaseCall {
    PieceReleaseCalled called{};
    uint8_t argument_count{};
    PieceReleaseRef arguments[2]{};
    PieceReleaseRef result{};
};
inline constexpr PieceReleaseCall piece_release_calls[] = {
    {piece_release_calls_detach, 2, {{-1, 32}, {piece_release_piece, 8}}, {-1, 0}},
    {piece_release_calls_renderer, 0, {}, {-1, 17}},
    {piece_release_calls_lock, 1, {{-1, 17}}, {piece_release_device, 0}},
    {piece_release_calls_release, 2, {{piece_release_device, 0}, {piece_release_piece, 28}}, {-1, 0}},
    {piece_release_calls_renderer, 0, {}, {-1, 17}},
    {piece_release_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {piece_release_calls_detach, 2, {{-1, 32}, {piece_release_piece, 8}}, {-1, 0}},
    {piece_release_calls_renderer, 0, {}, {-1, 17}},
    {piece_release_calls_lock, 1, {{-1, 17}}, {piece_release_device, 0}},
    {piece_release_calls_release, 2, {{piece_release_device, 0}, {piece_release_piece, 28}}, {-1, 0}},
    {piece_release_calls_renderer, 0, {}, {-1, 17}},
    {piece_release_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
};
// End of reference cases kkzjsmhmvg.

// Reference cases, generated: set tstrqnhpmg, 2 cases. Do not edit by hand.
enum TeardownBuffer : int8_t { teardown_header, teardown_nil, teardown_first, teardown_middle, teardown_last };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TeardownRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TeardownCase {
    TeardownRef header_links[3]{};
    uint32_t header_handle{};
    uint8_t header_nil{};
    TeardownRef nil_links[3]{};
    uint32_t nil_handle{};
    uint8_t nil_nil{};
    TeardownRef first_links[3]{};
    uint32_t first_handle{};
    uint8_t first_nil{};
    TeardownRef middle_links[3]{};
    uint32_t middle_handle{};
    uint8_t middle_nil{};
    TeardownRef last_links[3]{};
    uint32_t last_handle{};
    uint8_t last_nil{};
    TeardownRef root{};
    TeardownRef leaf{};
    uint32_t size{};
    bool size_written{};
    uint32_t size_after{};
    /// Index into teardown_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TeardownCase teardown_cases[] = {
    {{{teardown_first, 0}, {teardown_middle, 0}, {teardown_last, 0}}, 0u, 1u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 1u, {{teardown_nil, 0}, {teardown_middle, 0}, {teardown_nil, 0}}, 44u, 0u, {{teardown_first, 0}, {teardown_header, 0}, {teardown_last, 0}}, 59u, 0u, {{teardown_nil, 0}, {teardown_middle, 0}, {teardown_nil, 0}}, 88u, 0u, {teardown_header, 0}, {teardown_nil, 0}, 3u, true, 0u, 0, 5},
    {{{teardown_header, 0}, {teardown_nil, 0}, {teardown_header, 0}}, 0u, 1u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 1u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, {teardown_header, 0}, {teardown_nil, 0}, 0u, false, 0, 5, 2},
};
enum TeardownCalled : uint8_t { teardown_calls_dispose };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TeardownCall {
    TeardownCalled called{};
    uint8_t argument_count{};
    TeardownRef arguments[1]{};
    TeardownRef result{};
};
inline constexpr TeardownCall teardown_calls[] = {
    {teardown_calls_dispose, 1, {{teardown_last, 0}}, {-1, 0}},
    {teardown_calls_dispose, 1, {{teardown_middle, 0}}, {-1, 0}},
    {teardown_calls_dispose, 1, {{teardown_first, 0}}, {-1, 0}},
    {teardown_calls_dispose, 1, {{teardown_header, 0}}, {-1, 0}},
    {teardown_calls_dispose, 1, {{teardown_nil, 0}}, {-1, 0}},
    {teardown_calls_dispose, 1, {{teardown_header, 0}}, {-1, 0}},
    {teardown_calls_dispose, 1, {{teardown_nil, 0}}, {-1, 0}},
};
// End of reference cases tstrqnhpmg.

// Reference cases, generated: set nhvrjwrsgy, 7 cases. Do not edit by hand.
enum UploadBuffer : int8_t { upload_path, upload_file, upload_rgb, upload_pixels, upload_samples, upload_iterator, upload_added, upload_node, upload_header, upload_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UploadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UploadCase {
    UploadRef path_arg{};
    uint32_t flag{};
    uint32_t rgb_width{};
    uint32_t rgb_height{};
    uint32_t rgb_pitch{};
    UploadRef rgb_pixels{};
    uint8_t pixels_colour[18]{};
    UploadRef iterator_node{};
    UploadRef added_node{};
    uint32_t node_handle{};
    UploadRef root{};
    uint32_t result{};
    /// Index into upload_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into upload_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UploadCase upload_cases[] = {
    {{upload_path, 0}, 1u, 3u, 2u, 9u, {upload_pixels, 0}, {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u}, {upload_node, 0}, {upload_node, 0}, 659u, {upload_header, 0}, 659u, 0, 0, 0, 2},
    {{upload_path, 0}, 1u, 3u, 2u, 9u, {upload_pixels, 0}, {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u}, {upload_header, 0}, {upload_node, 0}, 0u, {upload_header, 0}, 219u, 0, 13, 2, 14},
    {{upload_path, 0}, 256u, 3u, 2u, 9u, {upload_pixels, 0}, {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u}, {upload_header, 0}, {upload_node, 0}, 0u, {upload_header, 0}, 219u, 13, 12, 16, 12},
    {{upload_path, 0}, 1u, 3u, 2u, 9u, {upload_pixels, 0}, {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u}, {upload_header, 0}, {upload_node, 0}, 0u, {upload_header, 0}, 0u, 25, 0, 28, 3},
    {{upload_path, 0}, 0u, 3u, 2u, 9u, {upload_pixels, 0}, {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u}, {upload_header, 0}, {upload_node, 0}, 0u, {upload_header, 0}, 0u, 25, 0, 31, 4},
    {{upload_path, 0}, 2u, 3u, 2u, 9u, {upload_pixels, 0}, {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u}, {upload_header, 0}, {upload_node, 0}, 0u, {upload_header, 0}, 0u, 25, 12, 35, 14},
    {{upload_path, 0}, 3u, 3u, 2u, 9u, {upload_pixels, 0}, {128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u, 128u}, {upload_header, 0}, {upload_node, 0}, 0u, {upload_header, 0}, 219u, 37, 13, 49, 14},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UploadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UploadChange upload_changes[] = {
    {upload_samples, 0, 0x10},
    {upload_samples, 1, 0xc2},
    {upload_samples, 2, 0x10},
    {upload_samples, 3, 0xc2},
    {upload_samples, 4, 0x10},
    {upload_samples, 5, 0xc2},
    {upload_samples, 6, 0x10},
    {upload_samples, 7, 0xc2},
    {upload_samples, 8, 0x10},
    {upload_samples, 9, 0xc2},
    {upload_samples, 10, 0x10},
    {upload_samples, 11, 0xc2},
    {upload_node, 28, 0xdb},
    {upload_samples, 0, 0x10},
    {upload_samples, 1, 0xc2},
    {upload_samples, 2, 0x10},
    {upload_samples, 3, 0xc2},
    {upload_samples, 4, 0x10},
    {upload_samples, 5, 0xc2},
    {upload_samples, 6, 0x10},
    {upload_samples, 7, 0xc2},
    {upload_samples, 8, 0x10},
    {upload_samples, 9, 0xc2},
    {upload_samples, 10, 0x10},
    {upload_samples, 11, 0xc2},
    {upload_samples, 0, 0x10},
    {upload_samples, 1, 0xc2},
    {upload_samples, 2, 0x10},
    {upload_samples, 3, 0xc2},
    {upload_samples, 4, 0x10},
    {upload_samples, 5, 0xc2},
    {upload_samples, 6, 0x10},
    {upload_samples, 7, 0xc2},
    {upload_samples, 8, 0x10},
    {upload_samples, 9, 0xc2},
    {upload_samples, 10, 0x10},
    {upload_samples, 11, 0xc2},
    {upload_samples, 0, 0x10},
    {upload_samples, 1, 0xc2},
    {upload_samples, 2, 0x10},
    {upload_samples, 3, 0xc2},
    {upload_samples, 4, 0x10},
    {upload_samples, 5, 0xc2},
    {upload_samples, 6, 0x10},
    {upload_samples, 7, 0xc2},
    {upload_samples, 8, 0x10},
    {upload_samples, 9, 0xc2},
    {upload_samples, 10, 0x10},
    {upload_samples, 11, 0xc2},
    {upload_node, 28, 0xdb},
};
enum UploadCalled : uint8_t { upload_calls_assign, upload_calls_find, upload_calls_load, upload_calls_decode, upload_calls_allocate, upload_calls_dispose, upload_calls_free_rgb, upload_calls_free_file, upload_calls_insert, upload_calls_renderer, upload_calls_lock, upload_calls_unlock, upload_calls_upload };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UploadCall {
    UploadCalled called{};
    uint8_t argument_count{};
    UploadRef arguments[7]{};
    UploadRef result{};
};
inline constexpr UploadCall upload_calls[] = {
    {upload_calls_assign, 3, {{-2, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {upload_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_iterator, 0}},
    {upload_calls_assign, 3, {{-2, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {upload_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_iterator, 0}},
    {upload_calls_load, 2, {{upload_path, 0}, {-2, 0}}, {upload_file, 0}},
    {upload_calls_decode, 3, {{upload_file, 0}, {-1, 16}, {-1, 0}}, {upload_rgb, 0}},
    {upload_calls_allocate, 1, {{-1, 12}}, {upload_samples, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_lock, 1, {{-1, 17}}, {upload_device, 0}},
    {upload_calls_upload, 7, {{upload_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {upload_samples, 0}, {-1, 0}, {-1, 0}}, {-1, 219}},
    {upload_calls_dispose, 1, {{upload_samples, 0}}, {-1, 0}},
    {upload_calls_free_rgb, 1, {{upload_rgb, 0}}, {-1, 0}},
    {upload_calls_free_file, 1, {{upload_file, 0}}, {-1, 0}},
    {upload_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_added, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {upload_calls_assign, 3, {{-2, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {upload_calls_load, 2, {{upload_path, 0}, {-2, 0}}, {upload_file, 0}},
    {upload_calls_decode, 3, {{upload_file, 0}, {-1, 16}, {-1, 0}}, {upload_rgb, 0}},
    {upload_calls_allocate, 1, {{-1, 12}}, {upload_samples, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_lock, 1, {{-1, 17}}, {upload_device, 0}},
    {upload_calls_upload, 7, {{upload_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {upload_samples, 0}, {-1, 0}, {-1, 0}}, {-1, 219}},
    {upload_calls_dispose, 1, {{upload_samples, 0}}, {-1, 0}},
    {upload_calls_free_rgb, 1, {{upload_rgb, 0}}, {-1, 0}},
    {upload_calls_free_file, 1, {{upload_file, 0}}, {-1, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {upload_calls_assign, 3, {{-2, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {upload_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_iterator, 0}},
    {upload_calls_load, 2, {{upload_path, 0}, {-2, 0}}, {-1, 0}},
    {upload_calls_assign, 3, {{-2, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {upload_calls_load, 2, {{upload_path, 0}, {-2, 0}}, {upload_file, 0}},
    {upload_calls_decode, 3, {{upload_file, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {upload_calls_free_file, 1, {{upload_file, 0}}, {-1, 0}},
    {upload_calls_assign, 3, {{-2, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {upload_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_iterator, 0}},
    {upload_calls_load, 2, {{upload_path, 0}, {-2, 0}}, {upload_file, 0}},
    {upload_calls_decode, 3, {{upload_file, 0}, {-1, 16}, {-1, 0}}, {upload_rgb, 0}},
    {upload_calls_allocate, 1, {{-1, 12}}, {upload_samples, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_lock, 1, {{-1, 17}}, {upload_device, 0}},
    {upload_calls_upload, 7, {{upload_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {upload_samples, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {upload_calls_dispose, 1, {{upload_samples, 0}}, {-1, 0}},
    {upload_calls_free_rgb, 1, {{upload_rgb, 0}}, {-1, 0}},
    {upload_calls_free_file, 1, {{upload_file, 0}}, {-1, 0}},
    {upload_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_added, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
    {upload_calls_assign, 3, {{-2, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {upload_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_iterator, 0}},
    {upload_calls_load, 2, {{upload_path, 0}, {-2, 0}}, {upload_file, 0}},
    {upload_calls_decode, 3, {{upload_file, 0}, {-1, 16}, {-1, 0}}, {upload_rgb, 0}},
    {upload_calls_allocate, 1, {{-1, 12}}, {upload_samples, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_lock, 1, {{-1, 17}}, {upload_device, 0}},
    {upload_calls_upload, 7, {{upload_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {upload_samples, 0}, {-1, 0}, {-1, 0}}, {-1, 219}},
    {upload_calls_dispose, 1, {{upload_samples, 0}}, {-1, 0}},
    {upload_calls_free_rgb, 1, {{upload_rgb, 0}}, {-1, 0}},
    {upload_calls_free_file, 1, {{upload_file, 0}}, {-1, 0}},
    {upload_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {upload_added, 0}},
    {upload_calls_renderer, 0, {}, {-1, 17}},
    {upload_calls_unlock, 1, {{-1, 17}}, {-1, 0}},
};
// End of reference cases nhvrjwrsgy.

// clang-format on

constexpr const char* overlay_lines[] = {
    "Polys rendered : 1 ( 0 shadow ) ( max 48x72, min 12x-19, avg -50x27 )",
    "Max polys rendered : 3 ( 3 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 3 ( 42 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 4 ( 100 bytes )",
    "Polys rendered : 0 ( 9 shadow ) ( max -1x-1, min -1x-1, avg 0x0 )",
    "Max polys rendered : 3 ( 9 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 1 ( 7812 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 4 ( 7812 bytes )",
    "Polys rendered : 7 ( 2 shadow ) ( max 48x72, min 12x-19, avg -7x3 )",
    "Max polys rendered : 7 ( 3 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 17 ( 34 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 17 ( 100 bytes )",
    "Polys rendered : 3 ( 3 shadow ) ( max 48x72, min 12x-19, avg -16x9 )",
    "Max polys rendered : 3 ( 3 shadow )",
    "Current textures : 65 ( 321 bytes )",
    "Changed textures : 4 ( 100 bytes )",
    "Max textures : 84 ( 766 bytes )",
    "Max changed textures : 4 ( 100 bytes )",
};

// The marker positions and diffuse colours in drawing order.
struct Corner {
    float x{};
    float y{};
    uint32_t colour{};
};

constexpr Corner corners[] = {
    {16.0f, -28.0f, 0x00ffffffu},
    {23.0f, -28.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {16.0f, -11.0f, 0x00ffffffu},
    {23.0f, -28.0f, 0x00ffffffu},
    {30.0f, -28.0f, 0x00ffffffu},
    {30.0f, -11.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {30.0f, -11.0f, 0x00ffffffu},
    {30.0f, 6.0f, 0x00ffffffu},
    {23.0f, 6.0f, 0x00ffffffu},
    {16.0f, -11.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x9dffffffu},
    {23.0f, 6.0f, 0x00ffffffu},
    {16.0f, 6.0f, 0x00ffffffu},
    {23.0f, -11.0f, 0x7fffffffu},
    {36.0f, -11.0f, 0x00ffffffu},
    {34.0499992f, 3.22313309f, 0x00ffffffu},
    {28.8500004f, 13.1117725f, 0x00ffffffu},
    {23.0f, 16.0f, 0x00ffffffu},
    {17.1499996f, 13.1117725f, 0x00ffffffu},
    {11.9499998f, 3.22313309f, 0x00ffffffu},
    {10.0f, -11.0f, 0x00ffffffu},
    {11.9499998f, -25.2231331f, 0x00ffffffu},
    {17.1499996f, -35.1117706f, 0x00ffffffu},
    {23.0f, -38.0f, 0x00ffffffu},
    {28.8500004f, -35.1117706f, 0x00ffffffu},
    {34.0499992f, -25.2231331f, 0x00ffffffu},
    {36.0f, -11.0f, 0x00ffffffu},
    {2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {-2.14748365e+09f, 2.14748365e+09f, 0x00ffffffu},
    {-2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {-2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {-2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0xffffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {2.14748365e+09f, -2.14748365e+09f, 0x00ffffffu},
    {0.0f, 0.0f, 0x00ffffffu},
    {1.0f, 0.0f, 0x00ffffffu},
    {0.850000024f, 0.526782691f, 0x00ffffffu},
    {0.449999988f, 0.893028617f, 0x00ffffffu},
    {0.0f, 1.0f, 0x00ffffffu},
    {-0.449999988f, 0.893028617f, 0x00ffffffu},
    {-0.850000024f, 0.526782691f, 0x00ffffffu},
    {-1.0f, 0.0f, 0x00ffffffu},
    {-0.850000024f, -0.526782691f, 0x00ffffffu},
    {-0.449999988f, -0.893028617f, 0x00ffffffu},
    {0.0f, -1.0f, 0x00ffffffu},
    {0.449999988f, -0.893028617f, 0x00ffffffu},
    {0.850000024f, -0.526782691f, 0x00ffffffu},
    {1.0f, 0.0f, 0x00ffffffu},
    {17931312.0f, -19234568.0f, 0x4fffffffu},
    {35388104.0f, -19234568.0f, 0x00ffffffu},
    {32769584.0f, -8763948.0f, 0x00ffffffu},
    {25786868.0f, -1484245.0f, 0x00ffffffu},
    {17931312.0f, 641976.0f, 0x00ffffffu},
    {10075758.0f, -1484245.0f, 0x00ffffffu},
    {3093042.0f, -8763948.0f, 0x00ffffffu},
    {474524.0f, -19234568.0f, 0x00ffffffu},
    {3093042.0f, -29705186.0f, 0x00ffffffu},
    {10075758.0f, -36984888.0f, 0x00ffffffu},
    {17931312.0f, -39111112.0f, 0x00ffffffu},
    {25786868.0f, -36984888.0f, 0x00ffffffu},
    {32769584.0f, -29705186.0f, 0x00ffffffu},
    {35388104.0f, -19234568.0f, 0x00ffffffu},
};

template <class T, class C>
auto changes(const T& c, const C* data) {
    return std::span(data + c.first_change, c.change_count);
}

template <class T, class C>
auto calls(const T& c, const C* data) {
    return std::span(data + c.first_call, c.call_count);
}

struct Device {
    std::vector<std::string> events{};
    std::vector<uint32_t> handles{};
    std::vector<uint16_t> samples{};
    std::vector<MarkerVertex> vertices{};
    std::vector<std::pair<int32_t, int32_t>> states{};
    std::array<uint32_t, 256> colours{};
    uint32_t prior_handle{};
    uint32_t result{};
    int32_t capability{};
    int32_t mode{};
    int32_t primitive{};
    PictureCache* cache{};
    PictureCache at_unlock{};

    static Device& self(void* context) { return *static_cast<Device*>(context); }

    PictureHooks hooks() {
        PictureHooks api{};
        api.context = this;
        api.lock = [](void* p) { self(p).events.emplace_back("lock"); };
        api.unlock = [](void* p) {
            auto& d = self(p);
            d.events.emplace_back("unlock");
            if (d.cache)
                d.at_unlock = *d.cache;
        };
        api.upload = [](void* p,
                        int32_t kind,
                        int32_t width,
                        int32_t height,
                        const uint16_t* pixels,
                        uint32_t flags,
                        oa_ref32 palette) {
            auto& d = self(p);
            d.events.emplace_back("upload");
            OA_CHECK(kind == 2 && width == 3 && height == 2 && flags == 0 && palette == 0);
            d.samples.assign(pixels, pixels + width * height);
            return d.result;
        };
        api.release = [](void* p, oa_ref32& handle) {
            self(p).events.emplace_back("release");
            self(p).handles.push_back(handle);
            handle = 0;
        };
        api.create_palette = [](void* p, const KingdomsEffect& effect) {
            auto& d = self(p);
            d.events.emplace_back("create");
            d.prior_handle = effect.palette_handle;
            std::memcpy(d.colours.data(), effect.palette, sizeof effect.palette);
            return d.result;
        };
        api.release_palette = [](void* p, KingdomsEffect& effect) {
            self(p).events.emplace_back("release");
            const uint32_t handle = effect.palette_handle;
            self(p).handles.push_back(handle);
            effect.palette_handle = 0;
        };
        api.refresh = [](void* p, oa_ref32 handle) {
            self(p).events.emplace_back("refresh");
            self(p).handles.push_back(handle);
        };
        api.query = [](void* p, int32_t what) {
            self(p).events.emplace_back("query");
            OA_CHECK(what == 4);
            return self(p).capability;
        };
        api.mode = [](void* p, int32_t value) {
            self(p).events.emplace_back("mode");
            self(p).mode = value;
        };
        api.quad = [](void* p, oa_ref32 handle, std::span<const MarkerVertex, 4> quad) {
            auto& d = self(p);
            d.events.emplace_back("quad");
            d.handles.push_back(handle);
            d.vertices.insert(d.vertices.end(), quad.begin(), quad.end());
        };
        api.state = [](void* p, int32_t key, int32_t value) {
            self(p).events.emplace_back("state");
            self(p).states.emplace_back(key, value);
        };
        api.fan = [](void* p, int32_t primitive, std::span<const MarkerVertex> fan) {
            auto& d = self(p);
            d.events.emplace_back("fan");
            d.primitive = primitive;
            d.vertices.assign(fan.begin(), fan.end());
        };
        return api;
    }
};

template <class Case, class Change, class Call, class Draw>
void check_palette(const Case& c, const Change* edits, const Call* steps, Draw draw) {
    KingdomsEffect effect{};
    effect.palette[0] = c.effect_start;
    effect.palette[97] = c.effect_mid;
    effect.palette[255] = c.effect_last;
    effect.palette_handle = c.effect_handle;
    auto expected = effect;
    auto* bytes = reinterpret_cast<uint8_t*>(&expected) + offsetof(KingdomsEffect, palette);
    for (const auto& change : changes(c, edits))
        bytes[change.offset] = change.value;
    Device device;
    std::vector<std::string> events;
    std::vector<uint32_t> released;
    for (const auto& call : calls(c, steps)) {
        // The clear, copy and ramp recordings share the same renderer operations.
        switch (static_cast<int>(call.called)) {
        case ramp_calls_lock:
            events.emplace_back("lock");
            break;
        case ramp_calls_release:
            events.emplace_back("release");
            released.push_back(c.effect_handle);
            break;
        case ramp_calls_create:
            device.result = static_cast<uint32_t>(call.result.offset);
            events.emplace_back("create");
            break;
        case ramp_calls_unlock:
            events.emplace_back("unlock");
            break;
        default:
            break;
        }
    }
    draw(effect, device.hooks());
    OA_CHECK(std::memcmp(&expected, &effect, sizeof effect) == 0);
    OA_CHECK(device.events == events);
    OA_CHECK(device.handles == released);
    if (device.result && released.empty())
        OA_CHECK(device.prior_handle == c.effect_handle);
    if (device.result)
        OA_CHECK(
            std::memcmp(device.colours.data(), expected.palette, sizeof expected.palette) == 0
        );
}

void check_palettes() {
    for (const auto& c : clear_cases)
        check_palette(
            c, clear_changes, clear_calls, [&](KingdomsEffect& effect, const PictureHooks& hooks) {
                OA_CHECK(&render_clear_palette(effect, hooks) == &effect);
            }
        );
    for (const auto& c : copy_cases)
        check_palette(
            c, copy_changes, copy_calls, [&](KingdomsEffect& effect, const PictureHooks& hooks) {
                std::array<uint32_t, 257> colours{};
                colours[0] = c.source_start;
                colours[97] = c.source_mid;
                colours[255] = c.source_last;
                OA_CHECK(
                    &render_copy_palette_256(
                        effect, std::span<const uint32_t, 256>(colours.data(), 256), hooks
                    ) == &effect
                );
            }
        );
    for (const auto& c : ramp_cases)
        check_palette(
            c, ramp_changes, ramp_calls, [&](KingdomsEffect& effect, const PictureHooks& hooks) {
                const PaletteEdit edit{
                    c.edit_kind,
                    static_cast<int32_t>(c.edit_first),
                    static_cast<int32_t>(c.edit_last),
                    c.edit_start,
                    c.edit_end
                };
                render_write_palette_ramp(effect, edit, c.refresh, hooks);
            }
        );
}

void check_surfaces() {
    using namespace sim::core::cache;
    for (const auto& c : piece_release_cases) {
        sim::script::calls::PieceSurface piece{};
        piece.picture = c.piece_user;
        piece.resource = c.piece_resource;
        piece.uploaded_pixels = c.piece_state;
        auto expected = piece;
        for (const auto& change : changes(c, piece_release_changes))
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        Device device;
        std::vector<std::string> events;
        std::vector<uint32_t> handles;
        bool detach = false;
        for (const auto& call : calls(c, piece_release_calls)) {
            switch (call.called) {
            case piece_release_calls_detach:
                detach = true;
                break;
            case piece_release_calls_lock:
                events.emplace_back("lock");
                break;
            case piece_release_calls_unlock:
                events.emplace_back("unlock");
                break;
            case piece_release_calls_release:
                events.emplace_back("release");
                handles.push_back(c.piece_resource);
                break;
            default:
                break;
            }
        }
        CacheBlock blocks[] = {{37, 8}, {538, 8}, {37, 8}};
        ObjectCache cache{24, reinterpret_cast<uint8_t*>(blocks)};
        render_release_surface(piece, c.game_cache ? &cache : nullptr, 37, device.hooks());
        OA_CHECK(std::memcmp(&expected, &piece, sizeof piece) == 0);
        OA_CHECK(blocks[0].owner == (detach ? 0u : 37u));
        OA_CHECK(blocks[1].owner == 538);
        OA_CHECK(blocks[2].owner == (detach ? 0u : 37u));
        OA_CHECK(device.events == events);
        OA_CHECK(device.handles == handles);
    }
}

void check_marker() {
    size_t at = 0;
    for (const auto& c : marker_cases) {
        Device device;
        std::vector<std::string> events;
        std::vector<uint32_t> textures;
        std::vector<std::pair<int32_t, int32_t>> states;
        size_t count = 0;
        int32_t mode = 0, primitive = 0;
        for (const auto& call : calls(c, marker_calls)) {
            switch (call.called) {
            case marker_calls_lock:
                events.emplace_back("lock");
                break;
            case marker_calls_unlock:
                events.emplace_back("unlock");
                break;
            case marker_calls_query:
                events.emplace_back("query");
                device.capability = static_cast<int32_t>(call.result.offset);
                break;
            case marker_calls_state:
                events.emplace_back("state");
                states.emplace_back(
                    static_cast<int32_t>(call.arguments[1].offset),
                    static_cast<int32_t>(call.arguments[2].offset)
                );
                break;
            case marker_calls_mode:
                events.emplace_back("mode");
                mode = static_cast<int32_t>(call.arguments[1].offset);
                break;
            case marker_calls_quad:
                events.emplace_back("quad");
                textures.push_back(static_cast<uint32_t>(call.arguments[1].offset));
                count += 4;
                break;
            case marker_calls_fan:
                events.emplace_back("fan");
                primitive = static_cast<int32_t>(call.arguments[1].offset);
                count = static_cast<size_t>(call.arguments[3].offset);
                break;
            default:
                break;
            }
        }
        render_draw_alpha_marker(
            c.x,
            c.y,
            c.width,
            c.height,
            static_cast<uint32_t>(c.alpha),
            c.game_texture,
            device.hooks()
        );
        OA_CHECK(device.events == events);
        OA_CHECK(device.handles == textures);
        OA_CHECK(device.mode == mode && device.primitive == primitive);
        OA_CHECK(device.states == states);
        OA_CHECK(device.vertices.size() == count);
        for (size_t i = 0; i < std::min(count, device.vertices.size()); ++i) {
            const auto& v = device.vertices[i];
            const auto& expected = corners[at + i];
            const float x = v.x, y = v.y;
            OA_CHECK(x == expected.x);
            OA_CHECK(y == expected.y);
            OA_CHECK(v.colour == expected.colour);
            OA_CHECK(v.z == 0 && v.specular == 0 && v.rhw == 1 && v.u == 0 && v.v == 0);
        }
        at += count;
    }
    OA_CHECK(at == std::size(corners));
}

struct Overlay {
    std::vector<std::string> events{};
    std::vector<std::string> text{};
    std::vector<int32_t> rows{};
    int font{};

    CountFontHooks hooks() {
        return {
            this,
            [](void* p) -> void* {
                auto& out = *static_cast<Overlay*>(p);
                out.events.emplace_back("lock");
                return &out.font;
            },
            [](void* p,
               void* font,
               int32_t x,
               int32_t y,
               const char* text,
               int32_t colour,
               uint32_t style) {
                auto& out = *static_cast<Overlay*>(p);
                OA_CHECK(font == &out.font);
                OA_CHECK(x == 5 && colour == -1 && style == 512);
                out.events.emplace_back("line");
                out.rows.push_back(y);
                out.text.emplace_back(text);
            },
            [](void* p) { static_cast<Overlay*>(p)->events.emplace_back("unlock"); }
        };
    }
};

void check_overlay() {
    size_t at = 0;
    for (const auto& c : counts_cases) {
        Overlay out;
        std::vector<std::string> events, text;
        std::vector<int32_t> rows;
        for (const auto& call : calls(c, counts_calls)) {
            switch (call.called) {
            case counts_calls_lock:
                events.emplace_back("lock");
                break;
            case counts_calls_unlock:
                events.emplace_back("unlock");
                break;
            case counts_calls_line:
                events.emplace_back("line");
                rows.push_back(static_cast<int32_t>(call.arguments[2].offset));
                text.emplace_back(overlay_lines[at++]);
                break;
            default:
                break;
            }
        }
        TextureCounts stats{
            c.min_x,
            c.min_y,
            c.max_x,
            c.max_y,
            c.polys,
            c.shadows,
            c.total_x,
            c.total_y,
            c.most_polys,
            c.most_shadows,
            c.textures,
            c.most_textures,
            c.bytes,
            c.most_bytes,
            c.changed,
            c.most_changed,
            c.changed_bytes,
            c.most_changed_bytes
        };
        render_log_texture_counts(stats, c.enabled != 0, out.hooks());
        OA_CHECK(out.events == events);
        OA_CHECK(out.rows == rows);
        OA_CHECK(out.text == text);
        OA_CHECK(stats.min_x == (c.min_x_written ? c.min_x_after : c.min_x));
        OA_CHECK(stats.min_y == (c.min_y_written ? c.min_y_after : c.min_y));
        OA_CHECK(stats.max_x == (c.max_x_written ? c.max_x_after : c.max_x));
        OA_CHECK(stats.max_y == (c.max_y_written ? c.max_y_after : c.max_y));
        OA_CHECK(stats.polys == (c.polys_written ? c.polys_after : c.polys));
        OA_CHECK(stats.shadows == (c.shadows_written ? c.shadows_after : c.shadows));
        OA_CHECK(stats.total_x == (c.total_x_written ? c.total_x_after : c.total_x));
        OA_CHECK(stats.total_y == (c.total_y_written ? c.total_y_after : c.total_y));
        OA_CHECK(stats.most_polys == (c.most_polys_written ? c.most_polys_after : c.most_polys));
        OA_CHECK(
            stats.most_shadows == (c.most_shadows_written ? c.most_shadows_after : c.most_shadows)
        );
        OA_CHECK(stats.changed == (c.changed_written ? c.changed_after : c.changed));
        OA_CHECK(
            stats.most_changed == (c.most_changed_written ? c.most_changed_after : c.most_changed)
        );
        OA_CHECK(
            stats.changed_bytes ==
            (c.changed_bytes_written ? c.changed_bytes_after : c.changed_bytes)
        );
        OA_CHECK(
            stats.most_changed_bytes ==
            (c.most_changed_bytes_written ? c.most_changed_bytes_after : c.most_changed_bytes)
        );
        OA_CHECK(stats.textures == c.textures && stats.most_textures == c.most_textures);
        OA_CHECK(stats.bytes == c.bytes && stats.most_bytes == c.most_bytes);
    }
    OA_CHECK(at == std::size(overlay_lines));
}

struct Planes {
    Picture frame{};
    Picture child{};
    uint8_t parts[4]{};
    CursorDisplay display{};
    std::array<ImageColour, 272> palette{};
    uint8_t pixels[48]{};
    std::span<const uint8_t> encoded{pixels};
    uint8_t scratch[64]{};
    std::array<uint16_t, 1500> output{};
    int32_t width{};
    int32_t height{};
    int32_t columns{};
    int32_t rows{};
    int extents{};
    int row_reads{};

    static uint8_t* resolve(void* p, oa_ref32 ref) {
        auto& planes = *static_cast<Planes*>(p);
        switch (ref) {
        case 1:
            return reinterpret_cast<uint8_t*>(&planes.frame);
        case 2:
            return reinterpret_cast<uint8_t*>(planes.palette.data());
        case 3:
            return planes.pixels;
        case 4:
            return planes.scratch;
        case blit_parts + 1:
            return planes.parts;
        case blit_child + 1:
            return reinterpret_cast<uint8_t*>(&planes.child);
        default:
            OA_CHECK(ref >= 5 && ref <= 8);
            return reinterpret_cast<uint8_t*>(planes.output.data()) + (ref - 5) * 128;
        }
    }

    static oa_ref32 refer(void* p, const void* pixels) {
        OA_CHECK(pixels == static_cast<Planes*>(p)->scratch);
        return 4;
    }

    static std::span<const uint8_t> runs(void* p, oa_ref32 data) {
        auto& planes = *static_cast<Planes*>(p);
        ++planes.row_reads;
        OA_CHECK(data == 3);
        return planes.encoded;
    }

    SpriteWorkspace workspace() {
        return {this, extent, {this, resolve, refer}, scratch, display, {this, nullptr, runs}};
    }

    static void extent(void* p, int32_t w, int32_t h, int32_t& columns, int32_t& rows) {
        auto& planes = *static_cast<Planes*>(p);
        ++planes.extents;
        OA_CHECK(w == planes.width && h == planes.height);
        columns = planes.columns;
        rows = planes.rows;
    }
};

template <class Case, class Change, class Call>
void check_sprite(const Case& c, const Change* edits, const Call* steps, int pixels, int dest) {
    Planes planes;
    planes.frame = {
        c.sprite_width,
        c.sprite_height,
        c.sprite_x,
        c.sprite_y,
        c.sprite_key,
        c.sprite_encoding,
        0,
        0,
        0,
        3,
        0
    };
    if constexpr (std::is_same_v<Case, BlitCase>) {
        if (c.sprite_children) {
            // The picture store reserves zero for null. Each reference names a whole buffer.
            OA_CHECK(c.sprite_children == 1);
            OA_CHECK(
                c.sprite_data.offset == 0 && c.parts_first.offset == 0 && c.child_data.offset == 0
            );
            planes.frame.child_count = c.sprite_children;
            planes.frame.data = static_cast<oa_ref32>(c.sprite_data.buffer + 1);
            planes.parts[0] = static_cast<uint8_t>(c.parts_first.buffer + 1);
            planes.child = {
                c.child_width,
                c.child_height,
                c.child_x,
                c.child_y,
                c.child_key,
                c.child_encoding,
                c.child_children,
                0,
                0,
                static_cast<oa_ref32>(c.child_data.buffer + 1),
                0
            };
        }
    }
    std::copy_n(c.data_pixels, 48, planes.pixels);
    for (size_t i = 0; i < planes.palette.size(); ++i)
        planes.palette[i] = {
            static_cast<uint8_t>(17 * i + 9),
            static_cast<uint8_t>(55 * i + 97),
            static_cast<uint8_t>(73 * i + 37),
            0
        };
    planes.palette[5] = {7, 7, 7, 0};
    planes.palette[6] = {8, 8, 8, 0};
    planes.output.fill(0xabab);
    auto expected = planes.output;
    std::array<uint8_t, 64> scratch{};
    for (const auto& change : changes(c, edits)) {
        if (change.buffer == pixels)
            scratch[change.offset] = change.value;
        else {
            OA_CHECK(change.buffer == dest);
            reinterpret_cast<uint8_t*>(expected.data())[change.offset] = change.value;
        }
    }
    const auto sequence = calls(c, steps);
    planes.width = static_cast<int32_t>(sequence[0].arguments[0].offset);
    planes.height = static_cast<int32_t>(sequence[0].arguments[1].offset);
    planes.columns = static_cast<int32_t>(sequence[1].arguments[1].offset);
    planes.rows = static_cast<int32_t>(sequence[1].arguments[2].offset);
    const auto work = planes.workspace();
    KingdomsGafFile file{};
    file.frame = 1;
    file.palette = 2;
    PictureRect bounds{c.clip_bounds[0], c.clip_bounds[1], c.clip_bounds[2], c.clip_bounds[3]};
    const PictureRect* clip = c.clip_arg.buffer < 0 ? nullptr : &bounds;
    uint8_t result{};
    if constexpr (std::is_same_v<Case, BlitCase>) {
        auto* output = planes.output.data() + c.dest_arg.offset / 2;
        result = render_blit_sprite_rgb565(file, c.team, output, c.stride, clip, c.bias, work);
    } else {
        PictureEdges edges{};
        edges.right_shift = static_cast<int32_t>(c.edges_shift);
        edges.split_x = static_cast<int32_t>(c.edges_split_x);
        edges.width = static_cast<int32_t>(c.edges_width);
        edges.split_y = static_cast<int32_t>(c.edges_split_y);
        edges.height = static_cast<int32_t>(c.edges_height);
        for (size_t i = 0; i < 4; ++i) {
            edges.pixels[i] = static_cast<uint32_t>(5 + c.edges_planes[i].offset / 128);
            edges.surfaces[i] = c.edges_handles[i];
        }
        Device device;
        if constexpr (std::is_same_v<Case, EdgesCase>)
            result =
                render_pack_tmpsurf_edges(file, c.team, edges, clip, c.bias, work, device.hooks());
        else
            result = render_average_tmpsurf_block(file, c.team, edges, clip, work, device.hooks());
        std::vector<std::string> events;
        std::vector<uint32_t> refreshed;
        for (const auto& call : sequence) {
            switch (static_cast<int>(call.called)) {
            case edges_calls_lock:
                events.emplace_back("lock");
                break;
            case edges_calls_unlock:
                events.emplace_back("unlock");
                break;
            case edges_calls_refresh:
                events.emplace_back("refresh");
                refreshed.push_back(static_cast<uint32_t>(call.arguments[1].offset));
                break;
            default:
                break;
            }
        }
        OA_CHECK(device.events == events);
        OA_CHECK(device.handles == refreshed);
    }
    OA_CHECK(result == c.result);
    OA_CHECK(planes.extents == 1);
    OA_CHECK(planes.row_reads == (planes.frame.encoding || planes.child.encoding ? 1 : 0));
    OA_CHECK(std::equal(scratch.begin(), scratch.end(), planes.scratch));
    OA_CHECK(expected == planes.output);

    if constexpr (std::is_same_v<Case, BlitCase>) {
        if (c.sprite_encoding == 1) {
            // The same literal with its final byte outside the picture store.
            planes.encoded = planes.encoded.first(6);
            planes.output.fill(0xabab);
            const auto untouched = planes.output;
            auto* output = planes.output.data() + c.dest_arg.offset / 2;
            (void)render_blit_sprite_rgb565(file, c.team, output, c.stride, clip, c.bias, work);
            OA_CHECK(planes.output == untouched);
            OA_CHECK(
                std::all_of(
                    std::begin(planes.scratch), std::end(planes.scratch), [](uint8_t pixel) {
                        return pixel == 9;
                    }
                )
            );
        }
    }
}

#ifndef _WIN32
template <class Run>
void check_fatal(Run run, const char* message, bool aborted) {
    std::fflush(nullptr);
    auto* error = std::tmpfile();
    OA_CHECK(error != nullptr);
    if (!error)
        return;
    const auto child = fork();
    if (child == 0) {
        if (dup2(fileno(error), STDERR_FILENO) != -1)
            run();
        _exit(99);
    }
    int status = 0;
    OA_CHECK(child > 0 && waitpid(child, &status, 0) == child);
    if (aborted)
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    else
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 1);
    std::rewind(error);
    char text[256]{};
    OA_CHECK(std::fgets(text, sizeof text, error) != nullptr);
    OA_CHECK(std::strstr(text, message) != nullptr);
    std::fclose(error);
}

// Invalid workspace sizes are rejected before the first pixel is drawn.
void check_storage(int32_t columns, int32_t rows) {
    Planes planes;
    planes.width = planes.height = 1;
    planes.frame.width = planes.frame.height = 1;
    planes.frame.data = 3;
    planes.columns = columns;
    planes.rows = rows;
    KingdomsGafFile file{};
    file.frame = 1;
    file.palette = 2;
    const auto work = planes.workspace();
    check_fatal(
        [&] {
            (void)render_blit_sprite_rgb565(file, 0, planes.output.data(), 32, nullptr, 0, work);
        },
        "TmpSurf storage",
        true
    );
}
#endif

void check_sprites() {
#ifndef _WIN32
    check_storage(0, 1);
    check_storage(1, 0);
    check_storage(8, 9);
#endif
    for (const auto& c : edges_cases)
        check_sprite(c, edges_changes, edges_calls, edges_pixels, edges_dest);
    for (const auto& c : average_cases)
        check_sprite(c, average_changes, average_calls, average_pixels, average_dest);
    for (const auto& c : blit_cases)
        check_sprite(c, blit_changes, blit_calls, blit_pixels, blit_dest);
}

struct Files {
    std::string path{};
    std::string loaded{};
    PictureSurface surface{};
    ImageColour* palette{};

    PictureFileHooks hooks() {
        return {
            this,
            [](void* p, const char* directory, const char* name, const char* extension) {
                auto& f = *static_cast<Files*>(p);
                const std::string file(name);
                f.path = std::string(directory) + "\\" + file.substr(0, file.rfind('.')) + "." +
                         extension;
                return f.path;
            },
            [](void* p, const char* path, ImageColour* palette) {
                auto& f = *static_cast<Files*>(p);
                f.loaded = path;
                f.palette = palette;
                return &f.surface;
            }
        };
    }
};

void check_files(const std::filesystem::path& root) {
    for (const auto& c : settings_cases) {
        const auto sequence = calls(c, settings_calls);
        const auto directory = root / "gamedata";
        std::filesystem::create_directories(directory);
        if (sequence.front().result.offset) {
            std::ofstream file(directory / "Render.TDF");
            if (sequence[1].result.offset == 0)
                file << "[OTHER]{transparentcolor=36;}";
            else if (sequence[2].result.offset == 5)
                file << "[RENDERINFO]{}";
            else
                file << "[RENDERINFO]{transparentcolor=36;}";
        }
        Files files;
        oa::AssetStore assets(root);
        auto actual = static_cast<int32_t>(c.display_key);
        int32_t expected = actual;
        for (const auto& change : changes(c, settings_changes))
            reinterpret_cast<uint8_t*>(&expected)[change.offset - 68] = change.value;
        render_read_renderinfo(assets, actual, files.hooks());
        OA_CHECK(files.path == "gamedata\\Render.TDF");
        OA_CHECK(actual == expected);
        // An empty file also lacks the requested section.
        if (sequence.size() == 2 && sequence[1].result.offset == 0) {
            std::ofstream(directory / "Render.TDF").close();
            oa::AssetStore empty(root);
            actual = static_cast<int32_t>(c.display_key);
            render_read_renderinfo(empty, actual, files.hooks());
            OA_CHECK(actual == expected);
        }
    }
    for (const auto& c : bitmap_cases) {
        Files files;
        ImageColour colours[256]{};
        const bool palette = c.palette_arg.buffer == bitmap_palette;
        const auto& load = bitmap_calls[c.first_call];
        if (load.result.buffer < 0) {
            OA_CHECK(
                c.call_count == 2 && bitmap_calls[c.first_call + 1].called == bitmap_calls_fatal
            );
#ifndef _WIN32
            check_fatal(
                [&] {
                    auto api = files.hooks();
                    api.load_pcx = [](void*, const char*, ImageColour*) -> PictureSurface* {
                        return nullptr;
                    };
                    (void)render_bitmap_path("Lost", nullptr, api);
                },
                "bitmaps\\Lost.PCX",
                false
            );
#endif
            continue;
        }
        const auto* surface = render_bitmap_path(
            palette ? "Fire.a" : "Glow", palette ? colours : nullptr, files.hooks()
        );
        OA_CHECK(surface == &files.surface);
        OA_CHECK(files.loaded == (palette ? "bitmaps\\Fire.PCX" : "bitmaps\\Glow.PCX"));
        OA_CHECK(files.palette == (load.arguments[1].buffer == bitmap_palette ? colours : nullptr));
    }
}

template <class Case>
PictureCache make_cache(const Case& c) {
    if (!c.size)
        return {};
    return {{"middle", c.middle_handle}, {"z", c.last_handle}, {"a", c.first_handle}};
}

void check_cache() {
    for (const auto& c : teardown_cases) {
        auto cache = make_cache(c);
        render_free_picture_cache(cache);
        OA_CHECK(cache.size() == (c.size_written ? c.size_after : c.size));
        OA_CHECK(cache.size() + calls(c, teardown_calls).size() == c.size + 2);
    }
    for (const auto& c : flush_cases) {
        auto cache = make_cache(c);
        Device device;
        device.cache = &cache;
        std::vector<std::string> events;
        std::vector<uint32_t> handles;
        for (const auto& call : calls(c, flush_calls)) {
            switch (call.called) {
            case flush_calls_lock:
                events.emplace_back("lock");
                break;
            case flush_calls_unlock:
                events.emplace_back("unlock");
                break;
            case flush_calls_release: {
                events.emplace_back("release");
                const auto node = call.arguments[1].buffer;
                handles.push_back(
                    node == flush_first    ? c.first_handle
                    : node == flush_middle ? c.middle_handle
                                           : c.last_handle
                );
                break;
            }
            default:
                break;
            }
        }
        render_release_cached_pictures(cache, device.hooks());
        OA_CHECK(cache.size() == (c.size_written ? c.size_after : c.size));
        OA_CHECK(device.at_unlock.empty());
        OA_CHECK(device.events == events);
        OA_CHECK(device.handles == handles);
    }
}

void check_upload(const std::filesystem::path& root) {
    for (const auto& c : upload_cases) {
        const auto* path = c.flag == 3 ? "AZur.JpG" : "Bolt.JpG";
        const auto* key = c.flag == 3 ? "azur.jpg" : "bolt.jpg";
        const auto file = root / path;
        std::filesystem::remove(file);
        Device device;
        PictureCache cache;
        if (c.iterator_node.buffer == upload_node)
            cache[key] = c.node_handle;
        device.cache = &cache;
        auto expected = cache;
        std::array<uint16_t, 6> samples{};
        uint32_t handle = c.node_handle;
        for (const auto& change : changes(c, upload_changes)) {
            if (change.buffer == upload_samples)
                reinterpret_cast<uint8_t*>(samples.data())[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == upload_node);
                reinterpret_cast<uint8_t*>(&handle)[change.offset - 28] = change.value;
            }
        }
        std::vector<std::string> events;
        for (const auto& call : calls(c, upload_calls)) {
            switch (call.called) {
            case upload_calls_decode:
                if (call.result.buffer == upload_rgb) {
                    auto* stream = oa::platform::open_file(file, "wb");
                    OA_CHECK(stream != nullptr);
                    if (stream) {
                        OA_CHECK(
                            oa::formats::jpeg::encode(
                                stream, c.pixels_colour, c.rgb_width, c.rgb_height, 100
                            )
                        );
                        std::fclose(stream);
                    }
                } else {
                    std::ofstream(file) << "bad";
                }
                break;
            case upload_calls_lock:
                events.emplace_back("lock");
                break;
            case upload_calls_unlock:
                events.emplace_back("unlock");
                break;
            case upload_calls_upload:
                events.emplace_back("upload");
                device.result = static_cast<uint32_t>(call.result.offset);
                break;
            case upload_calls_insert:
                expected[key] = handle;
                break;
            default:
                break;
            }
        }
        oa::AssetStore assets(root);
        OA_CHECK(
            render_upload_cached_image(cache, assets, path, c.flag, device.hooks()) == c.result
        );
        OA_CHECK(cache == expected);
        OA_CHECK(device.events == events);
        if (!events.empty()) {
            OA_CHECK(device.at_unlock == expected);
            OA_CHECK(
                std::equal(
                    device.samples.begin(), device.samples.end(), samples.begin(), samples.end()
                )
            );
        }
    }
}

} // namespace

void check_render_core_03() {
    OA_CHECK(oa::kingdoms::present::core::pending_render_core_03().empty());
    check_palettes();
    check_surfaces();
    check_marker();
    check_overlay();
    check_sprites();
    check_cache();
    const auto root = oa::test::make_scratch_directory("picture-cache");
    check_files(root);
    check_upload(root);
    std::filesystem::remove_all(root);
}
