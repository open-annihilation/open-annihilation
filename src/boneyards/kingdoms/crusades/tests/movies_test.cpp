// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Crusades' turn movie, war replays and end-of-war screen: the drawing
// of the lines, shields, veil and flash against recorded cases, the replay
// files and their download, the small maps, and the three screens as the
// War Room shows them. Run with "installed", the screens are checked
// against the installed panels.

#include "oa/boneyards/kingdoms_crusades_movies.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_crusades;
using namespace oa::boneyards::kingdoms_crusades_movies;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
namespace shown = oa::kingdoms::ui::screens_multiplayer;

// clang-format off
// Reference cases, generated: set zztgvwkryk, 8 cases. Do not edit by hand.
enum RestoreMovieMarksBuffer : int8_t { restore_movie_marks_object, restore_movie_marks_grid };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RestoreMovieMarksRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RestoreMovieMarksCase {
    const char* name{};
    RestoreMovieMarksRef self{};
    uint32_t x{};
    int32_t y{};
    uint32_t object_width{};
    uint32_t object_height{};
    RestoreMovieMarksRef object_grid{};
    int32_t result{};
    /// Index into restore_movie_marks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RestoreMovieMarksCase restore_movie_marks_cases[] = {
    {"no mark",
     {restore_movie_marks_object, 0},
     0u,
     0,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     0,
     0,
     0},
    {"one run",
     {restore_movie_marks_object, 0},
     2u,
     0,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     1,
     0,
     3},
    {"two rows",
     {restore_movie_marks_object, 0},
     1u,
     0,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     1,
     3,
     5},
    {"left of point",
     {restore_movie_marks_object, 0},
     3u,
     0,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     1,
     8,
     4},
    {"last row",
     {restore_movie_marks_object, 0},
     1u,
     3,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     1,
     12,
     2},
    {"below last row",
     {restore_movie_marks_object, 0},
     1u,
     3,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     1,
     14,
     2},
    {"run to edge",
     {restore_movie_marks_object, 0},
     5u,
     0,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     1,
     16,
     5},
    {"run from edge",
     {restore_movie_marks_object, 0},
     1u,
     0,
     8u,
     4u,
     {restore_movie_marks_grid, 0},
     1,
     21,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RestoreMovieMarksChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RestoreMovieMarksChange restore_movie_marks_changes[] = {
    {restore_movie_marks_grid, 1, 0x01},  {restore_movie_marks_grid, 2, 0x01},
    {restore_movie_marks_grid, 3, 0x01},  {restore_movie_marks_grid, 1, 0x01},
    {restore_movie_marks_grid, 2, 0x01},  {restore_movie_marks_grid, 8, 0x01},
    {restore_movie_marks_grid, 9, 0x01},  {restore_movie_marks_grid, 10, 0x01},
    {restore_movie_marks_grid, 2, 0x01},  {restore_movie_marks_grid, 3, 0x01},
    {restore_movie_marks_grid, 4, 0x01},  {restore_movie_marks_grid, 10, 0x01},
    {restore_movie_marks_grid, 25, 0x01}, {restore_movie_marks_grid, 26, 0x01},
    {restore_movie_marks_grid, 25, 0x01}, {restore_movie_marks_grid, 26, 0x01},
    {restore_movie_marks_grid, 3, 0x01},  {restore_movie_marks_grid, 4, 0x01},
    {restore_movie_marks_grid, 5, 0x01},  {restore_movie_marks_grid, 6, 0x01},
    {restore_movie_marks_grid, 7, 0x01},  {restore_movie_marks_grid, 0, 0x01},
    {restore_movie_marks_grid, 1, 0x01},
};

// End of reference cases zztgvwkryk.
// clang-format on

// clang-format off
// Reference cases, generated: set hqwvxzxhjx, 18 cases. Do not edit by hand.
enum DrawMovieShieldsBuffer : int8_t { draw_movie_shields_stage, draw_movie_shields_boxes, draw_movie_shields_nodes, draw_movie_shields_shields, draw_movie_shields_lock, draw_movie_shields_display, draw_movie_shields_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawMovieShieldsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawMovieShieldsCase {
    const char* name{};
    DrawMovieShieldsRef self{};
    /// Bit pattern.
    uint32_t step{};
    uint8_t stage_shown{};
    DrawMovieShieldsRef stage_boxes{};
    DrawMovieShieldsRef stage_list{};
    uint32_t boxes_black{};
    DrawMovieShieldsRef nodes_n0_next{};
    DrawMovieShieldsRef nodes_n1_next{};
    DrawMovieShieldsRef nodes_n1_data{};
    DrawMovieShieldsRef nodes_n2_next{};
    DrawMovieShieldsRef nodes_n2_data{};
    DrawMovieShieldsRef nodes_n3_next{};
    DrawMovieShieldsRef nodes_n3_data{};
    uint32_t shields_s0_name_length{};
    /// Bit pattern.
    uint32_t shields_s0_life{};
    /// Bit pattern.
    uint32_t shields_s0_x{};
    /// Bit pattern.
    uint32_t shields_s0_y{};
    /// Bit pattern.
    uint32_t shields_s0_dx{};
    /// Bit pattern.
    uint32_t shields_s0_dy{};
    /// Bit pattern.
    uint32_t shields_s0_opacity{};
    /// Bit pattern.
    uint32_t shields_s0_dop{};
    int32_t shields_s0_width{};
    int32_t shields_s0_height{};
    int32_t shields_s0_cuts[4]{};
    uint32_t shields_s0_textures[4]{};
    uint32_t shields_s1_name_length{};
    /// Bit pattern.
    uint32_t shields_s1_life{};
    /// Bit pattern.
    uint32_t shields_s1_x{};
    /// Bit pattern.
    uint32_t shields_s1_y{};
    /// Bit pattern.
    uint32_t shields_s1_dx{};
    /// Bit pattern.
    uint32_t shields_s1_dy{};
    /// Bit pattern.
    uint32_t shields_s1_opacity{};
    /// Bit pattern.
    uint32_t shields_s1_dop{};
    int32_t shields_s1_width{};
    int32_t shields_s1_height{};
    int32_t shields_s1_cuts[4]{};
    uint32_t shields_s1_textures[4]{};
    uint32_t shields_s2_name_length{};
    /// Bit pattern.
    uint32_t shields_s2_life{};
    /// Bit pattern.
    uint32_t shields_s2_x{};
    /// Bit pattern.
    uint32_t shields_s2_y{};
    /// Bit pattern.
    uint32_t shields_s2_dx{};
    /// Bit pattern.
    uint32_t shields_s2_dy{};
    /// Bit pattern.
    uint32_t shields_s2_opacity{};
    /// Bit pattern.
    uint32_t shields_s2_dop{};
    int32_t shields_s2_width{};
    int32_t shields_s2_height{};
    int32_t shields_s2_cuts[4]{};
    uint32_t shields_s2_textures[4]{};
    DrawMovieShieldsRef display_table{};
    uint32_t table_picture_quad{};
    uint32_t table_plain_quad{};
    uint32_t table_mode{};
    uint32_t table_state{};
    /// Index into draw_movie_shields_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_movie_shields_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawMovieShieldsCase draw_movie_shields_cases[] = {
    {"a box fading in", {draw_movie_shields_stage, 0}, 0x3f000000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0x41700000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x00000000u, 0x437f0000u, 0xc1a40000u, 400, 36, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 0, 3, 0, 13},
    {"the turn movie's first box", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0x41700000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x00000000u, 0x437f0000u, 0xc1a40000u, 400, 36, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 3, 3, 13, 13},
    {"a box in the same whole unit", {draw_movie_shields_stage, 0}, 0x3e800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0x41680000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x3ecccccdu, 0x436a8000u, 0xc1a40000u, 500, 36, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 6, 1, 26, 13},
    {"a box moving down", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0x41a00000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x3ecccccdu, 0x00000000u, 0x4171999au, 500, 36, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 7, 7, 39, 13},
    {"a box at full", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0x40400000u, 0x42200000u, 0x42180000u, 0x00000000u, 0x00000000u, 0x437a0000u, 0x41a40000u, 600, 36, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 14, 2, 52, 13},
    {"a box of opacity zero", {draw_movie_shields_stage, 0}, 0x3dcccccdu, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0x40400000u, 0x42200000u, 0x42180000u, 0x00000000u, 0x00000000u, 0x00000000u, 0xc1a40000u, 600, 36, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 16, 3, 65, 13},
    {"a shield fading in", {draw_movie_shields_stage, 0}, 0x3f400000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x42c80000u, 0x43870000u, 0x43340000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x40f00000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 19, 4, 78, 12},
    {"a shield half seen", {draw_movie_shields_stage, 0}, 0x3f000000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x42c68000u, 0x43870000u, 0x43340000u, 0x3f400000u, 0x3f400000u, 0x43160000u, 0x00000000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 23, 3, 90, 12},
    {"a shield whole", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x42f00000u, 0x438c0000u, 0x433e0000u, 0x00000000u, 0x00000000u, 0x437a0000u, 0x41200000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 26, 2, 102, 8},
    {"a shield past full", {draw_movie_shields_stage, 0}, 0x3e4ccccdu, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x42480000u, 0x41f00000u, 0x43660000u, 0x3f400000u, 0x3f400000u, 0x437f0000u, 0x40a00000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 28, 5, 110, 8},
    {"a shield ended", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x00000000u, 0x41f00000u, 0x43660000u, 0x3f400000u, 0x3f400000u, 0x42f00000u, 0x40a00000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 33, 0, 118, 7},
    {"a shield ending", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x3f000000u, 0x43e10000u, 0x42200000u, 0xbf400000u, 0xbf400000u, 0x43480000u, 0xc1200000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 33, 1, 125, 7},
    {"a shield at the far right", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x40e00000u, 0x4460e000u, 0xc3f9c000u, 0x3f400000u, 0xbf400000u, 0x42c80000u, 0x3f800000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 34, 6, 132, 12},
    {"three records", {draw_movie_shields_stage, 0}, 0x3ecccccdu, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 32}, {draw_movie_shields_shields, 0}, {draw_movie_shields_nodes, 48}, {draw_movie_shields_shields, 112}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 224}, 0u, 0x41700000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x00000000u, 0x437f0000u, 0xc1a40000u, 400, 36, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 12u, 0x42700000u, 0x41f00000u, 0x43660000u, 0x3f400000u, 0x3f400000u, 0x42140000u, 0x40a00000u, 0, 0, {128, 144, 128, 256}, {517u, 518u, 519u, 520u}, 0u, 0x41e80000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x3ecccccdu, 0x00000000u, 0x4121999au, 500, 36, {128, 144, 128, 256}, {521u, 522u, 523u, 524u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 40, 20, 144, 24},
    {"hidden stage", {draw_movie_shields_stage, 0}, 0x3f800000u, 0u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x42700000u, 0x41f00000u, 0x43660000u, 0x3f400000u, 0x3f400000u, 0x42140000u, 0x40a00000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 60, 0, 168, 0},
    {"an empty list", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 60, 0, 168, 7},
    {"a still shield below clear", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x41100000u, 0x41f00000u, 0x43660000u, 0x00000000u, 0x00000000u, 0xc1200000u, 0x00000000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 60, 3, 175, 7},
    {"a still shield past full", {draw_movie_shields_stage, 0}, 0x3f800000u, 1u, {draw_movie_shields_boxes, 0}, {draw_movie_shields_nodes, 0}, 257u, {draw_movie_shields_nodes, 16}, {draw_movie_shields_nodes, 0}, {draw_movie_shields_shields, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 12u, 0x41100000u, 0x41f00000u, 0x43660000u, 0x00000000u, 0x00000000u, 0x43960000u, 0x00000000u, 0, 0, {128, 144, 128, 256}, {513u, 514u, 515u, 516u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, 0u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, {0, 0, 0, 0}, {0u, 0u, 0u, 0u}, {draw_movie_shields_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 63, 1, 182, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawMovieShieldsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawMovieShieldsChange draw_movie_shields_changes[] = {
    {draw_movie_shields_shields, 18, 0x68},
    {draw_movie_shields_shields, 37, 0x80},
    {draw_movie_shields_shields, 38, 0x6a},
    {draw_movie_shields_shields, 18, 0x60},
    {draw_movie_shields_shields, 37, 0x80},
    {draw_movie_shields_shields, 38, 0x6a},
    {draw_movie_shields_shields, 18, 0x64},
    {draw_movie_shields_shields, 18, 0x98},
    {draw_movie_shields_shields, 24, 0x66},
    {draw_movie_shields_shields, 25, 0x66},
    {draw_movie_shields_shields, 36, 0x9a},
    {draw_movie_shields_shields, 37, 0x99},
    {draw_movie_shields_shields, 38, 0x71},
    {draw_movie_shields_shields, 39, 0x41},
    {draw_movie_shields_shields, 18, 0x00},
    {draw_movie_shields_shields, 38, 0x7f},
    {draw_movie_shields_shields, 16, 0x9a},
    {draw_movie_shields_shields, 17, 0x99},
    {draw_movie_shields_shields, 18, 0x39},
    {draw_movie_shields_shields, 17, 0x80},
    {draw_movie_shields_shields, 18, 0xc6},
    {draw_movie_shields_shields, 38, 0xf0},
    {draw_movie_shields_shields, 39, 0x40},
    {draw_movie_shields_shields, 18, 0xc5},
    {draw_movie_shields_shields, 21, 0x60},
    {draw_movie_shields_shields, 25, 0xc0},
    {draw_movie_shields_shields, 18, 0xee},
    {draw_movie_shields_shields, 38, 0x7f},
    {draw_movie_shields_shields, 16, 0x33},
    {draw_movie_shields_shields, 17, 0x33},
    {draw_movie_shields_shields, 18, 0x47},
    {draw_movie_shields_shields, 22, 0xf6},
    {draw_movie_shields_shields, 25, 0xc0},
    {draw_movie_shields_shields, 19, 0x00},
    {draw_movie_shields_shields, 18, 0xc0},
    {draw_movie_shields_shields, 21, 0x00},
    {draw_movie_shields_shields, 22, 0x61},
    {draw_movie_shields_shields, 25, 0x00},
    {draw_movie_shields_shields, 26, 0xfa},
    {draw_movie_shields_shields, 38, 0xca},
    {draw_movie_shields_shields, 16, 0x9a},
    {draw_movie_shields_shields, 17, 0x99},
    {draw_movie_shields_shields, 18, 0x69},
    {draw_movie_shields_shields, 37, 0x80},
    {draw_movie_shields_shields, 38, 0x6a},
    {draw_movie_shields_shields, 128, 0x66},
    {draw_movie_shields_shields, 129, 0x66},
    {draw_movie_shields_shields, 130, 0x6e},
    {draw_movie_shields_shields, 134, 0xf6},
    {draw_movie_shields_shields, 137, 0xc0},
    {draw_movie_shields_shields, 150, 0x28},
    {draw_movie_shields_shields, 240, 0xcd},
    {draw_movie_shields_shields, 241, 0xcc},
    {draw_movie_shields_shields, 242, 0xe4},
    {draw_movie_shields_shields, 248, 0x66},
    {draw_movie_shields_shields, 249, 0x66},
    {draw_movie_shields_shields, 260, 0x9a},
    {draw_movie_shields_shields, 261, 0x99},
    {draw_movie_shields_shields, 262, 0x21},
    {draw_movie_shields_shields, 263, 0x41},
    {draw_movie_shields_shields, 18, 0x00},
    {draw_movie_shields_shields, 38, 0x00},
    {draw_movie_shields_shields, 39, 0x00},
    {draw_movie_shields_shields, 18, 0x00},
};
enum DrawMovieShieldsCalled : uint8_t { draw_movie_shields_calls_screen_lock, draw_movie_shields_calls_screen_display, draw_movie_shields_calls_screen_release, draw_movie_shields_calls_picture_quad, draw_movie_shields_calls_plain_quad, draw_movie_shields_calls_mode, draw_movie_shields_calls_state };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawMovieShieldsCall {
    DrawMovieShieldsCalled called{};
    uint8_t argument_count{};
    DrawMovieShieldsRef arguments[3]{};
    DrawMovieShieldsRef result{};
};
inline constexpr DrawMovieShieldsCall draw_movie_shields_calls[] = {
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 4}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 513}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 514}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 515}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 516}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 513}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 514}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 515}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 516}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 4}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 4}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 513}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 514}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 515}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 516}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 517}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 518}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 519}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 520}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_plain_quad, 3, {{draw_movie_shields_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_display, 1, {{draw_movie_shields_lock, 0}}, {draw_movie_shields_display, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 8}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {draw_movie_shields_calls_mode, 2, {{draw_movie_shields_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 513}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 514}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 515}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_picture_quad, 3, {{draw_movie_shields_display, 0}, {-1, 516}, {-2, 0}}, {-1, 0}},
    {draw_movie_shields_calls_state, 3, {{draw_movie_shields_display, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {draw_movie_shields_calls_screen_lock, 0, {}, {draw_movie_shields_lock, 0}},
    {draw_movie_shields_calls_screen_release, 1, {{draw_movie_shields_lock, 0}}, {-1, 0}},
};
// End of reference cases hqwvxzxhjx.
// clang-format on

// clang-format off
// Reference cases, generated: set vqsmjpymms, 13 cases. Do not edit by hand.
enum DrawMovieVeilBuffer : int8_t { draw_movie_veil_veil, draw_movie_veil_grid, draw_movie_veil_lock, draw_movie_veil_display, draw_movie_veil_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawMovieVeilRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawMovieVeilCase {
    const char* name{};
    DrawMovieVeilRef self{};
    uint8_t veil_shown{};
    int32_t veil_x{};
    int32_t veil_y{};
    uint32_t veil_columns{};
    uint32_t veil_rows{};
    int32_t veil_mode{};
    uint32_t veil_black{};
    DrawMovieVeilRef veil_grid{};
    uint32_t veil_amplitude{};
    /// Bit pattern.
    uint32_t veil_level{};
    uint8_t grid_cells[20]{};
    DrawMovieVeilRef display_table{};
    uint32_t table_picture_quad{};
    uint32_t table_plain_quad{};
    uint32_t table_mode{};
    uint32_t table_state{};
    /// Index into draw_movie_veil_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_movie_veil_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawMovieVeilCase draw_movie_veil_cases[] = {
    {"held, all dark", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 0, 257u, {draw_movie_veil_grid, 0}, 4u, 0x437f0000u, {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 0, 0, 0, 12},
    {"lifting from dark", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 2, 257u, {draw_movie_veil_grid, 0}, 4u, 0x437f0000u, {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 0, 4, 12, 12},
    {"lifting near clear", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 2, 257u, {draw_movie_veil_grid, 0}, 4u, 0x3fc00000u, {255u, 255u, 255u, 255u, 255u, 1u, 1u, 255u, 1u, 1u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 4, 4, 24, 12},
    {"clear inside", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 0, 257u, {draw_movie_veil_grid, 0}, 4u, 0x00000000u, {255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 8, 0, 36, 10},
    {"all clear", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 0, 257u, {draw_movie_veil_grid, 0}, 4u, 0x00000000u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 8, 0, 46, 6},
    {"falling back", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 3, 257u, {draw_movie_veil_grid, 0}, 4u, 0x42c80000u, {255u, 255u, 255u, 16u, 32u, 100u, 48u, 0u, 0u, 128u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 8, 4, 52, 12},
    {"falling to full", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 3, 257u, {draw_movie_veil_grid, 0}, 4u, 0x437d0000u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 12, 7, 64, 12},
    {"noise", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 2u, 1, 257u, {draw_movie_veil_grid, 0}, 4u, 0x42480000u, {255u, 0u, 255u, 1u, 2u, 3u, 254u, 0u, 128u, 127u, 64u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 19, 2, 76, 14},
    {"hidden", {draw_movie_veil_veil, 0}, 0u, 74, 80, 3u, 2u, 2, 257u, {draw_movie_veil_grid, 0}, 4u, 0x437f0000u, {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 21, 0, 90, 0},
    {"one by one", {draw_movie_veil_veil, 0}, 1u, 74, 80, 1u, 1u, 2, 257u, {draw_movie_veil_grid, 0}, 4u, 0x43480000u, {255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 21, 2, 90, 7},
    {"the turn movie's veil at 200", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 3u, 2, 257u, {draw_movie_veil_grid, 0}, 4u, 0x425c0000u, {255u, 255u, 255u, 255u, 55u, 55u, 255u, 55u, 55u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 23, 5, 97, 15},
    {"no rows", {draw_movie_veil_veil, 0}, 1u, 74, 80, 3u, 0u, 2, 257u, {draw_movie_veil_grid, 0}, 4u, 0x42c80000u, {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 28, 1, 112, 6},
    {"no columns", {draw_movie_veil_veil, 0}, 1u, 74, 80, 0u, 2u, 2, 257u, {draw_movie_veil_grid, 0}, 4u, 0x42c80000u, {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_movie_veil_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 29, 1, 118, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawMovieVeilChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawMovieVeilChange draw_movie_veil_changes[] = {
    {draw_movie_veil_veil, 46, 0x80},
    {draw_movie_veil_veil, 47, 0x7c},
    {draw_movie_veil_grid, 4, 0xfc},
    {draw_movie_veil_grid, 5, 0xfc},
    {draw_movie_veil_veil, 47, 0x00},
    {draw_movie_veil_veil, 48, 0x00},
    {draw_movie_veil_grid, 4, 0x00},
    {draw_movie_veil_grid, 5, 0x00},
    {draw_movie_veil_veil, 47, 0xd0},
    {draw_movie_veil_grid, 3, 0x68},
    {draw_movie_veil_grid, 4, 0x68},
    {draw_movie_veil_grid, 5, 0x68},
    {draw_movie_veil_veil, 47, 0x7f},
    {draw_movie_veil_grid, 0, 0xff},
    {draw_movie_veil_grid, 1, 0xff},
    {draw_movie_veil_grid, 2, 0xff},
    {draw_movie_veil_grid, 3, 0xff},
    {draw_movie_veil_grid, 4, 0xff},
    {draw_movie_veil_grid, 5, 0xff},
    {draw_movie_veil_grid, 4, 0x00},
    {draw_movie_veil_grid, 5, 0x02},
    {draw_movie_veil_veil, 46, 0x80},
    {draw_movie_veil_veil, 47, 0x45},
    {draw_movie_veil_veil, 47, 0x52},
    {draw_movie_veil_grid, 4, 0x34},
    {draw_movie_veil_grid, 5, 0x34},
    {draw_movie_veil_grid, 7, 0x34},
    {draw_movie_veil_grid, 8, 0x34},
    {draw_movie_veil_veil, 47, 0xc3},
    {draw_movie_veil_veil, 47, 0xc3},
};
enum DrawMovieVeilCalled : uint8_t { draw_movie_veil_calls_screen_lock, draw_movie_veil_calls_screen_display, draw_movie_veil_calls_screen_release, draw_movie_veil_calls_picture_quad, draw_movie_veil_calls_plain_quad, draw_movie_veil_calls_mode, draw_movie_veil_calls_state, draw_movie_veil_calls_random };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawMovieVeilCall {
    DrawMovieVeilCalled called{};
    uint8_t argument_count{};
    DrawMovieVeilRef arguments[3]{};
    DrawMovieVeilRef result{};
};
inline constexpr DrawMovieVeilCall draw_movie_veil_calls[] = {
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_random, 1, {{-1, 4}}, {-1, 0}},
    {draw_movie_veil_calls_random, 1, {{-1, 4}}, {-1, 1}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_plain_quad, 3, {{draw_movie_veil_display, 0}, {-1, 257}, {-2, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_display, 1, {{draw_movie_veil_lock, 0}}, {draw_movie_veil_display, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_veil_calls_mode, 2, {{draw_movie_veil_display, 0}, {-1, 7}}, {-1, 0}},
    {draw_movie_veil_calls_screen_lock, 0, {}, {draw_movie_veil_lock, 0}},
    {draw_movie_veil_calls_screen_release, 1, {{draw_movie_veil_lock, 0}}, {-1, 0}},
};
// End of reference cases vqsmjpymms.
// clang-format on

// clang-format off
// Reference cases, generated: set rqzmztmpjk, 7 cases. Do not edit by hand.
enum DrawMovieFlashBuffer : int8_t { draw_movie_flash_flash, draw_movie_flash_gfx, draw_movie_flash_lock, draw_movie_flash_display, draw_movie_flash_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawMovieFlashRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawMovieFlashCase {
    const char* name{};
    DrawMovieFlashRef self{};
    /// Bit pattern.
    uint32_t step{};
    uint32_t flash_red{};
    /// Bit pattern.
    uint32_t flash_alpha{};
    /// Bit pattern.
    uint32_t flash_width{};
    uint32_t flash_colour{};
    DrawMovieFlashRef display_table{};
    uint32_t table_picture_quad{};
    uint32_t table_plain_quad{};
    uint32_t table_mode{};
    uint32_t table_state{};
    /// Index into draw_movie_flash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_movie_flash_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawMovieFlashCase draw_movie_flash_cases[] = {
    {"struck", {draw_movie_flash_flash, 0}, 0x3f000000u, 769u, 0x3f800000u, 0x41c80000u, 255u, {draw_movie_flash_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 0, 21, 0, 19},
    {"wider", {draw_movie_flash_flash, 0}, 0x3f000000u, 769u, 0x3f19999au, 0x420c0000u, 637534208u, {draw_movie_flash_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 21, 20, 19, 19},
    {"widest", {draw_movie_flash_flash, 0}, 0x3f000000u, 769u, 0x3e99999au, 0x425c0000u, 0u, {draw_movie_flash_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 41, 20, 38, 19},
    {"dying", {draw_movie_flash_flash, 0}, 0x3f000000u, 769u, 0x3d4ccccdu, 0x42340000u, 0u, {draw_movie_flash_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 61, 4, 57, 0},
    {"dark", {draw_movie_flash_flash, 0}, 0x3f000000u, 769u, 0x00000000u, 0x41c80000u, 255u, {draw_movie_flash_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 65, 1, 57, 0},
    {"odd width", {draw_movie_flash_flash, 0}, 0x3f000000u, 769u, 0x3f666666u, 0x41480000u, 0u, {draw_movie_flash_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 66, 20, 57, 19},
    {"uneven width", {draw_movie_flash_flash, 0}, 0x3f000000u, 769u, 0x3f333333u, 0x4144cccdu, 0u, {draw_movie_flash_table, 0}, 11309840u, 12935440u, 8724752u, 16494096u, 86, 30, 76, 19},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawMovieFlashChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawMovieFlashChange draw_movie_flash_changes[] = {
    {draw_movie_flash_flash, 4, 0x33},
    {draw_movie_flash_flash, 5, 0x33},
    {draw_movie_flash_flash, 6, 0x73},
    {draw_movie_flash_flash, 12, 0x00},
    {draw_movie_flash_flash, 15, 0x3c},
    {draw_movie_flash_flash, 18, 0xc8},
    {draw_movie_flash_flash, 19, 0x41},
    {draw_movie_flash_flash, 35, 0x3c},
    {draw_movie_flash_flash, 49, 0xc0},
    {draw_movie_flash_flash, 50, 0x19},
    {draw_movie_flash_flash, 51, 0x44},
    {draw_movie_flash_flash, 67, 0x3c},
    {draw_movie_flash_flash, 81, 0xc0},
    {draw_movie_flash_flash, 82, 0x19},
    {draw_movie_flash_flash, 83, 0x44},
    {draw_movie_flash_flash, 86, 0xc8},
    {draw_movie_flash_flash, 87, 0x41},
    {draw_movie_flash_flash, 114, 0xc8},
    {draw_movie_flash_flash, 115, 0x41},
    {draw_movie_flash_flash, 118, 0xc8},
    {draw_movie_flash_flash, 119, 0x41},
    {draw_movie_flash_flash, 4, 0xcd},
    {draw_movie_flash_flash, 5, 0xcc},
    {draw_movie_flash_flash, 6, 0x0c},
    {draw_movie_flash_flash, 15, 0x23},
    {draw_movie_flash_flash, 18, 0x0c},
    {draw_movie_flash_flash, 19, 0x42},
    {draw_movie_flash_flash, 35, 0x23},
    {draw_movie_flash_flash, 49, 0x40},
    {draw_movie_flash_flash, 50, 0x17},
    {draw_movie_flash_flash, 51, 0x44},
    {draw_movie_flash_flash, 67, 0x23},
    {draw_movie_flash_flash, 81, 0x40},
    {draw_movie_flash_flash, 82, 0x17},
    {draw_movie_flash_flash, 83, 0x44},
    {draw_movie_flash_flash, 86, 0x0c},
    {draw_movie_flash_flash, 87, 0x42},
    {draw_movie_flash_flash, 114, 0x0c},
    {draw_movie_flash_flash, 115, 0x42},
    {draw_movie_flash_flash, 118, 0x0c},
    {draw_movie_flash_flash, 119, 0x42},
    {draw_movie_flash_flash, 4, 0x00},
    {draw_movie_flash_flash, 5, 0x00},
    {draw_movie_flash_flash, 6, 0x80},
    {draw_movie_flash_flash, 15, 0x10},
    {draw_movie_flash_flash, 18, 0x5c},
    {draw_movie_flash_flash, 19, 0x42},
    {draw_movie_flash_flash, 35, 0x10},
    {draw_movie_flash_flash, 49, 0x40},
    {draw_movie_flash_flash, 50, 0x12},
    {draw_movie_flash_flash, 51, 0x44},
    {draw_movie_flash_flash, 67, 0x10},
    {draw_movie_flash_flash, 81, 0x40},
    {draw_movie_flash_flash, 82, 0x12},
    {draw_movie_flash_flash, 83, 0x44},
    {draw_movie_flash_flash, 86, 0x5c},
    {draw_movie_flash_flash, 87, 0x42},
    {draw_movie_flash_flash, 114, 0x5c},
    {draw_movie_flash_flash, 115, 0x42},
    {draw_movie_flash_flash, 118, 0x5c},
    {draw_movie_flash_flash, 119, 0x42},
    {draw_movie_flash_flash, 4, 0x00},
    {draw_movie_flash_flash, 5, 0x00},
    {draw_movie_flash_flash, 6, 0x00},
    {draw_movie_flash_flash, 7, 0x00},
    {draw_movie_flash_flash, 12, 0x00},
    {draw_movie_flash_flash, 4, 0x99},
    {draw_movie_flash_flash, 5, 0x99},
    {draw_movie_flash_flash, 6, 0x59},
    {draw_movie_flash_flash, 15, 0x36},
    {draw_movie_flash_flash, 18, 0x48},
    {draw_movie_flash_flash, 19, 0x41},
    {draw_movie_flash_flash, 35, 0x36},
    {draw_movie_flash_flash, 49, 0xe0},
    {draw_movie_flash_flash, 50, 0x1c},
    {draw_movie_flash_flash, 51, 0x44},
    {draw_movie_flash_flash, 67, 0x36},
    {draw_movie_flash_flash, 81, 0xe0},
    {draw_movie_flash_flash, 82, 0x1c},
    {draw_movie_flash_flash, 83, 0x44},
    {draw_movie_flash_flash, 86, 0x48},
    {draw_movie_flash_flash, 87, 0x41},
    {draw_movie_flash_flash, 114, 0x48},
    {draw_movie_flash_flash, 115, 0x41},
    {draw_movie_flash_flash, 118, 0x48},
    {draw_movie_flash_flash, 119, 0x41},
    {draw_movie_flash_flash, 4, 0x66},
    {draw_movie_flash_flash, 5, 0x66},
    {draw_movie_flash_flash, 6, 0x26},
    {draw_movie_flash_flash, 15, 0x29},
    {draw_movie_flash_flash, 16, 0xcd},
    {draw_movie_flash_flash, 17, 0xcc},
    {draw_movie_flash_flash, 18, 0x44},
    {draw_movie_flash_flash, 19, 0x41},
    {draw_movie_flash_flash, 35, 0x29},
    {draw_movie_flash_flash, 48, 0x33},
    {draw_movie_flash_flash, 49, 0xd3},
    {draw_movie_flash_flash, 50, 0x1c},
    {draw_movie_flash_flash, 51, 0x44},
    {draw_movie_flash_flash, 67, 0x29},
    {draw_movie_flash_flash, 80, 0x33},
    {draw_movie_flash_flash, 81, 0xd3},
    {draw_movie_flash_flash, 82, 0x1c},
    {draw_movie_flash_flash, 83, 0x44},
    {draw_movie_flash_flash, 84, 0xcd},
    {draw_movie_flash_flash, 85, 0xcc},
    {draw_movie_flash_flash, 86, 0x44},
    {draw_movie_flash_flash, 87, 0x41},
    {draw_movie_flash_flash, 112, 0xcd},
    {draw_movie_flash_flash, 113, 0xcc},
    {draw_movie_flash_flash, 114, 0x44},
    {draw_movie_flash_flash, 115, 0x41},
    {draw_movie_flash_flash, 116, 0xcd},
    {draw_movie_flash_flash, 117, 0xcc},
    {draw_movie_flash_flash, 118, 0x44},
    {draw_movie_flash_flash, 119, 0x41},
};
enum DrawMovieFlashCalled : uint8_t { draw_movie_flash_calls_screen_lock, draw_movie_flash_calls_screen_display, draw_movie_flash_calls_screen_release, draw_movie_flash_calls_picture_quad, draw_movie_flash_calls_plain_quad, draw_movie_flash_calls_mode, draw_movie_flash_calls_state, draw_movie_flash_calls_gfx_get, draw_movie_flash_calls_gfx_enter, draw_movie_flash_calls_gfx_leave, draw_movie_flash_calls_screen_width, draw_movie_flash_calls_screen_height };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawMovieFlashCall {
    DrawMovieFlashCalled called{};
    uint8_t argument_count{};
    DrawMovieFlashRef arguments[3]{};
    DrawMovieFlashRef result{};
};
inline constexpr DrawMovieFlashCall draw_movie_flash_calls[] = {
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_display, 1, {{draw_movie_flash_lock, 0}}, {draw_movie_flash_display, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_enter, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_height, 0, {}, {-1, 480}},
    {draw_movie_flash_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_flash_calls_mode, 2, {{draw_movie_flash_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_leave, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_release, 1, {{draw_movie_flash_lock, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_display, 1, {{draw_movie_flash_lock, 0}}, {draw_movie_flash_display, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_enter, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_height, 0, {}, {-1, 480}},
    {draw_movie_flash_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_flash_calls_mode, 2, {{draw_movie_flash_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_leave, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_release, 1, {{draw_movie_flash_lock, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_display, 1, {{draw_movie_flash_lock, 0}}, {draw_movie_flash_display, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_enter, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_height, 0, {}, {-1, 480}},
    {draw_movie_flash_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_flash_calls_mode, 2, {{draw_movie_flash_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_leave, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_release, 1, {{draw_movie_flash_lock, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_display, 1, {{draw_movie_flash_lock, 0}}, {draw_movie_flash_display, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_enter, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_height, 0, {}, {-1, 480}},
    {draw_movie_flash_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_flash_calls_mode, 2, {{draw_movie_flash_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_leave, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_release, 1, {{draw_movie_flash_lock, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_display, 1, {{draw_movie_flash_lock, 0}}, {draw_movie_flash_display, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_enter, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_height, 0, {}, {-1, 480}},
    {draw_movie_flash_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_flash_calls_mode, 2, {{draw_movie_flash_display, 0}, {-1, 6}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_picture_quad, 3, {{draw_movie_flash_display, 0}, {-1, 769}, {draw_movie_flash_flash, 16}}, {-1, 0}},
    {draw_movie_flash_calls_gfx_get, 0, {}, {draw_movie_flash_gfx, 0}},
    {draw_movie_flash_calls_gfx_leave, 1, {{draw_movie_flash_gfx, 0}}, {-1, 0}},
    {draw_movie_flash_calls_screen_lock, 0, {}, {draw_movie_flash_lock, 0}},
    {draw_movie_flash_calls_screen_release, 1, {{draw_movie_flash_lock, 0}}, {-1, 0}},
};
// End of reference cases rqzmztmpjk.
// clang-format on

// clang-format off
// Reference cases, generated: set stytjhhnvs, 13 cases. Do not edit by hand.
enum DrawMovieLinesBuffer : int8_t { draw_movie_lines_stage, draw_movie_lines_nodes, draw_movie_lines_lines, draw_movie_lines_panel, draw_movie_lines_label_table, draw_movie_lines_gfx, draw_movie_lines_text1, draw_movie_lines_text2, draw_movie_lines_text3 };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawMovieLinesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawMovieLinesCase {
    const char* name{};
    DrawMovieLinesRef self{};
    /// Bit pattern.
    uint32_t step{};
    uint8_t stage_shown{};
    DrawMovieLinesRef stage_text1{};
    DrawMovieLinesRef stage_text2{};
    DrawMovieLinesRef stage_text3{};
    DrawMovieLinesRef stage_list{};
    DrawMovieLinesRef nodes_n0_next{};
    DrawMovieLinesRef nodes_n1_next{};
    DrawMovieLinesRef nodes_n1_data{};
    DrawMovieLinesRef nodes_n2_next{};
    DrawMovieLinesRef nodes_n2_data{};
    DrawMovieLinesRef nodes_n3_next{};
    DrawMovieLinesRef nodes_n3_data{};
    DrawMovieLinesRef nodes_n4_next{};
    DrawMovieLinesRef nodes_n4_data{};
    int32_t lines_l0_control{};
    /// Bit pattern.
    uint32_t lines_l0_life{};
    /// Bit pattern.
    uint32_t lines_l0_delay{};
    /// Bit pattern.
    uint32_t lines_l0_x{};
    /// Bit pattern.
    uint32_t lines_l0_y{};
    /// Bit pattern.
    uint32_t lines_l0_dx{};
    /// Bit pattern.
    uint32_t lines_l0_dy{};
    int32_t lines_l1_control{};
    /// Bit pattern.
    uint32_t lines_l1_life{};
    /// Bit pattern.
    uint32_t lines_l1_delay{};
    /// Bit pattern.
    uint32_t lines_l1_x{};
    /// Bit pattern.
    uint32_t lines_l1_y{};
    /// Bit pattern.
    uint32_t lines_l1_dx{};
    /// Bit pattern.
    uint32_t lines_l1_dy{};
    int32_t lines_l2_control{};
    /// Bit pattern.
    uint32_t lines_l2_life{};
    /// Bit pattern.
    uint32_t lines_l2_delay{};
    /// Bit pattern.
    uint32_t lines_l2_x{};
    /// Bit pattern.
    uint32_t lines_l2_y{};
    /// Bit pattern.
    uint32_t lines_l2_dx{};
    /// Bit pattern.
    uint32_t lines_l2_dy{};
    int32_t lines_l3_control{};
    /// Bit pattern.
    uint32_t lines_l3_life{};
    /// Bit pattern.
    uint32_t lines_l3_delay{};
    /// Bit pattern.
    uint32_t lines_l3_x{};
    /// Bit pattern.
    uint32_t lines_l3_y{};
    /// Bit pattern.
    uint32_t lines_l3_dx{};
    /// Bit pattern.
    uint32_t lines_l3_dy{};
    int32_t panel_x{};
    int32_t panel_y{};
    int32_t panel_width{};
    int32_t panel_height{};
    uint32_t label_table_draw{};
    uint32_t label_table_resized{};
    DrawMovieLinesRef text1_table{};
    int32_t text1_x{};
    int32_t text1_y{};
    int32_t text1_width{};
    int32_t text1_height{};
    DrawMovieLinesRef text1_parent{};
    DrawMovieLinesRef text2_table{};
    int32_t text2_x{};
    int32_t text2_y{};
    int32_t text2_width{};
    int32_t text2_height{};
    DrawMovieLinesRef text2_parent{};
    DrawMovieLinesRef text3_table{};
    int32_t text3_x{};
    int32_t text3_y{};
    int32_t text3_width{};
    int32_t text3_height{};
    DrawMovieLinesRef text3_parent{};
    /// Index into draw_movie_lines_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_movie_lines_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawMovieLinesCase draw_movie_lines_cases[] = {
    {"one line waiting", {draw_movie_lines_stage, 0}, 0x3f000000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x429c0000u, 0x42480000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x3ecccccdu, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 0, 3, 0, 6},
    {"one line moving", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x41a40000u, 0x00000000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x3ecccccdu, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 3, 4, 6, 6},
    {"a line in the same unit", {draw_movie_lines_stage, 0}, 0x3e800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x41a40000u, 0x00000000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x3ecccccdu, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 7, 2, 12, 6},
    {"a wide first label", {draw_movie_lines_stage, 0}, 0x3e99999au, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x428c0000u, 0x00000000u, 0x42f00000u, 0x42820000u, 0xbe4ccccdu, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 9, 9, 18, 8},
    {"second and third labels", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 32}, {draw_movie_lines_lines, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 2, 0x42400000u, 0x00000000u, 0x42480000u, 0x43cd0000u, 0x00000000u, 0x00000000u, 3, 0x42280000u, 0x00000000u, 0x43700000u, 0x42640000u, 0xc0966666u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 18, 13, 26, 10},
    {"ended and ending", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 32}, {draw_movie_lines_lines, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 0x00000000u, 0x00000000u, 0x42a00000u, 0x429a0000u, 0x00000000u, 0x00000000u, 2, 0x3f19999au, 0x00000000u, 0x42200000u, 0x41900000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 31, 4, 36, 4},
    {"off the edges", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 32}, {draw_movie_lines_lines, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x41100000u, 0x00000000u, 0x4460e000u, 0xc3f98000u, 0x3f800000u, 0xc0000000u, 2, 0x41100000u, 0x00000000u, 0xc1200000u, 0x43eb0000u, 0xbf800000u, 0x3f800000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 35, 19, 40, 11},
    {"no parent", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 32}, {draw_movie_lines_lines, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x41100000u, 0x00000000u, 0x442f0000u, 0x43fa0000u, 0x00000000u, 0x00000000u, 3, 0x41100000u, 0x00000000u, 0xc1f00000u, 0xc2200000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {-1, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {-1, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {-1, 0}, 54, 19, 51, 15},
    {"unknown control", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 32}, {draw_movie_lines_lines, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 4, 0x41100000u, 0x00000000u, 0x41a00000u, 0x41a00000u, 0x00000000u, 0x00000000u, 0, 0x41100000u, 0x00000000u, 0x41a00000u, 0x41a00000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 73, 2, 66, 4},
    {"two on one label", {draw_movie_lines_stage, 0}, 0x3f000000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 32}, {draw_movie_lines_lines, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x41f00000u, 0x00000000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x00000000u, 1, 0x41f00000u, 0x00000000u, 0x43960000u, 0x42c80000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 75, 7, 70, 10},
    {"hidden stage", {draw_movie_lines_stage, 0}, 0x3f800000u, 0u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x41f00000u, 0x00000000u, 0x41a00000u, 0x433b0000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 82, 0, 80, 0},
    {"narrow first label", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 0x41f00000u, 0x00000000u, 0x44160000u, 0x41200000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 30, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 82, 4, 80, 6},
    {"still past the edges", {draw_movie_lines_stage, 0}, 0x3f800000u, 1u, {draw_movie_lines_text1, 0}, {draw_movie_lines_text2, 0}, {draw_movie_lines_text3, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_nodes, 16}, {draw_movie_lines_nodes, 32}, {draw_movie_lines_lines, 0}, {draw_movie_lines_nodes, 0}, {draw_movie_lines_lines, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 2, 0x41100000u, 0x00000000u, 0x446d8000u, 0xc4160000u, 0x00000000u, 0x00000000u, 3, 0x41100000u, 0x00000000u, 0xc4160000u, 0x446d8000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0, 640, 480, 13493776u, 13308432u, {draw_movie_lines_label_table, 0}, 20, 57, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 107, 600, 36, {draw_movie_lines_panel, 0}, {draw_movie_lines_label_table, 0}, 20, 203, 600, 36, {draw_movie_lines_panel, 0}, 86, 18, 86, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawMovieLinesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawMovieLinesChange draw_movie_lines_changes[] = {
    {draw_movie_lines_lines, 22, 0x9b},
    {draw_movie_lines_lines, 26, 0x46},
    {draw_movie_lines_text1, 8, 0xbb},
    {draw_movie_lines_lines, 22, 0x9c},
    {draw_movie_lines_lines, 32, 0x66},
    {draw_movie_lines_lines, 33, 0x66},
    {draw_movie_lines_text1, 8, 0xbb},
    {draw_movie_lines_lines, 22, 0xa2},
    {draw_movie_lines_text1, 8, 0xbb},
    {draw_movie_lines_lines, 20, 0x66},
    {draw_movie_lines_lines, 21, 0x66},
    {draw_movie_lines_lines, 22, 0x8b},
    {draw_movie_lines_lines, 28, 0x9a},
    {draw_movie_lines_lines, 29, 0x99},
    {draw_movie_lines_lines, 30, 0xef},
    {draw_movie_lines_text1, 4, 0x77},
    {draw_movie_lines_text1, 8, 0x41},
    {draw_movie_lines_text1, 12, 0x08},
    {draw_movie_lines_lines, 22, 0x3c},
    {draw_movie_lines_lines, 70, 0x24},
    {draw_movie_lines_lines, 76, 0xcd},
    {draw_movie_lines_lines, 77, 0x4c},
    {draw_movie_lines_lines, 78, 0x6b},
    {draw_movie_lines_text2, 4, 0x32},
    {draw_movie_lines_text2, 8, 0x9a},
    {draw_movie_lines_text2, 9, 0x01},
    {draw_movie_lines_text2, 12, 0x4e},
    {draw_movie_lines_text3, 4, 0xeb},
    {draw_movie_lines_text3, 8, 0x39},
    {draw_movie_lines_text3, 12, 0x94},
    {draw_movie_lines_text3, 13, 0x01},
    {draw_movie_lines_lines, 68, 0x00},
    {draw_movie_lines_lines, 69, 0x00},
    {draw_movie_lines_lines, 70, 0x00},
    {draw_movie_lines_lines, 71, 0x00},
    {draw_movie_lines_lines, 22, 0x00},
    {draw_movie_lines_lines, 29, 0x00},
    {draw_movie_lines_lines, 30, 0x61},
    {draw_movie_lines_lines, 33, 0x00},
    {draw_movie_lines_lines, 34, 0xfa},
    {draw_movie_lines_lines, 70, 0x00},
    {draw_movie_lines_lines, 78, 0x30},
    {draw_movie_lines_lines, 81, 0x80},
    {draw_movie_lines_text1, 4, 0x84},
    {draw_movie_lines_text1, 5, 0x03},
    {draw_movie_lines_text1, 8, 0x00},
    {draw_movie_lines_text1, 12, 0xfc},
    {draw_movie_lines_text1, 13, 0xfe},
    {draw_movie_lines_text1, 14, 0xff},
    {draw_movie_lines_text1, 15, 0xff},
    {draw_movie_lines_text2, 4, 0x00},
    {draw_movie_lines_text2, 8, 0xbc},
    {draw_movie_lines_text2, 9, 0x01},
    {draw_movie_lines_text2, 12, 0x8b},
    {draw_movie_lines_lines, 22, 0x00},
    {draw_movie_lines_lines, 70, 0x00},
    {draw_movie_lines_text1, 4, 0x7b},
    {draw_movie_lines_text1, 5, 0x02},
    {draw_movie_lines_text1, 8, 0xdb},
    {draw_movie_lines_text1, 9, 0x01},
    {draw_movie_lines_text1, 12, 0xc4},
    {draw_movie_lines_text1, 13, 0xff},
    {draw_movie_lines_text1, 14, 0xff},
    {draw_movie_lines_text1, 15, 0xff},
    {draw_movie_lines_text3, 4, 0xe2},
    {draw_movie_lines_text3, 5, 0xff},
    {draw_movie_lines_text3, 6, 0xff},
    {draw_movie_lines_text3, 7, 0xff},
    {draw_movie_lines_text3, 8, 0xe1},
    {draw_movie_lines_text3, 9, 0xff},
    {draw_movie_lines_text3, 10, 0xff},
    {draw_movie_lines_text3, 11, 0xff},
    {draw_movie_lines_text3, 12, 0x9e},
    {draw_movie_lines_lines, 22, 0x00},
    {draw_movie_lines_lines, 70, 0x00},
    {draw_movie_lines_lines, 22, 0xec},
    {draw_movie_lines_lines, 70, 0xec},
    {draw_movie_lines_text1, 4, 0x2c},
    {draw_movie_lines_text1, 5, 0x01},
    {draw_movie_lines_text1, 8, 0x64},
    {draw_movie_lines_text1, 12, 0x54},
    {draw_movie_lines_text1, 13, 0x01},
    {draw_movie_lines_lines, 22, 0xe8},
    {draw_movie_lines_text1, 4, 0x58},
    {draw_movie_lines_text1, 5, 0x02},
    {draw_movie_lines_text1, 8, 0x0a},
    {draw_movie_lines_lines, 22, 0x00},
    {draw_movie_lines_lines, 34, 0xfa},
    {draw_movie_lines_lines, 35, 0xc3},
    {draw_movie_lines_lines, 70, 0x00},
    {draw_movie_lines_lines, 78, 0xfa},
    {draw_movie_lines_lines, 79, 0xc3},
    {draw_movie_lines_text2, 4, 0xb6},
    {draw_movie_lines_text2, 5, 0x03},
    {draw_movie_lines_text2, 8, 0x00},
    {draw_movie_lines_text2, 12, 0xca},
    {draw_movie_lines_text2, 13, 0xfe},
    {draw_movie_lines_text2, 14, 0xff},
    {draw_movie_lines_text2, 15, 0xff},
    {draw_movie_lines_text3, 4, 0x00},
    {draw_movie_lines_text3, 8, 0xbc},
    {draw_movie_lines_text3, 9, 0x01},
    {draw_movie_lines_text3, 12, 0x74},
    {draw_movie_lines_text3, 13, 0x04},
};
enum DrawMovieLinesCalled : uint8_t { draw_movie_lines_calls_gfx_get, draw_movie_lines_calls_gfx_enter, draw_movie_lines_calls_gfx_leave, draw_movie_lines_calls_screen_width, draw_movie_lines_calls_screen_height, draw_movie_lines_calls_label_draw, draw_movie_lines_calls_label_resized };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawMovieLinesCall {
    DrawMovieLinesCalled called{};
    uint8_t argument_count{};
    DrawMovieLinesRef arguments[1]{};
    DrawMovieLinesRef result{};
};
inline constexpr DrawMovieLinesCall draw_movie_lines_calls[] = {
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text2, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text2, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text3, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text3, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text2, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text2, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_screen_height, 0, {}, {-1, 480}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text3, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_screen_height, 0, {}, {-1, 480}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text3, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text1, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_enter, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text2, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text2, 0}}, {-1, 0}},
    {draw_movie_lines_calls_screen_width, 0, {}, {-1, 640}},
    {draw_movie_lines_calls_label_resized, 1, {{draw_movie_lines_text3, 0}}, {-1, 0}},
    {draw_movie_lines_calls_label_draw, 1, {{draw_movie_lines_text3, 0}}, {-1, 0}},
    {draw_movie_lines_calls_gfx_get, 0, {}, {draw_movie_lines_gfx, 0}},
    {draw_movie_lines_calls_gfx_leave, 1, {{draw_movie_lines_gfx, 0}}, {-1, 0}},
};
// End of reference cases stytjhhnvs.
// clang-format on

// clang-format off
/// One quad a recorded case drew: the case, the call within it, and each
/// corner's column, row, depth, reciprocal depth, colour and picture place,
/// as bit patterns.
struct RecordedQuad {
    uint32_t case_index{};
    uint32_t call{};
    uint32_t x[4]{}, y[4]{}, z[4]{}, rhw[4]{}, colour[4]{}, u[4]{}, v[4]{};
};
constexpr RecordedQuad kRecordedShieldQuads[] = {
    {0, 7, {0x41a00000u, 0x43d20000u, 0x43d20000u, 0x41a00000u}, {0x433b0000u, 0x433b0000u, 0x435f0000u, 0x435f0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xea000000u, 0xea000000u, 0xea000000u, 0xea000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {1, 7, {0x41a00000u, 0x43d20000u, 0x43d20000u, 0x41a00000u}, {0x433b0000u, 0x433b0000u, 0x435f0000u, 0x435f0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xea000000u, 0xea000000u, 0xea000000u, 0xea000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {2, 7, {0x41a00000u, 0x44020000u, 0x44020000u, 0x41a00000u}, {0x433b0000u, 0x433b0000u, 0x435f0000u, 0x435f0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xea000000u, 0xea000000u, 0xea000000u, 0xea000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {3, 7, {0x41a00000u, 0x44020000u, 0x44020000u, 0x41a00000u}, {0x433b0000u, 0x433b0000u, 0x435f0000u, 0x435f0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x0f000000u, 0x0f000000u, 0x0f000000u, 0x0f000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {4, 7, {0x42200000u, 0x44200000u, 0x44200000u, 0x42200000u}, {0x42180000u, 0x42180000u, 0x42940000u, 0x42940000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {5, 7, {0x42200000u, 0x44200000u, 0x44200000u, 0x42200000u}, {0x42180000u, 0x42180000u, 0x42940000u, 0x42940000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 5, {0x43870000u, 0x43c70000u, 0x43c70000u, 0x43870000u}, {0x43340000u, 0x43340000u, 0x439a0000u, 0x439a0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x0fffffffu, 0x0fffffffu, 0x0fffffffu, 0x0fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 6, {0x43c70000u, 0x43cf0000u, 0x43cf0000u, 0x43c70000u}, {0x43340000u, 0x43340000u, 0x439a0000u, 0x439a0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x0fffffffu, 0x0fffffffu, 0x0fffffffu, 0x0fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 7, {0x43870000u, 0x43c70000u, 0x43c70000u, 0x43870000u}, {0x439a0000u, 0x439a0000u, 0x43da0000u, 0x43da0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x0fffffffu, 0x0fffffffu, 0x0fffffffu, 0x0fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 8, {0x43c70000u, 0x43cf0000u, 0x43cf0000u, 0x43c70000u}, {0x439a0000u, 0x439a0000u, 0x43da0000u, 0x43da0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x0fffffffu, 0x0fffffffu, 0x0fffffffu, 0x0fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 5, {0x43876000u, 0x43c76000u, 0x43c76000u, 0x43876000u}, {0x4334c000u, 0x4334c000u, 0x439a6000u, 0x439a6000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x9fffffffu, 0x9fffffffu, 0x9fffffffu, 0x9fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 6, {0x43c76000u, 0x43cf6000u, 0x43cf6000u, 0x43c76000u}, {0x4334c000u, 0x4334c000u, 0x439a6000u, 0x439a6000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x9fffffffu, 0x9fffffffu, 0x9fffffffu, 0x9fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 7, {0x43876000u, 0x43c76000u, 0x43c76000u, 0x43876000u}, {0x439a6000u, 0x439a6000u, 0x43da6000u, 0x43da6000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x9fffffffu, 0x9fffffffu, 0x9fffffffu, 0x9fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 8, {0x43c76000u, 0x43cf6000u, 0x43cf6000u, 0x43c76000u}, {0x439a6000u, 0x439a6000u, 0x43da6000u, 0x43da6000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x9fffffffu, 0x9fffffffu, 0x9fffffffu, 0x9fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {12, 5, {0x44610000u, 0x44808000u, 0x44808000u, 0x44610000u}, {0xc3fa0000u, 0xc3fa0000u, 0xc3ba0000u, 0xc3ba0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x6fffffffu, 0x6fffffffu, 0x6fffffffu, 0x6fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {12, 6, {0x44808000u, 0x44828000u, 0x44828000u, 0x44808000u}, {0xc3fa0000u, 0xc3fa0000u, 0xc3ba0000u, 0xc3ba0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x6fffffffu, 0x6fffffffu, 0x6fffffffu, 0x6fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {12, 7, {0x44610000u, 0x44808000u, 0x44808000u, 0x44610000u}, {0xc3ba0000u, 0xc3ba0000u, 0xc3740000u, 0xc3740000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x6fffffffu, 0x6fffffffu, 0x6fffffffu, 0x6fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {12, 8, {0x44808000u, 0x44828000u, 0x44828000u, 0x44808000u}, {0xc3ba0000u, 0xc3ba0000u, 0xc3740000u, 0xc3740000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x6fffffffu, 0x6fffffffu, 0x6fffffffu, 0x6fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {13, 7, {0x41a00000u, 0x43d20000u, 0x43d20000u, 0x41a00000u}, {0x433b0000u, 0x433b0000u, 0x435f0000u, 0x435f0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xea000000u, 0xea000000u, 0xea000000u, 0xea000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {13, 11, {0x41f60000u, 0x431ec000u, 0x431ec000u, 0x41f60000u}, {0x4366c000u, 0x4366c000u, 0x43b36000u, 0x43b36000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {13, 12, {0x431ec000u, 0x432ec000u, 0x432ec000u, 0x431ec000u}, {0x4366c000u, 0x4366c000u, 0x43b36000u, 0x43b36000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {13, 13, {0x41f60000u, 0x431ec000u, 0x431ec000u, 0x41f60000u}, {0x43b36000u, 0x43b36000u, 0x43f36000u, 0x43f36000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {13, 14, {0x431ec000u, 0x432ec000u, 0x432ec000u, 0x431ec000u}, {0x43b36000u, 0x43b36000u, 0x43f36000u, 0x43f36000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {13, 18, {0x41a00000u, 0x44020000u, 0x44020000u, 0x41a00000u}, {0x433b0000u, 0x433b0000u, 0x435f0000u, 0x435f0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x0a000000u, 0x0a000000u, 0x0a000000u, 0x0a000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {17, 5, {0x41f00000u, 0x431e0000u, 0x431e0000u, 0x41f00000u}, {0x43660000u, 0x43660000u, 0x43b30000u, 0x43b30000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {17, 6, {0x431e0000u, 0x432e0000u, 0x432e0000u, 0x431e0000u}, {0x43660000u, 0x43660000u, 0x43b30000u, 0x43b30000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {17, 7, {0x41f00000u, 0x431e0000u, 0x431e0000u, 0x41f00000u}, {0x43b30000u, 0x43b30000u, 0x43f30000u, 0x43f30000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {17, 8, {0x431e0000u, 0x432e0000u, 0x432e0000u, 0x431e0000u}, {0x43b30000u, 0x43b30000u, 0x43f30000u, 0x43f30000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x2fffffffu, 0x2fffffffu, 0x2fffffffu, 0x2fffffffu}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
};
constexpr RecordedQuad kRecordedVeilQuads[] = {
    {0, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {0, 5, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {0, 6, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {0, 7, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {0, 8, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {0, 9, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {1, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xfc000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {1, 5, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xfc000000u, 0xfc000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {1, 6, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xfc000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {1, 7, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xfc000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {1, 8, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xfc000000u, 0xfc000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {1, 9, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xfc000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {2, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {2, 5, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {2, 6, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x01000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {2, 7, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x00000000u, 0xff000000u, 0x01000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {2, 8, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x00000000u, 0x00000000u, 0x01000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {2, 9, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x00000000u, 0x01000000u, 0x01000000u, 0x01000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {3, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {3, 5, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {3, 6, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {3, 7, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {5, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x68000000u, 0x68000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {5, 5, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x68000000u, 0x68000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {5, 6, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x68000000u, 0x30000000u, 0x68000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {5, 7, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x68000000u, 0x68000000u, 0x00000000u, 0x30000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {5, 8, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x68000000u, 0x68000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {5, 9, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x68000000u, 0x30000000u, 0x80000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 5, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 6, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 7, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 8, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {6, 9, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 6, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x00000000u, 0x00000000u, 0x01000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 7, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x00000000u, 0xff000000u, 0x02000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 8, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x01000000u, 0xfe000000u, 0x02000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 9, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x01000000u, 0x00000000u, 0x00000000u, 0xfe000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 10, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x00000000u, 0x02000000u, 0x80000000u, 0x00000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {7, 11, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x02000000u, 0xfe000000u, 0x7f000000u, 0x80000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {9, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 4, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x34000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 5, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0x34000000u, 0x34000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 6, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42a00000u, 0x42a00000u, 0x42c00000u, 0x42c00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0xff000000u, 0xff000000u, 0x34000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 7, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x34000000u, 0x34000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 8, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x34000000u, 0x34000000u, 0x34000000u, 0x34000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 9, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42c00000u, 0x42c00000u, 0x42e00000u, 0x42e00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x34000000u, 0xff000000u, 0xff000000u, 0x34000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 10, {0x42940000u, 0x42b40000u, 0x42b40000u, 0x42940000u}, {0x42e00000u, 0x42e00000u, 0x43000000u, 0x43000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0xff000000u, 0x34000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 11, {0x42b40000u, 0x42d40000u, 0x42d40000u, 0x42b40000u}, {0x42e00000u, 0x42e00000u, 0x43000000u, 0x43000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x34000000u, 0x34000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
    {10, 12, {0x42d40000u, 0x42f40000u, 0x42f40000u, 0x42d40000u}, {0x42e00000u, 0x42e00000u, 0x43000000u, 0x43000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3f800000u, 0x3f800000u, 0x3f800000u, 0x3f800000u}, {0x34000000u, 0xff000000u, 0xff000000u, 0xff000000u}, {0x00000000u, 0x3f800000u, 0x3f800000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3f800000u, 0x3f800000u}},
};
constexpr RecordedQuad kRecordedFlashQuads[] = {
    {0, 7, {0x00000000u, 0x41c80000u, 0x41c80000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x41c80000u, 0x41c80000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3c000000u, 0x3c000000u, 0x00000000u, 0x3c000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {0, 8, {0x00000000u, 0x41c80000u, 0x41c80000u, 0x00000000u}, {0x41c80000u, 0x41c80000u, 0x43e38000u, 0x43e38000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3c000000u, 0x00000000u, 0x00000000u, 0x3c000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {0, 9, {0x00000000u, 0x41c80000u, 0x41c80000u, 0x00000000u}, {0x43e38000u, 0x43e38000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3c000000u, 0x00000000u, 0x3c000000u, 0x3c000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {0, 10, {0x41c80000u, 0x4419c000u, 0x4419c000u, 0x41c80000u}, {0x43e38000u, 0x43e38000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x3c000000u, 0x3c000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {0, 11, {0x4419c000u, 0x44200000u, 0x44200000u, 0x4419c000u}, {0x43e38000u, 0x43e38000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3c000000u, 0x3c000000u, 0x3c000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {0, 12, {0x4419c000u, 0x44200000u, 0x44200000u, 0x4419c000u}, {0x41c80000u, 0x41c80000u, 0x43e38000u, 0x43e38000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x3c000000u, 0x3c000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {0, 13, {0x4419c000u, 0x44200000u, 0x44200000u, 0x4419c000u}, {0x00000000u, 0x00000000u, 0x41c80000u, 0x41c80000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3c000000u, 0x3c000000u, 0x3c000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {0, 14, {0x41c80000u, 0x4419c000u, 0x4419c000u, 0x41c80000u}, {0x00000000u, 0x00000000u, 0x41c80000u, 0x41c80000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x3c000000u, 0x3c000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 7, {0x00000000u, 0x420c0000u, 0x420c0000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x420c0000u, 0x420c0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x23000000u, 0x23000000u, 0x00000000u, 0x23000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 8, {0x00000000u, 0x420c0000u, 0x420c0000u, 0x00000000u}, {0x420c0000u, 0x420c0000u, 0x43de8000u, 0x43de8000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x23000000u, 0x00000000u, 0x00000000u, 0x23000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 9, {0x00000000u, 0x420c0000u, 0x420c0000u, 0x00000000u}, {0x43de8000u, 0x43de8000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x23000000u, 0x00000000u, 0x23000000u, 0x23000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 10, {0x420c0000u, 0x44174000u, 0x44174000u, 0x420c0000u}, {0x43de8000u, 0x43de8000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x23000000u, 0x23000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 11, {0x44174000u, 0x44200000u, 0x44200000u, 0x44174000u}, {0x43de8000u, 0x43de8000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x23000000u, 0x23000000u, 0x23000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 12, {0x44174000u, 0x44200000u, 0x44200000u, 0x44174000u}, {0x420c0000u, 0x420c0000u, 0x43de8000u, 0x43de8000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x23000000u, 0x23000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 13, {0x44174000u, 0x44200000u, 0x44200000u, 0x44174000u}, {0x00000000u, 0x00000000u, 0x420c0000u, 0x420c0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x23000000u, 0x23000000u, 0x23000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {1, 14, {0x420c0000u, 0x44174000u, 0x44174000u, 0x420c0000u}, {0x00000000u, 0x00000000u, 0x420c0000u, 0x420c0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x23000000u, 0x23000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 7, {0x00000000u, 0x425c0000u, 0x425c0000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x425c0000u, 0x425c0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x10000000u, 0x10000000u, 0x00000000u, 0x10000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 8, {0x00000000u, 0x425c0000u, 0x425c0000u, 0x00000000u}, {0x425c0000u, 0x425c0000u, 0x43d48000u, 0x43d48000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x10000000u, 0x00000000u, 0x00000000u, 0x10000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 9, {0x00000000u, 0x425c0000u, 0x425c0000u, 0x00000000u}, {0x43d48000u, 0x43d48000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x10000000u, 0x00000000u, 0x10000000u, 0x10000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 10, {0x425c0000u, 0x44124000u, 0x44124000u, 0x425c0000u}, {0x43d48000u, 0x43d48000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x10000000u, 0x10000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 11, {0x44124000u, 0x44200000u, 0x44200000u, 0x44124000u}, {0x43d48000u, 0x43d48000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x10000000u, 0x10000000u, 0x10000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 12, {0x44124000u, 0x44200000u, 0x44200000u, 0x44124000u}, {0x425c0000u, 0x425c0000u, 0x43d48000u, 0x43d48000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x10000000u, 0x10000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 13, {0x44124000u, 0x44200000u, 0x44200000u, 0x44124000u}, {0x00000000u, 0x00000000u, 0x425c0000u, 0x425c0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x10000000u, 0x10000000u, 0x10000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {2, 14, {0x425c0000u, 0x44124000u, 0x44124000u, 0x425c0000u}, {0x00000000u, 0x00000000u, 0x425c0000u, 0x425c0000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x10000000u, 0x10000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 7, {0x00000000u, 0x41480000u, 0x41480000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x41480000u, 0x41480000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x36000000u, 0x36000000u, 0x00000000u, 0x36000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 8, {0x00000000u, 0x41480000u, 0x41480000u, 0x00000000u}, {0x41480000u, 0x41480000u, 0x43e9c000u, 0x43e9c000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x36000000u, 0x00000000u, 0x00000000u, 0x36000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 9, {0x00000000u, 0x41480000u, 0x41480000u, 0x00000000u}, {0x43e9c000u, 0x43e9c000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x36000000u, 0x00000000u, 0x36000000u, 0x36000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 10, {0x41480000u, 0x441ce000u, 0x441ce000u, 0x41480000u}, {0x43e9c000u, 0x43e9c000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x36000000u, 0x36000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 11, {0x441ce000u, 0x44200000u, 0x44200000u, 0x441ce000u}, {0x43e9c000u, 0x43e9c000u, 0x43f00000u, 0x43f00000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x36000000u, 0x36000000u, 0x36000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 12, {0x441ce000u, 0x44200000u, 0x44200000u, 0x441ce000u}, {0x41480000u, 0x41480000u, 0x43e9c000u, 0x43e9c000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x36000000u, 0x36000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 13, {0x441ce000u, 0x44200000u, 0x44200000u, 0x441ce000u}, {0x00000000u, 0x00000000u, 0x41480000u, 0x41480000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x36000000u, 0x36000000u, 0x36000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {5, 14, {0x41480000u, 0x441ce000u, 0x441ce000u, 0x41480000u}, {0x00000000u, 0x00000000u, 0x41480000u, 0x41480000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x36000000u, 0x36000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 7, {0x00000000u, 0x4144cccdu, 0x4144cccdu, 0x00000000u}, {0x00000000u, 0x00000000u, 0x4144cccdu, 0x4144cccdu}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x29000000u, 0x29000000u, 0x00000000u, 0x29000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 8, {0x00000000u, 0x4144cccdu, 0x4144cccdu, 0x00000000u}, {0x4144cccdu, 0x4144cccdu, 0x43e9a666u, 0x43e9a666u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x29000000u, 0x00000000u, 0x00000000u, 0x29000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 9, {0x00000000u, 0x4144cccdu, 0x4144cccdu, 0x00000000u}, {0x43e9a666u, 0x43e9a666u, 0x43efcccdu, 0x43efcccdu}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x29000000u, 0x00000000u, 0x29000000u, 0x29000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 10, {0x4144cccdu, 0x441cd333u, 0x441cd333u, 0x4144cccdu}, {0x43e9a666u, 0x43e9a666u, 0x43efccccu, 0x43efccccu}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x29000000u, 0x29000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 11, {0x441cd333u, 0x441fe666u, 0x441fe666u, 0x441cd333u}, {0x43e9a666u, 0x43e9a666u, 0x43efcccdu, 0x43efcccdu}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x29000000u, 0x29000000u, 0x29000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 12, {0x441cd333u, 0x441fe666u, 0x441fe666u, 0x441cd333u}, {0x4144cccdu, 0x4144cccdu, 0x43e9a666u, 0x43e9a666u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x29000000u, 0x29000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 13, {0x441cd333u, 0x441fe666u, 0x441fe666u, 0x441cd333u}, {0x00000000u, 0x00000000u, 0x4144cccdu, 0x4144cccdu}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x29000000u, 0x29000000u, 0x29000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
    {6, 14, {0x4144cccdu, 0x441cd333u, 0x441cd333u, 0x4144cccdu}, {0x00000000u, 0x00000000u, 0x4144cccdu, 0x4144cccdu}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x29000000u, 0x29000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},
};
// clang-format on

float as_float(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

/// The requests a recorded case made of the display, in order, with the
/// pictures named as MovieDraw names them.
struct Expected {
    MovieDraw::Kind kind{};
    int32_t value{};
    int32_t second{};
    uint32_t call{}; ///< the call within its case, for its quad
};

/// Compares the requests made with the requests recorded, quads corner by
/// corner: place, colour and picture place.
void check_requests(
    const std::vector<MovieDraw>& made,
    const std::vector<Expected>& expected,
    std::span<const RecordedQuad> quads,
    uint32_t case_index
) {
    OA_CHECK(made.size() == expected.size());
    for (std::size_t at = 0; at < made.size() && at < expected.size(); ++at) {
        const MovieDraw& draw = made[at];
        const Expected& want = expected[at];
        OA_CHECK(draw.kind == want.kind);
        OA_CHECK(draw.value == want.value);
        if (want.kind == MovieDraw::Kind::state)
            OA_CHECK(draw.second == want.second);
        if (want.kind != MovieDraw::Kind::plain && want.kind != MovieDraw::Kind::picture)
            continue;
        const auto quad = std::ranges::find_if(quads, [&](const RecordedQuad& q) {
            return q.case_index == case_index && q.call == want.call;
        });
        OA_CHECK(quad != quads.end());
        if (quad == quads.end())
            continue;
        for (std::size_t c = 0; c < 4; ++c) {
            const MovieVertex& vertex = draw.corners[c];
            OA_CHECK(vertex.x == as_float(quad->x[c]));
            OA_CHECK(vertex.y == as_float(quad->y[c]));
            OA_CHECK(vertex.z == as_float(quad->z[c]));
            OA_CHECK(vertex.rhw == as_float(quad->rhw[c]));
            OA_CHECK(vertex.colour == quad->colour[c]);
            OA_CHECK(vertex.u == as_float(quad->u[c]));
            OA_CHECK(vertex.v == as_float(quad->v[c]));
        }
    }
}

/// Puts a recorded field's bits into a buffer image.
void put(std::vector<uint8_t>& image, std::size_t offset, uint32_t bits) {
    std::memcpy(image.data() + offset, &bits, sizeof bits);
}

/// Reads a field's bits back out of a buffer image.
uint32_t got(const std::vector<uint8_t>& image, std::size_t offset) {
    uint32_t bits{};
    std::memcpy(&bits, image.data() + offset, sizeof bits);
    return bits;
}

/// The records a recorded list holds, in its order: each node's data, by
/// the record it points at.
template <typename Ref>
std::vector<std::size_t> list_order(
    Ref head,
    std::span<const Ref> nexts,
    std::span<const Ref> data,
    int8_t nodes,
    int8_t records,
    std::size_t record_size
) {
    std::vector<std::size_t> order;
    Ref next = head;
    while (next.buffer == nodes && next.offset != 0 && order.size() < nexts.size()) {
        const std::size_t node = static_cast<std::size_t>(next.offset / 16);
        if (node == 0 || node > nexts.size())
            break;
        const Ref record = data[node - 1];
        OA_CHECK(record.buffer == records);
        order.push_back(static_cast<std::size_t>(record.offset) / record_size);
        next = nexts[node - 1];
    }
    return order;
}

void check_recorded_shields() {
    constexpr std::size_t kRecordSize = 0x70;
    uint32_t case_index = 0;
    for (const DrawMovieShieldsCase& c : draw_movie_shields_cases) {
        const uint32_t this_case = case_index++;
        // A hidden stage draws nothing and changes nothing; the screens
        // draw the shields only while their stage shows.
        if (c.stage_shown == 0) {
            OA_CHECK(c.change_count == 0);
            continue;
        }
        const DrawMovieShieldsRef nexts[] = {c.nodes_n1_next, c.nodes_n2_next, c.nodes_n3_next};
        const DrawMovieShieldsRef data[] = {c.nodes_n1_data, c.nodes_n2_data, c.nodes_n3_data};
        const std::vector<std::size_t> order = list_order<DrawMovieShieldsRef>(
            c.nodes_n0_next,
            nexts,
            data,
            draw_movie_shields_nodes,
            draw_movie_shields_shields,
            kRecordSize
        );

        struct Record {
            uint32_t name_length, life, x, y, dx, dy, opacity, dop;
            int32_t width, height;
            const uint32_t* textures;
        };

        const Record records[] = {
            {c.shields_s0_name_length,
             c.shields_s0_life,
             c.shields_s0_x,
             c.shields_s0_y,
             c.shields_s0_dx,
             c.shields_s0_dy,
             c.shields_s0_opacity,
             c.shields_s0_dop,
             c.shields_s0_width,
             c.shields_s0_height,
             c.shields_s0_textures},
            {c.shields_s1_name_length,
             c.shields_s1_life,
             c.shields_s1_x,
             c.shields_s1_y,
             c.shields_s1_dx,
             c.shields_s1_dy,
             c.shields_s1_opacity,
             c.shields_s1_dop,
             c.shields_s1_width,
             c.shields_s1_height,
             c.shields_s1_textures},
            {c.shields_s2_name_length,
             c.shields_s2_life,
             c.shields_s2_x,
             c.shields_s2_y,
             c.shields_s2_dx,
             c.shields_s2_dy,
             c.shields_s2_opacity,
             c.shields_s2_dop,
             c.shields_s2_width,
             c.shields_s2_height,
             c.shields_s2_textures},
        };
        std::vector<MovieShield> shields;
        std::vector<uint8_t> image(3 * kRecordSize, 0);
        for (const std::size_t record : order) {
            const Record& r = records[record];
            MovieShield shield{};
            // A record with no name is a black box.
            shield.picture = r.name_length == 0 ? -1 : 0;
            shield.life = as_float(r.life);
            shield.x = as_float(r.x);
            shield.y = as_float(r.y);
            shield.dx = as_float(r.dx);
            shield.dy = as_float(r.dy);
            shield.opacity = as_float(r.opacity);
            shield.change = as_float(r.dop);
            shield.width = r.width;
            shield.height = r.height;
            shields.push_back(shield);
        }
        for (std::size_t record = 0; record < 3; ++record) {
            const std::size_t base = record * kRecordSize;
            put(image, base + 0x10, records[record].life);
            put(image, base + 0x14, records[record].x);
            put(image, base + 0x18, records[record].y);
            put(image, base + 0x24, records[record].opacity);
        }
        const std::vector<MovieDraw> made = draw_movie_shields(shields, as_float(c.step));

        std::vector<Expected> expected;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const DrawMovieShieldsCall& call = draw_movie_shields_calls[c.first_call + k];
            const auto number = [&](std::size_t argument) {
                return static_cast<int32_t>(call.arguments[argument].offset);
            };
            switch (call.called) {
            case draw_movie_shields_calls_mode:
                expected.push_back({MovieDraw::Kind::mode, number(1), 0, k});
                break;
            case draw_movie_shields_calls_state:
                expected.push_back({MovieDraw::Kind::state, number(1), number(2), k});
                break;
            case draw_movie_shields_calls_plain_quad:
            case draw_movie_shields_calls_picture_quad: {
                const uint32_t texture = static_cast<uint32_t>(number(1));
                int32_t picture = texture == c.boxes_black ? movie_picture_black : -1;
                for (std::size_t place = 0; place < order.size(); ++place)
                    for (int32_t piece = 0; piece < 4; ++piece)
                        if (records[order[place]].textures[piece] == texture)
                            picture =
                                movie_picture_shield + 4 * static_cast<int32_t>(place) + piece;
                expected.push_back(
                    {call.called == draw_movie_shields_calls_plain_quad ? MovieDraw::Kind::plain
                                                                        : MovieDraw::Kind::picture,
                     picture,
                     0,
                     k}
                );
                break;
            }
            default:
                break;
            }
        }
        check_requests(made, expected, kRecordedShieldQuads, this_case);

        for (uint32_t k = 0; k < c.change_count; ++k) {
            const DrawMovieShieldsChange& change = draw_movie_shields_changes[c.first_change + k];
            OA_CHECK(change.buffer == draw_movie_shields_shields);
            const std::size_t field = change.offset % kRecordSize;
            OA_CHECK((field >= 0x10 && field < 0x1c) || (field >= 0x24 && field < 0x28));
            image[change.offset] = change.value;
        }
        for (std::size_t place = 0; place < order.size() && place < shields.size(); ++place) {
            const std::size_t base = order[place] * kRecordSize;
            OA_CHECK(std::bit_cast<uint32_t>(shields[place].life) == got(image, base + 0x10));
            OA_CHECK(std::bit_cast<uint32_t>(shields[place].x) == got(image, base + 0x14));
            OA_CHECK(std::bit_cast<uint32_t>(shields[place].y) == got(image, base + 0x18));
            OA_CHECK(std::bit_cast<uint32_t>(shields[place].opacity) == got(image, base + 0x24));
        }
    }
}

/// The numbers the veil's shimmer drew in a recorded case, in order.
std::deque<std::pair<int32_t, int32_t>> g_shimmer;

int32_t recorded_shimmer(int32_t limit) {
    OA_CHECK(!g_shimmer.empty());
    if (g_shimmer.empty())
        return 0;
    const auto [asked, value] = g_shimmer.front();
    g_shimmer.pop_front();
    OA_CHECK(asked == limit);
    return value;
}

void check_recorded_veil() {
    constexpr std::size_t kLevel = 0x2d;
    uint32_t case_index = 0;
    for (const DrawMovieVeilCase& c : draw_movie_veil_cases) {
        const uint32_t this_case = case_index++;
        if (c.veil_shown == 0) {
            OA_CHECK(c.change_count == 0 && c.call_count == 0);
            continue;
        }
        MovieVeil veil{};
        veil.x = c.veil_x;
        veil.y = c.veil_y;
        veil.columns = static_cast<int32_t>(c.veil_columns);
        veil.rows = static_cast<int32_t>(c.veil_rows);
        veil.mode = c.veil_mode;
        veil.amplitude = static_cast<int32_t>(c.veil_amplitude);
        veil.level = as_float(c.veil_level);
        veil.grid.assign(std::begin(c.grid_cells), std::end(c.grid_cells));
        std::vector<uint8_t> veil_image(0x34, 0);
        put(veil_image, kLevel, c.veil_level);
        std::vector<uint8_t> grid_image = veil.grid;

        std::vector<Expected> expected;
        g_shimmer.clear();
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const DrawMovieVeilCall& call = draw_movie_veil_calls[c.first_call + k];
            const auto number = [&](std::size_t argument) {
                return static_cast<int32_t>(call.arguments[argument].offset);
            };
            switch (call.called) {
            case draw_movie_veil_calls_random:
                g_shimmer.emplace_back(number(0), static_cast<int32_t>(call.result.offset));
                break;
            case draw_movie_veil_calls_mode:
                expected.push_back({MovieDraw::Kind::mode, number(1), 0, k});
                break;
            case draw_movie_veil_calls_state:
                expected.push_back({MovieDraw::Kind::state, number(1), number(2), k});
                break;
            case draw_movie_veil_calls_plain_quad:
            case draw_movie_veil_calls_picture_quad:
                OA_CHECK(static_cast<uint32_t>(number(1)) == c.veil_black);
                expected.push_back(
                    {call.called == draw_movie_veil_calls_plain_quad ? MovieDraw::Kind::plain
                                                                     : MovieDraw::Kind::picture,
                     movie_picture_black,
                     0,
                     k}
                );
                break;
            default:
                break;
            }
        }
        const std::vector<MovieDraw> made = draw_movie_veil(veil, &recorded_shimmer);
        OA_CHECK(g_shimmer.empty());
        check_requests(made, expected, kRecordedVeilQuads, this_case);

        for (uint32_t k = 0; k < c.change_count; ++k) {
            const DrawMovieVeilChange& change = draw_movie_veil_changes[c.first_change + k];
            if (change.buffer == draw_movie_veil_veil) {
                OA_CHECK(change.offset >= kLevel && change.offset < kLevel + 4);
                veil_image[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == draw_movie_veil_grid);
                grid_image[change.offset] = change.value;
            }
        }
        OA_CHECK(std::bit_cast<uint32_t>(veil.level) == got(veil_image, kLevel));
        OA_CHECK(veil.grid == grid_image);
    }
}

void check_recorded_flash() {
    uint32_t case_index = 0;
    for (const DrawMovieFlashCase& c : draw_movie_flash_cases) {
        const uint32_t this_case = case_index++;
        MovieFlash flash{};
        flash.strength = as_float(c.flash_alpha);
        flash.width = as_float(c.flash_width);
        flash.colour = c.flash_colour;
        std::vector<uint8_t> image(0x90, 0);
        put(image, 4, c.flash_alpha);
        put(image, 0xc, c.flash_colour);
        std::vector<Expected> expected;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const DrawMovieFlashCall& call = draw_movie_flash_calls[c.first_call + k];
            const auto number = [&](std::size_t argument) {
                return static_cast<int32_t>(call.arguments[argument].offset);
            };
            switch (call.called) {
            case draw_movie_flash_calls_mode:
                expected.push_back({MovieDraw::Kind::mode, number(1), 0, k});
                break;
            case draw_movie_flash_calls_state:
                expected.push_back({MovieDraw::Kind::state, number(1), number(2), k});
                break;
            case draw_movie_flash_calls_plain_quad:
            case draw_movie_flash_calls_picture_quad:
                OA_CHECK(static_cast<uint32_t>(number(1)) == c.flash_red);
                expected.push_back(
                    {call.called == draw_movie_flash_calls_plain_quad ? MovieDraw::Kind::plain
                                                                      : MovieDraw::Kind::picture,
                     movie_picture_red,
                     0,
                     k}
                );
                break;
            default:
                break;
            }
        }
        // The screen the recording drew on was 640 by 480.
        const std::vector<MovieDraw> made = draw_movie_flash(flash, 640, 480);
        check_requests(made, expected, kRecordedFlashQuads, this_case);
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const DrawMovieFlashChange& change = draw_movie_flash_changes[c.first_change + k];
            OA_CHECK(change.buffer == draw_movie_flash_flash);
            // From 0x10 the record holds the corners of the quad being made.
            OA_CHECK((change.offset >= 4 && change.offset < 8) || change.offset >= 0xc);
            if (change.offset < 0x10)
                image[change.offset] = change.value;
        }
        OA_CHECK(std::bit_cast<uint32_t>(flash.strength) == got(image, 4));
        OA_CHECK(flash.colour == got(image, 0xc));
    }
}

void check_recorded_lines() {
    constexpr std::size_t kRecordSize = 0x30;
    uint32_t case_index = 0;
    for (const DrawMovieLinesCase& c : draw_movie_lines_cases) {
        ++case_index;
        if (c.stage_shown == 0) {
            OA_CHECK(c.change_count == 0);
            continue;
        }
        const DrawMovieLinesRef nexts[] = {
            c.nodes_n1_next, c.nodes_n2_next, c.nodes_n3_next, c.nodes_n4_next
        };
        const DrawMovieLinesRef data[] = {
            c.nodes_n1_data, c.nodes_n2_data, c.nodes_n3_data, c.nodes_n4_data
        };
        const std::vector<std::size_t> order = list_order<DrawMovieLinesRef>(
            c.nodes_n0_next,
            nexts,
            data,
            draw_movie_lines_nodes,
            draw_movie_lines_lines,
            kRecordSize
        );

        struct Record {
            int32_t control;
            uint32_t life, delay, x, y, dx, dy;
        };

        const Record records[] = {
            {c.lines_l0_control,
             c.lines_l0_life,
             c.lines_l0_delay,
             c.lines_l0_x,
             c.lines_l0_y,
             c.lines_l0_dx,
             c.lines_l0_dy},
            {c.lines_l1_control,
             c.lines_l1_life,
             c.lines_l1_delay,
             c.lines_l1_x,
             c.lines_l1_y,
             c.lines_l1_dx,
             c.lines_l1_dy},
            {c.lines_l2_control,
             c.lines_l2_life,
             c.lines_l2_delay,
             c.lines_l2_x,
             c.lines_l2_y,
             c.lines_l2_dx,
             c.lines_l2_dy},
            {c.lines_l3_control,
             c.lines_l3_life,
             c.lines_l3_delay,
             c.lines_l3_x,
             c.lines_l3_y,
             c.lines_l3_dx,
             c.lines_l3_dy},
        };
        std::vector<MovieLine> lines;
        std::vector<uint8_t> image(4 * kRecordSize, 0);
        for (const std::size_t record : order) {
            const Record& r = records[record];
            lines.push_back(
                MovieLine{
                    r.control,
                    as_float(r.life),
                    as_float(r.delay),
                    as_float(r.x),
                    as_float(r.y),
                    as_float(r.dx),
                    as_float(r.dy)
                }
            );
        }
        for (std::size_t record = 0; record < 4; ++record) {
            const std::size_t base = record * kRecordSize;
            put(image, base + 0x14, records[record].life);
            put(image, base + 0x18, records[record].delay);
            put(image, base + 0x1c, records[record].x);
            put(image, base + 0x20, records[record].y);
        }
        std::array<MovieLabel, 3> labels = {
            MovieLabel{c.text1_x, c.text1_y, c.text1_width, c.text1_height},
            MovieLabel{c.text2_x, c.text2_y, c.text2_width, c.text2_height},
            MovieLabel{c.text3_x, c.text3_y, c.text3_width, c.text3_height},
        };
        // The three labels share one parent, or none.
        OA_CHECK(c.text1_parent.buffer == c.text2_parent.buffer);
        OA_CHECK(c.text1_parent.buffer == c.text3_parent.buffer);
        const MovieLabel panel{c.panel_x, c.panel_y, c.panel_width, c.panel_height};
        const bool parented = c.text1_parent.buffer == draw_movie_lines_panel;
        const std::vector<MovieLabelDraw> drawn =
            draw_movie_lines(lines, as_float(c.step), labels, parented ? &panel : nullptr);

        std::vector<int32_t> expected;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const DrawMovieLinesCall& call = draw_movie_lines_calls[c.first_call + k];
            if (call.called != draw_movie_lines_calls_label_draw)
                continue;
            const int8_t label = call.arguments[0].buffer;
            expected.push_back(
                label == draw_movie_lines_text1   ? 1
                : label == draw_movie_lines_text2 ? 2
                : label == draw_movie_lines_text3 ? 3
                                                  : 0
            );
        }
        OA_CHECK(drawn.size() == expected.size());
        for (std::size_t at = 0; at < drawn.size() && at < expected.size(); ++at)
            OA_CHECK(drawn[at].control == expected[at]);

        std::array<std::vector<uint8_t>, 3> label_images;
        for (std::size_t index = 0; index < 3; ++index) {
            label_images[index].assign(0x40, 0);
            const MovieLabel& before =
                index == 0   ? MovieLabel{c.text1_x, c.text1_y, c.text1_width, c.text1_height}
                : index == 1 ? MovieLabel{c.text2_x, c.text2_y, c.text2_width, c.text2_height}
                             : MovieLabel{c.text3_x, c.text3_y, c.text3_width, c.text3_height};
            put(label_images[index], 4, static_cast<uint32_t>(before.x));
            put(label_images[index], 8, static_cast<uint32_t>(before.y));
            put(label_images[index], 0xc, static_cast<uint32_t>(before.width));
        }
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const DrawMovieLinesChange& change = draw_movie_lines_changes[c.first_change + k];
            if (change.buffer == draw_movie_lines_lines) {
                const std::size_t field = change.offset % kRecordSize;
                OA_CHECK(field >= 0x14 && field < 0x24);
                image[change.offset] = change.value;
                continue;
            }
            const std::size_t index = change.buffer == draw_movie_lines_text1   ? 0
                                      : change.buffer == draw_movie_lines_text2 ? 1
                                                                                : 2;
            OA_CHECK(
                change.buffer == draw_movie_lines_text1 ||
                change.buffer == draw_movie_lines_text2 || change.buffer == draw_movie_lines_text3
            );
            OA_CHECK(change.offset >= 4 && change.offset < 0x10);
            label_images[index][change.offset] = change.value;
        }
        for (std::size_t place = 0; place < order.size() && place < lines.size(); ++place) {
            const std::size_t base = order[place] * kRecordSize;
            OA_CHECK(std::bit_cast<uint32_t>(lines[place].life) == got(image, base + 0x14));
            OA_CHECK(std::bit_cast<uint32_t>(lines[place].delay) == got(image, base + 0x18));
            OA_CHECK(std::bit_cast<uint32_t>(lines[place].x) == got(image, base + 0x1c));
            OA_CHECK(std::bit_cast<uint32_t>(lines[place].y) == got(image, base + 0x20));
        }
        for (std::size_t index = 0; index < 3; ++index) {
            OA_CHECK(static_cast<uint32_t>(labels[index].x) == got(label_images[index], 4));
            OA_CHECK(static_cast<uint32_t>(labels[index].y) == got(label_images[index], 8));
            OA_CHECK(static_cast<uint32_t>(labels[index].width) == got(label_images[index], 0xc));
        }
    }
    (void)case_index;
}

/// The bits of a grid of eight columns, from its first rows.
///
/// @param rows the rows' bytes, eight per row
/// @return the grid, 8 by 4
std::vector<uint8_t> grid_of(std::initializer_list<uint8_t> rows) {
    std::vector<uint8_t> grid(32, 0);
    std::copy(rows.begin(), rows.end(), grid.begin());
    return grid;
}

void check_restore_marks() {
    std::vector<uint8_t> last_row(40, 0);
    const uint8_t last_bytes[] = {1, 10, 10, 1, 1, 1, 1, 1};
    std::copy(std::begin(last_bytes), std::end(last_bytes), last_row.begin() + 24);
    std::vector<uint8_t> below_row = last_row;
    below_row[33] = 10;
    const std::vector<uint8_t> inputs[] = {
        grid_of({1, 1, 1, 1, 1, 1, 1, 1}),
        grid_of({1, 10, 10, 1, 1, 1, 1, 1}),
        grid_of({1, 10, 10, 1, 1, 1, 1, 1, 10, 10, 10, 1, 1, 1, 1, 1}),
        grid_of({1, 1, 10, 10, 10, 1, 1, 1, 1, 1, 10, 1, 1, 1, 1, 1}),
        last_row,
        below_row,
        grid_of({1, 1, 1, 10, 10, 10, 10, 10, 10, 1, 1, 1, 1, 1, 1, 1}),
        grid_of({10, 10, 1, 1, 1, 1, 1, 1}),
    };
    for (std::size_t index = 0; index < 8; ++index) {
        const RestoreMovieMarksCase& recorded = restore_movie_marks_cases[index];
        std::vector<uint8_t> grid = inputs[index];
        const std::vector<uint8_t> before = grid;
        const bool result = restore_movie_marks(
            grid,
            static_cast<int32_t>(recorded.object_width),
            static_cast<int32_t>(recorded.object_height),
            static_cast<int32_t>(recorded.x),
            recorded.y
        );
        OA_CHECK(result == (recorded.result != 0));
        std::vector<uint8_t> expected = before;
        for (uint32_t change = 0; change < recorded.change_count; ++change) {
            const RestoreMovieMarksChange& delta =
                restore_movie_marks_changes[recorded.first_change + change];
            expected[delta.offset] = delta.value;
        }
        OA_CHECK(grid == expected);
    }
    // A run is searched from its left end, wherever in it the point lies: the cell under that
    // end is found from the other end too.
    std::vector<uint8_t> bent = grid_of({10, 10, 10, 10, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 0, 0});
    OA_CHECK(restore_movie_marks(bent, 8, 4, 3, 0));
    OA_CHECK(bent == grid_of({1, 1, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}));
    // A grid shorter than its sides changes nothing.
    std::vector<uint8_t> grid = grid_of({1, 10, 1});
    grid.resize(31);
    OA_CHECK(!restore_movie_marks(grid, 8, 4, 1, 0));
    OA_CHECK(grid[1] == 10);
}

// ---- replay files and maps

DarienMap movie_map() {
    DarienMap map{};
    const char* names[] = {"Alpha", "Beta", "Gamma"};
    for (int32_t index = 0; index < 3; ++index) {
        Territory territory{};
        territory.terr_id = 101 + index;
        territory.name = names[index];
        map.territories.push_back(territory);
    }
    // Anchors in the border picture's own columns and rows.
    map.territories[0].fire_x = 100;
    map.territories[0].fire_y = 100;
    map.territories[1].fire_x = 700;
    map.territories[1].fire_y = 100;
    map.territories[2].fire_x = 492;
    map.territories[2].fire_y = 50;
    return map;
}

/// A picture of one colour.
IndexedPicture
flat_picture(int32_t width, int32_t height, uint8_t red, uint8_t green, uint8_t blue) {
    IndexedPicture picture{};
    picture.width = width;
    picture.height = height;
    picture.palette[0][0] = red;
    picture.palette[0][1] = green;
    picture.palette[0][2] = blue;
    picture.pixels.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
    return picture;
}

constexpr int32_t kPictureWidth = 984;
constexpr int32_t kPictureHeight = 638;

/// The territories over pictures twice the turn movie's map: the side
/// pictures one colour each, and borders of two inside regions split by
/// column 492, which the third territory's anchor lies on.
CrusadesData movie_data() {
    CrusadesData data{};
    data.map = movie_map();
    data.pictures.borders = flat_picture(kPictureWidth, kPictureHeight, 0, 0, 0);
    for (int32_t row = 0; row < kPictureHeight; ++row)
        for (int32_t column = 0; column < kPictureWidth; ++column)
            data.pictures.borders.pixels
                [static_cast<std::size_t>(row) * kPictureWidth + static_cast<std::size_t>(column)] =
                column == 492 ? 0 : 1;
    data.pictures.contested = flat_picture(kPictureWidth, kPictureHeight, 200, 0, 0);
    data.pictures.honor = flat_picture(kPictureWidth, kPictureHeight, 0, 200, 0);
    data.pictures.terror = flat_picture(kPictureWidth, kPictureHeight, 0, 0, 200);
    IndexedPicture shield = flat_picture(256, 256, 250, 250, 0);
    data.honor_shield = shield;
    shield.palette[0][0] = 10;
    data.terror_shield = shield;
    return data;
}

const uint16_t kContested = picture_colour16(200, 0, 0);
const uint16_t kHonor = picture_colour16(0, 200, 0);
const uint16_t kTerror = picture_colour16(0, 0, 200);

std::vector<uint8_t> bytes_of(std::string_view text) {
    return {text.begin(), text.end()};
}

void check_movie_file() {
    const DarienMap map = movie_map();
    // The first number is hexadecimal; a change at 0x12 runs the replay to
    // frame 0x13; a change at frame 0 ends the series.
    MovieScript script{};
    MovieFileRead read =
        read_movie_file(bytes_of("10 CHT\n12 102 T 0\n0 101 H 0\n"), map, true, &script);
    OA_CHECK(!read.more);
    OA_CHECK(script.first_frame == 16 && script.frame_count == 3);
    OA_CHECK(script.initial.size() == 3);
    OA_CHECK(script.initial[0] == Owner::contested && script.initial[1] == Owner::honor);
    OA_CHECK(script.initial[2] == Owner::terror);
    OA_CHECK(script.events.size() == 1);
    OA_CHECK((script.events[0] == MovieEvent{18, 102, Owner::terror}));
    // Without a change at frame 0 the series goes on in the next file,
    // whose letters change no owner and whose changes add to the first's.
    read = read_movie_file(bytes_of("10 CHT\n12 102 T 0\n"), map, true, &script);
    OA_CHECK(read.more);
    read = read_movie_file(bytes_of("20 TTT\n21 103 C 0\n0 0 C 0\n"), map, false, &script);
    OA_CHECK(!read.more);
    OA_CHECK(script.initial[0] == Owner::contested);
    OA_CHECK(script.events.size() == 2);
    OA_CHECK(script.first_frame == 16 && script.frame_count == 0x22 - 16);
    // A change of a territory the map lacks is dropped.
    read = read_movie_file(bytes_of("10 HHH\n11 999 T 0\n0 0 C 0\n"), map, true, &script);
    OA_CHECK(script.events.empty());
    // Any white space parts the fields, and a hexadecimal number may carry
    // its prefix.
    read = read_movie_file(
        bytes_of("0x10 CHT\r\n0X12\t102\v T\f0\r\n0 0 C 0\r\n"), map, true, &script
    );
    OA_CHECK(!read.more && script.first_frame == 16);
    OA_CHECK(script.events.size() == 1);
    OA_CHECK((script.events.front() == MovieEvent{18, 102, Owner::terror}));
    // A sign with no number after it is no frame: the file stops short.
    read = read_movie_file(bytes_of("10 CHT\n- 102 T 0\n0 0 C 0\n"), map, true, &script);
    OA_CHECK(read.more && script.events.empty());
    // A change without its last number stops the file short.
    read = read_movie_file(bytes_of("10 CHT\n12 102 T X\n0 0 C 0\n"), map, true, &script);
    OA_CHECK(read.more && script.events.empty());
    // A change without a territory number stops the file short.
    read = read_movie_file(bytes_of("10 CHT\n12 X 0 0\n0 0 C 0\n"), map, true, &script);
    OA_CHECK(read.more && script.events.empty());
    // A sign before a number is read with it.
    read = read_movie_file(bytes_of("+10 CHT\n0 0 C 0\n"), map, true, &script);
    OA_CHECK(script.first_frame == 16 && !read.more);
    // A series whose first frame is 0 holds no changes.
    read = read_movie_file(bytes_of("0 CHT\n12 102 T 0\n"), map, true, &script);
    OA_CHECK(!read.more && script.events.empty() && script.frame_count == 0);
    // A number ends at the first character that is not one of its digits:
    // the change stops short and the series goes on in the next file.
    read = read_movie_file(bytes_of("10 CHT\n12 10: T 0\n0 0 C 0\n"), map, true, &script);
    OA_CHECK(read.more && script.events.empty());
    // Reading ends at the file's end, whatever lies past it: a letter not
    // read leaves the last letter read standing, and a number not read
    // leaves the series going on.
    const std::vector<uint8_t> longer = bytes_of("10 CHT\n0");
    read = read_movie_file(std::span(longer).first(5), map, true, &script);
    OA_CHECK(script.initial[2] == Owner::honor);
    read = read_movie_file(std::span(longer).first(7), map, true, &script);
    OA_CHECK(read.more && script.initial[2] == Owner::terror);

    OA_CHECK(replay_address("7", 0) == "70.frd");
    OA_CHECK(replay_address("7", 1) == "71.frd");
    OA_CHECK(replay_address("", 2) == "2.frd");
    OA_CHECK(replay_download_line(1) == "Downloading Darien1...");
}

void check_playback() {
    MovieScript script{};
    script.first_frame = 0;
    script.frame_count = 4;
    script.initial = {Owner::contested, Owner::honor, Owner::terror};
    script.events = {{0, 101, Owner::honor}, {2, 102, Owner::terror}};
    MoviePlayback playback{};
    playback.load(script);
    playback.play();
    // Half a frame a tick while a thousandth of the length is less.
    playback.tick();
    OA_CHECK(playback.position() == 0.5);
    // The place runs on past the end; a player's own move does not.
    for (int tick = 0; tick < 9; ++tick)
        playback.tick();
    OA_CHECK(playback.frame() == 5 && playback.state() == MovieState::playing);
    playback.seek(99);
    OA_CHECK(playback.frame() == 4);
    playback.stop();
    OA_CHECK(playback.frame() == 0 && playback.state() == MovieState::stopped);
    // A later file's changes join without moving the place.
    playback.play();
    playback.tick();
    script.frame_count = 8;
    playback.extend(script);
    OA_CHECK(playback.position() == 0.5 && playback.frame_count() == 8);
    MovieScript long_movie{};
    long_movie.frame_count = 2000;
    MoviePlayback long_playback{};
    long_playback.load(long_movie);
    long_playback.play();
    long_playback.tick();
    OA_CHECK(long_playback.position() == 2.0);
    // An empty file leaves playback ready for a later file.
    MoviePlayback empty{};
    empty.load(MovieScript{});
    empty.play();
    empty.tick();
    OA_CHECK(empty.state() == MovieState::playing && empty.position() == 0.5);
    empty.seek(5);
    OA_CHECK(empty.position() == 0.0 && empty.frame() == 0);
    // A stopped movie stays stopped when paused, and neither moves.
    playback.load(script);
    playback.pause();
    OA_CHECK(playback.state() == MovieState::stopped);
    playback.tick();
    OA_CHECK(playback.position() == 0.0);
    playback.play();
    playback.pause();
    OA_CHECK(playback.state() == MovieState::paused);
    playback.tick();
    OA_CHECK(playback.position() == 0.0);
    OA_CHECK(movie_step(10.0) == 1.0f);
    OA_CHECK(movie_step(21.0) == 0.5f);
    OA_CHECK(movie_step(0.0) == 1.0f);
    OA_CHECK(movie_step(105.0) == 0.1f);
    OA_CHECK(movie_step(1000.0) == 0.1f);
}

void check_movie_map() {
    CrusadesData data = movie_data();
    for (Territory& territory : data.map.territories)
        territory.owner = Owner::honor;
    MovieMap map{};
    map.paint(data.map, data.pictures, 367, 240);
    OA_CHECK(map.width() == 367 && map.height() == 240);
    // Honor everywhere first.
    OA_CHECK(std::ranges::all_of(map.samples(), [](uint16_t s) { return s == kHonor; }));
    // A fill runs through the inside region of its anchor and no further.
    map.fill(1, Owner::terror);
    const auto at = [&](int32_t x, int32_t y) {
        return map.samples()[static_cast<std::size_t>(y) * 367 + static_cast<std::size_t>(x)];
    };
    OA_CHECK(at(366, 0) == kTerror && at(366, 239) == kTerror);
    OA_CHECK(at(100, 100) == kHonor);
    // An anchor on a border paints its own place only.
    map.fill(2, Owner::contested);
    OA_CHECK(at(183, 18) == kContested);
    OA_CHECK(at(183, 30) != kContested);
    // A second fill of a filled region fills it again.
    map.fill(1, Owner::honor);
    OA_CHECK(at(366, 0) == kHonor);
    // A shrunk picture averages each block of samples, five bits a channel.
    IndexedPicture stripes = flat_picture(4, 2, 0, 0, 0);
    stripes.palette[1][0] = 248;
    stripes.pixels = {0, 1, 0, 1, 0, 1, 0, 1};
    const std::vector<uint16_t> shrunk = shrink_movie_picture(stripes, 2, 1);
    OA_CHECK(shrunk.size() == 2 && shrunk[0] == (0x8000 | (15 << 10)));
    OA_CHECK(shrink_movie_picture(stripes, 2, 0).empty());
    for (const auto& [columns, rows] : {std::pair{0, 2}, {4, 0}}) {
        IndexedPicture empty_picture = stripes;
        empty_picture.width = columns;
        empty_picture.height = rows;
        OA_CHECK(std::ranges::all_of(shrink_movie_picture(empty_picture, 2, 1), [](uint16_t s) {
            return s == shown::dialogue_clear_sample;
        }));
    }
    IndexedPicture short_picture = stripes;
    short_picture.pixels.resize(7);
    OA_CHECK(std::ranges::all_of(shrink_movie_picture(short_picture, 2, 1), [](uint16_t s) {
        return s == shown::dialogue_clear_sample;
    }));
    // An anchor below the borders fills nothing.
    CrusadesData outside = movie_data();
    for (Territory& territory : outside.map.territories)
        territory.owner = Owner::honor;
    outside.map.territories[0].fire_y = kPictureHeight + 10;
    MovieMap below{};
    below.paint(outside.map, outside.pictures, 367, 240);
    below.fill(0, Owner::terror);
    OA_CHECK(std::ranges::all_of(below.samples(), [](uint16_t s) { return s == kHonor; }));
    // The same pictures painted at another size are shrunk again.
    MovieMap resized{};
    resized.paint(data.map, data.pictures, 367, 240);
    resized.paint(data.map, data.pictures, 367, 300);
    MovieMap fresh{};
    fresh.paint(data.map, data.pictures, 367, 300);
    OA_CHECK(std::ranges::equal(resized.samples(), fresh.samples()));
    // Other pictures at the same size are shrunk again too.
    CrusadesData other = movie_data();
    other.pictures.honor = flat_picture(kPictureWidth, kPictureHeight, 0, 100, 0);
    resized.paint(data.map, other.pictures, 367, 300);
    fresh.paint(data.map, other.pictures, 367, 300);
    OA_CHECK(std::ranges::equal(resized.samples(), fresh.samples()));
    OA_CHECK(resized.samples().front() == picture_colour16(0, 100, 0));
    // The veil keeps a corner more than its cells each way.
    const MovieVeil none = make_movie_veil(74, 80, 0, 0);
    OA_CHECK(none.columns == 0 && none.rows == 0 && none.grid.size() == 1);
    const MovieVeil one = make_movie_veil(74, 80, 1, 1);
    OA_CHECK(one.x == 74 && one.y == 80 && one.grid.size() == 4);
}

// ---- the screens

struct FakeDownload {
    std::vector<std::string> urls{};
    oa::boneyards::ServiceResult result{oa::boneyards::ServiceResult::pending};

    static oa::boneyards::ServiceResult
    fetch(void* user, const char* url, char* dest_path, std::size_t capacity) {
        auto& fake = *static_cast<FakeDownload*>(user);
        fake.urls.emplace_back(url);
        const std::string dest = "download.frd";
        if (capacity > dest.size())
            std::strcpy(dest_path, dest.c_str());
        return fake.result;
    }
};

oa::boneyards::BoneyardsService service_for(FakeDownload& fake) {
    oa::boneyards::BoneyardsService service{};
    service.user = &fake;
    service.fetch_file = &FakeDownload::fetch;
    return service;
}

std::filesystem::path
write_arrival(const std::filesystem::path& folder, const char* name, std::string_view body) {
    const std::filesystem::path arrived = folder / name;
    std::ofstream out(arrived, std::ios::binary);
    out << body;
    return arrived;
}

struct Place {
    const char* name{};
    Kind kind{};
    int32_t x{}, y{}, width{}, height{};
};

Widget panel_of(
    int32_t x, int32_t y, int32_t width, int32_t height, std::initializer_list<Place> controls
) {
    Widget panel;
    panel.x = x;
    panel.y = y;
    panel.width = width;
    panel.height = height;
    for (const Place& place : controls) {
        Widget control;
        control.kind = place.kind;
        control.name.text = place.name;
        control.x = place.x;
        control.y = place.y;
        control.width = place.width;
        control.height = place.height;
        control.texts.resize(1);
        panel.children.push_back(control);
    }
    return panel;
}

/// The turn movie's panel, as the installed one places its controls.
Widget turn_movie_panel() {
    return panel_of(
        0,
        0,
        640,
        480,
        {
            {"Okay", Kind::button, 535, 404, 60, 57},
            {"LargeMap0", Kind::static_widget, 74, 80, 256, 256},
            {"LargeMap2", Kind::static_widget, 74, 336, 256, 64},
            {"LargeMap3", Kind::static_widget, 330, 336, 256, 64},
            {"LargeMap1", Kind::static_widget, 330, 80, 256, 256},
            {"Text2", Kind::static_widget, 20, 107, 600, 36},
            {"Text1", Kind::static_widget, 20, 57, 600, 36},
            {"Text3", Kind::static_widget, 20, 203, 600, 36},
        }
    );
}

/// The replay viewer's panel, as the installed one places its controls.
Widget viewer_panel() {
    return panel_of(
        10,
        10,
        486,
        415,
        {
            {"Ok", Kind::button, 415, 362, 38, 53},
            {"Cancel", Kind::button, 53, 362, 38, 53},
            {"Message", Kind::static_widget, 70, 313, 365, 20},
            {"Play", Kind::button, 111, 345, 35, 32},
            {"Pause", Kind::button, 154, 345, 35, 32},
            {"Stop", Kind::button, 197, 345, 35, 32},
            {"MovieSlider", Kind::slider, 240, 351, 160, 24},
            {"LargeMap0", Kind::static_widget, 69, 63, 256, 128},
            {"LargeMap2", Kind::static_widget, 69, 191, 256, 128},
            {"LargeMap1", Kind::static_widget, 325, 63, 128, 128},
            {"LargeMap3", Kind::static_widget, 325, 191, 128, 128},
        }
    );
}

Widget& control(Widget& panel, std::string_view name) {
    for (auto& child : panel.children)
        if (child.name.text == name)
            return child;
    OA_CHECK(false);
    return panel;
}

std::string caption(Widget& panel, std::string_view name) {
    const Widget& found = control(panel, name);
    return found.texts.empty() ? std::string{} : found.texts.at(0).text.text;
}

const shown::DialoguePicture*
picture_at(const MovieDialogues& dialogues, std::string_view control) {
    for (const auto& picture : dialogues.pictures())
        if (picture.control == control)
            return &picture;
    return nullptr;
}

uint16_t sample_of(const shown::DialoguePicture& picture, int32_t x, int32_t y) {
    return picture.samples
        [static_cast<std::size_t>(y) * static_cast<std::size_t>(picture.width) +
         static_cast<std::size_t>(x)];
}

uint8_t alpha_of(const shown::DialoguePicture& picture, int32_t x, int32_t y) {
    return picture.alpha
        [static_cast<std::size_t>(y) * static_cast<std::size_t>(picture.width) +
         static_cast<std::size_t>(x)];
}

/// The sample of the viewer's map at one of its columns, in row 37.
uint16_t viewer_sample(const MovieDialogues& dialogues, int32_t x) {
    constexpr int32_t split = 256, row = 37;
    const auto* piece = picture_at(dialogues, x < split ? "LargeMap0" : "LargeMap1");
    OA_CHECK(piece != nullptr);
    return piece == nullptr ? uint16_t{0} : sample_of(*piece, x < split ? x : x - split, row);
}

/// Columns of the viewer's map inside the first and second territories, and on the border
/// between them.
constexpr int32_t kLeftLand = 37, kRightLand = 356, kBorder = 492 * 367 / kPictureWidth;

/// Pumps the screens a tenth of a second at a time, a step of 1 each,
/// until the frame drawn last is the one at `elapsed`.
struct Clock {
    uint64_t ms{1000};
    int32_t drawn{-1};

    void start(MovieDialogues& dialogues) {
        dialogues.pump(ms);
        drawn = -1;
    }

    void
    to(MovieDialogues& dialogues, Widget& panel, const oa::AssetStore& files, int32_t elapsed) {
        while (drawn < elapsed) {
            ms += 100;
            dialogues.pump(ms);
            dialogues.refresh(panel, files);
            ++drawn;
        }
    }
};

void check_replay(const oa::AssetStore& files) {
    const std::filesystem::path folder = oa::test::make_scratch_directory("oa-movies-test-replay");
    CrusadesData data = movie_data();
    data.map.darien_id = "7";

    // War 7 asks for 70.frd, then 71.frd when file 0 asks for more; file 1
    // failing leaves file 0 playing to its end.
    FakeDownload fake{};
    oa::boneyards::BoneyardsService service = service_for(fake);
    MovieDialogues dialogues;
    dialogues.bind(&service);
    OA_CHECK(dialogues.open_replay(data));
    OA_CHECK(dialogues.screen() == "bymovieviewerdialogue");
    OA_CHECK((fake.urls == std::vector<std::string>{"70.frd"}));
    Widget panel = viewer_panel();
    // A message line with no caption yet is given one.
    control(panel, "Message").texts.clear();
    dialogues.opened(panel, files);
    OA_CHECK(caption(panel, "Message") == "Downloading Darien0...");
    const auto* bar = picture_at(dialogues, "Message");
    const bool complete = bar && bar->width == 368 && bar->height == 22 &&
                          bar->samples.size() == 368 * 22 && bar->alpha.size() == 368 * 22;
    OA_CHECK(complete);
    if (complete) {
        OA_CHECK(!bar->under && bar->x == -1 && bar->y == 0);
        OA_CHECK(sample_of(*bar, 0, 0) == 0xb148 && alpha_of(*bar, 0, 0) == 255);
        OA_CHECK(sample_of(*bar, 1, 1) == 0x8000 && alpha_of(*bar, 1, 1) == 128);
    }
    const auto first = write_arrival(folder, "first.frd", "10 CHT\n12 101 H 0\n12 102 T 0\n");
    dialogues.on_file_arrived("70.frd", first.string().c_str(), 0);
    OA_CHECK((fake.urls == std::vector<std::string>{"70.frd", "71.frd"}));
    // A file the screen is not waiting for is left alone.
    dialogues.on_file_arrived("70.frd", first.string().c_str(), 0);
    OA_CHECK(fake.urls.size() == 2);
    OA_CHECK(dialogues.refresh(panel, files));
    OA_CHECK(caption(panel, "Message") == "Downloading Darien1...");
    OA_CHECK(picture_at(dialogues, "Message") != nullptr);
    dialogues.on_file_arrived("71.frd", "", oa::boneyards::kFetchFailed);
    OA_CHECK(dialogues.take_notice().text == kMovieDownloadFailed);
    OA_CHECK(dialogues.refresh(panel, files));
    OA_CHECK(caption(panel, "Message") == kMovieDownloadFailed);
    OA_CHECK(picture_at(dialogues, "Message") == nullptr);
    // The viewer's map is 367 by 240, cut into the panel's four pieces.
    OA_CHECK(dialogues.pictures().size() == 4);
    const shown::DialoguePicture* second = picture_at(dialogues, "LargeMap1");
    const shown::DialoguePicture* fourth = picture_at(dialogues, "LargeMap3");
    OA_CHECK(second != nullptr && fourth != nullptr);
    if (second == nullptr || fourth == nullptr)
        return;
    OA_CHECK(sample_of(*second, 110, 0) != shown::dialogue_clear_sample);
    OA_CHECK(sample_of(*second, 111, 0) == shown::dialogue_clear_sample);
    OA_CHECK(sample_of(*fourth, 110, 111) != shown::dialogue_clear_sample);
    OA_CHECK(sample_of(*fourth, 110, 112) == shown::dialogue_clear_sample);
    // The starting owners: the first territory's region contested.
    const shown::DialoguePicture* top_left = picture_at(dialogues, "LargeMap0");
    OA_CHECK(top_left != nullptr && sample_of(*top_left, 37, 37) == kContested);
    OA_CHECK(sample_of(*second, 100, 37) == kHonor);
    Clock clock{};
    clock.start(dialogues);
    // Each change shows once the replay passes its frame, and not before;
    // the first territory's too.
    for (int32_t elapsed = 0; elapsed <= 8; ++elapsed) {
        clock.to(dialogues, panel, files, elapsed);
        if (dialogues.scroll().position < 2)
            OA_CHECK(sample_of(*picture_at(dialogues, "LargeMap1"), 100, 37) == kHonor);
    }
    OA_CHECK(dialogues.scroll().position == 3 && dialogues.scroll().last == 3);
    OA_CHECK(dialogues.pictures().size() == 4);
    second = picture_at(dialogues, "LargeMap1");
    OA_CHECK(second != nullptr && sample_of(*second, 100, 37) == kTerror);
    OA_CHECK(sample_of(*picture_at(dialogues, "LargeMap0"), 37, 37) == kHonor);
    // No sample of the viewer is a marker's white.
    for (const auto& picture : dialogues.pictures())
        OA_CHECK(std::ranges::none_of(picture.samples, [](uint16_t s) { return s == 0xffff; }));
    // Stop goes back to the starting owners; the slider shows any frame.
    dialogues.press(panel, "Stop");
    OA_CHECK(dialogues.scroll().position == 0);
    OA_CHECK(sample_of(*picture_at(dialogues, "LargeMap1"), 100, 37) == kHonor);
    OA_CHECK(sample_of(*picture_at(dialogues, "LargeMap0"), 37, 37) == kContested);
    dialogues.scroll_to(2);
    OA_CHECK(sample_of(*picture_at(dialogues, "LargeMap1"), 100, 37) == kHonor);
    dialogues.scroll_to(3);
    OA_CHECK(sample_of(*picture_at(dialogues, "LargeMap1"), 100, 37) == kTerror);
    OA_CHECK(!dialogues.map_wanted());
    dialogues.press(panel, "Ok");
    OA_CHECK(dialogues.screen().empty() && dialogues.pictures().empty());
    // Ok asks once for the Crusades' map.
    OA_CHECK(dialogues.map_wanted() && !dialogues.map_wanted() && !dialogues.war_room_wanted());

    // A download that ends after its screen closed, or one with no address,
    // is left alone.
    {
        MovieDialogues late;
        late.bind(&service);
        OA_CHECK(late.open_replay(data));
        late.on_file_arrived(nullptr, first.string().c_str(), 0);
        OA_CHECK(late.take_notice().text.empty() && late.pictures().empty());
        const std::string waiting = fake.urls.back();
        late.dismiss();
        late.on_file_arrived(waiting.c_str(), "", oa::boneyards::kFetchFailed);
        OA_CHECK(late.take_notice().text.empty());
    }

    // A piece of no height holds no picture.
    {
        MovieDialogues flat;
        flat.bind(&service);
        OA_CHECK(flat.open_replay(data));
        Widget flat_panel = viewer_panel();
        control(flat_panel, "LargeMap3").height = 0;
        flat.opened(flat_panel, files);
        flat.on_file_arrived(fake.urls.back().c_str(), first.string().c_str(), 0);
        OA_CHECK(flat.pictures().size() == 4);
        OA_CHECK(picture_at(flat, "Message") != nullptr);
        OA_CHECK(picture_at(flat, "LargeMap3") == nullptr);
    }

    // A screen with no service, or one that cannot download, says so.
    for (const bool any_service : {false, true}) {
        oa::boneyards::BoneyardsService none{};
        MovieDialogues unserved;
        unserved.bind(any_service ? &none : nullptr);
        OA_CHECK(unserved.open_replay(data));
        OA_CHECK(unserved.take_notice().text == "No replay is available for this war.");
    }

    // A download that cannot start says so at once.
    fake.result = oa::boneyards::ServiceResult::failed;
    OA_CHECK(dialogues.open_replay(data));
    OA_CHECK(dialogues.take_notice().text == "No replay is available for this war.");
    OA_CHECK(!dialogues.open_replay(CrusadesData{}));

    // A replay of a war that ended opens the end of war on its first frame.
    fake.result = oa::boneyards::ServiceResult::pending;
    data.map.war_over = true;
    OA_CHECK(dialogues.open_replay(data));
    Clock over{};
    over.start(dialogues);
    over.to(dialogues, panel, files, 0);
    OA_CHECK(dialogues.screen() == "bymetamovie");
    std::filesystem::remove_all(folder);
}

/// A war's replay with its viewer open and its panel loaded.
struct Viewer {
    FakeDownload fake{};
    oa::boneyards::BoneyardsService service{service_for(fake)};
    MovieDialogues dialogues{};
    Widget panel{viewer_panel()};
    Clock clock{};
    const oa::AssetStore& files;
    std::filesystem::path folder{oa::test::make_scratch_directory("oa-movies-test-viewer")};

    Viewer(const oa::AssetStore& store, const CrusadesData& data) : files(store) {
        dialogues.bind(&service);
        OA_CHECK(dialogues.open_replay(data));
        control(panel, "Cancel").state = 2; // raised, as in the game's own panel
        dialogues.opened(panel, files);
    }

    ~Viewer() { std::filesystem::remove_all(folder); }

    /// Hands over the file the viewer waits for.
    void arrive(std::string_view body) {
        const auto file = write_arrival(folder, "film.frd", body);
        dialogues.on_file_arrived(fake.urls.back().c_str(), file.string().c_str(), 0);
        dialogues.refresh(panel, files);
        clock.start(dialogues);
    }
};

/// Stop and the slider fill only the lands that change hands, in the map's order. The
/// border two lands share shows the one filled last, so it can differ from a map painted anew.
void check_refill(const oa::AssetStore& files) {
    CrusadesData data = movie_data();
    data.map.darien_id = "7";
    Viewer viewer(files, data);
    auto& film = viewer.dialogues;
    // Left contested and right Honor's; right falls to Terror, then left to Honor.
    viewer.arrive("10 CHC\n11 102 T 0\n13 101 H 0\n0\n");
    OA_CHECK(viewer_sample(film, kLeftLand) == kContested);
    OA_CHECK(viewer_sample(film, kBorder) == kContested);
    viewer.clock.to(film, viewer.panel, files, 8);
    OA_CHECK(viewer_sample(film, kRightLand) == kTerror);
    OA_CHECK(viewer_sample(film, kBorder) == kHonor);
    // Back to the start both lands are filled again, the right one last.
    film.press(viewer.panel, "Stop");
    OA_CHECK(viewer_sample(film, kLeftLand) == kContested);
    OA_CHECK(viewer_sample(film, kRightLand) == kHonor);
    OA_CHECK(viewer_sample(film, kBorder) == kHonor);
    // A move that changes the right land alone leaves the left one as it is.
    film.scroll_to(2);
    OA_CHECK(viewer_sample(film, kLeftLand) == kContested);
    OA_CHECK(viewer_sample(film, kBorder) == kTerror);
    // To the end only the left land changes, and the border goes with it.
    film.scroll_to(4);
    OA_CHECK(viewer_sample(film, kRightLand) == kTerror);
    OA_CHECK(viewer_sample(film, kBorder) == kHonor);
}

/// A film runs on past its end, so the changes a late file brings for frames gone by show
/// only when the player moves the slider.
void check_late_file(const oa::AssetStore& files) {
    CrusadesData data = movie_data();
    data.map.darien_id = "7";
    Viewer viewer(files, data);
    auto& film = viewer.dialogues;
    viewer.arrive("10 CHC\n11 101 H 0\n");
    viewer.clock.to(film, viewer.panel, files, 19);
    // Two frames long, and twenty steps of half a frame gone.
    OA_CHECK(film.scroll().last == 2 && film.scroll().position == 2);
    viewer.arrive("12 CHC\n14 102 T 0\n2f 101 T 0\n0\n");
    OA_CHECK(film.scroll().last == 32 && film.scroll().position == 10);
    viewer.clock.to(film, viewer.panel, files, 9);
    OA_CHECK(film.scroll().position == 15);
    OA_CHECK(viewer_sample(film, kRightLand) == kHonor);
    film.scroll_to(16);
    OA_CHECK(viewer_sample(film, kRightLand) == kTerror);
}

/// Cancel shows only around a war's end. Escape presses it out of sight too, and the player
/// goes to the War Room, not to the map.
void check_leaving(const oa::AssetStore& files) {
    CrusadesData data = movie_data();
    data.map.darien_id = "7";
    for (const bool begun : {false, true}) {
        data.map.war_begun = begun;
        Viewer viewer(files, data);
        viewer.arrive("1 CHT\n9 103 T 0\n");
        const Widget& cancel = control(viewer.panel, "Cancel");
        OA_CHECK((cancel.width > 0) == begun);
        OA_CHECK(cancel.state != 0);
        viewer.dialogues.press(viewer.panel, "Cancel");
        OA_CHECK(viewer.dialogues.screen().empty());
        OA_CHECK(!viewer.dialogues.map_wanted() && viewer.dialogues.war_room_wanted());
    }
}

/// A land whose owner the film does not tell starts with the owner the game is installed
/// with, not today's.
void check_installed_owners(const oa::AssetStore& files) {
    CrusadesData data = movie_data();
    data.map.darien_id = "7";
    for (Territory& territory : data.map.territories)
        territory.owner = Owner::honor;
    data.opening_owners = "TCH";
    Viewer viewer(files, data);
    viewer.arrive("1 ???\n9 103 T 0\n");
    OA_CHECK(viewer_sample(viewer.dialogues, kLeftLand) == kTerror);
    OA_CHECK(viewer_sample(viewer.dialogues, kRightLand) == kContested);
}

/// The place in the panel of a territory's anchor on the turn movie's map.
std::pair<int32_t, int32_t> turn_place(int32_t fire_x, int32_t fire_y) {
    return {74 + fire_x * 492 / kPictureWidth, 80 + fire_y * 319 / kPictureHeight};
}

const RecordedQuad&
recorded_quad(std::span<const RecordedQuad> quads, uint32_t case_index, std::size_t nth) {
    std::size_t seen = 0;
    for (const RecordedQuad& quad : quads)
        if (quad.case_index == case_index && seen++ == nth)
            return quad;
    OA_CHECK(false);
    return quads.front();
}

template <typename Case>
uint32_t case_named(std::span<const Case> cases, std::string_view name) {
    for (std::size_t index = 0; index < cases.size(); ++index)
        if (name == cases[index].name)
            return static_cast<uint32_t>(index);
    OA_CHECK(false);
    return 0;
}

void check_turn_movie(const oa::AssetStore& files) {
    CrusadesData data = movie_data();
    // Borders all around, so a territory's fill is its anchor alone, and
    // territories of the movie's own opening lists and groups.
    std::ranges::fill(data.pictures.borders.pixels, uint8_t{0});
    data.map.territories.clear();
    const int32_t ids[] = {4500, 4262, 4312, 4374, 4362, 4132, 4350, 4097};
    for (std::size_t index = 0; index < std::size(ids); ++index) {
        Territory territory{};
        territory.terr_id = ids[index];
        territory.fire_x = 200 + 100 * static_cast<int32_t>(index);
        territory.fire_y = 200;
        data.map.territories.push_back(territory);
    }
    std::ranges::sort(data.map.territories, {}, &Territory::terr_id);
    const auto place_of = [&](int32_t terr_id) {
        const Territory& t =
            data.map.territories[static_cast<std::size_t>(find_territory(data.map, terr_id))];
        return turn_place(t.fire_x, t.fire_y);
    };

    MovieDialogues dialogues;
    OA_CHECK(dialogues.open_turn_movie(data));
    OA_CHECK(dialogues.screen() == "bymetamovie");
    Widget panel = turn_movie_panel();
    dialogues.opened(panel, files);
    // The movie draws itself; its Okay button is never drawn.
    OA_CHECK(control(panel, "Okay").frames.empty());
    Clock clock{};
    clock.start(dialogues);

    // Peace: the screen is black and the first box covers the first line
    // at the recorded case's opacity.
    clock.to(dialogues, panel, files, 10);
    OA_CHECK(dialogues.pictures().size() == 2);
    const shown::DialoguePicture* under = &dialogues.pictures()[0];
    const shown::DialoguePicture* over = &dialogues.pictures()[1];
    OA_CHECK(under->under && !over->under);
    OA_CHECK(under->width == 640 && under->height == 480);
    OA_CHECK(alpha_of(*under, 600, 20) == 255 && (sample_of(*under, 600, 20) & 0x7fff) == 0);
    const uint32_t first_box =
        case_named<DrawMovieShieldsCase>(draw_movie_shields_cases, "the turn movie's first box");
    const uint32_t box_opacity = recorded_quad(kRecordedShieldQuads, first_box, 0).colour[0] >> 24;
    OA_CHECK(alpha_of(*over, 100, 200) == box_opacity);
    OA_CHECK((sample_of(*over, 100, 200) & 0x7fff) == 0);
    // The box covers the rows whose middles lie above its bottom edge.
    const float box_bottom = as_float(recorded_quad(kRecordedShieldQuads, first_box, 0).y[2]);
    const auto past_box = static_cast<int32_t>(std::ceil(box_bottom - 0.5f));
    OA_CHECK(alpha_of(*over, 100, past_box - 1) == box_opacity);
    OA_CHECK(alpha_of(*over, 100, past_box) == 0);
    // And the columns whose middles lie left of its right edge.
    const float box_right = as_float(recorded_quad(kRecordedShieldQuads, first_box, 0).x[1]);
    const auto right_of_box = static_cast<int32_t>(std::ceil(box_right - 0.5f));
    OA_CHECK(alpha_of(*over, right_of_box - 1, 200) == box_opacity);
    OA_CHECK(alpha_of(*over, right_of_box, 200) == 0);
    // Each line at its own place and size, with its own time.
    OA_CHECK(caption(panel, "Text1") == "Peace");
    OA_CHECK(control(panel, "Text1").x == 20 && control(panel, "Text1").y == 187);
    OA_CHECK(caption(panel, "Text2").empty());
    clock.to(dialogues, panel, files, 50);
    OA_CHECK(caption(panel, "Text2") == "Not Today");
    OA_CHECK(control(panel, "Text2").x == 40 && control(panel, "Text2").y == 18);
    OA_CHECK(control(panel, "Text2").width == 600);
    clock.to(dialogues, panel, files, 69);
    OA_CHECK(control(panel, "Text1").y == 187);
    clock.to(dialogues, panel, files, 90);
    OA_CHECK(control(panel, "Text1").y > 187);
    clock.to(dialogues, panel, files, 130);
    OA_CHECK(caption(panel, "Text1").empty());
    OA_CHECK(caption(panel, "Text3") == "Not in Darien");

    // The veil lifts: inside the map, its cell darkens the map as the
    // recorded case's inside corners do.
    clock.to(dialogues, panel, files, 200);
    under = &dialogues.pictures()[0];
    const uint32_t veil_case =
        case_named<DrawMovieVeilCase>(draw_movie_veil_cases, "the turn movie's veil at 200");
    const uint32_t veil_opacity = recorded_quad(kRecordedVeilQuads, veil_case, 4).colour[0] >> 24;
    const int32_t green = (kHonor >> 5) & 31;
    const int32_t veiled = green * static_cast<int32_t>(255 - veil_opacity) / 255;
    OA_CHECK(sample_of(*under, 162, 168) == (0x8000 | (veiled << 5)));
    OA_CHECK(alpha_of(*under, 162, 168) == 255);

    // Clear: the opening owners from the movie's own lists.
    clock.to(dialogues, panel, files, 300);
    under = &dialogues.pictures()[0];
    const auto map_sample = [&](int32_t terr_id) {
        const auto [x, y] = place_of(terr_id);
        return sample_of(dialogues.pictures()[0], x, y);
    };
    OA_CHECK(map_sample(4500) == kHonor);
    OA_CHECK(map_sample(4097) == kHonor);
    OA_CHECK(map_sample(4262) == kTerror);
    OA_CHECK(map_sample(4312) == kContested);
    OA_CHECK(map_sample(4374) == kHonor);
    // The map is 492 by 319: its last column and row, then none.
    OA_CHECK((sample_of(*under, 565, 300) >> 5 & 31) != 0);
    OA_CHECK((sample_of(*under, 566, 300) & 0x7fff) == 0);
    OA_CHECK((sample_of(*under, 300, 398) >> 5 & 31) != 0);
    OA_CHECK((sample_of(*under, 300, 399) & 0x7fff) == 0);

    // The first flash: the left edge at the recorded case's colour,
    // fading to nothing at its width.
    clock.to(dialogues, panel, files, 381);
    over = &dialogues.pictures()[1];
    const uint32_t struck = case_named<DrawMovieFlashCase>(draw_movie_flash_cases, "struck");
    const RecordedQuad& left_edge = recorded_quad(kRecordedFlashQuads, struck, 1);
    const float edge = static_cast<float>(left_edge.colour[0] >> 24);
    const float reach = as_float(left_edge.x[1]);
    const int32_t flash_opacity = static_cast<int32_t>(edge * (reach - 0.5f) / reach + 0.5f);
    OA_CHECK(alpha_of(*over, 0, 240) == flash_opacity);
    OA_CHECK(sample_of(*over, 0, 240) == 0xfc00);
    OA_CHECK(alpha_of(*over, 30, 240) == 0);

    // All four times of groups: the first group's Terror, the second's
    // Contested turned Terror by the third, and the last group's Contested.
    clock.to(dialogues, panel, files, 560);
    OA_CHECK(map_sample(4374) == kTerror);
    OA_CHECK(map_sample(4362) == kTerror);
    OA_CHECK(map_sample(4132) == kContested);
    OA_CHECK(map_sample(4500) == kHonor);
    OA_CHECK(map_sample(4350) == kTerror);
    OA_CHECK(map_sample(4312) == kTerror);
    OA_CHECK(map_sample(4097) == kContested);

    // The movie closes itself at 731.
    clock.to(dialogues, panel, files, 730);
    OA_CHECK(dialogues.screen() == "bymetamovie");
    OA_CHECK(caption(panel, "Text2") == "Darien Crusades");
    clock.to(dialogues, panel, files, 731);
    OA_CHECK(dialogues.screen().empty() && dialogues.pictures().empty());
    OA_CHECK(!dialogues.open_turn_movie(CrusadesData{}));

    // A map piece past the screen's right edge draws nothing past it.
    MovieDialogues past_edge;
    OA_CHECK(past_edge.open_turn_movie(data));
    Widget edge_panel = turn_movie_panel();
    control(edge_panel, "LargeMap1").x = 600;
    control(edge_panel, "LargeMap3").y = 450;
    past_edge.opened(edge_panel, files);
    Clock edge_clock{};
    edge_clock.start(past_edge);
    edge_clock.to(past_edge, edge_panel, files, 300);
    for (int32_t row = 81; row < 337; row += 17)
        OA_CHECK((sample_of(past_edge.pictures()[0], 5, row) & 0x7fff) == 0);
    // Okay closes the movie before its end.
    past_edge.press(edge_panel, "Okay");
    OA_CHECK(past_edge.screen().empty());
}

/// Each new caption of the three labels, in the order they appear.
std::vector<std::string> run_end_of_war(
    MovieDialogues& dialogues, Widget& panel, const oa::AssetStore& files, int32_t until
) {
    std::vector<std::string> seen;
    std::array<std::string, 3> last{};
    Clock clock{};
    clock.start(dialogues);
    for (int32_t elapsed = 0; elapsed <= until && dialogues.screen() == "bymetamovie"; ++elapsed) {
        clock.to(dialogues, panel, files, elapsed);
        for (std::size_t index = 0; index < 3; ++index) {
            const std::string name = "Text" + std::to_string(index + 1);
            const std::string now = dialogues.screen() == "bymetamovie" ? caption(panel, name) : "";
            if (!now.empty() && now != last[index])
                seen.push_back(name + " " + now);
            last[index] = now;
        }
    }
    return seen;
}

void check_end_of_war(const oa::AssetStore& files) {
    CrusadesData data = movie_data();
    data.map.darien_id = "7";
    FakeDownload fake{};
    oa::boneyards::BoneyardsService service = service_for(fake);
    MovieDialogues dialogues;
    dialogues.bind(&service);
    OA_CHECK(!dialogues.open_end_of_war(data));

    // Honor won: the lines in the order and places of the screen's script.
    data.map.war_over = true;
    data.map.honor_won = true;
    OA_CHECK(dialogues.open_end_of_war(data));
    OA_CHECK(dialogues.screen() == "bymetamovie");
    Widget panel = turn_movie_panel();
    dialogues.opened(panel, files);
    const std::vector<std::string> honor = run_end_of_war(dialogues, panel, files, 344);
    OA_CHECK(
        (honor == std::vector<std::string>{
                      "Text1 Silence",
                      "Text1 The War is Over",
                      "Text2 The Council of Terror",
                      "Text3 Has been Crushed!",
                      "Text2 The Order of Honor",
                      "Text3 Reigns Supreme"
                  })
    );
    // In the original game "The Order of Honor" and "Reigns Supreme" start at their script's 40
    // and 120. Lines of the first label stand in its middle.
    OA_CHECK(control(panel, "Text1").texts.at(0).alignment == 0);
    OA_CHECK(control(panel, "Text2").x == 40 && control(panel, "Text3").x == 120);
    OA_CHECK(control(panel, "Text2").texts.at(0).alignment == 1);
    OA_CHECK(control(panel, "Text3").texts.at(0).alignment == 1);
    // The end of war has no map: nothing under the lines but the black.
    const shown::DialoguePicture& under = dialogues.pictures()[0];
    OA_CHECK(std::ranges::all_of(under.samples, [](uint16_t s) {
        return (s & 0x7fff) == 0 || s == shown::dialogue_clear_sample;
    }));

    // The shields: the Terror shield at the opacity its change gives it.
    {
        MovieDialogues shields;
        OA_CHECK(shields.open_end_of_war(data));
        Widget shield_panel = turn_movie_panel();
        shields.opened(shield_panel, files);
        Clock clock{};
        clock.start(shields);
        clock.to(shields, shield_panel, files, 200);
        const shown::DialoguePicture& over = shields.pictures()[1];
        // Its second piece, right of the Honor shield fading in over it. A
        // shield's colour sets the low four bits of its opacity's byte.
        OA_CHECK(alpha_of(over, 420, 200) == (((150u << 24) | 0x0fffffffu) >> 24));
        OA_CHECK(sample_of(over, 420, 200) == picture_colour16(10, 250, 0));
        OA_CHECK(alpha_of(over, 430, 200) == 0);
        // Each change moves its own shield only: the Honor shield's change
        // leaves the Terror shield's piece where it was.
        clock.to(shields, shield_panel, files, 220);
        OA_CHECK(alpha_of(shields.pictures()[1], 420, 200) != 0);
    }

    // A shield picture smaller than its pieces shows nothing past its edge.
    {
        CrusadesData small = data;
        small.honor_shield = flat_picture(100, 100, 250, 250, 0);
        small.terror_shield = flat_picture(100, 100, 10, 250, 0);
        MovieDialogues shields;
        OA_CHECK(shields.open_end_of_war(small));
        Widget shield_panel = turn_movie_panel();
        shields.opened(shield_panel, files);
        Clock clock{};
        clock.start(shields);
        clock.to(shields, shield_panel, files, 200);
        OA_CHECK(alpha_of(shields.pictures()[1], 300, 220) != 0);
        OA_CHECK(alpha_of(shields.pictures()[1], 385, 240) == 0);
    }

    // The end of war shows nothing of the screen before it, and has no
    // field to type in.
    {
        MovieDialogues earlier;
        OA_CHECK(earlier.open_turn_movie(data));
        Widget turn_panel = turn_movie_panel();
        earlier.opened(turn_panel, files);
        Clock clock{};
        clock.start(earlier);
        clock.to(earlier, turn_panel, files, 10);
        OA_CHECK(!earlier.pictures().empty());
        OA_CHECK(earlier.open_end_of_war(data));
        OA_CHECK(earlier.pictures().empty());
        OA_CHECK(earlier.text_limit("Text1") == 0);
    }

    // Neither Okay nor Escape cuts the screen short, and the pointer stays out of sight.
    dialogues.press(panel, "Okay");
    dialogues.dismiss();
    OA_CHECK(dialogues.screen() == "bymetamovie" && dialogues.pointer_hidden());
    OA_CHECK(dialogues.backdrop().file.empty());

    // At its end the screen opens the war's replay, over a picture of its own.
    run_end_of_war(dialogues, panel, files, 400);
    OA_CHECK(dialogues.screen() == "bymovieviewerdialogue" && !dialogues.pointer_hidden());
    OA_CHECK(
        (dialogues.backdrop() == shown::DialogueIcon{"BYFakeMetaMapBG.GAF", "BYFakeMetaMapBG", 0})
    );
    OA_CHECK((fake.urls == std::vector<std::string>{"70.frd"}));

    // Ok does nothing until the next war has begun.
    {
        const auto folder = oa::test::make_scratch_directory("oa-movies-test-war");
        const auto film = write_arrival(folder, "film.frd", "1 CHT\n9 103 T 0\n0 103 T 0\n");
        Widget viewer = viewer_panel();
        dialogues.opened(viewer, files);
        dialogues.on_file_arrived("70.frd", film.string().c_str(), 0);
        dialogues.refresh(viewer, files);
        dialogues.press(viewer, "Ok");
        OA_CHECK(dialogues.screen() == "bymovieviewerdialogue" && !dialogues.map_wanted());
        data.map.war_begun = true;
        dialogues.follow_war(data.map);
        dialogues.press(viewer, "Ok");
        OA_CHECK(dialogues.screen().empty() && dialogues.map_wanted());
        std::filesystem::remove_all(folder);
    }

    // Terror won; a war with no address can be left after its last line.
    data.map.honor_won = data.map.war_begun = false;
    data.map.darien_id.clear();
    OA_CHECK(dialogues.open_end_of_war(data));
    dialogues.opened(panel, files);
    const std::vector<std::string> terror = run_end_of_war(dialogues, panel, files, 400);
    OA_CHECK(
        (terror == std::vector<std::string>{
                       "Text1 Silence",
                       "Text1 The War is Over",
                       "Text2 The Order of Honor",
                       "Text3 Lies in Ruins!",
                       "Text2 The Council of Terror",
                       "Text3 Reigns Supreme"
                   })
    );
    OA_CHECK(dialogues.screen() == "bymovieviewerdialogue");
    Widget viewer = viewer_panel();
    dialogues.opened(viewer, files);
    OA_CHECK(caption(viewer, "Message") == "No replay is available for this war.");
    dialogues.press(viewer, "Ok");
    OA_CHECK(dialogues.screen().empty() && dialogues.map_wanted());
    OA_CHECK(fake.urls.size() == 1);
}

// ---- the installed panels

Widget installed_panel(const oa::AssetStore& store, const char* file) {
    const auto data = store.read(file);
    const auto decoded = oa::formats::gui::parse(std::string(data.bytes.begin(), data.bytes.end()));
    OA_CHECK(decoded.ok() && decoded.value->roots.size() == 1);
    if (!decoded.ok() || decoded.value->roots.empty())
        return Widget{};
    return decoded.value->roots.at(0);
}

int check_installed() {
    const auto folder = oa::test::require_kingdoms_game_directory("the movie screens' panels");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const CrusadesData data = movie_data();

    // The replay viewer's four pieces hold the 367 by 240 map.
    {
        CrusadesData named = data;
        named.map.darien_id = "7";
        FakeDownload fake{};
        oa::boneyards::BoneyardsService service = service_for(fake);
        MovieDialogues dialogues;
        dialogues.bind(&service);
        OA_CHECK(dialogues.open_replay(named));
        Widget panel = installed_panel(store, "guis/bymovieviewerdialogue.gui");
        dialogues.opened(panel, store);
        const std::filesystem::path scratch =
            oa::test::make_scratch_directory("oa-movies-test-installed");
        const auto file = write_arrival(scratch, "first.frd", "10 CHT\n12 102 T 0\n0 0 C 0\n");
        dialogues.on_file_arrived("70.frd", file.string().c_str(), 0);
        OA_CHECK(dialogues.pictures().size() == 4);
        const shown::DialoguePicture* second = picture_at(dialogues, "LargeMap1");
        const shown::DialoguePicture* fourth = picture_at(dialogues, "LargeMap3");
        OA_CHECK(second != nullptr && fourth != nullptr);
        if (second != nullptr && fourth != nullptr) {
            OA_CHECK(second->width == 128 && second->height == 128);
            OA_CHECK(sample_of(*second, 110, 0) != shown::dialogue_clear_sample);
            OA_CHECK(sample_of(*second, 111, 0) == shown::dialogue_clear_sample);
            OA_CHECK(sample_of(*fourth, 110, 111) != shown::dialogue_clear_sample);
            OA_CHECK(sample_of(*fourth, 110, 112) == shown::dialogue_clear_sample);
        }
        std::filesystem::remove_all(scratch);
    }

    // The turn movie's map is 492 by 319 at the first piece's corner; the
    // end of war draws none.
    {
        MovieDialogues dialogues;
        OA_CHECK(dialogues.open_turn_movie(data));
        Widget panel = installed_panel(store, "guis/bymetamovie.gui");
        OA_CHECK(panel.width == 640 && panel.height == 480);
        dialogues.opened(panel, store);
        Clock clock{};
        clock.start(dialogues);
        clock.to(dialogues, panel, store, 300);
        const shown::DialoguePicture& under = dialogues.pictures()[0];
        OA_CHECK(sample_of(under, 200, 200) == kHonor);
        OA_CHECK((sample_of(under, 565, 300) >> 5 & 31) != 0);
        OA_CHECK((sample_of(under, 566, 300) & 0x7fff) == 0);
        OA_CHECK((sample_of(under, 300, 398) >> 5 & 31) != 0);
        OA_CHECK((sample_of(under, 300, 399) & 0x7fff) == 0);
        OA_CHECK((sample_of(under, 73, 200) & 0x7fff) == 0);
        CrusadesData over = data;
        over.map.war_over = true;
        OA_CHECK(dialogues.open_end_of_war(over));
        dialogues.opened(panel, store);
        clock.start(dialogues);
        clock.to(dialogues, panel, store, 300);
        OA_CHECK(std::ranges::none_of(dialogues.pictures()[0].samples, [](uint16_t s) {
            return s == kHonor;
        }));
    }
    return oa::test::check_exit_status();
}

} // namespace

/// Runs one part, or every part but the installed panels when none is
/// named: recorded, files, replay, turn, war or installed.
int main(int argc, char** argv) {
    const std::string_view part = argc > 1 ? std::string_view{argv[1]} : std::string_view{};
    if (part == "installed")
        return check_installed();
    const bool all = part.empty();
    if (all || part == "recorded") {
        check_recorded_shields();
        check_recorded_veil();
        check_recorded_flash();
        check_recorded_lines();
        check_restore_marks();
    }
    if (all || part == "files") {
        check_movie_file();
        check_playback();
        check_movie_map();
    }
    const oa::AssetStore files{std::filesystem::temp_directory_path()};
    if (all || part == "replay") {
        check_replay(files);
        check_refill(files);
        check_late_file(files);
        check_installed_owners(files);
        check_leaving(files);
    }
    if (all || part == "turn")
        check_turn_movie(files);
    if (all || part == "war")
        check_end_of_war(files);
    return oa::test::check_exit_status();
}
