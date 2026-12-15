// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground projection, contour strokes, cell markings and the desktop scroll gate.
#include "oa/kingdoms/ui/hud/footprints.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
namespace map = oa::kingdoms::sim::map;
namespace gui = oa::kingdoms::ui::gui;

// clang-format off

// Reference cases, generated: set wwxjkpqxyg, 4 cases. Do not edit by hand.
enum ProjectBuffer : int8_t { project_screen, project_game, project_plots, project_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProjectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ProjectCase {
    ProjectRef pos{};
    ProjectRef sx{};
    ProjectRef sy{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t plots_a{};
    uint8_t plots_b{};
    uint8_t plots_c{};
    uint8_t plots_d{};
    uint32_t point_x{};
    uint32_t point_z{};
    ProjectRef match{};
    /// Index into project_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ProjectCase project_cases[] = {
    {{project_point, 0}, {project_screen, 0}, {project_screen, 4}, 2, -9, 2, 2, 9u, 51u, 192u, 251u, 393215u, 721049u, {project_game, 0}, 0, 5},
    {{project_point, 0}, {project_screen, 0}, {project_screen, 4}, (-2147483647 - 1), 2147483647, 2, 2, 9u, 51u, 192u, 251u, 4294049791u, 458905u, {project_game, 0}, 5, 6},
    {{project_point, 0}, {project_screen, 0}, {project_screen, 4}, -9, 29, 2, 2, 9u, 51u, 192u, 251u, 851967u, 196761u, {project_game, 0}, 11, 5},
    {{project_point, 0}, {project_screen, 0}, {project_screen, 4}, 11, 78, 2, 2, 9u, 51u, 192u, 251u, 65535u, 153u, {project_game, 0}, 16, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProjectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ProjectChange project_changes[] = {
    {project_screen, 0, 0x03},
    {project_screen, 4, 0xc9},
    {project_screen, 5, 0xff},
    {project_screen, 6, 0xff},
    {project_screen, 7, 0xff},
    {project_screen, 0, 0xf1},
    {project_screen, 1, 0xff},
    {project_screen, 2, 0xff},
    {project_screen, 3, 0x7f},
    {project_screen, 4, 0x09},
    {project_screen, 7, 0x80},
    {project_screen, 0, 0x15},
    {project_screen, 4, 0xc0},
    {project_screen, 5, 0xff},
    {project_screen, 6, 0xff},
    {project_screen, 7, 0xff},
    {project_screen, 0, 0xf5},
    {project_screen, 1, 0xff},
    {project_screen, 2, 0xff},
    {project_screen, 3, 0xff},
    {project_screen, 4, 0xae},
    {project_screen, 5, 0xff},
    {project_screen, 6, 0xff},
    {project_screen, 7, 0xff},
};
// End of reference cases wwxjkpqxyg.

// Reference cases, generated: set xwvjynyzvp, 4 cases. Do not edit by hand.
enum WholeBuffer : int8_t { whole_screen, whole_game, whole_plots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WholeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WholeCase {
    int32_t x{};
    int32_t z{};
    WholeRef sx{};
    WholeRef sy{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t plots_a{};
    uint8_t plots_b{};
    uint8_t plots_c{};
    uint8_t plots_d{};
    WholeRef match{};
    /// Index into whole_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr WholeCase whole_cases[] = {
    {5, 11, {whole_screen, 0}, {whole_screen, 4}, 2, -9, 2, 2, 9u, 51u, 192u, 251u, {whole_game, 0}, 0, 5},
    {-15, 7, {whole_screen, 0}, {whole_screen, 4}, (-2147483647 - 1), 2147483647, 2, 2, 9u, 51u, 192u, 251u, {whole_game, 0}, 5, 6},
    {65548, 65539, {whole_screen, 0}, {whole_screen, 4}, -9, 29, 2, 2, 9u, 51u, 192u, 251u, {whole_game, 0}, 11, 5},
    {0, 0, {whole_screen, 0}, {whole_screen, 4}, 11, 78, 2, 2, 9u, 51u, 192u, 251u, {whole_game, 0}, 16, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WholeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WholeChange whole_changes[] = {
    {whole_screen, 0, 0x03},
    {whole_screen, 4, 0xc9},
    {whole_screen, 5, 0xff},
    {whole_screen, 6, 0xff},
    {whole_screen, 7, 0xff},
    {whole_screen, 0, 0xf1},
    {whole_screen, 1, 0xff},
    {whole_screen, 2, 0xff},
    {whole_screen, 3, 0x7f},
    {whole_screen, 4, 0x09},
    {whole_screen, 7, 0x80},
    {whole_screen, 0, 0x15},
    {whole_screen, 4, 0xc0},
    {whole_screen, 5, 0xff},
    {whole_screen, 6, 0xff},
    {whole_screen, 7, 0xff},
    {whole_screen, 0, 0xf5},
    {whole_screen, 1, 0xff},
    {whole_screen, 2, 0xff},
    {whole_screen, 3, 0xff},
    {whole_screen, 4, 0xae},
    {whole_screen, 5, 0xff},
    {whole_screen, 6, 0xff},
    {whole_screen, 7, 0xff},
};
// End of reference cases xwvjynyzvp.

// Reference cases, generated: set hxqnhnwmmx, 17 cases. Do not edit by hand.
enum SpanBuffer : int8_t { span_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpanRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpanCase {
    int32_t ax{};
    int32_t ay{};
    int32_t ah{};
    int32_t bx{};
    int32_t by{};
    int32_t bh{};
    int32_t cx{};
    int32_t cy{};
    int32_t ch{};
    uint8_t game_sea{};
    uint32_t game_colors[9]{};
    SpanRef match{};
    int32_t step{};
    int32_t phase{};
    /// Index into span_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SpanCase span_cases[] = {
    {-23, 18, 12288, 12, -5, 16384, 23, -18, 20480, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 2048, 0, 0, 4},
    {-23, 18, 20480, 12, -5, 16384, 23, -18, 12288, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 2048, 128, 4, 4},
    {-23, 18, 16384, 12, -5, 12288, 23, -18, 20480, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 2560, 0, 8, 4},
    {-23, 18, 15360, 12, -5, 15360, 23, -18, 15360, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 100, 0, 12, 0},
    {-23, 18, 18176, 12, -5, 18176, 23, -18, 16384, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 768, 55, 12, 2},
    {-23, 18, 12544, 12, -5, 18176, 23, -18, 12544, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1792, 1792, 14, 3},
    {-23, 18, 17920, 12, -5, 15616, 23, -18, 15360, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1024, 0, 17, 2},
    {-23, 18, 15360, 12, -5, 19200, 23, -18, 15616, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1024, 128, 19, 4},
    {-23, 18, 15616, 12, -5, 15360, 23, -18, 19200, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1024, 256, 23, 4},
    {-23, 18, 12288, 12, -5, 12288, 23, -18, 16384, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 4096, 0, 27, 1},
    {2147483647, 18, 12288, 12, (-2147483647 - 1), 16384, 23, -18, 20480, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 2048, 0, 28, 4},
    {-23, 18, 16384, 12, -5, 16386, 23, -18, 16386, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1, 0, 32, 2},
    {-23, 18, 16384, 12, -5, 16384, 23, -18, 16386, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1, 0, 34, 2},
    {-23, 18, 16383, 12, -5, 16384, 23, -18, 16385, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1, 0, 36, 2},
    {-23, 18, 16384, 12, -5, 16385, 23, -18, 16385, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1, 0, 38, 1},
    {-23, 18, 16384, (-2147483647 - 1), -5, 16385, 23, 1073741824, 16386, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1, 0, 39, 2},
    {-23, 18, 16384, 12, 1073741824, 16386, 23, 1073741824, 16388, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {span_game, 0}, 1, 0, 41, 4},
};
enum SpanCalled : uint8_t { span_calls_line };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpanCall {
    SpanCalled called{};
    uint8_t argument_count{};
    SpanRef arguments[5]{};
    SpanRef result{};
};
inline constexpr SpanCall span_calls[] = {
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 23}, {-1, 4294967278}, {-1, 4279372806}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 11}, {-1, 4294967287}, {-1, 17}, {-1, 4294967285}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 0}, {-1, 12}, {-1, 4294967291}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967285}, {-1, 9}, {-1, 4294967291}, {-1, 6}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967284}, {-1, 9}, {-1, 4294967290}, {-1, 7}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 0}, {-1, 10}, {-1, 4294967292}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 10}, {-1, 4294967288}, {-1, 17}, {-1, 4294967285}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 22}, {-1, 4294967279}, {-1, 22}, {-1, 4294967279}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 23}, {-1, 4294967278}, {-1, 4279372806}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 19}, {-1, 4294967283}, {-1, 4294967291}, {-1, 4}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 16}, {-1, 4294967287}, {-1, 4294967282}, {-1, 12}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 12}, {-1, 4294967291}, {-1, 7}, {-1, 4294967294}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 14}, {-1, 4294967288}, {-1, 4294967285}, {-1, 8}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 19}, {-1, 4294967283}, {-1, 8}, {-1, 4294967290}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 10}, {-1, 4294967293}, {-1, 12}, {-1, 4294967291}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 3}, {-1, 16}, {-1, 4294967287}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967285}, {-1, 10}, {-1, 19}, {-1, 4294967283}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967283}, {-1, 10}, {-1, 4294967281}, {-1, 12}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4}, {-1, 4294967293}, {-1, 0}, {-1, 2}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 6}, {-1, 4294967295}, {-1, 13}, {-1, 4294967289}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967293}, {-1, 4}, {-1, 17}, {-1, 4294967285}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967284}, {-1, 11}, {-1, 20}, {-1, 4294967282}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967275}, {-1, 17}, {-1, 0}, {-1, 0}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 21}, {-1, 4294967280}, {-1, 16}, {-1, 4294967284}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 18}, {-1, 4294967284}, {-1, 3}, {-1, 4294967294}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 15}, {-1, 4294967287}, {-1, 4294967287}, {-1, 7}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 12}, {-1, 4294967291}, {-1, 4294967273}, {-1, 18}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 23}, {-1, 4294967278}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 23}, {-1, 4294967278}, {-1, 4279372806}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 17}, {-1, 4294967287}, {-1, 17}, {-1, 4294967287}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 11}, {-1, 0}, {-1, 12}, {-1, 0}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 5}, {-1, 9}, {-1, 5}, {-1, 9}, {-1, 4278978564}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 12}, {-1, 4294967291}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 0}, {-1, 4294967291}, {-1, 6}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 23}, {-1, 4294967278}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 0}, {-1, 17}, {-1, 4294967285}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 23}, {-1, 4294967278}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 0}, {-1, 12}, {-1, 4294967291}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 4294967278}, {-1, 12}, {-1, 4294967291}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 3221225472}, {-1, 23}, {-1, 1073741824}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 536870921}, {-1, 2147483648}, {-1, 4294967291}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 23}, {-1, 0}, {-1, 23}, {-1, 3221225472}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 11}, {-1, 4026531845}, {-1, 17}, {-1, 3221225472}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 0}, {-1, 3758096393}, {-1, 12}, {-1, 3221225472}, {-1, 4279175685}}, {-1, 0}},
    {span_calls_line, 5, {{-1, 4294967285}, {-1, 268435469}, {-1, 4294967291}, {-1, 536870921}, {-1, 4279175685}}, {-1, 0}},
};
// End of reference cases hxqnhnwmmx.

// Reference cases, generated: set wkpqkhyrxj, 4 cases. Do not edit by hand.
enum ContourBuffer : int8_t { contour_game, contour_quad, contour_heights };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ContourRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ContourCase {
    ContourRef corners{};
    ContourRef samples{};
    uint8_t game_sea{};
    uint32_t game_colors[9]{};
    int32_t quad_xy[8]{};
    uint8_t heights_values[4]{};
    ContourRef match{};
    int32_t step{};
    int32_t phase{};
    /// Index into contour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ContourCase contour_cases[] = {
    {{contour_quad, 0}, {contour_heights, 0}, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {0, 0, 8, 0, 9, 8, 0, 10}, {60u, 64u, 66u, 62u}, {contour_game, 0}, 256, 0, 0, 14},
    {{contour_quad, 0}, {contour_heights, 0}, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {-24, -8, -8, -12, -8, 1, -24, 3}, {64u, 72u, 78u, 74u}, {contour_game, 0}, 768, 64, 14, 9},
    {{contour_quad, 0}, {contour_heights, 0}, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {1, 3, 17, -2, 17, 16, 1, 19}, {68u, 79u, 67u, 64u}, {contour_game, 0}, 1024, 0, 23, 7},
    {{contour_quad, 0}, {contour_heights, 0}, 64u, {1140916739u, 1140982790u, 1141048841u, 1141114892u, 1141180943u, 1141246994u, 1141313045u, 1141379096u, 1141445147u}, {2147483647, 1, 2, 3, 4, 5, 6, 7}, {60u, 72u, 60u, 72u}, {contour_game, 0}, 768, 0, 30, 16},
};
enum ContourCalled : uint8_t { contour_calls_line };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ContourCall {
    ContourCalled called{};
    uint8_t argument_count{};
    ContourRef arguments[5]{};
    ContourRef result{};
};
inline constexpr ContourCall contour_calls[] = {
    {contour_calls_line, 5, {{-1, 8}, {-1, 0}, {-1, 8}, {-1, 0}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 6}, {-1, 0}, {-1, 4}, {-1, 5}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 2}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 9}, {-1, 8}, {-1, 9}, {-1, 8}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 7}, {-1, 7}, {-1, 8}, {-1, 4}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 5}, {-1, 6}, {-1, 8}, {-1, 0}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 9}, {-1, 8}, {-1, 9}, {-1, 8}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 6}, {-1, 8}, {-1, 7}, {-1, 7}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4}, {-1, 9}, {-1, 5}, {-1, 6}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 2}, {-1, 9}, {-1, 4}, {-1, 5}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4}, {-1, 5}, {-1, 4}, {-1, 5}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 2}, {-1, 3}, {-1, 0}, {-1, 10}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 1}, {-1, 1}, {-1, 0}, {-1, 5}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967278}, {-1, 4294967292}, {-1, 4294967283}, {-1, 4294967286}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967275}, {-1, 4294967290}, {-1, 4294967277}, {-1, 4294967287}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967288}, {-1, 4294967292}, {-1, 4294967285}, {-1, 0}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967288}, {-1, 4294967285}, {-1, 4294967282}, {-1, 4294967294}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967285}, {-1, 0}, {-1, 4294967277}, {-1, 2}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967282}, {-1, 4294967294}, {-1, 4294967280}, {-1, 4294967294}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967272}, {-1, 1}, {-1, 4294967280}, {-1, 4294967294}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967272}, {-1, 4294967294}, {-1, 4294967278}, {-1, 4294967292}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4294967272}, {-1, 4294967291}, {-1, 4294967275}, {-1, 4294967290}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 12}, {-1, 0}, {-1, 14}, {-1, 1}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 6}, {-1, 1}, {-1, 11}, {-1, 6}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 17}, {-1, 2}, {-1, 14}, {-1, 1}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 17}, {-1, 8}, {-1, 11}, {-1, 6}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 17}, {-1, 14}, {-1, 13}, {-1, 13}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 6}, {-1, 11}, {-1, 13}, {-1, 13}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 6}, {-1, 11}, {-1, 1}, {-1, 3}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 2}, {-1, 3}, {-1, 2}, {-1, 3}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 1}, {-1, 2}, {-1, 3}, {-1, 3}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 0}, {-1, 2}, {-1, 4}, {-1, 4}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 0}, {-1, 1}, {-1, 1}, {-1, 2}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 2}, {-1, 3}, {-1, 2}, {-1, 3}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 2}, {-1, 3}, {-1, 3}, {-1, 3}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 3}, {-1, 4}, {-1, 4}, {-1, 4}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 3}, {-1, 4}, {-1, 4}, {-1, 4}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 6}, {-1, 7}, {-1, 6}, {-1, 7}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 5}, {-1, 6}, {-1, 5}, {-1, 5}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 5}, {-1, 6}, {-1, 4}, {-1, 4}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4}, {-1, 5}, {-1, 4}, {-1, 4}, {-1, 4278978564}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 6}, {-1, 7}, {-1, 6}, {-1, 7}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 4}, {-1, 5}, {-1, 5}, {-1, 5}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 2}, {-1, 4}, {-1, 4}, {-1, 4}, {-1, 4279175685}}, {-1, 0}},
    {contour_calls_line, 5, {{-1, 0}, {-1, 2}, {-1, 1}, {-1, 2}, {-1, 4278978564}}, {-1, 0}},
};
// End of reference cases wkpqkhyrxj.

// Reference cases, generated: set txgqvtgnym, 54 cases. Do not edit by hand.
enum OverlayBuffer : int8_t { overlay_game, overlay_plots, overlay_ui, overlay_screen, overlay_search, overlay_cells, overlay_los, overlay_sight, overlay_units, overlay_def, overlay_grid, overlay_words };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OverlayRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OverlayCase {
    const char* name{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_mode{};
    int32_t game_limit{};
    uint8_t game_seat{};
    uint8_t game_sea{};
    uint32_t game_owner{};
    uint32_t game_special{};
    uint32_t game_tone{};
    int32_t game_pitch{};
    uint16_t game_first{};
    uint16_t game_last{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_h4{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h7{};
    uint8_t plots_h8{};
    uint8_t plots_h9{};
    uint8_t plots_h10{};
    uint8_t plots_h11{};
    uint8_t plots_h37{};
    uint8_t plots_h38{};
    uint8_t plots_h41{};
    uint8_t plots_h42{};
    uint16_t plots_ground{};
    uint16_t plots_air{};
    uint16_t plots_feature{};
    uint16_t plots_marks{};
    int32_t screen_bottom{};
    int32_t search_width{};
    uint8_t cells_mark{};
    uint8_t cells_dir{};
    uint8_t cells_far{};
    uint8_t los_data[5]{};
    uint16_t sight_bits{};
    uint16_t sight_far{};
    uint32_t units_zero{};
    uint32_t units_past{};
    uint32_t units_flags{};
    int32_t grid_width{};
    int32_t grid_height{};
    uint32_t words_word{};
    uint32_t words_far{};
    OverlayRef match{};
    int32_t step{};
    int32_t phase{};
    OverlayRef interface_state{};
    /// Index into overlay_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OverlayCase overlay_cases[] = {
    {"case 0", 3, 6, 2, 2, 0u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 0, 0},
    {"case 1", 3, 6, 2, 2, 0u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 1024, 192, {overlay_ui, 0}, 0, 6},
    {"case 2", 3, 6, 4, 4, 3u, 2, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 4, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 4, 4, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 6, 23},
    {"case 3", 3, 6, 4, 4, 3u, 0, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, -38, 4, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 4, 4, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 29, 3},
    {"case 4", 3, 6, 4, 4, 3u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, -37, 4, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 4, 4, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 32, 12},
    {"case 5", -11, -1, 2, 2, 3u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 44, 3},
    {"case 6", 16, 6, 2, 2, 3u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 47, 0},
    {"case 7", 3, 16, 2, 2, 3u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 47, 0},
    {"case 8", 3, 6, 2, 2, 2u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 47, 2},
    {"case 9", 3, 6, 2, 2, 2u, 1, 2u, 65u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 291u, 65535u, 65535u, 4096u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 49, 11},
    {"case 10", 3, 6, 2, 2, 2u, 1, 2u, 66u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 263u, 4u, 4096u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 60, 9},
    {"case 11", 3, 6, 2, 2, 2u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 256u, 256u, 65532u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 69, 5},
    {"case 12", 3, 6, 2, 2, 2u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 768, 128, {overlay_ui, 0}, 74, 10},
    {"case 13", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 3u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 84, 0},
    {"case 14", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 84, 0},
    {"case 15", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 1u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 84, 3},
    {"case 16", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 2u, 1u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 87, 3},
    {"case 17", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 1u, 2u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 90, 3},
    {"case 18", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 2u, 3u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 93, 3},
    {"case 19", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 1u, 4u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 96, 3},
    {"case 20", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 2u, 5u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 99, 3},
    {"case 21", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 1u, 6u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 102, 3},
    {"case 22", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 2u, 7u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 105, 3},
    {"case 23", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 4u, 4u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 108, 8},
    {"case 24", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 8u, 4u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 116, 4},
    {"case 25", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 16u, 4u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 120, 4},
    {"case 26", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 32u, 4u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 124, 8},
    {"case 27", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 63u, 4u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 132, 27},
    {"case 28", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 64u, 4u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 159, 0},
    {"case 29", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 159, 6},
    {"case 30", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 1u, 16u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 165, 6},
    {"case 31", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 2u, 32u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 171, 6},
    {"case 32", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 3u, 48u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 177, 6},
    {"case 33", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 4u, 64u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 183, 2},
    {"case 34", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 5u, 80u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 185, 6},
    {"case 35", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 6u, 96u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 191, 0},
    {"case 36", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 7u, 112u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 191, 2},
    {"case 37", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 8u, 128u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 193, 10},
    {"case 38", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 14u, 224u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 203, 4},
    {"case 39", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 0u, 0u, 0u, 0u, 16777232u, 2, 2, 6u, 96u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 207, 4},
    {"case 40", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65532u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 4u, 64u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 211, 6},
    {"case 41", 18, 147, 4, 11, 1u, 0, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 4, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 4, 11, 10u, 160u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 217, 21},
    {"intermediate surface", 3, 6, 2, 2, 2u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 123u, 7u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 1024, 192, {overlay_ui, 0}, 238, 11},
    {"case 43", 3, 6, 4, 4, 3u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, -39, 4, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 4, 4, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 249, 12},
    {"case 44", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 2u, 2u, 0u, 0u, 16777232u, 2, 2, 1u, 16u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 261, 6},
    {"case 45", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65532u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 267, 6},
    {"case 46", 3, 6, 2, 2, 2u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 1u, 7u, 65535u, 1u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 273, 5},
    {"reserved and past the end", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 0u, 3u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 16777232u, 16777232u, 16777216u, 2, 2, 1u, 16u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 278, 0},
    {"case 48", 16, 128, 4, 10, 1u, 0, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65535u, 0u, 100, 4, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 4, 10, 2u, 2u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 278, 6},
    {"case 49", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65533u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 4u, 64u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 284, 2},
    {"case 50", 3, 6, 2, 2, 1u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 0u, 65531u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777232u, 2, 2, 4u, 64u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 286, 2},
    {"case 51", 3, 6, 2, 2, 2u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 65534u, 65534u, 4097u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 288, 9},
    {"case 52", 3, 6, 2, 2, 2u, 1, 2u, 64u, 570622981u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 128u, 1u, 4096u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 297, 9},
    {"case 53", 3, 6, 2, 2, 2u, 1, 2u, 64u, 4037694975u, 1427256406u, 2289263185u, 3, 1u, 2u, 65u, 71u, 78u, 70u, 61u, 67u, 64u, 62u, 78u, 71u, 70u, 68u, 57u, 58u, 70u, 65u, 0u, 7u, 65535u, 0u, 100, 2, 0u, 0u, 33u, {1u, 0u, 0u, 0u, 1u}, 4u, 4u, 0u, 0u, 16777216u, 2, 2, 0u, 0u, {overlay_game, 0}, 0, 0, {overlay_ui, 0}, 306, 4},
};
enum OverlayCalled : uint8_t { overlay_calls_line, overlay_calls_polygon, overlay_calls_box };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OverlayCall {
    OverlayCalled called{};
    uint8_t argument_count{};
    OverlayRef arguments[5]{};
    OverlayRef result{};
};
inline constexpr OverlayCall overlay_calls[] = {
    {overlay_calls_line, 5, {{-1, 2}, {-1, 4294967262}, {-1, 7}, {-1, 4294967257}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967268}, {-1, 4294967295}, {-1, 4294967267}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 7}, {-1, 4294967270}, {-1, 3}, {-1, 4294967265}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}, {-1, 4294967267}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967264}, {-1, 3}, {-1, 4294967265}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967261}, {-1, 2}, {-1, 4294967262}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967276}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 29}, {-1, 4294967251}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967273}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 29}, {-1, 4294967251}, {-1, 45}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 29}, {-1, 4294967251}, {-1, 29}, {-1, 4294967274}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967276}, {-1, 13}, {-1, 4294967273}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967276}, {-1, 4294967293}, {-1, 4294967283}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967273}, {-1, 29}, {-1, 4294967274}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967273}, {-1, 13}, {-1, 4294967287}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 29}, {-1, 4294967274}, {-1, 45}, {-1, 4294967275}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 29}, {-1, 4294967274}, {-1, 29}, {-1, 4294967287}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967283}, {-1, 13}, {-1, 4294967287}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967283}, {-1, 4294967293}, {-1, 42}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967287}, {-1, 29}, {-1, 4294967287}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967287}, {-1, 13}, {-1, 42}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 29}, {-1, 4294967287}, {-1, 45}, {-1, 4294967288}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 29}, {-1, 4294967287}, {-1, 29}, {-1, 42}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967276}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967276}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 29}, {-1, 4294967251}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967273}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967276}, {-1, 13}, {-1, 4294967273}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967276}, {-1, 4294967293}, {-1, 4294967283}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967273}, {-1, 29}, {-1, 4294967274}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967273}, {-1, 13}, {-1, 4294967287}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967265}, {-1, 27}, {-1, 4294967262}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967265}, {-1, 11}, {-1, 4294967274}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294902015}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294902015}}, {-1, 0}},
    {overlay_calls_polygon, 2, {{-2, 0}, {-1, 4294967075}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4283839506}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4283839506}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967263}, {-1, 4294967293}, {-1, 4294967263}, {-1, 4283839506}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967263}, {-1, 4294967293}, {-1, 4294967263}, {-1, 4283839506}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967259}, {-1, 11}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967263}, {-1, 5}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967267}, {-1, 4294967295}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967295}, {-1, 4294967263}, {-1, 5}, {-1, 4294967259}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294902015}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294902015}}, {-1, 0}},
    {overlay_calls_polygon, 2, {{-2, 0}, {-1, 4294967244}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4278518787}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278518787}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967259}, {-1, 11}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967263}, {-1, 5}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967267}, {-1, 4294967295}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967295}, {-1, 4294967263}, {-1, 5}, {-1, 4294967259}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_polygon, 2, {{-2, 0}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 3}, {-1, 4294967263}, {-1, 9}, {-1, 4294967256}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967295}, {-1, 4294967260}, {-1, 1}, {-1, 4294967258}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 2}, {-1, 4294967269}, {-1, 0}, {-1, 4294967266}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 8}, {-1, 4294967270}, {-1, 3}, {-1, 4294967265}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967266}, {-1, 0}, {-1, 4294967266}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967264}, {-1, 3}, {-1, 4294967265}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967262}, {-1, 3}, {-1, 4294967263}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967260}, {-1, 4294967295}, {-1, 4294967260}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967280}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967270}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967270}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 19}, {-1, 4294967280}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967266}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967270}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 19}, {-1, 4294967266}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967270}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 19}, {-1, 4294967252}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967266}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967252}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967287}, {-1, 4294967252}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967266}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967287}, {-1, 4294967266}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967270}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967287}, {-1, 4294967280}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967270}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967266}, {-1, 5}, {-1, 4294967266}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967266}, {-1, 5}, {-1, 4294967261}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967261}, {-1, 10}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967266}, {-1, 5}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967271}, {-1, 0}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967266}, {-1, 5}, {-1, 4294967258}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967258}, {-1, 13}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967266}, {-1, 5}, {-1, 4294967274}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967274}, {-1, 4294967293}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967262}, {-1, 9}, {-1, 4294967262}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967262}, {-1, 9}, {-1, 4294967270}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967270}, {-1, 1}, {-1, 4294967270}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967270}, {-1, 1}, {-1, 4294967262}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967266}, {-1, 5}, {-1, 4294967262}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967262}, {-1, 9}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967266}, {-1, 5}, {-1, 4294967270}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967270}, {-1, 1}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967261}, {-1, 10}, {-1, 4294967261}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967261}, {-1, 10}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967271}, {-1, 0}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967271}, {-1, 0}, {-1, 4294967261}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967258}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967258}, {-1, 13}, {-1, 4294967274}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967274}, {-1, 4294967293}, {-1, 4294967274}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967274}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967262}, {-1, 9}, {-1, 4294967262}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967262}, {-1, 9}, {-1, 4294967270}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967270}, {-1, 1}, {-1, 4294967270}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967270}, {-1, 1}, {-1, 4294967262}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967266}, {-1, 5}, {-1, 4294967262}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967262}, {-1, 9}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967266}, {-1, 5}, {-1, 4294967270}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967270}, {-1, 1}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967266}, {-1, 5}, {-1, 4294967261}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967261}, {-1, 10}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967266}, {-1, 5}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967271}, {-1, 0}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967266}, {-1, 5}, {-1, 4294967258}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967258}, {-1, 13}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967266}, {-1, 5}, {-1, 4294967274}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967274}, {-1, 4294967293}, {-1, 4294967266}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967261}, {-1, 10}, {-1, 4294967261}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967261}, {-1, 10}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967271}, {-1, 0}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967271}, {-1, 0}, {-1, 4294967261}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967258}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967258}, {-1, 13}, {-1, 4294967274}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967274}, {-1, 4294967293}, {-1, 4294967274}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967274}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967252}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967262}, {-1, 5}, {-1, 4294967266}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4286611456}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286611456}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4286611456}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4286611456}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286611456}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4286611456}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4286578816}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286578816}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967262}, {-1, 9}, {-1, 4294967262}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967262}, {-1, 9}, {-1, 4294967270}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967270}, {-1, 1}, {-1, 4294967270}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967270}, {-1, 1}, {-1, 4294967262}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967262}, {-1, 9}, {-1, 4294967262}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967262}, {-1, 9}, {-1, 4294967270}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 9}, {-1, 4294967270}, {-1, 1}, {-1, 4294967270}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967270}, {-1, 1}, {-1, 4294967262}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 2}, {-1, 4294967269}, {-1, 10}, {-1, 4294967269}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967269}, {-1, 10}, {-1, 4294967277}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967277}, {-1, 2}, {-1, 4294967277}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 2}, {-1, 4294967277}, {-1, 2}, {-1, 4294967269}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967294}, {-1, 4294967265}, {-1, 14}, {-1, 4294967277}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 14}, {-1, 4294967264}, {-1, 4294967294}, {-1, 4294967274}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967294}, {-1, 4294967265}, {-1, 14}, {-1, 4294967264}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 14}, {-1, 4294967264}, {-1, 14}, {-1, 4294967277}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 14}, {-1, 4294967277}, {-1, 4294967294}, {-1, 4294967274}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967294}, {-1, 4294967274}, {-1, 4294967294}, {-1, 4294967265}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967268}, {-1, 11}, {-1, 4294967268}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967268}, {-1, 11}, {-1, 4294967278}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967278}, {-1, 1}, {-1, 4294967278}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 1}, {-1, 4294967278}, {-1, 1}, {-1, 4294967268}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967294}, {-1, 4294967265}, {-1, 14}, {-1, 4294967265}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 14}, {-1, 4294967265}, {-1, 14}, {-1, 4294967281}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 14}, {-1, 4294967281}, {-1, 4294967294}, {-1, 4294967281}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967294}, {-1, 4294967281}, {-1, 4294967294}, {-1, 4294967265}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 6}, {-1, 4294967287}, {-1, 6}, {-1, 4294967273}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 4294967277}, {-1, 6}, {-1, 4294967273}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 2}, {-1, 4294967277}, {-1, 6}, {-1, 4294967273}, {-1, 4278222848}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_polygon, 2, {{-2, 0}, {-1, 4294967163}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 3}, {-1, 16}, {-1, 16}, {-1, 4278518787}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 16}, {-1, 0}, {-1, 0}, {-1, 12}, {-1, 4278518787}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 6}, {-1, 10}, {-1, 1}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 2}, {-1, 12}, {-1, 1}, {-1, 11}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 10}, {-1, 14}, {-1, 6}, {-1, 9}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 11}, {-1, 1}, {-1, 11}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 8}, {-1, 6}, {-1, 9}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 5}, {-1, 5}, {-1, 6}, {-1, 4283523699}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967276}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 29}, {-1, 4294967251}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967273}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967276}, {-1, 13}, {-1, 4294967273}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967276}, {-1, 4294967293}, {-1, 4294967283}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967273}, {-1, 29}, {-1, 4294967274}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967273}, {-1, 13}, {-1, 4294967287}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_box, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190208}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4286578688}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 13}, {-1, 4294967271}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967271}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967267}, {-1, 4294967293}, {-1, 4294967258}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_polygon, 2, {{-2, 0}, {-1, 4294967041}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4278518787}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278518787}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 0}, {-1, 16}, {-1, 4294967283}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 16}, {-1, 0}, {-1, 0}, {-1, 4294967284}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 0}, {-1, 16}, {-1, 0}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 16}, {-1, 0}, {-1, 16}, {-1, 4294967283}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 16}, {-1, 4294967283}, {-1, 0}, {-1, 4294967284}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 0}, {-1, 4294967284}, {-1, 0}, {-1, 0}, {-1, 4294901760}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967040}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_polygon, 2, {{-2, 0}, {-1, 4294967238}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4278190080}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967259}, {-1, 11}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967263}, {-1, 5}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967267}, {-1, 4294967295}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967295}, {-1, 4294967263}, {-1, 5}, {-1, 4294967259}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_polygon, 2, {{-2, 0}, {-1, 4294967241}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4283839506}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4283839506}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967259}, {-1, 11}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 11}, {-1, 4294967263}, {-1, 5}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 5}, {-1, 4294967267}, {-1, 4294967295}, {-1, 4294967263}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967295}, {-1, 4294967263}, {-1, 5}, {-1, 4294967259}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967255}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294967295}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 4294967293}, {-1, 4294967258}, {-1, 13}, {-1, 4294967271}, {-1, 4294923690}}, {-1, 0}},
    {overlay_calls_line, 5, {{-1, 13}, {-1, 4294967255}, {-1, 4294967293}, {-1, 4294967267}, {-1, 4294923690}}, {-1, 0}},
};
// End of reference cases txgqvtgnym.

// Reference cases, generated: set xnzwtnwmnz, 2 cases. Do not edit by hand.
enum GuardBuffer : int8_t { guard_slot };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuardRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GuardCase {
    GuardRef dest{};
    GuardRef result{};
    /// Index into guard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into guard_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GuardCase guard_cases[] = {
    {{guard_slot, 0}, {guard_slot, 0}, 0, 4, 0, 2},
    {{guard_slot, 0}, {guard_slot, 0}, 4, 0, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GuardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GuardChange guard_changes[] = {
    {guard_slot, 0, 0xdb},
    {guard_slot, 1, 0x45},
    {guard_slot, 2, 0x23},
    {guard_slot, 3, 0xa1},
};
enum GuardCalled : uint8_t { guard_calls_mutex, guard_calls_acquire };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GuardCall {
    GuardCalled called{};
    uint8_t argument_count{};
    GuardRef arguments[1]{};
    GuardRef result{};
};
inline constexpr GuardCall guard_calls[] = {
    {guard_calls_mutex, 0, {}, {-1, 77}},
    {guard_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {guard_calls_mutex, 0, {}, {-1, 77}},
    {guard_calls_acquire, 1, {{-1, 77}}, {-1, 0}},
};
// End of reference cases xnzwtnwmnz.

// Reference cases, generated: set pxwnkzrmzm, 7 cases. Do not edit by hand.
enum ScrollBuffer : int8_t { scroll_root, scroll_slots, scroll_windows, scroll_texts };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScrollRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScrollCase {
    ScrollRef root_begin{};
    ScrollRef root_end{};
    uint8_t windows_shown0{};
    uint8_t windows_shown1{};
    uint8_t windows_shown2{};
    uint8_t windows_shown3{};
    uint8_t windows_shown4{};
    uint8_t texts_text0[16]{};
    uint8_t texts_text1[16]{};
    uint8_t texts_text2[16]{};
    uint8_t texts_text3[16]{};
    uint8_t texts_text4[16]{};
    uint8_t result{};
    /// Index into scroll_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ScrollCase scroll_cases[] = {
    {{scroll_slots, 0}, {scroll_slots, 0}, 0u, 0u, 0u, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1u, 0, 5},
    {{scroll_slots, 0}, {scroll_slots, 20}, 1u, 1u, 1u, 1u, 1u, {73u, 110u, 71u, 97u, 109u, 101u, 68u, 101u, 115u, 107u, 116u, 111u, 112u, 0u, 0u, 0u}, {80u, 97u, 117u, 115u, 101u, 100u, 84u, 101u, 120u, 116u, 0u, 0u, 0u, 0u, 0u, 0u}, {86u, 105u, 99u, 116u, 111u, 114u, 121u, 84u, 101u, 120u, 116u, 0u, 0u, 0u, 0u, 0u}, {68u, 101u, 102u, 101u, 97u, 116u, 84u, 101u, 120u, 116u, 0u, 0u, 0u, 0u, 0u, 0u}, {76u, 101u, 97u, 100u, 101u, 114u, 66u, 111u, 97u, 114u, 100u, 0u, 0u, 0u, 0u, 0u}, 1u, 5, 5},
    {{scroll_slots, 0}, {scroll_slots, 12}, 1u, 1u, 1u, 0u, 0u, {80u, 97u, 117u, 115u, 101u, 100u, 84u, 101u, 120u, 116u, 0u, 0u, 0u, 0u, 0u, 0u}, {112u, 97u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {86u, 105u, 99u, 116u, 111u, 114u, 121u, 84u, 101u, 120u, 116u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 10, 5},
    {{scroll_slots, 0}, {scroll_slots, 8}, 0u, 1u, 0u, 0u, 0u, {79u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {73u, 110u, 71u, 97u, 109u, 101u, 68u, 101u, 115u, 107u, 116u, 111u, 112u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1u, 15, 5},
    {{scroll_slots, 0}, {scroll_slots, 4}, 1u, 0u, 0u, 0u, 0u, {108u, 101u, 97u, 100u, 101u, 114u, 98u, 111u, 97u, 114u, 100u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 20, 5},
    {{scroll_slots, 0}, {scroll_slots, 8}, 1u, 1u, 0u, 0u, 0u, {76u, 101u, 97u, 100u, 101u, 114u, 66u, 111u, 97u, 114u, 100u, 0u, 0u, 0u, 0u, 0u}, {88u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 25, 5},
    {{scroll_slots, 0}, {scroll_slots, 4}, 1u, 0u, 0u, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 30, 5},
};
enum ScrollCalled : uint8_t { scroll_calls_mutex, scroll_calls_acquire, scroll_calls_root, scroll_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScrollCall {
    ScrollCalled called{};
    uint8_t argument_count{};
    ScrollRef arguments[1]{};
    ScrollRef result{};
};
inline constexpr ScrollCall scroll_calls[] = {
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {scroll_calls_root, 0, {}, {scroll_root, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {scroll_calls_root, 0, {}, {scroll_root, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {scroll_calls_root, 0, {}, {scroll_root, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {scroll_calls_root, 0, {}, {scroll_root, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {scroll_calls_root, 0, {}, {scroll_root, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {scroll_calls_root, 0, {}, {scroll_root, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_acquire, 1, {{-1, 77}}, {-1, 2703443419}},
    {scroll_calls_root, 0, {}, {scroll_root, 0}},
    {scroll_calls_mutex, 0, {}, {-1, 77}},
    {scroll_calls_release, 1, {{-1, 77}}, {-1, 0}},
};
// End of reference cases pxwnkzrmzm.

// Coordinates passed to the filled shapes, in drawing order.
struct Shape {
    uint32_t call{};
    int32_t xy[8]{};
};
constexpr Shape shapes[] = {
{8,{-8,-43,2,-33}},
{11,{8,-46,18,-36}},
{16,{-8,-25,2,-15}},
{19,{8,-28,18,-18}},
{28,{24,-14,34,-4}},
{31,{-8,-43,2,-33}},
{34,{-8,-43,2,-33}},
{37,{8,-46,18,-36}},
{40,{-8,-25,2,-15}},
{43,{8,-28,18,-18}},
{46,{6,-36,16,-26}},
{51,{-3,-38,13,-41,13,-25,-3,-29}},
{62,{-3,-38,13,-41,13,-25,-3,-29}},
{71,{-3,-38,13,-41,13,-25,-3,-29}},
{240,{-3,-38,13,-41,13,-25,-3,-29}},
{251,{-8,-43,2,-33}},
{254,{8,-46,18,-36}},
{257,{-8,-25,2,-15}},
{260,{8,-28,18,-18}},
{275,{-3,-38,13,-41,13,-25,-3,-29}},
{290,{-3,-38,13,-41,13,-25,-3,-29}},
{299,{-3,-38,13,-41,13,-25,-3,-29}},
};
// clang-format on

template <class Case, class Change>
void check_words(
    const Case& sample, const Change* changes, int buffer, std::span<const uint32_t> actual
) {
    std::array<uint32_t, 2> expected{};
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        OA_CHECK(change.buffer == buffer);
        expected[change.offset / 4] |= static_cast<uint32_t>(change.value)
                                       << (8 * (change.offset % 4));
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
        OA_CHECK(actual[i] == expected[i]);
}

template <class Case, class Change>
void project(const Case& sample, const Change* changes, int buffer) {
    KingdomsGame game{};
    game.view_x = sample.game_view_x;
    game.view_y = sample.game_view_y;
    game.map_tiles_x = sample.game_width;
    game.map_tiles_y = sample.game_height;
    map::MapPlot plots[4]{};
    plots[0].height = sample.plots_a;
    plots[1].height = sample.plots_b;
    plots[2].height = sample.plots_c;
    plots[3].height = sample.plots_d;
    ScreenPoint result{};
    if constexpr (requires { sample.point_x; }) {
        result = ui_hud_project_ground(
            game,
            plots,
            {static_cast<int32_t>(sample.point_x), 0, static_cast<int32_t>(sample.point_z)}
        );
    } else {
        result = ui_hud_project_path_point(game, plots, sample.x, sample.z);
    }
    const uint32_t words[] = {static_cast<uint32_t>(result.x), static_cast<uint32_t>(result.y)};
    check_words(sample, changes, buffer, words);
}

struct Stroke {
    OverlayCalled kind{};
    CellQuad corners{};
    uint32_t ink{};
};

struct Drawing {
    KingdomsGame game{};
    uint32_t palette[256]{};
    std::vector<Stroke> strokes;
    bool intermediate{};

    static void line(void* ctx, ScreenPoint a, ScreenPoint b, uint32_t ink) {
        static_cast<Drawing*>(ctx)->strokes.push_back({overlay_calls_line, {a, b}, ink});
    }

    static void box(void* ctx, ScreenPoint a, ScreenPoint b, uint32_t ink) {
        static_cast<Drawing*>(ctx)->strokes.push_back({overlay_calls_box, {a, b}, ink});
    }

    static void polygon(void* ctx, CellQuad& q, uint8_t index) {
        auto& d = *static_cast<Drawing*>(ctx);
        d.strokes.push_back({overlay_calls_polygon, q, index});
        if (d.intermediate) {
            int32_t left = q[0].x, top = q[0].y;
            for (const auto p : q) {
                if (p.x < left)
                    left = p.x;
                if (p.y < top)
                    top = p.y;
            }
            for (auto& p : q) {
                p.x -= left;
                p.y -= top;
            }
        }
    }

    template <class Case>
    CellDisplay display(const Case& sample) {
        game.sea_level = sample.game_sea;
        if constexpr (requires { sample.game_colors; })
            std::copy_n(sample.game_colors, 9, palette + 12);
        return {game, palette, sample.step, sample.phase, {this, line, polygon, box}};
    }

    template <class Case, class Call>
    void check(const Case& sample, const Call* calls) const {
        OA_CHECK(strokes.size() == sample.call_count);
        for (std::size_t i = 0; i < strokes.size() && i < sample.call_count; ++i) {
            const auto index = sample.first_call + i;
            const auto& expected = calls[index];
            const auto& stroke = strokes[i];
            const auto& q = stroke.corners;
            OA_CHECK(static_cast<int>(expected.called) == static_cast<int>(stroke.kind));
            if (expected.argument_count == 5) {
                OA_CHECK(q[0].x == static_cast<int32_t>(expected.arguments[0].offset));
                OA_CHECK(q[0].y == static_cast<int32_t>(expected.arguments[1].offset));
                OA_CHECK(q[1].x == static_cast<int32_t>(expected.arguments[2].offset));
                OA_CHECK(q[1].y == static_cast<int32_t>(expected.arguments[3].offset));
                OA_CHECK(stroke.ink == expected.arguments[4].offset);
            } else {
                OA_CHECK(expected.argument_count == 2);
                OA_CHECK(expected.arguments[0].buffer == -2);
                if (stroke.kind == overlay_calls_polygon)
                    OA_CHECK(stroke.ink == static_cast<uint8_t>(expected.arguments[1].offset));
                else
                    OA_CHECK(stroke.ink == expected.arguments[1].offset);
                const auto* shape =
                    std::find_if(std::begin(shapes), std::end(shapes), [&](const Shape& item) {
                        return item.call == index;
                    });
                OA_CHECK(shape != std::end(shapes));
                if (shape != std::end(shapes)) {
                    for (std::size_t j = 0; j < 4; ++j) {
                        OA_CHECK(q[j].x == shape->xy[2 * j]);
                        OA_CHECK(q[j].y == shape->xy[2 * j + 1]);
                    }
                }
            }
        }
    }
};

void contours() {
    for (const auto& c : span_cases) {
        Drawing d;
        ui_hud_trace_cell_span(
            d.display(c), {{c.ax, c.ay}, c.ah}, {{c.bx, c.by}, c.bh}, {{c.cx, c.cy}, c.ch}
        );
        d.check(c, span_calls);
    }
    for (const auto& c : contour_cases) {
        Drawing d;
        CellQuad q{};
        CellHeights h{};
        for (std::size_t i = 0; i < 4; ++i) {
            q[i] = {c.quad_xy[2 * i], c.quad_xy[2 * i + 1]};
            h[i] = c.heights_values[i];
        }
        ui_hud_walk_cell_row(d.display(c), q, h);
        d.check(c, contour_calls);
    }
}

void overlays() {
    for (const auto& c : overlay_cases) {
        Drawing d;
        d.intermediate = std::string_view(c.name) == "intermediate surface";
        d.game.view_x = c.game_view_x;
        d.game.view_y = c.game_view_y;
        d.game.map_tiles_x = c.game_width;
        d.game.map_tiles_y = c.game_height;
        d.game.periodic_seat = c.game_seat;
        d.game.players[2].los_pitch = static_cast<uint32_t>(c.game_pitch);
        d.palette[7] = c.game_owner;
        d.palette[128] = c.game_special;
        d.palette[16] = c.game_tone;
        map::MapPlot plots[48]{};
        const uint8_t heights[] = {
            c.plots_h0,
            c.plots_h1,
            c.plots_h2,
            c.plots_h3,
            c.plots_h4,
            c.plots_h5,
            c.plots_h6,
            c.plots_h7,
            c.plots_h8,
            c.plots_h9,
            c.plots_h10,
            c.plots_h11
        };
        for (std::size_t i = 0; i < 12; ++i)
            plots[i].height = heights[i];
        plots[37].height = c.plots_h37;
        plots[38].height = c.plots_h38;
        plots[41].height = c.plots_h41;
        plots[42].height = c.plots_h42;
        plots[0].ground_unit = c.plots_ground;
        plots[0].air_unit = c.plots_air;
        plots[0].feature = c.plots_feature;
        plots[0].marks = c.plots_marks;
        map::PathSearch search{};
        search.width = c.search_width;
        map::SearchCell cells[48]{};
        cells[0] = {c.cells_mark, c.cells_dir, 0};
        cells[37].mark = c.cells_far;
        uint16_t sight[16]{};
        sight[0] = c.sight_bits;
        sight[8] = c.sight_far;
        KingdomsUnit units[4]{};
        units[0].flags = c.units_zero;
        units[0].def = 1;
        units[3].flags = c.units_past;
        units[3].def = 1;
        units[1].flags = c.units_flags;
        units[1].def = 1;
        KingdomsUnitDef definitions[2]{};
        definitions[1].movement_class = 1;
        uint32_t words[8]{};
        words[0] = c.words_word;
        words[5] = c.words_far;
        const MovementGrid grids[] = {
            {{0, 0, static_cast<uint32_t>(c.grid_width), static_cast<uint32_t>(c.grid_height)},
             words}
        };
        const CellOverlay overlay{
            plots,
            c.game_mode,
            c.game_limit,
            c.screen_bottom,
            c.los_data,
            &search,
            cells,
            sight,
            c.game_first,
            c.game_last,
            {units, 3},
            definitions,
            grids
        };
        ui_hud_draw_footprint_cells(d.display(c), overlay);
        d.check(c, overlay_calls);
    }
}

struct Desktop {
    KingdomsUiBlock block{};
    KingdomsWindow windows[5]{};
    char names[5][16]{};
    oa_ref32 slots[5] = {1, 2, 3, 4, 5};
    uint32_t word{};
    std::vector<ScrollCalled> order;
    static constexpr oa_ref32 root_ref = 10;
    static constexpr oa_ref32 entries = 100;

    static uint8_t* bytes(void* ctx, oa_ref32 ref) {
        auto& self = *static_cast<Desktop*>(ctx);
        if (ref == root_ref)
            return reinterpret_cast<uint8_t*>(&self.block);
        if (ref >= entries && ref < entries + 20)
            return reinterpret_cast<uint8_t*>(self.slots) + (ref - entries);
        OA_CHECK(ref >= 1 && ref <= 5);
        return reinterpret_cast<uint8_t*>(&self.windows[ref - 1]);
    }

    static char* name(void* ctx, oa_ref32 ref) {
        return static_cast<Desktop*>(ctx)->names[ref - 1];
    }

    static oa_ref32 mutex(void* ctx) {
        static_cast<Desktop*>(ctx)->order.push_back(scroll_calls_mutex);
        return 77;
    }

    static uint32_t enter(void* ctx, oa_ref32 ref) {
        auto& self = *static_cast<Desktop*>(ctx);
        self.order.push_back(scroll_calls_acquire);
        OA_CHECK(ref == 77);
        return self.word;
    }

    static gui::DesktopRecords root(void* ctx) {
        static_cast<Desktop*>(ctx)->order.push_back(scroll_calls_root);
        gui::ToolkitStore store{};
        store.context = ctx;
        store.bytes = bytes;
        store.name_text = name;
        return {store, {}, root_ref};
    }

    static void leave(void* ctx, oa_ref32 ref) {
        OA_CHECK(ref == 77);
        static_cast<Desktop*>(ctx)->order.push_back(scroll_calls_release);
    }

    ScrollHooks hooks() { return {this, mutex, enter, root, leave}; }

    template <class Case, class Call>
    void check(const Case& sample, const Call* calls) const {
        OA_CHECK(order.size() == sample.call_count);
        for (std::size_t i = 0; i < order.size() && i < sample.call_count; ++i) {
            const auto& expected = calls[sample.first_call + i];
            OA_CHECK(static_cast<int>(order[i]) == static_cast<int>(expected.called));
            if (expected.argument_count)
                OA_CHECK(expected.arguments[0].offset == 77);
            if (order[i] == scroll_calls_mutex)
                OA_CHECK(expected.result.offset == 77);
        }
    }
};

void desktop() {
    for (const auto& c : guard_cases) {
        Desktop d;
        d.word = static_cast<uint32_t>(guard_calls[c.first_call + 1].result.offset);
        uint32_t slot = 123;
        OA_CHECK(&ui_hud_acquire_desktop_lock(slot, d.hooks()) == &slot);
        OA_CHECK(c.result.buffer == c.dest.buffer && c.result.offset == c.dest.offset);
        check_words(c, guard_changes, guard_slot, {&slot, 1});
        d.check(c, guard_calls);
    }
    for (const auto& c : scroll_cases) {
        Desktop d;
        d.word = static_cast<uint32_t>(scroll_calls[c.first_call + 1].result.offset);
        d.block.begin = Desktop::entries + static_cast<uint32_t>(c.root_begin.offset);
        d.block.end = Desktop::entries + static_cast<uint32_t>(c.root_end.offset);
        const uint8_t shown[] = {
            c.windows_shown0, c.windows_shown1, c.windows_shown2, c.windows_shown3, c.windows_shown4
        };
        const uint8_t* names[] = {
            c.texts_text0, c.texts_text1, c.texts_text2, c.texts_text3, c.texts_text4
        };
        for (uint32_t i = 0; i < 5; ++i) {
            d.windows[i].enabled = shown[i];
            d.windows[i].name = i + 1;
            std::memcpy(d.names[i], names[i], 16);
        }
        OA_CHECK(static_cast<uint8_t>(ui_hud_pick_end_banner(d.hooks())) == c.result);
        d.check(c, scroll_calls);
    }
}
} // namespace

int main() {
    OA_CHECK(not_implemented_footprints().empty());
    for (const auto& c : project_cases)
        project(c, project_changes, project_screen);
    for (const auto& c : whole_cases)
        project(c, whole_changes, whole_screen);
    contours();
    overlays();
    desktop();
    return oa::test::check_exit_status();
}
