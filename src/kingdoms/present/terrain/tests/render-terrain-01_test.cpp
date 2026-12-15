// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground picture ownership, section uploads and per-square texture selection.
#include "oa/kingdoms/present/terrain.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <cstdio>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
namespace drawing = oa::kingdoms::present::core;
namespace terrain = oa::kingdoms::present::terrain;
namespace sha = oa::base::sha256;
namespace fs = std::filesystem;

// Reference cases, generated: set jhpnvhsqxz, 7 cases. Do not edit by hand.
enum SectionCopyBuffer : int8_t {
    section_copy_source,
    section_copy_target,
    section_copy_samples,
    section_copy_plane
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SectionCopyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SectionCopyCase {
    const char* name{};
    SectionCopyRef surface{};
    int32_t source_width{};
    int32_t source_height{};
    int32_t source_pitch{};
    SectionCopyRef source_pixels{};
    int16_t source_origin_x{};
    int16_t source_origin_y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    SectionCopyRef target_pixels{};
    uint8_t samples_values[8]{};
    SectionCopyRef result{};
    /// Index into section_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into section_copy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SectionCopyCase section_copy_cases[] = {
    {"pitched rows",
     {section_copy_source, 0},
     3,
     2,
     4,
     {section_copy_samples, 0},
     0,
     0,
     256,
     256,
     256,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     0,
     6,
     0,
     2},
    {"shifted hotspot",
     {section_copy_source, 0},
     3,
     2,
     4,
     {section_copy_samples, 0},
     1,
     -1,
     256,
     256,
     256,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     6,
     4,
     2,
     2},
    {"aligned",
     {section_copy_source, 0},
     512,
     256,
     512,
     {section_copy_samples, 0},
     0,
     0,
     512,
     256,
     512,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_source, 0},
     10,
     0,
     4,
     0},
    {"width only",
     {section_copy_source, 0},
     257,
     256,
     257,
     {section_copy_samples, 0},
     0,
     0,
     512,
     256,
     512,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     10,
     8,
     4,
     2},
    {"height only",
     {section_copy_source, 0},
     256,
     257,
     256,
     {section_copy_samples, 0},
     0,
     0,
     256,
     512,
     256,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     18,
     8,
     6,
     2},
    {"one pixel",
     {section_copy_source, 0},
     1,
     1,
     1,
     {section_copy_samples, 0},
     0,
     0,
     256,
     256,
     256,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     26,
     1,
     8,
     2},
    {"last pixel",
     {section_copy_source, 0},
     255,
     255,
     255,
     {section_copy_samples, 0},
     0,
     0,
     256,
     256,
     256,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     27,
     8,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SectionCopyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SectionCopyChange section_copy_changes[] = {
    {section_copy_plane, 0, 0x0a},   {section_copy_plane, 1, 0x14},
    {section_copy_plane, 2, 0x1e},   {section_copy_plane, 256, 0x28},
    {section_copy_plane, 257, 0x32}, {section_copy_plane, 258, 0x3c},
    {section_copy_plane, 256, 0x14}, {section_copy_plane, 257, 0x1e},
    {section_copy_plane, 512, 0x32}, {section_copy_plane, 513, 0x3c},
    {section_copy_plane, 0, 0x0a},   {section_copy_plane, 1, 0x14},
    {section_copy_plane, 2, 0x1e},   {section_copy_plane, 3, 0xfa},
    {section_copy_plane, 4, 0x28},   {section_copy_plane, 5, 0x32},
    {section_copy_plane, 6, 0x3c},   {section_copy_plane, 7, 0xff},
    {section_copy_plane, 0, 0x0a},   {section_copy_plane, 1, 0x14},
    {section_copy_plane, 2, 0x1e},   {section_copy_plane, 3, 0xfa},
    {section_copy_plane, 4, 0x28},   {section_copy_plane, 5, 0x32},
    {section_copy_plane, 6, 0x3c},   {section_copy_plane, 7, 0xff},
    {section_copy_plane, 0, 0x0a},   {section_copy_plane, 0, 0x0a},
    {section_copy_plane, 1, 0x14},   {section_copy_plane, 2, 0x1e},
    {section_copy_plane, 3, 0xfa},   {section_copy_plane, 4, 0x28},
    {section_copy_plane, 5, 0x32},   {section_copy_plane, 6, 0x3c},
    {section_copy_plane, 7, 0xff},
};

enum SectionCopyCalled : uint8_t { section_copy_calls_create, section_copy_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SectionCopyCall {
    SectionCopyCalled called{};
    uint8_t argument_count{};
    SectionCopyRef arguments[3]{};
    SectionCopyRef result{};
};

inline constexpr SectionCopyCall section_copy_calls[] = {
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 256}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 256}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 512}, {-1, 256}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 512}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 256}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 256}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
};

// End of reference cases jhpnvhsqxz.
// Reference cases, generated: set hszyxvsrvx, 17 cases. Do not edit by hand.
enum GroundBuffer : int8_t {
    ground_load,
    ground_game,
    ground_set,
    ground_sections,
    ground_texels,
    ground_cells,
    ground_mission,
    ground_colours,
    ground_driver,
    ground_methods,
    ground_surface,
    ground_pixels,
    ground_file,
    ground_jpeg,
    ground_indices,
    ground_padded,
    ground_plane
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroundCase {
    const char* name{};
    GroundRef map{};
    int32_t load_width{};
    int32_t load_height{};
    uint8_t game_progress{};
    int32_t set_count{};
    uint32_t set_palette{};
    uint32_t cells_name0{};
    uint8_t cells_col0{};
    uint8_t cells_row0{};
    uint32_t cells_name1{};
    uint8_t cells_col1{};
    uint8_t cells_row1{};
    uint32_t cells_name2{};
    uint8_t cells_col2{};
    uint8_t cells_row2{};
    uint32_t cells_name3{};
    uint8_t cells_col3{};
    uint8_t cells_row3{};
    uint32_t cells_name4{};
    uint8_t cells_col4{};
    uint8_t cells_row4{};
    uint32_t cells_name5{};
    uint8_t cells_col5{};
    uint8_t cells_row5{};
    int32_t surface_width{};
    int32_t surface_height{};
    GroundRef world{};
    /// Index into ground_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroundCase ground_cases[] = {
    {"zero columns",
     {ground_load, 0},
     1,
     5,
     77u,
     0,
     889u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     0,
     0,
     0,
     2},
    {"mixed periods",
     {ground_load, 0},
     7,
     5,
     77u,
     6,
     889u,
     17u,
     20u,
     39u,
     17u,
     15u,
     7u,
     23u,
     11u,
     13u,
     17u,
     24u,
     32u,
     19u,
     4u,
     9u,
     17u,
     255u,
     255u,
     0,
     0,
     {ground_game, 0},
     0,
     25,
     2,
     2},
    {"dds and reuse",
     {ground_load, 0},
     6,
     2,
     77u,
     0,
     889u,
     6844u,
     5u,
     13u,
     6844u,
     8u,
     12u,
     6844u,
     7u,
     8u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     25,
     25,
     4,
     14},
    {"dds height",
     {ground_load, 0},
     4,
     2,
     77u,
     0,
     889u,
     10940u,
     14u,
     7u,
     10940u,
     12u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     50,
     21,
     18,
     14},
    {"missing last",
     {ground_load, 0},
     4,
     2,
     77u,
     1,
     889u,
     17u,
     6u,
     7u,
     18u,
     7u,
     5u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     71,
     5,
     32,
     10},
    {"retry missing then reuse",
     {ground_load, 0},
     6,
     2,
     77u,
     1,
     889u,
     18u,
     1u,
     3u,
     18u,
     4u,
     1u,
     17u,
     5u,
     2u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     76,
     5,
     42,
     16},
    {"bad jpeg then pcx",
     {ground_load, 0},
     4,
     4,
     77u,
     0,
     889u,
     411u,
     10u,
     3u,
     411u,
     7u,
     12u,
     411u,
     8u,
     15u,
     411u,
     7u,
     5u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     512,
     512,
     {ground_game, 0},
     81,
     45,
     58,
     21},
    {"jpeg", {ground_load, 0},
     2,      2,
     77u,    0,
     889u,   171u,
     3u,     4u,
     0u,     0u,
     0u,     0u,
     0u,     0u,
     0u,     0u,
     0u,     0u,
     0u,     0u,
     0u,     0u,
     0u,     3,
     2,      {ground_game, 0},
     126,    25,
     79,     18},
    {"pcx after empty dds",
     {ground_load, 0},
     3,
     4,
     77u,
     0,
     889u,
     523u,
     15u,
     7u,
     523u,
     14u,
     15u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     512,
     512,
     {ground_game, 0},
     151,
     37,
     97,
     20},
    {"no pictures",
     {ground_load, 0},
     2,
     2,
     77u,
     0,
     889u,
     18u,
     1u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     188,
     0,
     117,
     9},
    {"empty wrapped product",
     {ground_load, 0},
     131072,
     131072,
     77u,
     0,
     889u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     188,
     0,
     126,
     2},
    {"last section missing",
     {ground_load, 0},
     4,
     2,
     77u,
     1,
     889u,
     17u,
     2u,
     3u,
     17u,
     12u,
     11u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     188,
     9,
     128,
     2},
    {"dds without periods",
     {ground_load, 0},
     2,
     2,
     77u,
     0,
     889u,
     15036u,
     24u,
     15u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     197,
     11,
     130,
     14},
    {"empty map with existing terrain",
     {ground_load, 0},
     0,
     2,
     77u,
     1,
     889u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     208,
     0,
     144,
     2},
    {"bad PCX version",
     {ground_load, 0},
     2,
     2,
     77u,
     0,
     889u,
     55u,
     4u,
     3u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     208,
     0,
     146,
     9},
    {"no indexed plane",
     {ground_load, 0},
     2,
     2,
     77u,
     0,
     889u,
     56u,
     4u,
     3u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     208,
     0,
     155,
     9},
    {"first texel",
     {ground_load, 0},
     2,
     2,
     77u,
     1,
     889u,
     17u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     {ground_game, 0},
     208,
     5,
     164,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroundChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GroundChange ground_changes[] = {
    {ground_game, 95700, 0x53},  {ground_texels, 0, 0x02},    {ground_texels, 1, 0x00},
    {ground_texels, 2, 0x04},    {ground_texels, 3, 0x07},    {ground_texels, 4, 0x00},
    {ground_texels, 5, 0x00},    {ground_texels, 6, 0x07},    {ground_texels, 7, 0x07},
    {ground_texels, 8, 0x04},    {ground_texels, 9, 0x00},    {ground_texels, 10, 0x0b},
    {ground_texels, 11, 0x05},   {ground_texels, 12, 0x02},   {ground_texels, 13, 0x00},
    {ground_texels, 14, 0x00},   {ground_texels, 15, 0x00},   {ground_texels, 16, 0x03},
    {ground_texels, 17, 0x00},   {ground_texels, 18, 0x04},   {ground_texels, 19, 0x09},
    {ground_texels, 20, 0x00},   {ground_texels, 21, 0x00},   {ground_texels, 22, 0x00},
    {ground_texels, 23, 0x00},   {ground_game, 95700, 0x42},  {ground_set, 0, 0x01},
    {ground_set, 5, 0xb2},       {ground_set, 6, 0x01},       {ground_set, 7, 0x38},
    {ground_sections, 0, 0xbc},  {ground_sections, 1, 0x1a},  {ground_sections, 9, 0x02},
    {ground_sections, 11, 0x01}, {ground_sections, 12, 0x34}, {ground_sections, 13, 0x12},
    {ground_sections, 14, 0x76}, {ground_sections, 15, 0x98}, {ground_texels, 0, 0x00},
    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x05},    {ground_texels, 3, 0x05},
    {ground_texels, 4, 0x00},    {ground_texels, 5, 0x00},    {ground_texels, 6, 0x00},
    {ground_texels, 7, 0x00},    {ground_texels, 8, 0x00},    {ground_texels, 9, 0x00},
    {ground_texels, 10, 0x07},   {ground_texels, 11, 0x00},   {ground_game, 95700, 0x32},
    {ground_set, 0, 0x01},       {ground_set, 5, 0xb2},       {ground_set, 6, 0x01},
    {ground_set, 7, 0x38},       {ground_sections, 0, 0xbc},  {ground_sections, 1, 0x2a},
    {ground_sections, 9, 0x01},  {ground_sections, 11, 0x02}, {ground_sections, 12, 0x34},
    {ground_sections, 13, 0x12}, {ground_sections, 14, 0x76}, {ground_sections, 15, 0x98},
    {ground_texels, 0, 0x00},    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x06},
    {ground_texels, 3, 0x07},    {ground_texels, 4, 0x00},    {ground_texels, 5, 0x00},
    {ground_texels, 6, 0x00},    {ground_texels, 7, 0x00},    {ground_game, 95700, 0x00},
    {ground_texels, 0, 0x00},    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x06},
    {ground_texels, 3, 0x07},    {ground_game, 95700, 0x42},  {ground_texels, 8, 0x00},
    {ground_texels, 9, 0x00},    {ground_texels, 10, 0x05},   {ground_texels, 11, 0x02},
    {ground_game, 95700, 0x4b},  {ground_set, 0, 0x04},       {ground_set, 5, 0xb2},
    {ground_set, 6, 0x01},       {ground_set, 7, 0x38},       {ground_sections, 0, 0x9b},
    {ground_sections, 1, 0x01},  {ground_sections, 9, 0x01},  {ground_sections, 11, 0x01},
    {ground_sections, 12, 0x65}, {ground_sections, 16, 0x9b}, {ground_sections, 17, 0x01},
    {ground_sections, 22, 0x01}, {ground_sections, 25, 0x01}, {ground_sections, 27, 0x01},
    {ground_sections, 28, 0x66}, {ground_sections, 32, 0x9b}, {ground_sections, 33, 0x01},
    {ground_sections, 36, 0x01}, {ground_sections, 41, 0x01}, {ground_sections, 43, 0x01},
    {ground_sections, 44, 0x67}, {ground_sections, 48, 0x9b}, {ground_sections, 49, 0x01},
    {ground_sections, 52, 0x01}, {ground_sections, 54, 0x01}, {ground_sections, 57, 0x01},
    {ground_sections, 59, 0x01}, {ground_sections, 60, 0x68}, {ground_texels, 0, 0x01},
    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x02},    {ground_texels, 3, 0x03},
    {ground_texels, 4, 0x02},    {ground_texels, 5, 0x00},    {ground_texels, 6, 0x07},
    {ground_texels, 7, 0x04},    {ground_texels, 8, 0x03},    {ground_texels, 9, 0x00},
    {ground_texels, 10, 0x00},   {ground_texels, 11, 0x07},   {ground_texels, 12, 0x00},
    {ground_texels, 13, 0x00},   {ground_texels, 14, 0x07},   {ground_texels, 15, 0x05},
    {ground_game, 95700, 0x00},  {ground_set, 0, 0x01},       {ground_set, 5, 0xb2},
    {ground_set, 6, 0x01},       {ground_set, 7, 0x38},       {ground_sections, 0, 0xab},
    {ground_sections, 9, 0x01},  {ground_sections, 11, 0x01}, {ground_sections, 12, 0x65},
    {ground_texels, 0, 0x00},    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x03},
    {ground_texels, 3, 0x04},    {ground_pixels, 0, 0xff},    {ground_pixels, 1, 0xff},
    {ground_pixels, 2, 0xff},    {ground_pixels, 3, 0xff},    {ground_pixels, 4, 0xff},
    {ground_pixels, 5, 0xff},    {ground_plane, 0, 0xff},     {ground_plane, 1, 0xff},
    {ground_plane, 2, 0xff},     {ground_plane, 256, 0xff},   {ground_plane, 257, 0xff},
    {ground_plane, 258, 0xff},   {ground_game, 95700, 0x32},  {ground_set, 0, 0x04},
    {ground_set, 5, 0xb2},       {ground_set, 6, 0x01},       {ground_set, 7, 0x38},
    {ground_sections, 0, 0x0b},  {ground_sections, 1, 0x02},  {ground_sections, 9, 0x01},
    {ground_sections, 11, 0x01}, {ground_sections, 12, 0x65}, {ground_sections, 16, 0x0b},
    {ground_sections, 17, 0x02}, {ground_sections, 22, 0x01}, {ground_sections, 25, 0x01},
    {ground_sections, 27, 0x01}, {ground_sections, 28, 0x66}, {ground_sections, 32, 0x0b},
    {ground_sections, 33, 0x02}, {ground_sections, 36, 0x01}, {ground_sections, 41, 0x01},
    {ground_sections, 43, 0x01}, {ground_sections, 44, 0x67}, {ground_sections, 48, 0x0b},
    {ground_sections, 49, 0x02}, {ground_sections, 52, 0x01}, {ground_sections, 54, 0x01},
    {ground_sections, 57, 0x01}, {ground_sections, 59, 0x01}, {ground_sections, 60, 0x68},
    {ground_texels, 0, 0x01},    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x07},
    {ground_texels, 3, 0x07},    {ground_texels, 4, 0x03},    {ground_texels, 5, 0x00},
    {ground_texels, 6, 0x06},    {ground_texels, 7, 0x07},    {ground_game, 95700, 0x32},
    {ground_texels, 0, 0x00},    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x02},
    {ground_texels, 3, 0x03},    {ground_texels, 4, 0x00},    {ground_texels, 5, 0x00},
    {ground_texels, 6, 0x00},    {ground_texels, 7, 0x00},    {ground_game, 95700, 0x00},
    {ground_set, 0, 0x01},       {ground_set, 5, 0xb2},       {ground_set, 6, 0x01},
    {ground_set, 7, 0x38},       {ground_sections, 0, 0xbc},  {ground_sections, 1, 0x3a},
    {ground_texels, 0, 0x00},    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x00},
    {ground_texels, 3, 0x00},    {ground_game, 95700, 0x00},  {ground_texels, 0, 0x00},
    {ground_texels, 1, 0x00},    {ground_texels, 2, 0x00},    {ground_texels, 3, 0x00},
};

enum GroundCalled : uint8_t {
    ground_calls_palette,
    ground_calls_release,
    ground_calls_holder,
    ground_calls_acquire,
    ground_calls_leave,
    ground_calls_query,
    ground_calls_state,
    ground_calls_upload,
    ground_calls_dds,
    ground_calls_length,
    ground_calls_open,
    ground_calls_read,
    ground_calls_close,
    ground_calls_picture,
    ground_calls_decode,
    ground_calls_create,
    ground_calls_discard,
    ground_calls_pcx,
    ground_calls_grow
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundCall {
    GroundCalled called{};
    uint8_t argument_count{};
    GroundRef arguments[7]{};
    GroundRef result{};
};

inline constexpr GroundCall ground_calls[] = {
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 256}},
    {ground_calls_length, 1, {{-2, 0}}, {-1, 4}},
    {ground_calls_open, 1, {{-2, 0}}, {-1, 45}},
    {ground_calls_read, 3, {{-2, 0}, {-1, 45}, {-2, 0}}, {ground_file, 0}},
    {ground_calls_close, 1, {{-1, 45}}, {-1, 0}},
    {ground_calls_dds,
     4,
     {{ground_driver, 0}, {ground_file, 0}, {-2, 0}, {-2, 0}},
     {-1, 2557874740}},
    {ground_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 16}}, {ground_sections, 0}},
    {ground_calls_release, 1, {{ground_file, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 1}},
    {ground_calls_length, 1, {{-2, 0}}, {-1, 4}},
    {ground_calls_open, 1, {{-2, 0}}, {-1, 45}},
    {ground_calls_read, 3, {{-2, 0}, {-1, 45}, {-2, 0}}, {ground_file, 0}},
    {ground_calls_close, 1, {{-1, 45}}, {-1, 0}},
    {ground_calls_dds,
     4,
     {{ground_driver, 0}, {ground_file, 0}, {-2, 0}, {-2, 0}},
     {-1, 2557874740}},
    {ground_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 16}}, {ground_sections, 0}},
    {ground_calls_release, 1, {{ground_file, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 1}},
    {ground_calls_length, 1, {{-2, 0}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {ground_file, 0}},
    {ground_calls_decode, 3, {{ground_file, 0}, {-1, 6}, {-2, 0}}, {-1, 0}},
    {ground_calls_release, 1, {{ground_file, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {ground_surface, 0}},
    {ground_calls_state, 3, {{ground_driver, 0}, {-1, 41}, {-1, 0}}, {-1, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 101}},
    {ground_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 16}}, {ground_sections, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 102}},
    {ground_calls_grow, 3, {{ground_sections, 0}, {-3, 0}, {-1, 32}}, {ground_sections, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 103}},
    {ground_calls_grow, 3, {{ground_sections, 0}, {-3, 0}, {-1, 48}}, {ground_sections, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 104}},
    {ground_calls_grow, 3, {{ground_sections, 0}, {-3, 0}, {-1, 64}}, {ground_sections, 0}},
    {ground_calls_release, 1, {{ground_surface, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {ground_file, 0}},
    {ground_calls_decode, 3, {{ground_file, 0}, {-1, 6}, {-2, 0}}, {ground_jpeg, 0}},
    {ground_calls_release, 1, {{ground_file, 0}}, {-1, 0}},
    {ground_calls_create, 3, {{-3, 0}, {-1, 3}, {-1, 2}}, {ground_surface, 0}},
    {ground_calls_discard, 1, {{ground_jpeg, 0}}, {-1, 0}},
    {ground_calls_state, 3, {{ground_driver, 0}, {-1, 41}, {-1, 0}}, {-1, 0}},
    {ground_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 256}}, {ground_padded, 0}},
    {ground_calls_release, 1, {{ground_surface, 0}}, {-1, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 101}},
    {ground_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 16}}, {ground_sections, 0}},
    {ground_calls_release, 1, {{ground_padded, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 1}},
    {ground_calls_length, 1, {{-2, 0}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {ground_surface, 0}},
    {ground_calls_state, 3, {{ground_driver, 0}, {-1, 41}, {-1, 0}}, {-1, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 101}},
    {ground_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 16}}, {ground_sections, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 102}},
    {ground_calls_grow, 3, {{ground_sections, 0}, {-3, 0}, {-1, 32}}, {ground_sections, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 103}},
    {ground_calls_grow, 3, {{ground_sections, 0}, {-3, 0}, {-1, 48}}, {ground_sections, 0}},
    {ground_calls_upload,
     7,
     {{ground_driver, 0}, {-1, 6}, {-1, 256}, {-1, 256}, {-2, 0}, {-1, 0}, {-1, 889}},
     {-1, 104}},
    {ground_calls_grow, 3, {{ground_sections, 0}, {-3, 0}, {-1, 64}}, {ground_sections, 0}},
    {ground_calls_release, 1, {{ground_surface, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 1}},
    {ground_calls_length, 1, {{-2, 0}}, {-1, 4}},
    {ground_calls_open, 1, {{-2, 0}}, {-1, 45}},
    {ground_calls_read, 3, {{-2, 0}, {-1, 45}, {-2, 0}}, {ground_file, 0}},
    {ground_calls_close, 1, {{-1, 45}}, {-1, 0}},
    {ground_calls_dds, 4, {{ground_driver, 0}, {ground_file, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 16}}, {ground_sections, 0}},
    {ground_calls_release, 1, {{ground_file, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_acquire, 1, {{-1, 91}}, {ground_driver, 0}},
    {ground_calls_query, 2, {{ground_driver, 0}, {-1, 12}}, {-1, 0}},
    {ground_calls_picture, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {ground_calls_pcx, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {ground_calls_holder, 0, {}, {-1, 91}},
    {ground_calls_leave, 1, {{-1, 91}}, {-1, 0}},
    {ground_calls_palette, 1, {{ground_mission, 3244}}, {ground_colours, 0}},
    {ground_calls_release, 1, {{ground_colours, 0}}, {-1, 0}},
};
// End of reference cases hszyxvsrvx.

/// Resolves the planes of the input and, when needed, its replacement.
struct Planes {
    std::vector<const void*> rows{};
    std::vector<uint8_t> source{};

    /// Remembers the original pixels before the old block is released.
    drawing::PictureAccess access() {
        drawing::PictureAccess result{};
        result.context = this;
        result.refer = [](void* ctx, const void* pixels) {
            auto& planes = *static_cast<Planes*>(ctx);
            planes.rows.push_back(pixels);
            return static_cast<uint32_t>(planes.rows.size());
        };
        result.resolve = [](void* ctx, uint32_t ref) {
            auto& planes = *static_cast<Planes*>(ctx);
            auto* pixels = static_cast<const uint8_t*>(planes.rows.at(ref - 1));
            if (ref == 1 && !planes.source.empty())
                std::copy_n(pixels, planes.source.size(), planes.source.begin());
            return const_cast<uint8_t*>(pixels);
        };
        return result;
    }
};

/// Checks identity, the allocation dimensions and the entire output plane.
void check_padding(const SectionCopyCase& sample) {
    drawing::ImageBuffers images;
    Planes planes;
    const auto access = planes.access();
    const auto area = static_cast<size_t>(sample.source_pitch) * sample.source_height;
    const auto input = images.allocate(48 + area);
    auto bytes = images.bytes(input);
    auto* rows = bytes.data() + 48;
    drawing::PictureSurface source{};
    drawing::init_surface(
        source, sample.source_width, sample.source_height, sample.source_pitch, rows, access
    );
    source.origin_x = sample.source_origin_x;
    source.origin_y = sample.source_origin_y;
    std::memcpy(bytes.data(), &source, sizeof source);
    std::copy_n(sample.samples_values, std::min(area, std::size(sample.samples_values)), rows);
    const auto output = terrain::render_note_terrain_gap(input, images, access);
    const auto block = images.bytes(output);
    if (sample.result.buffer == section_copy_source) {
        OA_CHECK(sample.call_count == 0);
        OA_CHECK(input == output);
        OA_CHECK(planes.rows.size() == 1);
        OA_CHECK(std::memcmp(block.data(), &source, sizeof source) == 0);
        OA_CHECK(std::ranges::equal(block.subspan(48, 8), sample.samples_values));
        OA_CHECK(std::ranges::all_of(block.subspan(56), [](auto x) { return x == 0; }));
        return;
    }
    OA_CHECK(sample.call_count == 2);
    const auto& create = section_copy_calls[sample.first_call];
    const auto& release = section_copy_calls[sample.first_call + 1];
    OA_CHECK(
        create.called == section_copy_calls_create && create.result.buffer == sample.result.buffer
    );
    OA_CHECK(
        release.called == section_copy_calls_release &&
        release.arguments[0].buffer == sample.surface.buffer
    );
    OA_CHECK(input != output && images.bytes(input).empty());
    drawing::PictureSurface target{};
    std::memcpy(&target, block.data(), sizeof target);
    OA_CHECK(target.width == create.arguments[1].offset && target.width == sample.target_width);
    OA_CHECK(target.height == create.arguments[2].offset && target.height == sample.target_height);
    OA_CHECK(target.pitch == sample.target_pitch);
    OA_CHECK(target.origin_x == 0 && target.origin_y == 0);
    OA_CHECK(target.clip.x1 == 0 && target.clip.y1 == 0);
    OA_CHECK(
        target.clip.x2 == sample.target_width - 1 && target.clip.y2 == sample.target_height - 1
    );
    OA_CHECK(target.pixels == 2 && planes.rows.at(1) == block.data() + 48);
    OA_CHECK(target.flags == 1 && target.after_pixels == 10000 && target.before_origin == -1);
    std::vector<uint8_t> expected(static_cast<size_t>(sample.target_pitch) * sample.target_height);
    for (const auto change :
         std::span(section_copy_changes).subspan(sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == section_copy_plane);
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::ranges::equal(block.subspan(48), expected));
}

/// Writes a synthetic resource under the test's loose root.
void write(const fs::path& path, std::span<const uint8_t> bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(out.good());
}

constexpr std::array<uint8_t, 4> dds_data{147, 5, 252, 97};

/// Makes distinct indexed sections, a one-colour JPEG and short fallback files.
void pictures(const fs::path& root) {
    fs::create_directory(root / "palettes");
    const auto dir = root / "terrain";
    fs::create_directory(dir);
    std::vector<uint8_t> palette(128 + 768);
    palette[0] = 10;
    palette[1] = 5;
    constexpr uint8_t first[]{5, 15, 25};
    constexpr uint8_t last[]{10, 20, 30, 220, 50, 90};
    std::ranges::copy(first, palette.begin() + 128);
    std::ranges::copy(last, palette.end() - 6);
    write(root / "palettes" / "above.pcx", palette);
    const auto rgb = terrain::ground_palette(palette);
    OA_CHECK(
        rgb &&
        sha::digest_of(*rgb) ==
            sha::parse_hex("42d30fce51865ddc47036afc524dc229f746aa260b473c7bac455a76d32cea31")
    );
    OA_CHECK(!terrain::ground_palette({}));

    std::vector<uint8_t> pcx(128 + 512 * 512 + 769);
    pcx[0] = 10;
    pcx[1] = 5;
    pcx[3] = 8;
    pcx[8] = pcx[10] = 255;
    pcx[9] = pcx[11] = 1;
    pcx[65] = 1;
    pcx[67] = 2;
    for (size_t i = 0; i < 512 * 512; ++i)
        pcx[128 + i] = static_cast<uint8_t>(((i / 512) * 7 + (i % 512) * 3 + i / 256 + 1) % 251);
    pcx[128 + 512 * 512] = 12;
    write(dir / "0000019b.pcx", pcx);
    write(dir / "0000020b.pcx", pcx);
    pcx[1] = 3;
    OA_CHECK(oa::decode_pcx(pcx).ok());
    write(dir / "00000037.pcx", pcx);
    pcx[1] = 5;
    pcx[65] = 3;
    pcx.resize(128 + 3 * 512 * 512);
    const auto rgb_picture = oa::decode_pcx(pcx);
    OA_CHECK(rgb_picture.ok() && rgb_picture.value->indices.empty());
    write(dir / "00000038.pcx", pcx);
    write(dir / "0000020b.dds", {});
    write(dir / "0000019b.jpg", std::array<uint8_t, 6>{147, 5, 252, 97, 0, 0});
    write(dir / "00001abc.dds", dds_data);
    write(dir / "00002abc.dds", dds_data);
    write(dir / "00003abc.dds", dds_data);
    const auto path = oa::platform::path_to_utf8(dir / "000000ab.jpg");
    constexpr uint8_t red[]{
        220, 50, 90, 220, 50, 90, 220, 50, 90, 220, 50, 90, 220, 50, 90, 220, 50, 90
    };
    OA_CHECK(drawing::render_jpeg_open_file(path.c_str(), red, 3, 2, 100) == 1);
}

/// Checks the renderer events in order while the real file readers supply the images.
struct Device {
    std::span<const GroundCall> calls{};
    KingdomsTerrainTileSet& set;
    uint32_t name{};
    KingdomsDrawHolder holder{0, 0, ground_driver};
    size_t uploads{};
    std::vector<uint8_t> jpeg_plane{};

    /// Advances to the next device event, checking array growth since the last upload.
    GroundCall next(GroundCalled kind) {
        while (!calls.empty()) {
            const auto call = calls.front();
            calls = calls.subspan(1);
            switch (call.called) {
            case ground_calls_grow:
                OA_CHECK(call.result.buffer == ground_sections);
                OA_CHECK(set.sections == ground_sections);
                OA_CHECK(set.count * 16 == call.arguments[2].offset);
                break;
            case ground_calls_holder:
            case ground_calls_acquire:
            case ground_calls_leave:
            case ground_calls_query:
            case ground_calls_state:
            case ground_calls_upload:
            case ground_calls_dds:
                OA_CHECK(call.called == kind);
                return call;
            default:
                break;
            }
        }
        OA_CHECK(false);
        return {};
    }

    /// Acquires one renderer per new picture, including failed attempts.
    drawing::HandlerDrawHooks draw() {
        drawing::HandlerDrawHooks api{};
        api.context = this;
        api.holder = [](void* ctx) -> KingdomsDrawHolder& {
            auto& self = *static_cast<Device*>(ctx);
            self.next(ground_calls_holder);
            return self.holder;
        };
        api.acquire = [](void* ctx, KingdomsDrawHolder& current) -> oa_ref32 {
            auto& self = *static_cast<Device*>(ctx);
            const auto call = self.next(ground_calls_acquire);
            OA_CHECK(&current == &self.holder && current.use_count == 0);
            OA_CHECK(current.backend == static_cast<oa_ref32>(call.result.buffer));
            current.flag = 1;
            ++current.use_count;
            return current.backend;
        };
        api.leave = [](void* ctx, KingdomsDrawHolder& current) {
            auto& self = *static_cast<Device*>(ctx);
            self.next(ground_calls_leave);
            OA_CHECK(&current == &self.holder && current.use_count == 1);
            --current.use_count;
            current.flag = 0;
        };
        api.query_value = [](void* ctx, oa_ref32 backend, int32_t selector) {
            const auto call = static_cast<Device*>(ctx)->next(ground_calls_query);
            OA_CHECK(
                backend == static_cast<oa_ref32>(call.arguments[0].buffer) &&
                selector == call.arguments[1].offset
            );
            return static_cast<int32_t>(call.result.offset);
        };
        return api;
    }

    /// Checks indexed samples against digests of the entire uploaded blocks.
    terrain::TerrainHooks textures() {
        terrain::TerrainHooks hooks{};
        hooks.context = this;
        hooks.state = [](void* ctx, oa_ref32 backend, int32_t selector, int32_t value) {
            const auto call = static_cast<Device*>(ctx)->next(ground_calls_state);
            OA_CHECK(backend == static_cast<oa_ref32>(call.arguments[0].buffer));
            OA_CHECK(selector == call.arguments[1].offset && value == call.arguments[2].offset);
        };
        hooks.upload = [](void* ctx,
                          oa_ref32 backend,
                          int32_t format,
                          int32_t width,
                          int32_t height,
                          std::span<const uint8_t> pixels,
                          uint32_t flags,
                          oa_ref32 palette) {
            auto& self = *static_cast<Device*>(ctx);
            const auto call = self.next(ground_calls_upload);
            const auto& args = call.arguments;
            OA_CHECK(backend == static_cast<oa_ref32>(args[0].buffer) && format == args[1].offset);
            OA_CHECK(width == args[2].offset && height == args[3].offset);
            OA_CHECK(flags == args[5].offset && palette == args[6].offset);
            OA_CHECK(pixels.size() == 65536);
            if (self.name == 0xab) {
                OA_CHECK(std::ranges::equal(pixels, self.jpeg_plane));
            } else {
                constexpr std::array digests{
                    "2bc149a5bb4516395a580343f33ee92162048d774e74edf8989a2fd06739881d",
                    "d1d26e59ed57fe76c0577419927536946e77b380118a69c5ae21c630164440cb",
                    "6611b9a4e69b0009f0d36188979ed9c3479d0696ae2bb811c46d7b75db58918f",
                    "3c10ffe87119b8f2791731c3d65eb50b120702513cd38baeef427b55a00a4624"
                };
                OA_CHECK(sha::digest_of(pixels) == sha::parse_hex(digests.at(self.uploads)));
            }
            ++self.uploads;
            return static_cast<oa_ref32>(call.result.offset);
        };
        hooks.dds = [](void* ctx,
                       oa_ref32 backend,
                       std::span<const uint8_t> bytes,
                       uint16_t& width,
                       uint16_t& height) {
            auto& self = *static_cast<Device*>(ctx);
            const auto call = self.next(ground_calls_dds);
            OA_CHECK(
                backend == static_cast<oa_ref32>(call.arguments[0].buffer) &&
                std::ranges::equal(bytes, dds_data)
            );
            if (self.name == 0x1abc) {
                width = 512;
                height = 256;
            } else if (self.name == 0x2abc) {
                width = 256;
                height = 512;
            }
            return static_cast<oa_ref32>(call.result.offset);
        };
        return hooks;
    }
};

/// Applies the complete byte difference to a copy of one typed buffer.
template <class T>
void apply(T& expected, GroundChange change) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = static_cast<std::byte>(change.value);
}

#ifndef _WIN32
/// Checks that a broken owner contract stops at the named operation.
template <class F>
void check_failure(std::string_view diagnostic, F run) {
    int ends[2]{};
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const auto child = fork();
    if (child == 0) {
        close(ends[0]);
        if (dup2(ends[1], STDERR_FILENO) < 0)
            _exit(1);
        close(ends[1]);
        run();
        _exit(1);
    }
    close(ends[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char message[256]{};
        std::string received;
        for (;;) {
            const auto length = read(ends[0], message, sizeof message);
            if (length <= 0)
                break;
            received.append(message, static_cast<size_t>(length));
        }
        if (received != diagnostic)
            std::fprintf(
                stderr,
                "expected %.*sreceived %s",
                static_cast<int>(diagnostic.size()),
                diagnostic.data(),
                received.c_str()
            );
        OA_CHECK(received == diagnostic);
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
    close(ends[0]);
}

#endif

/// Compares whole records, including the cells which retain their previous bytes.
void check_ground(const GroundCase& sample, const oa::AssetStore& store) {
    sim::scenario::mission_state::Mission mission{};
    std::memcpy(mission.kingdom, "above", 6);
    auto game = std::make_unique<KingdomsGame>();
    game->terrain_load_percent = sample.game_progress;
    game->terrain_tile_set = ground_set;
    game->terrain_texels = ground_texels;
    game->mission = ground_mission;
    KingdomsTerrainLoad map{};
    map.width = sample.load_width;
    map.height = sample.load_height;
    map.graphic_cells = ground_cells;
    const KingdomsGraphicCell cells[]{
        {sample.cells_name0, sample.cells_col0, sample.cells_row0, 0},
        {sample.cells_name1, sample.cells_col1, sample.cells_row1, 0},
        {sample.cells_name2, sample.cells_col2, sample.cells_row2, 0},
        {sample.cells_name3, sample.cells_col3, sample.cells_row3, 0},
        {sample.cells_name4, sample.cells_col4, sample.cells_row4, 0},
        {sample.cells_name5, sample.cells_col5, sample.cells_row5, 0}
    };
    std::array<KingdomsTerrainTile, 6> tiles{};
    if (sample.set_count)
        tiles[0] = {17, 0, 0, 256, 256, 2};
    if (sample.set_count == 6) {
        tiles[1] = {17, 1, 1, 256, 256, 3};
        tiles[2] = {17, 1, 1, 256, 256, 4};
        tiles[3] = {19, 0, 0, 256, 512, 5};
        tiles[4] = {23, 0, 1, 512, 256, 6};
        tiles[5] = {29, 0, 0, 512, 256, 7};
    }
    KingdomsTerrainTileSet set{
        sample.set_count,
        sample.set_count ? static_cast<oa_ref32>(ground_sections) : 0u,
        sample.set_palette,
        0
    };
    std::array<KingdomsTerrainTexel, 6> texels{};
    texels.fill({0xa5a5, 0xa5, 0xa5});
    auto expected_game = std::make_unique<KingdomsGame>(*game);
    auto expected_tiles = tiles;
    auto expected_set = set;
    auto expected_texels = texels;
    const auto calls = std::span(ground_calls).subspan(sample.first_call, sample.call_count);
    OA_CHECK(
        calls[0].called == ground_calls_palette && calls[0].arguments[0].buffer == ground_mission
    );
    OA_CHECK(
        calls[1].called == ground_calls_release && calls[1].arguments[0].buffer == ground_colours
    );
    Device device{calls.subspan(2), set, sample.cells_name0};
    Planes planes;
    std::vector<uint8_t> expected_pixels;
    if (sample.cells_name0 == 0xab) {
        planes.source.resize(6);
        expected_pixels.resize(6);
        device.jpeg_plane.resize(65536);
    }
    for (const auto change :
         std::span(ground_changes).subspan(sample.first_change, sample.change_count)) {
        switch (change.buffer) {
        case ground_game:
            apply(*expected_game, change);
            break;
        case ground_set:
            apply(expected_set, change);
            break;
        case ground_sections:
            apply(expected_tiles, change);
            break;
        case ground_texels:
            apply(expected_texels, change);
            break;
        case ground_pixels:
            expected_pixels.at(change.offset) = change.value;
            break;
        case ground_plane:
            device.jpeg_plane.at(change.offset) = change.value;
            break;
        default:
            OA_CHECK(false);
        }
    }
    // The resolved section array has one stable reference in this store.
    if (expected_set.sections)
        expected_set.sections = ground_sections;
    drawing::ImageBuffers images;
    terrain::SectionStorage storage{cells, set, tiles, ground_sections, texels};
    // No section reference needs resolving on an empty walk.
    if (map.width == 0)
        storage.sections = {};
    auto draw = device.draw();
    auto hooks = device.textures();
    auto access = planes.access();
    const auto load = [&] {
        terrain::render_load_terrain_section(
            *game, map, mission, storage, store, images, access, draw, hooks
        );
    };
#ifndef _WIN32
    if (sample.cells_name0 == 0xab) {
        check_failure("terrain: incomplete terrain grids\n", [&] {
            storage.cells = {};
            load();
        });
        check_failure("terrain: incomplete terrain grids\n", [&] {
            storage.texels = {};
            load();
        });
        check_failure("terrain: incomplete terrain grids\n", [&] {
            set.count = 7;
            load();
        });
        check_failure("terrain: section array full\n", [&] {
            storage.sections = {};
            load();
        });
        check_failure("not implemented: draw holder\n", [&] {
            draw.holder = nullptr;
            load();
        });
        check_failure("not implemented: upload indexed terrain\n", [&] {
            hooks.upload = nullptr;
            load();
        });
        check_failure("not implemented: picture pixels\n", [&] {
            access.resolve = nullptr;
            load();
        });
        check_failure("not implemented: picture pixel reference\n", [&] {
            access.refer = nullptr;
            load();
        });
    }
#endif
    load();
    OA_CHECK(device.calls.empty());
    OA_CHECK(device.holder.use_count == 0 && device.holder.flag == 0);
    OA_CHECK(std::memcmp(game.get(), expected_game.get(), sizeof *game) == 0);
    OA_CHECK(std::memcmp(&set, &expected_set, sizeof set) == 0);
    OA_CHECK(std::memcmp(tiles.data(), expected_tiles.data(), sizeof tiles) == 0);
    OA_CHECK(std::memcmp(texels.data(), expected_texels.data(), sizeof texels) == 0);
    OA_CHECK(planes.source == expected_pixels);
    if (sample.set_count == 1 && sample.load_width == 2 && sample.cells_name0 == 17) {
        // A broken device can leave one period unusable. The origin still
        // maps to a clear texel, without taking a remainder by zero.
        for (const auto period : {0, 1}) {
            tiles[0].u_period = period == 0 ? 0 : 256;
            tiles[0].v_period = period == 1 ? 0 : 256;
            texels.fill({0xa5a5, 0xa5, 0xa5});
            load();
            OA_CHECK(std::memcmp(texels.data(), expected_texels.data(), sizeof texels) == 0);
        }
    }
    for (size_t i = 0; i < planes.rows.size(); ++i)
        OA_CHECK(images.bytes(static_cast<oa_ref32>(i + 1)).empty());
}

} // namespace

int main() {
    OA_CHECK(terrain::sections_not_implemented().empty());
    OA_CHECK(terrain::section_pixels == 256);
    for (const auto& sample : section_copy_cases)
        check_padding(sample);
    const auto root = oa::test::make_scratch_directory("ground-sections");
    pictures(root);
    const oa::AssetStore assets(root);
    for (const auto& sample : ground_cases)
        check_ground(sample, assets);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
