// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check cursor and brush lifetimes, stream entries and the vertices and pixels of flat draws.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

// Reference cases, generated: set xkxzzqvkmh, 11 cases. Do not edit by hand.
enum AddRefBuffer : int8_t { add_ref_obj };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddRefRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AddRefCase {
    AddRefRef self{};
    int32_t index{};
    uint32_t obj_first{};
    uint32_t obj_last{};
    int32_t obj_active{};
    /// Index into add_ref_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AddRefCase add_ref_cases[] = {
    {{add_ref_obj, 0}, -2, 4u, 9u, 11, 0, 0},
    {{add_ref_obj, 0}, -1, 4u, 9u, 11, 0, 0},
    {{add_ref_obj, 0}, 0, 4u, 9u, 11, 0, 1},
    {{add_ref_obj, 0}, 1, 4u, 9u, 11, 1, 0},
    {{add_ref_obj, 0}, 30, 4u, 9u, 11, 1, 0},
    {{add_ref_obj, 0}, 31, 4u, 9u, 11, 1, 1},
    {{add_ref_obj, 0}, 32, 4u, 9u, 11, 2, 0},
    {{add_ref_obj, 0}, 0, 0u, 0u, 11, 2, 0},
    {{add_ref_obj, 0}, 31, 0u, 0u, 11, 2, 0},
    {{add_ref_obj, 0}, 0, 4294967295u, 2u, 11, 2, 4},
    {{add_ref_obj, 0}, 31, 1u, 255u, 11, 6, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AddRefChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AddRefChange add_ref_changes[] = {
    {add_ref_obj, 12, 0x05},
    {add_ref_obj, 1004, 0x0a},
    {add_ref_obj, 12, 0x00},
    {add_ref_obj, 13, 0x00},
    {add_ref_obj, 14, 0x00},
    {add_ref_obj, 15, 0x00},
    {add_ref_obj, 1004, 0x00},
    {add_ref_obj, 1005, 0x01},
};
// End of reference cases xkxzzqvkmh.

// Reference cases, generated: set kvjwyzhxtj, 8 cases. Do not edit by hand.
enum AllocColorBuffer : int8_t { alloc_color_obj, alloc_color_colors, alloc_color_fresh };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllocColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AllocColorCase {
    AllocColorRef self{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
    AllocColorRef obj_begin{};
    AllocColorRef obj_end{};
    AllocColorRef obj_limit{};
    uint8_t colors_data[15]{};
    int32_t result{};
    /// Index into alloc_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into alloc_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AllocColorCase alloc_color_cases[] = {
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     -1,
     0,
     0,
     0,
     0},
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     1u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     0,
     0,
     12,
     0,
     2},
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     201u,
     {alloc_color_colors, 0},
     {alloc_color_colors, 15},
     {alloc_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 7u, 33u, 44u, 55u, 66u, 0u},
     1,
     12,
     5,
     2,
     0},
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     209u,
     {alloc_color_colors, 0},
     {alloc_color_colors, 15},
     {alloc_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 1u},
     2,
     17,
     5,
     2,
     0},
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     255u,
     {alloc_color_colors, 0},
     {alloc_color_colors, 15},
     {alloc_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     3,
     22,
     21,
     2,
     2},
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     11u,
     {alloc_color_colors, 0},
     {alloc_color_colors, 10},
     {alloc_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     2,
     43,
     5,
     4,
     0},
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     0u,
     {alloc_color_colors, 0},
     {alloc_color_colors, 15},
     {alloc_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 1u, 33u, 44u, 55u, 66u, 0u},
     -1,
     48,
     0,
     4,
     0},
    {{alloc_color_obj, 0},
     99u,
     73u,
     215u,
     4u,
     {alloc_color_colors, 0},
     {alloc_color_colors, 15},
     {alloc_color_colors, 15},
     {44u, 55u, 66u, 77u, 1u, 191u, 85u, 42u, 128u, 1u, 33u, 44u, 55u, 66u, 0u},
     0,
     48,
     5,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AllocColorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AllocColorChange alloc_color_changes[] = {
    {alloc_color_obj, 9, 0x12},     {alloc_color_obj, 11, 0x38},    {alloc_color_obj, 12, 0x05},
    {alloc_color_obj, 13, 0x12},    {alloc_color_obj, 15, 0x38},    {alloc_color_obj, 16, 0x05},
    {alloc_color_obj, 17, 0x12},    {alloc_color_obj, 19, 0x38},    {alloc_color_fresh, 0, 0x63},
    {alloc_color_fresh, 1, 0x49},   {alloc_color_fresh, 2, 0xd7},   {alloc_color_fresh, 3, 0x01},
    {alloc_color_colors, 5, 0x63},  {alloc_color_colors, 6, 0x49},  {alloc_color_colors, 7, 0xd7},
    {alloc_color_colors, 8, 0xc9},  {alloc_color_colors, 9, 0x00},  {alloc_color_colors, 10, 0x63},
    {alloc_color_colors, 11, 0x49}, {alloc_color_colors, 12, 0xd7}, {alloc_color_colors, 13, 0xd1},
    {alloc_color_colors, 14, 0x00}, {alloc_color_obj, 9, 0x12},     {alloc_color_obj, 12, 0x14},
    {alloc_color_obj, 13, 0x12},    {alloc_color_obj, 16, 0x1e},    {alloc_color_obj, 17, 0x12},
    {alloc_color_fresh, 0, 0x01},   {alloc_color_fresh, 1, 0x02},   {alloc_color_fresh, 2, 0x03},
    {alloc_color_fresh, 3, 0x04},   {alloc_color_fresh, 5, 0xbf},   {alloc_color_fresh, 6, 0x55},
    {alloc_color_fresh, 7, 0x2a},   {alloc_color_fresh, 8, 0x80},   {alloc_color_fresh, 10, 0x21},
    {alloc_color_fresh, 11, 0x2c},  {alloc_color_fresh, 12, 0x37},  {alloc_color_fresh, 13, 0x42},
    {alloc_color_fresh, 15, 0x63},  {alloc_color_fresh, 16, 0x49},  {alloc_color_fresh, 17, 0xd7},
    {alloc_color_fresh, 18, 0xff},  {alloc_color_obj, 12, 0x0f},    {alloc_color_colors, 10, 0x63},
    {alloc_color_colors, 11, 0x49}, {alloc_color_colors, 12, 0xd7}, {alloc_color_colors, 13, 0x0b},
    {alloc_color_colors, 0, 0x63},  {alloc_color_colors, 1, 0x49},  {alloc_color_colors, 2, 0xd7},
    {alloc_color_colors, 3, 0x04},  {alloc_color_colors, 4, 0x00},
};

enum AllocColorCalled : uint8_t { alloc_color_calls_alloc, alloc_color_calls_dispose };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllocColorCall {
    AllocColorCalled called{};
    uint8_t argument_count{};
    AllocColorRef arguments[1]{};
    AllocColorRef result{};
};

inline constexpr AllocColorCall alloc_color_calls[] = {
    {alloc_color_calls_alloc, 1, {{-1, 5}}, {alloc_color_fresh, 0}},
    {alloc_color_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {alloc_color_calls_alloc, 1, {{-1, 30}}, {alloc_color_fresh, 0}},
    {alloc_color_calls_dispose, 1, {{alloc_color_colors, 0}}, {-1, 0}},
};
// End of reference cases kvjwyzhxtj.

// Reference cases, generated: set kztjxrxxxn, 3 cases. Do not edit by hand.
enum DrawFrameBuffer : int8_t {
    draw_frame_obj,
    draw_frame_device,
    draw_frame_holder,
    draw_frame_pixels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawFrameCase {
    DrawFrameRef self{};
    int32_t x{};
    int32_t y{};
    int32_t w{};
    int32_t h{};
    uint8_t obj_opened{};
    /// Index into draw_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawFrameCase draw_frame_cases[] = {
    {{draw_frame_obj, 0}, -7, 17, 35, 19, 1u, 0, 12, 0, 15},
    {{draw_frame_obj, 0}, 2147483647, (-2147483647 - 1), 2, -5, 2u, 12, 2, 15, 15},
    {{draw_frame_obj, 0}, -7, 17, 35, 19, 0u, 14, 0, 30, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DrawFrameChange draw_frame_changes[] = {
    {draw_frame_pixels, 0, 0xdd},
    {draw_frame_pixels, 1, 0xdd},
    {draw_frame_pixels, 2, 0xdd},
    {draw_frame_pixels, 3, 0xdd},
    {draw_frame_pixels, 4, 0xdd},
    {draw_frame_pixels, 5, 0xdd},
    {draw_frame_pixels, 6, 0xdd},
    {draw_frame_pixels, 7, 0xdd},
    {draw_frame_pixels, 8, 0xdd},
    {draw_frame_pixels, 9, 0xdd},
    {draw_frame_pixels, 10, 0xdd},
    {draw_frame_pixels, 11, 0xdd},
    {draw_frame_pixels, 0, 0xdd},
    {draw_frame_pixels, 1, 0xdd},
};

enum DrawFrameCalled : uint8_t {
    draw_frame_calls_holder,
    draw_frame_calls_enter,
    draw_frame_calls_query,
    draw_frame_calls_alloc,
    draw_frame_calls_bind,
    draw_frame_calls_state,
    draw_frame_calls_draw,
    draw_frame_calls_release,
    draw_frame_calls_dispose,
    draw_frame_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawFrameCall {
    DrawFrameCalled called{};
    uint8_t argument_count{};
    DrawFrameRef arguments[6]{};
    DrawFrameRef result{};
};

inline constexpr DrawFrameCall draw_frame_calls[] = {
    {draw_frame_calls_holder, 0, {}, {draw_frame_holder, 0}},
    {draw_frame_calls_enter, 1, {{draw_frame_holder, 0}}, {draw_frame_device, 0}},
    {draw_frame_calls_query, 2, {{draw_frame_device, 0}, {-1, 9}}, {-1, 3}},
    {draw_frame_calls_query, 2, {{draw_frame_device, 0}, {-1, 10}}, {-1, 2}},
    {draw_frame_calls_alloc, 1, {{-1, 12}}, {draw_frame_pixels, 0}},
    {draw_frame_calls_bind,
     6,
     {{draw_frame_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {draw_frame_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {draw_frame_calls_state, 2, {{draw_frame_device, 0}, {-1, 4}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_release, 2, {{draw_frame_device, 0}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_dispose, 1, {{draw_frame_pixels, 0}}, {-1, 0}},
    {draw_frame_calls_holder, 0, {}, {draw_frame_holder, 0}},
    {draw_frame_calls_leave, 1, {{draw_frame_holder, 0}}, {-1, 0}},
    {draw_frame_calls_holder, 0, {}, {draw_frame_holder, 0}},
    {draw_frame_calls_enter, 1, {{draw_frame_holder, 0}}, {draw_frame_device, 0}},
    {draw_frame_calls_query, 2, {{draw_frame_device, 0}, {-1, 9}}, {-1, 1}},
    {draw_frame_calls_query, 2, {{draw_frame_device, 0}, {-1, 10}}, {-1, 1}},
    {draw_frame_calls_alloc, 1, {{-1, 2}}, {draw_frame_pixels, 0}},
    {draw_frame_calls_bind,
     6,
     {{draw_frame_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {draw_frame_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {draw_frame_calls_state, 2, {{draw_frame_device, 0}, {-1, 4}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_draw, 3, {{draw_frame_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_release, 2, {{draw_frame_device, 0}, {-2, 0}}, {-1, 0}},
    {draw_frame_calls_dispose, 1, {{draw_frame_pixels, 0}}, {-1, 0}},
    {draw_frame_calls_holder, 0, {}, {draw_frame_holder, 0}},
    {draw_frame_calls_leave, 1, {{draw_frame_holder, 0}}, {-1, 0}},
};
// End of reference cases kztjxrxxxn.

// Reference cases, generated: set wrsnnmmrms, 4 cases. Do not edit by hand.
enum FillQuadBuffer : int8_t {
    fill_quad_obj,
    fill_quad_device,
    fill_quad_holder,
    fill_quad_pixels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillQuadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillQuadCase {
    FillQuadRef self{};
    int32_t x{};
    int32_t y{};
    int32_t w{};
    int32_t h{};
    uint8_t obj_opened{};
    /// Index into fill_quad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_quad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FillQuadCase fill_quad_cases[] = {
    {{fill_quad_obj, 0}, -7, 17, 35, 19, 1u, 0, 12, 0, 12},
    {{fill_quad_obj, 0}, 2147483647, (-2147483647 - 1), 2, -5, 2u, 12, 2, 12, 12},
    {{fill_quad_obj, 0}, -7, 17, 35, 19, 1u, 14, 0, 24, 12},
    {{fill_quad_obj, 0}, 19, 11, -2, 1, 0u, 14, 6, 36, 12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillQuadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillQuadChange fill_quad_changes[] = {
    {fill_quad_pixels, 0, 0xdd}, {fill_quad_pixels, 1, 0xdd},  {fill_quad_pixels, 2, 0xdd},
    {fill_quad_pixels, 3, 0xdd}, {fill_quad_pixels, 4, 0xdd},  {fill_quad_pixels, 5, 0xdd},
    {fill_quad_pixels, 6, 0xdd}, {fill_quad_pixels, 7, 0xdd},  {fill_quad_pixels, 8, 0xdd},
    {fill_quad_pixels, 9, 0xdd}, {fill_quad_pixels, 10, 0xdd}, {fill_quad_pixels, 11, 0xdd},
    {fill_quad_pixels, 0, 0xdd}, {fill_quad_pixels, 1, 0xdd},  {fill_quad_pixels, 0, 0xdd},
    {fill_quad_pixels, 1, 0xdd}, {fill_quad_pixels, 2, 0xdd},  {fill_quad_pixels, 3, 0xdd},
    {fill_quad_pixels, 4, 0xdd}, {fill_quad_pixels, 5, 0xdd},
};

enum FillQuadCalled : uint8_t {
    fill_quad_calls_holder,
    fill_quad_calls_enter,
    fill_quad_calls_query,
    fill_quad_calls_alloc,
    fill_quad_calls_bind,
    fill_quad_calls_state,
    fill_quad_calls_draw,
    fill_quad_calls_release,
    fill_quad_calls_dispose,
    fill_quad_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillQuadCall {
    FillQuadCalled called{};
    uint8_t argument_count{};
    FillQuadRef arguments[6]{};
    FillQuadRef result{};
};

inline constexpr FillQuadCall fill_quad_calls[] = {
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_enter, 1, {{fill_quad_holder, 0}}, {fill_quad_device, 0}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 9}}, {-1, 3}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 10}}, {-1, 2}},
    {fill_quad_calls_alloc, 1, {{-1, 12}}, {fill_quad_pixels, 0}},
    {fill_quad_calls_bind,
     6,
     {{fill_quad_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {fill_quad_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_quad_calls_state, 2, {{fill_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_quad_calls_draw, 3, {{fill_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_release, 2, {{fill_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_dispose, 1, {{fill_quad_pixels, 0}}, {-1, 0}},
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_leave, 1, {{fill_quad_holder, 0}}, {-1, 0}},
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_enter, 1, {{fill_quad_holder, 0}}, {fill_quad_device, 0}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 9}}, {-1, 1}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 10}}, {-1, 1}},
    {fill_quad_calls_alloc, 1, {{-1, 2}}, {fill_quad_pixels, 0}},
    {fill_quad_calls_bind,
     6,
     {{fill_quad_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {fill_quad_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_quad_calls_state, 2, {{fill_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_quad_calls_draw, 3, {{fill_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_release, 2, {{fill_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_dispose, 1, {{fill_quad_pixels, 0}}, {-1, 0}},
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_leave, 1, {{fill_quad_holder, 0}}, {-1, 0}},
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_enter, 1, {{fill_quad_holder, 0}}, {fill_quad_device, 0}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 9}}, {-1, 1}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 10}}, {-1, 0}},
    {fill_quad_calls_alloc, 1, {{-1, 0}}, {fill_quad_pixels, 0}},
    {fill_quad_calls_bind,
     6,
     {{fill_quad_device, 0}, {-1, 2}, {-1, 1}, {-1, 0}, {fill_quad_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_quad_calls_state, 2, {{fill_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_quad_calls_draw, 3, {{fill_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_release, 2, {{fill_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_dispose, 1, {{fill_quad_pixels, 0}}, {-1, 0}},
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_leave, 1, {{fill_quad_holder, 0}}, {-1, 0}},
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_enter, 1, {{fill_quad_holder, 0}}, {fill_quad_device, 0}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 9}}, {-1, 1}},
    {fill_quad_calls_query, 2, {{fill_quad_device, 0}, {-1, 10}}, {-1, 3}},
    {fill_quad_calls_alloc, 1, {{-1, 6}}, {fill_quad_pixels, 0}},
    {fill_quad_calls_bind,
     6,
     {{fill_quad_device, 0}, {-1, 2}, {-1, 1}, {-1, 3}, {fill_quad_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_quad_calls_state, 2, {{fill_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_quad_calls_draw, 3, {{fill_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_release, 2, {{fill_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_quad_calls_dispose, 1, {{fill_quad_pixels, 0}}, {-1, 0}},
    {fill_quad_calls_holder, 0, {}, {fill_quad_holder, 0}},
    {fill_quad_calls_leave, 1, {{fill_quad_holder, 0}}, {-1, 0}},
};
// End of reference cases wrsnnmmrms.

// Reference cases, generated: set zjrtxgjggr, 7 cases. Do not edit by hand.
enum FillRectBuffer : int8_t {
    fill_rect_obj,
    fill_rect_colors,
    fill_rect_device,
    fill_rect_holder,
    fill_rect_pixels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillRectCase {
    FillRectRef self{};
    int32_t x{};
    int32_t y{};
    int32_t w{};
    int32_t h{};
    int32_t index{};
    FillRectRef obj_begin{};
    FillRectRef obj_end{};
    FillRectRef obj_limit{};
    uint8_t colors_data[15]{};
    uint8_t enabled{};
    /// Index into fill_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FillRectCase fill_rect_cases[] = {
    {{fill_rect_obj, 0},
     -7,
     17,
     35,
     19,
     1,
     {fill_rect_colors, 0},
     {fill_rect_colors, 15},
     {fill_rect_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     1u,
     0,
     12,
     0,
     13},
    {{fill_rect_obj, 0},
     2147483647,
     (-2147483647 - 1),
     2,
     -5,
     1,
     {fill_rect_colors, 0},
     {fill_rect_colors, 15},
     {fill_rect_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 129u, 0u, 33u, 44u, 55u, 66u, 0u},
     1u,
     12,
     2,
     13,
     13},
    {{fill_rect_obj, 0},
     -7,
     17,
     35,
     19,
     1,
     {fill_rect_colors, 0},
     {fill_rect_colors, 15},
     {fill_rect_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     0u,
     14,
     12,
     26,
     13},
    {{fill_rect_obj, 0},
     -7,
     17,
     35,
     19,
     3,
     {fill_rect_colors, 0},
     {fill_rect_colors, 15},
     {fill_rect_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     1u,
     26,
     0,
     39,
     0},
    {{fill_rect_obj, 0},
     -7,
     17,
     35,
     19,
     1,
     {fill_rect_colors, 0},
     {fill_rect_colors, 15},
     {fill_rect_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 2u, 33u, 44u, 55u, 66u, 0u},
     1u,
     26,
     0,
     39,
     0},
    {{fill_rect_obj, 0},
     -7,
     17,
     35,
     19,
     -1,
     {fill_rect_colors, 0},
     {fill_rect_colors, 15},
     {fill_rect_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     1u,
     26,
     0,
     39,
     0},
    {{fill_rect_obj, 0},
     -7,
     17,
     35,
     19,
     0,
     {fill_rect_colors, 0},
     {fill_rect_colors, 15},
     {fill_rect_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     1u,
     26,
     6,
     39,
     13},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillRectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillRectChange fill_rect_changes[] = {
    {fill_rect_pixels, 0, 0x45},  {fill_rect_pixels, 1, 0xdd},  {fill_rect_pixels, 2, 0x45},
    {fill_rect_pixels, 3, 0xdd},  {fill_rect_pixels, 4, 0x45},  {fill_rect_pixels, 5, 0xdd},
    {fill_rect_pixels, 6, 0x45},  {fill_rect_pixels, 7, 0xdd},  {fill_rect_pixels, 8, 0x45},
    {fill_rect_pixels, 9, 0xdd},  {fill_rect_pixels, 10, 0x45}, {fill_rect_pixels, 11, 0xdd},
    {fill_rect_pixels, 0, 0x45},  {fill_rect_pixels, 1, 0xdd},  {fill_rect_pixels, 0, 0x45},
    {fill_rect_pixels, 1, 0xdd},  {fill_rect_pixels, 2, 0x45},  {fill_rect_pixels, 3, 0xdd},
    {fill_rect_pixels, 4, 0x45},  {fill_rect_pixels, 5, 0xdd},  {fill_rect_pixels, 6, 0x45},
    {fill_rect_pixels, 7, 0xdd},  {fill_rect_pixels, 8, 0x45},  {fill_rect_pixels, 9, 0xdd},
    {fill_rect_pixels, 10, 0x45}, {fill_rect_pixels, 11, 0xdd}, {fill_rect_pixels, 1, 0x80},
    {fill_rect_pixels, 3, 0x80},  {fill_rect_pixels, 5, 0x80},  {fill_rect_pixels, 7, 0x80},
    {fill_rect_pixels, 9, 0x80},  {fill_rect_pixels, 11, 0x80},
};

enum FillRectCalled : uint8_t {
    fill_rect_calls_holder,
    fill_rect_calls_enter,
    fill_rect_calls_query,
    fill_rect_calls_alloc,
    fill_rect_calls_bind,
    fill_rect_calls_state,
    fill_rect_calls_draw,
    fill_rect_calls_release,
    fill_rect_calls_dispose,
    fill_rect_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillRectCall {
    FillRectCalled called{};
    uint8_t argument_count{};
    FillRectRef arguments[6]{};
    FillRectRef result{};
};

inline constexpr FillRectCall fill_rect_calls[] = {
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_enter, 1, {{fill_rect_holder, 0}}, {fill_rect_device, 0}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 9}}, {-1, 3}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 10}}, {-1, 2}},
    {fill_rect_calls_alloc, 1, {{-1, 12}}, {fill_rect_pixels, 0}},
    {fill_rect_calls_bind,
     6,
     {{fill_rect_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {fill_rect_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 5}}, {-1, 0}},
    {fill_rect_calls_draw, 3, {{fill_rect_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_release, 2, {{fill_rect_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_rect_calls_dispose, 1, {{fill_rect_pixels, 0}}, {-1, 0}},
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_leave, 1, {{fill_rect_holder, 0}}, {-1, 0}},
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_enter, 1, {{fill_rect_holder, 0}}, {fill_rect_device, 0}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {fill_rect_calls_alloc, 1, {{-1, 2}}, {fill_rect_pixels, 0}},
    {fill_rect_calls_bind,
     6,
     {{fill_rect_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {fill_rect_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 6}}, {-1, 0}},
    {fill_rect_calls_draw, 3, {{fill_rect_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_release, 2, {{fill_rect_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_rect_calls_dispose, 1, {{fill_rect_pixels, 0}}, {-1, 0}},
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_leave, 1, {{fill_rect_holder, 0}}, {-1, 0}},
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_enter, 1, {{fill_rect_holder, 0}}, {fill_rect_device, 0}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 9}}, {-1, 3}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 10}}, {-1, 2}},
    {fill_rect_calls_alloc, 1, {{-1, 12}}, {fill_rect_pixels, 0}},
    {fill_rect_calls_bind,
     6,
     {{fill_rect_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {fill_rect_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 6}}, {-1, 0}},
    {fill_rect_calls_draw, 3, {{fill_rect_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_release, 2, {{fill_rect_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_rect_calls_dispose, 1, {{fill_rect_pixels, 0}}, {-1, 0}},
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_leave, 1, {{fill_rect_holder, 0}}, {-1, 0}},
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_enter, 1, {{fill_rect_holder, 0}}, {fill_rect_device, 0}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 9}}, {-1, 3}},
    {fill_rect_calls_query, 2, {{fill_rect_device, 0}, {-1, 10}}, {-1, 2}},
    {fill_rect_calls_alloc, 1, {{-1, 12}}, {fill_rect_pixels, 0}},
    {fill_rect_calls_bind,
     6,
     {{fill_rect_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {fill_rect_pixels, 0}, {-1, 0}},
     {-1, 777}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 6}}, {-1, 0}},
    {fill_rect_calls_draw, 3, {{fill_rect_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_release, 2, {{fill_rect_device, 0}, {-2, 0}}, {-1, 0}},
    {fill_rect_calls_state, 2, {{fill_rect_device, 0}, {-1, 4}}, {-1, 0}},
    {fill_rect_calls_dispose, 1, {{fill_rect_pixels, 0}}, {-1, 0}},
    {fill_rect_calls_holder, 0, {}, {fill_rect_holder, 0}},
    {fill_rect_calls_leave, 1, {{fill_rect_holder, 0}}, {-1, 0}},
};
// End of reference cases zjrtxgjggr.

// Reference cases, generated: set yvkrpwzvtz, 8 cases. Do not edit by hand.
enum FreeColorBuffer : int8_t { free_color_obj, free_color_colors };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreeColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FreeColorCase {
    FreeColorRef self{};
    int32_t index{};
    FreeColorRef obj_begin{};
    FreeColorRef obj_end{};
    FreeColorRef obj_limit{};
    uint8_t colors_data[15]{};
    /// Index into free_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FreeColorCase free_color_cases[] = {
    {{free_color_obj, 0},
     -2,
     {free_color_colors, 0},
     {free_color_colors, 15},
     {free_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     0,
     0},
    {{free_color_obj, 0},
     -1,
     {free_color_colors, 0},
     {free_color_colors, 15},
     {free_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     0,
     0},
    {{free_color_obj, 0},
     0,
     {free_color_colors, 0},
     {free_color_colors, 15},
     {free_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     0,
     1},
    {{free_color_obj, 0},
     1,
     {free_color_colors, 0},
     {free_color_colors, 15},
     {free_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     1,
     1},
    {{free_color_obj, 0},
     2,
     {free_color_colors, 0},
     {free_color_colors, 15},
     {free_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     2,
     1},
    {{free_color_obj, 0},
     3,
     {free_color_colors, 0},
     {free_color_colors, 15},
     {free_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     3,
     0},
    {{free_color_obj, 0},
     1,
     {free_color_colors, 0},
     {free_color_colors, 15},
     {free_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 9u, 33u, 44u, 55u, 66u, 0u},
     3,
     0},
    {{free_color_obj, 0},
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreeColorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FreeColorChange free_color_changes[] = {
    {free_color_colors, 4, 0x01},
    {free_color_colors, 9, 0x01},
    {free_color_colors, 14, 0x01},
};
// End of reference cases yvkrpwzvtz.

// Reference cases, generated: set wkqpxnrrzq, 10 cases. Do not edit by hand.
enum LoadCursorBuffer : int8_t {
    load_cursor_obj,
    load_cursor_images,
    load_cursor_left,
    load_cursor_right,
    load_cursor_existing,
    load_cursor_blank,
    load_cursor_copies,
    load_cursor_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadCursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadCursorCase {
    const char* name{};
    LoadCursorRef self{};
    LoadCursorRef path{};
    LoadCursorRef label{};
    LoadCursorRef obj_images{};
    int32_t result{};
    /// Index into load_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadCursorCase load_cursor_cases[] = {
    {"null", {load_cursor_obj, 0}, {-1, 0}, {load_cursor_right, 0}, {-1, 0}, -1, 0, 0, 0, 0},
    {"null2", {load_cursor_obj, 0}, {load_cursor_left, 0}, {-1, 0}, {-1, 0}, -1, 0, 0, 0, 0},
    {"last",
     {load_cursor_obj, 0},
     {load_cursor_left, 0},
     {load_cursor_right, 0},
     {-1, 0},
     31,
     0,
     1,
     0,
     0},
    {"empty",
     {load_cursor_obj, 0},
     {load_cursor_blank, 0},
     {load_cursor_blank, 0},
     {-1, 0},
     0,
     1,
     1,
     0,
     0},
    {"full",
     {load_cursor_obj, 0},
     {load_cursor_left, 0},
     {load_cursor_right, 0},
     {-1, 0},
     -1,
     2,
     0,
     0,
     0},
    {"slot31",
     {load_cursor_obj, 0},
     {load_cursor_left, 0},
     {load_cursor_right, 0},
     {-1, 0},
     31,
     2,
     21,
     0,
     6},
    {"many",
     {load_cursor_obj, 0},
     {load_cursor_left, 0},
     {load_cursor_right, 0},
     {load_cursor_images, 0},
     0,
     23,
     28,
     6,
     15},
    {"zero",
     {load_cursor_obj, 0},
     {load_cursor_left, 0},
     {load_cursor_right, 0},
     {load_cursor_images, 0},
     0,
     51,
     9,
     21,
     5},
    {"negative",
     {load_cursor_obj, 0},
     {load_cursor_left, 0},
     {load_cursor_right, 0},
     {load_cursor_images, 0},
     0,
     60,
     9,
     26,
     5},
    {"different",
     {load_cursor_obj, 0},
     {load_cursor_left, 0},
     {load_cursor_right, 0},
     {load_cursor_images, 0},
     0,
     69,
     28,
     31,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadCursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadCursorChange load_cursor_changes[] = {
    {load_cursor_obj, 1004, 0x01},  {load_cursor_obj, 12, 0x01},    {load_cursor_obj, 997, 0x1a},
    {load_cursor_obj, 1000, 0x03},  {load_cursor_obj, 1001, 0x1a},  {load_cursor_obj, 1004, 0x01},
    {load_cursor_obj, 1017, 0x1b},  {load_cursor_obj, 1019, 0x38},  {load_cursor_obj, 1020, 0x04},
    {load_cursor_obj, 1021, 0x1b},  {load_cursor_obj, 1023, 0x38},  {load_cursor_obj, 1024, 0x04},
    {load_cursor_obj, 1025, 0x1b},  {load_cursor_obj, 1027, 0x38},  {load_cursor_copies, 0, 0x41},
    {load_cursor_copies, 1, 0x31},  {load_cursor_copies, 3, 0x42},  {load_cursor_copies, 4, 0x65},
    {load_cursor_copies, 5, 0x65},  {load_cursor_frames, 0, 0xff},  {load_cursor_frames, 1, 0xff},
    {load_cursor_frames, 2, 0xff},  {load_cursor_frames, 3, 0xff},  {load_cursor_obj, 5, 0x1a},
    {load_cursor_obj, 8, 0x03},     {load_cursor_obj, 9, 0x1a},     {load_cursor_obj, 12, 0x01},
    {load_cursor_obj, 24, 0x0c},    {load_cursor_obj, 25, 0x1b},    {load_cursor_obj, 27, 0x38},
    {load_cursor_obj, 28, 0x1c},    {load_cursor_obj, 29, 0x1b},    {load_cursor_obj, 31, 0x38},
    {load_cursor_obj, 32, 0x1c},    {load_cursor_obj, 33, 0x1b},    {load_cursor_obj, 35, 0x38},
    {load_cursor_copies, 0, 0x41},  {load_cursor_copies, 1, 0x31},  {load_cursor_copies, 3, 0x42},
    {load_cursor_copies, 4, 0x65},  {load_cursor_copies, 5, 0x65},  {load_cursor_frames, 0, 0x0b},
    {load_cursor_frames, 4, 0x0b},  {load_cursor_frames, 8, 0x2d},  {load_cursor_frames, 12, 0x0b},
    {load_cursor_frames, 16, 0x2d}, {load_cursor_frames, 20, 0xff}, {load_cursor_frames, 21, 0xff},
    {load_cursor_frames, 22, 0xff}, {load_cursor_frames, 23, 0xff}, {load_cursor_frames, 24, 0x17},
    {load_cursor_obj, 5, 0x1a},     {load_cursor_obj, 8, 0x03},     {load_cursor_obj, 9, 0x1a},
    {load_cursor_obj, 12, 0x01},    {load_cursor_copies, 0, 0x41},  {load_cursor_copies, 1, 0x31},
    {load_cursor_copies, 3, 0x42},  {load_cursor_copies, 4, 0x65},  {load_cursor_copies, 5, 0x65},
    {load_cursor_obj, 5, 0x1a},     {load_cursor_obj, 8, 0x03},     {load_cursor_obj, 9, 0x1a},
    {load_cursor_obj, 12, 0x01},    {load_cursor_copies, 0, 0x41},  {load_cursor_copies, 1, 0x31},
    {load_cursor_copies, 3, 0x42},  {load_cursor_copies, 4, 0x65},  {load_cursor_copies, 5, 0x65},
    {load_cursor_obj, 5, 0x1a},     {load_cursor_obj, 8, 0x03},     {load_cursor_obj, 9, 0x1a},
    {load_cursor_obj, 12, 0x01},    {load_cursor_obj, 24, 0x0c},    {load_cursor_obj, 25, 0x1b},
    {load_cursor_obj, 27, 0x38},    {load_cursor_obj, 28, 0x1c},    {load_cursor_obj, 29, 0x1b},
    {load_cursor_obj, 31, 0x38},    {load_cursor_obj, 32, 0x1c},    {load_cursor_obj, 33, 0x1b},
    {load_cursor_obj, 35, 0x38},    {load_cursor_copies, 0, 0x41},  {load_cursor_copies, 1, 0x31},
    {load_cursor_copies, 3, 0x42},  {load_cursor_copies, 4, 0x65},  {load_cursor_copies, 5, 0x65},
    {load_cursor_frames, 0, 0x0b},  {load_cursor_frames, 4, 0x0b},  {load_cursor_frames, 8, 0x2d},
    {load_cursor_frames, 12, 0x0b}, {load_cursor_frames, 16, 0x2d}, {load_cursor_frames, 20, 0xff},
    {load_cursor_frames, 21, 0xff}, {load_cursor_frames, 22, 0xff}, {load_cursor_frames, 23, 0xff},
    {load_cursor_frames, 24, 0x17},
};

enum LoadCursorCalled : uint8_t {
    load_cursor_calls_alloc,
    load_cursor_calls_dispose,
    load_cursor_calls_count,
    load_cursor_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadCursorCall {
    LoadCursorCalled called{};
    uint8_t argument_count{};
    LoadCursorRef arguments[5]{};
    LoadCursorRef result{};
};

inline constexpr LoadCursorCall load_cursor_calls[] = {
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 3}}, {load_cursor_copies, 0}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_copies, 3}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_frames, 0}},
    {load_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 3}}, {load_cursor_copies, 0}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_copies, 3}},
    {load_cursor_calls_count,
     4,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 0}},
     {-1, 4}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 0}, {-1, 9}},
     {-1, 11}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_frames, 0}},
    {load_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 1}, {-1, 9}},
     {-1, 45}},
    {load_cursor_calls_alloc, 1, {{-1, 8}}, {load_cursor_frames, 4}},
    {load_cursor_calls_dispose, 1, {{load_cursor_frames, 0}}, {-1, 0}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 2}, {-1, 9}},
     {-1, 4294967295}},
    {load_cursor_calls_alloc, 1, {{-1, 16}}, {load_cursor_frames, 12}},
    {load_cursor_calls_dispose, 1, {{load_cursor_frames, 4}}, {-1, 0}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 3}, {-1, 9}},
     {-1, 23}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 3}}, {load_cursor_copies, 0}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_copies, 3}},
    {load_cursor_calls_count,
     4,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 0}},
     {-1, 0}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 3}}, {load_cursor_copies, 0}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_copies, 3}},
    {load_cursor_calls_count,
     4,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 0}},
     {-1, 4294967295}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 3}}, {load_cursor_copies, 0}},
    {load_cursor_calls_dispose, 1, {{load_cursor_blank, 0}}, {-1, 0}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_copies, 3}},
    {load_cursor_calls_count,
     4,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 0}},
     {-1, 4}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 0}, {-1, 9}},
     {-1, 11}},
    {load_cursor_calls_alloc, 1, {{-1, 4}}, {load_cursor_frames, 0}},
    {load_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 1}, {-1, 9}},
     {-1, 45}},
    {load_cursor_calls_alloc, 1, {{-1, 8}}, {load_cursor_frames, 4}},
    {load_cursor_calls_dispose, 1, {{load_cursor_frames, 0}}, {-1, 0}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 2}, {-1, 9}},
     {-1, 4294967295}},
    {load_cursor_calls_alloc, 1, {{-1, 16}}, {load_cursor_frames, 12}},
    {load_cursor_calls_dispose, 1, {{load_cursor_frames, 4}}, {-1, 0}},
    {load_cursor_calls_load,
     5,
     {{load_cursor_images, 0}, {load_cursor_left, 0}, {load_cursor_right, 0}, {-1, 3}, {-1, 9}},
     {-1, 23}},
};
// End of reference cases wkqpxnrrzq.

// Reference cases, generated: set szwskxkgxg, 5 cases. Do not edit by hand.
enum ReadColorBuffer : int8_t { read_color_obj, read_color_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadColorCase {
    const char* name{};
    ReadColorRef self{};
    ReadColorRef stream{};
    int32_t result{};
    /// Index into read_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadColorCase read_color_cases[] = {
    {"0", {read_color_obj, 0}, {read_color_io, 0}, 0, 0, 5},
    {"1", {read_color_obj, 0}, {read_color_io, 0}, 0, 5, 5},
    {"2", {read_color_obj, 0}, {read_color_io, 0}, 0, 10, 6},
    {"3", {read_color_obj, 0}, {read_color_io, 0}, 0, 16, 6},
    {"4", {read_color_obj, 0}, {read_color_io, 0}, -1, 22, 2},
};

enum ReadColorCalled : uint8_t {
    read_color_calls_number,
    read_color_calls_byte,
    read_color_calls_create
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadColorCall {
    ReadColorCalled called{};
    uint8_t argument_count{};
    ReadColorRef arguments[5]{};
    ReadColorRef result{};
};

inline constexpr ReadColorCall read_color_calls[] = {
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_create,
     5,
     {{read_color_obj, 0}, {-1, 167}, {-1, 167}, {-1, 167}, {-1, 255}},
     {-1, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_create,
     5,
     {{read_color_obj, 0}, {-1, 167}, {-1, 167}, {-1, 167}, {-1, 255}},
     {-1, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_byte, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_create,
     5,
     {{read_color_obj, 0}, {-1, 167}, {-1, 167}, {-1, 167}, {-1, 167}},
     {-1, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_create,
     5,
     {{read_color_obj, 0}, {-1, 3}, {-1, 3}, {-1, 3}, {-1, 3}},
     {-1, 0}},
    {read_color_calls_number, 2, {{read_color_io, 0}, {-2, 0}}, {read_color_io, 0}},
    {read_color_calls_create,
     5,
     {{read_color_obj, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 4294967295}},
};
// End of reference cases szwskxkgxg.

// Reference cases, generated: set zryhrrsqrq, 2 cases. Do not edit by hand.
enum NumericColorBuffer : int8_t { numeric_color_obj, numeric_color_io, numeric_color_fresh };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NumericColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NumericColorCase {
    const char* name{};
    NumericColorRef self{};
    NumericColorRef stream{};
    int32_t result{};
    /// Index into numeric_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into numeric_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NumericColorCase numeric_color_cases[] = {
    {"3 600 -7 42 255", {numeric_color_obj, 0}, {numeric_color_io, 0}, 0, 0, 13, 0, 7},
    {"3 -5 2 3 4", {numeric_color_obj, 0}, {numeric_color_io, 0}, -1, 13, 0, 7, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NumericColorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NumericColorChange numeric_color_changes[] = {
    {numeric_color_obj, 9, 0x12},
    {numeric_color_obj, 11, 0x38},
    {numeric_color_obj, 12, 0x05},
    {numeric_color_obj, 13, 0x12},
    {numeric_color_obj, 15, 0x38},
    {numeric_color_obj, 16, 0x05},
    {numeric_color_obj, 17, 0x12},
    {numeric_color_obj, 19, 0x38},
    {numeric_color_fresh, 0, 0x00},
    {numeric_color_fresh, 1, 0x2a},
    {numeric_color_fresh, 2, 0xff},
    {numeric_color_fresh, 3, 0xff},
    {numeric_color_fresh, 4, 0x00},
};

enum NumericColorCalled : uint8_t {
    numeric_color_calls_number,
    numeric_color_calls_alloc,
    numeric_color_calls_dispose
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NumericColorCall {
    NumericColorCalled called{};
    uint8_t argument_count{};
    NumericColorRef arguments[2]{};
    NumericColorRef result{};
};

inline constexpr NumericColorCall numeric_color_calls[] = {
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_alloc, 1, {{-1, 5}}, {numeric_color_fresh, 0}},
    {numeric_color_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
    {numeric_color_calls_number, 2, {{numeric_color_io, 0}, {-2, 0}}, {numeric_color_io, 0}},
};
// End of reference cases zryhrrsqrq.

// Reference cases, generated: set thxxzptsss, 4 cases. Do not edit by hand.
enum ReadEntryBuffer : int8_t { read_entry_obj, read_entry_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadEntryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadEntryCase {
    const char* name{};
    ReadEntryRef self{};
    ReadEntryRef stream{};
    int32_t result{};
    /// Index into read_entry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadEntryCase read_entry_cases[] = {
    {"case 0", {read_entry_obj, 0}, {read_entry_io, 0}, -1, 0, 7},
    {"a", {read_entry_obj, 0}, {read_entry_io, 0}, 0, 7, 8},
    {"A b", {read_entry_obj, 0}, {read_entry_io, 0}, 0, 15, 8},
    {"long", {read_entry_obj, 0}, {read_entry_io, 0}, 0, 23, 8},
};

enum ReadEntryCalled : uint8_t {
    read_entry_calls_number,
    read_entry_calls_ignore,
    read_entry_calls_read,
    read_entry_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadEntryCall {
    ReadEntryCalled called{};
    uint8_t argument_count{};
    ReadEntryRef arguments[3]{};
    ReadEntryRef result{};
};

inline constexpr ReadEntryCall read_entry_calls[] = {
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 0}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 0}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 1}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 1}}, {read_entry_io, 0}},
    {read_entry_calls_load, 3, {{read_entry_obj, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 3}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 3}}, {read_entry_io, 0}},
    {read_entry_calls_load, 3, {{read_entry_obj, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 511}}, {read_entry_io, 0}},
    {read_entry_calls_number, 2, {{read_entry_io, 0}, {-2, 0}}, {read_entry_io, 0}},
    {read_entry_calls_ignore,
     3,
     {{read_entry_io, 0}, {-1, 2147483647}, {-1, 32}},
     {read_entry_io, 0}},
    {read_entry_calls_read, 3, {{read_entry_io, 0}, {-2, 0}, {-1, 511}}, {read_entry_io, 0}},
    {read_entry_calls_load, 3, {{read_entry_obj, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases thxxzptsss.

// Reference cases, generated: set tgmrmqysqq, 7 cases. Do not edit by hand.
enum ReleaseCursorBuffer : int8_t {
    release_cursor_obj,
    release_cursor_images,
    release_cursor_frames,
    release_cursor_names,
    release_cursor_empty
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseCursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCursorCase {
    ReleaseCursorRef self{};
    int32_t index{};
    ReleaseCursorRef obj_path{};
    ReleaseCursorRef obj_label{};
    uint32_t obj_count{};
    uint32_t obj_frame{};
    ReleaseCursorRef obj_begin{};
    ReleaseCursorRef obj_end{};
    ReleaseCursorRef obj_cap{};
    ReleaseCursorRef obj_images{};
    int32_t frames_ids[3]{};
    /// Index into release_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCursorCase release_cursor_cases[] = {
    {{release_cursor_obj, 0},
     -1,
     {release_cursor_names, 0},
     {release_cursor_names, 4},
     1u,
     7u,
     {release_cursor_frames, 0},
     {release_cursor_frames, 12},
     {release_cursor_frames, 16},
     {release_cursor_images, 0},
     {87, -1, 14},
     0,
     0,
     0,
     0},
    {{release_cursor_obj, 0},
     0,
     {release_cursor_names, 0},
     {release_cursor_names, 4},
     1u,
     7u,
     {release_cursor_frames, 0},
     {release_cursor_frames, 12},
     {release_cursor_frames, 16},
     {release_cursor_images, 0},
     {87, -1, 14},
     0,
     0,
     0,
     0},
    {{release_cursor_obj, 0},
     31,
     {release_cursor_names, 0},
     {release_cursor_names, 4},
     1u,
     7u,
     {release_cursor_frames, 0},
     {release_cursor_frames, 12},
     {release_cursor_frames, 16},
     {release_cursor_images, 0},
     {87, -1, 14},
     0,
     8,
     0,
     7},
    {{release_cursor_obj, 0},
     32,
     {release_cursor_names, 0},
     {release_cursor_names, 4},
     1u,
     7u,
     {release_cursor_frames, 0},
     {release_cursor_frames, 12},
     {release_cursor_frames, 16},
     {release_cursor_images, 0},
     {87, -1, 14},
     8,
     0,
     7,
     0},
    {{release_cursor_obj, 0},
     31,
     {release_cursor_names, 0},
     {release_cursor_names, 4},
     0u,
     7u,
     {release_cursor_frames, 0},
     {release_cursor_frames, 12},
     {release_cursor_frames, 16},
     {release_cursor_images, 0},
     {87, -1, 14},
     8,
     0,
     7,
     0},
    {{release_cursor_obj, 0},
     31,
     {release_cursor_names, 0},
     {release_cursor_names, 4},
     2u,
     7u,
     {release_cursor_frames, 0},
     {release_cursor_frames, 12},
     {release_cursor_frames, 16},
     {release_cursor_images, 0},
     {87, -1, 14},
     8,
     1,
     7,
     0},
    {{release_cursor_obj, 0},
     31,
     {release_cursor_names, 0},
     {release_cursor_names, 4},
     1u,
     7u,
     {release_cursor_frames, 0},
     {release_cursor_frames, 12},
     {release_cursor_frames, 16},
     {-1, 0},
     {87, -1, 14},
     9,
     8,
     7,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseCursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseCursorChange release_cursor_changes[] = {
    {release_cursor_obj, 997, 0x18},
    {release_cursor_obj, 1000, 0x01},
    {release_cursor_obj, 1001, 0x18},
    {release_cursor_obj, 1004, 0x00},
    {release_cursor_obj, 1008, 0x00},
    {release_cursor_obj, 1020, 0x00},
    {release_cursor_empty, 0, 0x00},
    {release_cursor_empty, 1, 0x00},
    {release_cursor_obj, 1004, 0x01},
    {release_cursor_obj, 997, 0x18},
    {release_cursor_obj, 1000, 0x01},
    {release_cursor_obj, 1001, 0x18},
    {release_cursor_obj, 1004, 0x00},
    {release_cursor_obj, 1008, 0x00},
    {release_cursor_obj, 1020, 0x00},
    {release_cursor_empty, 0, 0x00},
    {release_cursor_empty, 1, 0x00},
};

enum ReleaseCursorCalled : uint8_t {
    release_cursor_calls_dispose,
    release_cursor_calls_alloc,
    release_cursor_calls_drop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCursorCall {
    ReleaseCursorCalled called{};
    uint8_t argument_count{};
    ReleaseCursorRef arguments[2]{};
    ReleaseCursorRef result{};
};

inline constexpr ReleaseCursorCall release_cursor_calls[] = {
    {release_cursor_calls_dispose, 1, {{release_cursor_names, 0}}, {-1, 0}},
    {release_cursor_calls_alloc, 1, {{-1, 1}}, {release_cursor_empty, 0}},
    {release_cursor_calls_dispose, 1, {{release_cursor_names, 4}}, {-1, 0}},
    {release_cursor_calls_alloc, 1, {{-1, 1}}, {release_cursor_empty, 1}},
    {release_cursor_calls_drop, 2, {{release_cursor_images, 0}, {-1, 87}}, {-1, 0}},
    {release_cursor_calls_drop, 2, {{release_cursor_images, 0}, {-1, 4294967295}}, {-1, 0}},
    {release_cursor_calls_drop, 2, {{release_cursor_images, 0}, {-1, 14}}, {-1, 0}},
    {release_cursor_calls_dispose, 1, {{release_cursor_names, 0}}, {-1, 0}},
    {release_cursor_calls_alloc, 1, {{-1, 1}}, {release_cursor_empty, 0}},
    {release_cursor_calls_dispose, 1, {{release_cursor_names, 4}}, {-1, 0}},
    {release_cursor_calls_alloc, 1, {{-1, 1}}, {release_cursor_empty, 1}},
};
// End of reference cases tgmrmqysqq.

// Reference cases, generated: set yztwmxztng, 11 cases. Do not edit by hand.
enum SetActiveBuffer : int8_t { set_active_obj };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetActiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetActiveCase {
    SetActiveRef self{};
    int32_t index{};
    uint32_t obj_first{};
    uint32_t obj_last{};
    int32_t obj_active{};
    /// Index into set_active_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetActiveCase set_active_cases[] = {
    {{set_active_obj, 0}, -2, 4u, 9u, 11, 0, 0},
    {{set_active_obj, 0}, -1, 4u, 9u, 11, 0, 4},
    {{set_active_obj, 0}, 0, 4u, 9u, 11, 4, 1},
    {{set_active_obj, 0}, 1, 4u, 9u, 11, 5, 0},
    {{set_active_obj, 0}, 30, 4u, 9u, 11, 5, 0},
    {{set_active_obj, 0}, 31, 4u, 9u, 11, 5, 1},
    {{set_active_obj, 0}, 32, 4u, 9u, 11, 6, 0},
    {{set_active_obj, 0}, 0, 0u, 0u, 11, 6, 0},
    {{set_active_obj, 0}, 31, 0u, 0u, 11, 6, 0},
    {{set_active_obj, 0}, 0, 4294967295u, 2u, 11, 6, 1},
    {{set_active_obj, 0}, 31, 1u, 255u, 11, 7, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetActiveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetActiveChange set_active_changes[] = {
    {set_active_obj, 1037, 0xff},
    {set_active_obj, 1038, 0xff},
    {set_active_obj, 1039, 0xff},
    {set_active_obj, 1040, 0xff},
    {set_active_obj, 1037, 0x00},
    {set_active_obj, 1037, 0x1f},
    {set_active_obj, 1037, 0x00},
    {set_active_obj, 1037, 0x1f},
};
// End of reference cases yztwmxztng.

// Reference cases, generated: set xqjhnrknvm, 1 case. Do not edit by hand.
enum SingleNameBuffer : int8_t {
    single_name_obj,
    single_name_io,
    single_name_table,
    single_name_second,
    single_name_sink
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SingleNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SingleNameCase {
    SingleNameRef self{};
    SingleNameRef stream{};
    int32_t result{};
    /// Index into single_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into single_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SingleNameCase single_name_cases[] = {
    {{single_name_obj, 0}, {single_name_io, 0}, -1, 0, 2, 0, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SingleNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SingleNameChange single_name_changes[] = {
    {single_name_io, 4, 0x03},
    {single_name_sink, 1, 0x17},
};

enum SingleNameCalled : uint8_t {
    single_name_calls_number,
    single_name_calls_ignore,
    single_name_calls_prepare,
    single_name_calls_first,
    single_name_calls_second
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SingleNameCall {
    SingleNameCalled called{};
    uint8_t argument_count{};
    SingleNameRef arguments[3]{};
    SingleNameRef result{};
};

inline constexpr SingleNameCall single_name_calls[] = {
    {single_name_calls_number, 2, {{single_name_io, 0}, {-2, 0}}, {single_name_io, 0}},
    {single_name_calls_number, 2, {{single_name_io, 0}, {-2, 0}}, {single_name_io, 0}},
    {single_name_calls_ignore,
     3,
     {{single_name_io, 0}, {-1, 2147483647}, {-1, 32}},
     {single_name_io, 0}},
    {single_name_calls_prepare, 2, {{single_name_io, 0}, {-1, 1}}, {-1, 1}},
    {single_name_calls_first, 3, {{single_name_sink, 0}, {-2, 0}, {-1, 3}}, {-1, 3}},
    {single_name_calls_number, 2, {{single_name_io, 0}, {-2, 0}}, {single_name_io, 0}},
    {single_name_calls_ignore,
     3,
     {{single_name_io, 0}, {-1, 2147483647}, {-1, 32}},
     {single_name_io, 0}},
    {single_name_calls_prepare, 2, {{single_name_io, 0}, {-1, 1}}, {-1, 1}},
    {single_name_calls_second, 3, {{single_name_sink, 0}, {-2, 0}, {-1, 3}}, {-1, 3}},
};
// End of reference cases xqjhnrknvm.

// Reference cases, generated: set zjrgjrwttz, 1 case. Do not edit by hand.
enum EmptySequenceBuffer : int8_t { empty_sequence_obj, empty_sequence_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EmptySequenceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EmptySequenceCase {
    const char* name{};
    EmptySequenceRef self{};
    EmptySequenceRef stream{};
    int32_t result{};
    /// Index into empty_sequence_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EmptySequenceCase empty_sequence_cases[] = {
    {"1 1 x 0 ", {empty_sequence_obj, 0}, {empty_sequence_io, 0}, -1, 0, 7},
};

enum EmptySequenceCalled : uint8_t {
    empty_sequence_calls_number,
    empty_sequence_calls_ignore,
    empty_sequence_calls_read
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EmptySequenceCall {
    EmptySequenceCalled called{};
    uint8_t argument_count{};
    EmptySequenceRef arguments[3]{};
    EmptySequenceRef result{};
};

inline constexpr EmptySequenceCall empty_sequence_calls[] = {
    {empty_sequence_calls_number, 2, {{empty_sequence_io, 0}, {-2, 0}}, {empty_sequence_io, 0}},
    {empty_sequence_calls_number, 2, {{empty_sequence_io, 0}, {-2, 0}}, {empty_sequence_io, 0}},
    {empty_sequence_calls_ignore,
     3,
     {{empty_sequence_io, 0}, {-1, 2147483647}, {-1, 32}},
     {empty_sequence_io, 0}},
    {empty_sequence_calls_read,
     3,
     {{empty_sequence_io, 0}, {-2, 0}, {-1, 1}},
     {empty_sequence_io, 0}},
    {empty_sequence_calls_number, 2, {{empty_sequence_io, 0}, {-2, 0}}, {empty_sequence_io, 0}},
    {empty_sequence_calls_ignore,
     3,
     {{empty_sequence_io, 0}, {-1, 2147483647}, {-1, 32}},
     {empty_sequence_io, 0}},
    {empty_sequence_calls_read,
     3,
     {{empty_sequence_io, 0}, {-2, 0}, {-1, 0}},
     {empty_sequence_io, 0}},
};
// End of reference cases zjrgjrwttz.

// Reference cases, generated: set nyzrztzgqr, 1 case. Do not edit by hand.
enum StartBrushBuffer : int8_t { start_brush_obj };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartBrushRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartBrushCase {
    StartBrushRef self{};
    StartBrushRef result{};
    /// Index into start_brush_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StartBrushCase start_brush_cases[] = {
    {{start_brush_obj, 0}, {start_brush_obj, 0}, 0, 17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartBrushChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartBrushChange start_brush_changes[] = {
    {start_brush_obj, 0, 0x84},
    {start_brush_obj, 1, 0x57},
    {start_brush_obj, 2, 0x5f},
    {start_brush_obj, 3, 0x00},
    {start_brush_obj, 4, 0x00},
    {start_brush_obj, 8, 0x00},
    {start_brush_obj, 9, 0x00},
    {start_brush_obj, 10, 0x00},
    {start_brush_obj, 11, 0x00},
    {start_brush_obj, 12, 0x00},
    {start_brush_obj, 13, 0x00},
    {start_brush_obj, 14, 0x00},
    {start_brush_obj, 15, 0x00},
    {start_brush_obj, 16, 0x00},
    {start_brush_obj, 17, 0x00},
    {start_brush_obj, 18, 0x00},
    {start_brush_obj, 19, 0x00},
};
// End of reference cases nyzrztzgqr.

// Reference cases, generated: set trknwvjgnh, 1 case. Do not edit by hand.
enum StartCursorBuffer : int8_t { start_cursor_obj, start_cursor_names };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartCursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartCursorCase {
    StartCursorRef self{};
    StartCursorRef result{};
    /// Index into start_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartCursorCase start_cursor_cases[] = {
    {{start_cursor_obj, 0}, {start_cursor_obj, 0}, 0, 1013, 0, 64},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartCursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartCursorChange start_cursor_changes[] = {
    {start_cursor_obj, 0, 0x1c},    {start_cursor_obj, 1, 0x57},    {start_cursor_obj, 2, 0x5f},
    {start_cursor_obj, 3, 0x00},    {start_cursor_obj, 4, 0x00},    {start_cursor_obj, 5, 0x15},
    {start_cursor_obj, 6, 0x00},    {start_cursor_obj, 7, 0x38},    {start_cursor_obj, 8, 0x01},
    {start_cursor_obj, 9, 0x15},    {start_cursor_obj, 10, 0x00},   {start_cursor_obj, 11, 0x38},
    {start_cursor_obj, 12, 0x00},   {start_cursor_obj, 13, 0x00},   {start_cursor_obj, 14, 0x00},
    {start_cursor_obj, 15, 0x00},   {start_cursor_obj, 16, 0x00},   {start_cursor_obj, 17, 0x00},
    {start_cursor_obj, 18, 0x00},   {start_cursor_obj, 19, 0x00},   {start_cursor_obj, 20, 0x00},
    {start_cursor_obj, 24, 0x00},   {start_cursor_obj, 25, 0x00},   {start_cursor_obj, 26, 0x00},
    {start_cursor_obj, 27, 0x00},   {start_cursor_obj, 28, 0x00},   {start_cursor_obj, 29, 0x00},
    {start_cursor_obj, 30, 0x00},   {start_cursor_obj, 31, 0x00},   {start_cursor_obj, 32, 0x00},
    {start_cursor_obj, 33, 0x00},   {start_cursor_obj, 34, 0x00},   {start_cursor_obj, 35, 0x00},
    {start_cursor_obj, 36, 0x02},   {start_cursor_obj, 37, 0x15},   {start_cursor_obj, 38, 0x00},
    {start_cursor_obj, 39, 0x38},   {start_cursor_obj, 40, 0x03},   {start_cursor_obj, 41, 0x15},
    {start_cursor_obj, 42, 0x00},   {start_cursor_obj, 43, 0x38},   {start_cursor_obj, 44, 0x00},
    {start_cursor_obj, 45, 0x00},   {start_cursor_obj, 46, 0x00},   {start_cursor_obj, 47, 0x00},
    {start_cursor_obj, 48, 0x00},   {start_cursor_obj, 49, 0x00},   {start_cursor_obj, 50, 0x00},
    {start_cursor_obj, 51, 0x00},   {start_cursor_obj, 52, 0x00},   {start_cursor_obj, 56, 0x00},
    {start_cursor_obj, 57, 0x00},   {start_cursor_obj, 58, 0x00},   {start_cursor_obj, 59, 0x00},
    {start_cursor_obj, 60, 0x00},   {start_cursor_obj, 61, 0x00},   {start_cursor_obj, 62, 0x00},
    {start_cursor_obj, 63, 0x00},   {start_cursor_obj, 64, 0x00},   {start_cursor_obj, 65, 0x00},
    {start_cursor_obj, 66, 0x00},   {start_cursor_obj, 67, 0x00},   {start_cursor_obj, 68, 0x04},
    {start_cursor_obj, 69, 0x15},   {start_cursor_obj, 70, 0x00},   {start_cursor_obj, 71, 0x38},
    {start_cursor_obj, 72, 0x05},   {start_cursor_obj, 73, 0x15},   {start_cursor_obj, 74, 0x00},
    {start_cursor_obj, 75, 0x38},   {start_cursor_obj, 76, 0x00},   {start_cursor_obj, 77, 0x00},
    {start_cursor_obj, 78, 0x00},   {start_cursor_obj, 79, 0x00},   {start_cursor_obj, 80, 0x00},
    {start_cursor_obj, 81, 0x00},   {start_cursor_obj, 82, 0x00},   {start_cursor_obj, 83, 0x00},
    {start_cursor_obj, 84, 0x00},   {start_cursor_obj, 88, 0x00},   {start_cursor_obj, 89, 0x00},
    {start_cursor_obj, 90, 0x00},   {start_cursor_obj, 91, 0x00},   {start_cursor_obj, 92, 0x00},
    {start_cursor_obj, 93, 0x00},   {start_cursor_obj, 94, 0x00},   {start_cursor_obj, 95, 0x00},
    {start_cursor_obj, 96, 0x00},   {start_cursor_obj, 97, 0x00},   {start_cursor_obj, 98, 0x00},
    {start_cursor_obj, 99, 0x00},   {start_cursor_obj, 100, 0x06},  {start_cursor_obj, 101, 0x15},
    {start_cursor_obj, 102, 0x00},  {start_cursor_obj, 103, 0x38},  {start_cursor_obj, 104, 0x07},
    {start_cursor_obj, 105, 0x15},  {start_cursor_obj, 106, 0x00},  {start_cursor_obj, 107, 0x38},
    {start_cursor_obj, 108, 0x00},  {start_cursor_obj, 109, 0x00},  {start_cursor_obj, 110, 0x00},
    {start_cursor_obj, 111, 0x00},  {start_cursor_obj, 112, 0x00},  {start_cursor_obj, 113, 0x00},
    {start_cursor_obj, 114, 0x00},  {start_cursor_obj, 115, 0x00},  {start_cursor_obj, 116, 0x00},
    {start_cursor_obj, 120, 0x00},  {start_cursor_obj, 121, 0x00},  {start_cursor_obj, 122, 0x00},
    {start_cursor_obj, 123, 0x00},  {start_cursor_obj, 124, 0x00},  {start_cursor_obj, 125, 0x00},
    {start_cursor_obj, 126, 0x00},  {start_cursor_obj, 127, 0x00},  {start_cursor_obj, 128, 0x00},
    {start_cursor_obj, 129, 0x00},  {start_cursor_obj, 130, 0x00},  {start_cursor_obj, 131, 0x00},
    {start_cursor_obj, 132, 0x08},  {start_cursor_obj, 133, 0x15},  {start_cursor_obj, 134, 0x00},
    {start_cursor_obj, 135, 0x38},  {start_cursor_obj, 136, 0x09},  {start_cursor_obj, 137, 0x15},
    {start_cursor_obj, 138, 0x00},  {start_cursor_obj, 139, 0x38},  {start_cursor_obj, 140, 0x00},
    {start_cursor_obj, 141, 0x00},  {start_cursor_obj, 142, 0x00},  {start_cursor_obj, 143, 0x00},
    {start_cursor_obj, 144, 0x00},  {start_cursor_obj, 145, 0x00},  {start_cursor_obj, 146, 0x00},
    {start_cursor_obj, 147, 0x00},  {start_cursor_obj, 148, 0x00},  {start_cursor_obj, 152, 0x00},
    {start_cursor_obj, 153, 0x00},  {start_cursor_obj, 154, 0x00},  {start_cursor_obj, 155, 0x00},
    {start_cursor_obj, 156, 0x00},  {start_cursor_obj, 157, 0x00},  {start_cursor_obj, 158, 0x00},
    {start_cursor_obj, 159, 0x00},  {start_cursor_obj, 160, 0x00},  {start_cursor_obj, 161, 0x00},
    {start_cursor_obj, 162, 0x00},  {start_cursor_obj, 163, 0x00},  {start_cursor_obj, 164, 0x0a},
    {start_cursor_obj, 165, 0x15},  {start_cursor_obj, 166, 0x00},  {start_cursor_obj, 167, 0x38},
    {start_cursor_obj, 168, 0x0b},  {start_cursor_obj, 169, 0x15},  {start_cursor_obj, 170, 0x00},
    {start_cursor_obj, 171, 0x38},  {start_cursor_obj, 172, 0x00},  {start_cursor_obj, 173, 0x00},
    {start_cursor_obj, 174, 0x00},  {start_cursor_obj, 175, 0x00},  {start_cursor_obj, 176, 0x00},
    {start_cursor_obj, 177, 0x00},  {start_cursor_obj, 178, 0x00},  {start_cursor_obj, 179, 0x00},
    {start_cursor_obj, 180, 0x00},  {start_cursor_obj, 184, 0x00},  {start_cursor_obj, 185, 0x00},
    {start_cursor_obj, 186, 0x00},  {start_cursor_obj, 187, 0x00},  {start_cursor_obj, 188, 0x00},
    {start_cursor_obj, 189, 0x00},  {start_cursor_obj, 190, 0x00},  {start_cursor_obj, 191, 0x00},
    {start_cursor_obj, 192, 0x00},  {start_cursor_obj, 193, 0x00},  {start_cursor_obj, 194, 0x00},
    {start_cursor_obj, 195, 0x00},  {start_cursor_obj, 196, 0x0c},  {start_cursor_obj, 197, 0x15},
    {start_cursor_obj, 198, 0x00},  {start_cursor_obj, 199, 0x38},  {start_cursor_obj, 200, 0x0d},
    {start_cursor_obj, 201, 0x15},  {start_cursor_obj, 202, 0x00},  {start_cursor_obj, 203, 0x38},
    {start_cursor_obj, 204, 0x00},  {start_cursor_obj, 205, 0x00},  {start_cursor_obj, 206, 0x00},
    {start_cursor_obj, 207, 0x00},  {start_cursor_obj, 208, 0x00},  {start_cursor_obj, 209, 0x00},
    {start_cursor_obj, 210, 0x00},  {start_cursor_obj, 211, 0x00},  {start_cursor_obj, 212, 0x00},
    {start_cursor_obj, 216, 0x00},  {start_cursor_obj, 217, 0x00},  {start_cursor_obj, 218, 0x00},
    {start_cursor_obj, 219, 0x00},  {start_cursor_obj, 220, 0x00},  {start_cursor_obj, 221, 0x00},
    {start_cursor_obj, 222, 0x00},  {start_cursor_obj, 223, 0x00},  {start_cursor_obj, 224, 0x00},
    {start_cursor_obj, 225, 0x00},  {start_cursor_obj, 226, 0x00},  {start_cursor_obj, 227, 0x00},
    {start_cursor_obj, 228, 0x0e},  {start_cursor_obj, 229, 0x15},  {start_cursor_obj, 230, 0x00},
    {start_cursor_obj, 231, 0x38},  {start_cursor_obj, 232, 0x0f},  {start_cursor_obj, 233, 0x15},
    {start_cursor_obj, 234, 0x00},  {start_cursor_obj, 235, 0x38},  {start_cursor_obj, 236, 0x00},
    {start_cursor_obj, 237, 0x00},  {start_cursor_obj, 238, 0x00},  {start_cursor_obj, 239, 0x00},
    {start_cursor_obj, 240, 0x00},  {start_cursor_obj, 241, 0x00},  {start_cursor_obj, 242, 0x00},
    {start_cursor_obj, 243, 0x00},  {start_cursor_obj, 244, 0x00},  {start_cursor_obj, 248, 0x00},
    {start_cursor_obj, 249, 0x00},  {start_cursor_obj, 250, 0x00},  {start_cursor_obj, 251, 0x00},
    {start_cursor_obj, 252, 0x00},  {start_cursor_obj, 253, 0x00},  {start_cursor_obj, 254, 0x00},
    {start_cursor_obj, 255, 0x00},  {start_cursor_obj, 256, 0x00},  {start_cursor_obj, 257, 0x00},
    {start_cursor_obj, 258, 0x00},  {start_cursor_obj, 259, 0x00},  {start_cursor_obj, 260, 0x10},
    {start_cursor_obj, 261, 0x15},  {start_cursor_obj, 262, 0x00},  {start_cursor_obj, 263, 0x38},
    {start_cursor_obj, 264, 0x11},  {start_cursor_obj, 265, 0x15},  {start_cursor_obj, 266, 0x00},
    {start_cursor_obj, 267, 0x38},  {start_cursor_obj, 268, 0x00},  {start_cursor_obj, 269, 0x00},
    {start_cursor_obj, 270, 0x00},  {start_cursor_obj, 271, 0x00},  {start_cursor_obj, 272, 0x00},
    {start_cursor_obj, 273, 0x00},  {start_cursor_obj, 274, 0x00},  {start_cursor_obj, 275, 0x00},
    {start_cursor_obj, 276, 0x00},  {start_cursor_obj, 280, 0x00},  {start_cursor_obj, 281, 0x00},
    {start_cursor_obj, 282, 0x00},  {start_cursor_obj, 283, 0x00},  {start_cursor_obj, 284, 0x00},
    {start_cursor_obj, 285, 0x00},  {start_cursor_obj, 286, 0x00},  {start_cursor_obj, 287, 0x00},
    {start_cursor_obj, 288, 0x00},  {start_cursor_obj, 289, 0x00},  {start_cursor_obj, 290, 0x00},
    {start_cursor_obj, 291, 0x00},  {start_cursor_obj, 292, 0x12},  {start_cursor_obj, 293, 0x15},
    {start_cursor_obj, 294, 0x00},  {start_cursor_obj, 295, 0x38},  {start_cursor_obj, 296, 0x13},
    {start_cursor_obj, 297, 0x15},  {start_cursor_obj, 298, 0x00},  {start_cursor_obj, 299, 0x38},
    {start_cursor_obj, 300, 0x00},  {start_cursor_obj, 301, 0x00},  {start_cursor_obj, 302, 0x00},
    {start_cursor_obj, 303, 0x00},  {start_cursor_obj, 304, 0x00},  {start_cursor_obj, 305, 0x00},
    {start_cursor_obj, 306, 0x00},  {start_cursor_obj, 307, 0x00},  {start_cursor_obj, 308, 0x00},
    {start_cursor_obj, 312, 0x00},  {start_cursor_obj, 313, 0x00},  {start_cursor_obj, 314, 0x00},
    {start_cursor_obj, 315, 0x00},  {start_cursor_obj, 316, 0x00},  {start_cursor_obj, 317, 0x00},
    {start_cursor_obj, 318, 0x00},  {start_cursor_obj, 319, 0x00},  {start_cursor_obj, 320, 0x00},
    {start_cursor_obj, 321, 0x00},  {start_cursor_obj, 322, 0x00},  {start_cursor_obj, 323, 0x00},
    {start_cursor_obj, 324, 0x14},  {start_cursor_obj, 325, 0x15},  {start_cursor_obj, 326, 0x00},
    {start_cursor_obj, 327, 0x38},  {start_cursor_obj, 328, 0x15},  {start_cursor_obj, 329, 0x15},
    {start_cursor_obj, 330, 0x00},  {start_cursor_obj, 331, 0x38},  {start_cursor_obj, 332, 0x00},
    {start_cursor_obj, 333, 0x00},  {start_cursor_obj, 334, 0x00},  {start_cursor_obj, 335, 0x00},
    {start_cursor_obj, 336, 0x00},  {start_cursor_obj, 337, 0x00},  {start_cursor_obj, 338, 0x00},
    {start_cursor_obj, 339, 0x00},  {start_cursor_obj, 340, 0x00},  {start_cursor_obj, 344, 0x00},
    {start_cursor_obj, 345, 0x00},  {start_cursor_obj, 346, 0x00},  {start_cursor_obj, 347, 0x00},
    {start_cursor_obj, 348, 0x00},  {start_cursor_obj, 349, 0x00},  {start_cursor_obj, 350, 0x00},
    {start_cursor_obj, 351, 0x00},  {start_cursor_obj, 352, 0x00},  {start_cursor_obj, 353, 0x00},
    {start_cursor_obj, 354, 0x00},  {start_cursor_obj, 355, 0x00},  {start_cursor_obj, 356, 0x16},
    {start_cursor_obj, 357, 0x15},  {start_cursor_obj, 358, 0x00},  {start_cursor_obj, 359, 0x38},
    {start_cursor_obj, 360, 0x17},  {start_cursor_obj, 361, 0x15},  {start_cursor_obj, 362, 0x00},
    {start_cursor_obj, 363, 0x38},  {start_cursor_obj, 364, 0x00},  {start_cursor_obj, 365, 0x00},
    {start_cursor_obj, 366, 0x00},  {start_cursor_obj, 367, 0x00},  {start_cursor_obj, 368, 0x00},
    {start_cursor_obj, 369, 0x00},  {start_cursor_obj, 370, 0x00},  {start_cursor_obj, 371, 0x00},
    {start_cursor_obj, 372, 0x00},  {start_cursor_obj, 376, 0x00},  {start_cursor_obj, 377, 0x00},
    {start_cursor_obj, 378, 0x00},  {start_cursor_obj, 379, 0x00},  {start_cursor_obj, 380, 0x00},
    {start_cursor_obj, 381, 0x00},  {start_cursor_obj, 382, 0x00},  {start_cursor_obj, 383, 0x00},
    {start_cursor_obj, 384, 0x00},  {start_cursor_obj, 385, 0x00},  {start_cursor_obj, 386, 0x00},
    {start_cursor_obj, 387, 0x00},  {start_cursor_obj, 388, 0x18},  {start_cursor_obj, 389, 0x15},
    {start_cursor_obj, 390, 0x00},  {start_cursor_obj, 391, 0x38},  {start_cursor_obj, 392, 0x19},
    {start_cursor_obj, 393, 0x15},  {start_cursor_obj, 394, 0x00},  {start_cursor_obj, 395, 0x38},
    {start_cursor_obj, 396, 0x00},  {start_cursor_obj, 397, 0x00},  {start_cursor_obj, 398, 0x00},
    {start_cursor_obj, 399, 0x00},  {start_cursor_obj, 400, 0x00},  {start_cursor_obj, 401, 0x00},
    {start_cursor_obj, 402, 0x00},  {start_cursor_obj, 403, 0x00},  {start_cursor_obj, 404, 0x00},
    {start_cursor_obj, 408, 0x00},  {start_cursor_obj, 409, 0x00},  {start_cursor_obj, 410, 0x00},
    {start_cursor_obj, 411, 0x00},  {start_cursor_obj, 412, 0x00},  {start_cursor_obj, 413, 0x00},
    {start_cursor_obj, 414, 0x00},  {start_cursor_obj, 415, 0x00},  {start_cursor_obj, 416, 0x00},
    {start_cursor_obj, 417, 0x00},  {start_cursor_obj, 418, 0x00},  {start_cursor_obj, 419, 0x00},
    {start_cursor_obj, 420, 0x1a},  {start_cursor_obj, 421, 0x15},  {start_cursor_obj, 422, 0x00},
    {start_cursor_obj, 423, 0x38},  {start_cursor_obj, 424, 0x1b},  {start_cursor_obj, 425, 0x15},
    {start_cursor_obj, 426, 0x00},  {start_cursor_obj, 427, 0x38},  {start_cursor_obj, 428, 0x00},
    {start_cursor_obj, 429, 0x00},  {start_cursor_obj, 430, 0x00},  {start_cursor_obj, 431, 0x00},
    {start_cursor_obj, 432, 0x00},  {start_cursor_obj, 433, 0x00},  {start_cursor_obj, 434, 0x00},
    {start_cursor_obj, 435, 0x00},  {start_cursor_obj, 436, 0x00},  {start_cursor_obj, 440, 0x00},
    {start_cursor_obj, 441, 0x00},  {start_cursor_obj, 442, 0x00},  {start_cursor_obj, 443, 0x00},
    {start_cursor_obj, 444, 0x00},  {start_cursor_obj, 445, 0x00},  {start_cursor_obj, 446, 0x00},
    {start_cursor_obj, 447, 0x00},  {start_cursor_obj, 448, 0x00},  {start_cursor_obj, 449, 0x00},
    {start_cursor_obj, 450, 0x00},  {start_cursor_obj, 451, 0x00},  {start_cursor_obj, 452, 0x1c},
    {start_cursor_obj, 453, 0x15},  {start_cursor_obj, 454, 0x00},  {start_cursor_obj, 455, 0x38},
    {start_cursor_obj, 456, 0x1d},  {start_cursor_obj, 457, 0x15},  {start_cursor_obj, 458, 0x00},
    {start_cursor_obj, 459, 0x38},  {start_cursor_obj, 460, 0x00},  {start_cursor_obj, 461, 0x00},
    {start_cursor_obj, 462, 0x00},  {start_cursor_obj, 463, 0x00},  {start_cursor_obj, 464, 0x00},
    {start_cursor_obj, 465, 0x00},  {start_cursor_obj, 466, 0x00},  {start_cursor_obj, 467, 0x00},
    {start_cursor_obj, 468, 0x00},  {start_cursor_obj, 472, 0x00},  {start_cursor_obj, 473, 0x00},
    {start_cursor_obj, 474, 0x00},  {start_cursor_obj, 475, 0x00},  {start_cursor_obj, 476, 0x00},
    {start_cursor_obj, 477, 0x00},  {start_cursor_obj, 478, 0x00},  {start_cursor_obj, 479, 0x00},
    {start_cursor_obj, 480, 0x00},  {start_cursor_obj, 481, 0x00},  {start_cursor_obj, 482, 0x00},
    {start_cursor_obj, 483, 0x00},  {start_cursor_obj, 484, 0x1e},  {start_cursor_obj, 485, 0x15},
    {start_cursor_obj, 486, 0x00},  {start_cursor_obj, 487, 0x38},  {start_cursor_obj, 488, 0x1f},
    {start_cursor_obj, 489, 0x15},  {start_cursor_obj, 490, 0x00},  {start_cursor_obj, 491, 0x38},
    {start_cursor_obj, 492, 0x00},  {start_cursor_obj, 493, 0x00},  {start_cursor_obj, 494, 0x00},
    {start_cursor_obj, 495, 0x00},  {start_cursor_obj, 496, 0x00},  {start_cursor_obj, 497, 0x00},
    {start_cursor_obj, 498, 0x00},  {start_cursor_obj, 499, 0x00},  {start_cursor_obj, 500, 0x00},
    {start_cursor_obj, 504, 0x00},  {start_cursor_obj, 505, 0x00},  {start_cursor_obj, 506, 0x00},
    {start_cursor_obj, 507, 0x00},  {start_cursor_obj, 508, 0x00},  {start_cursor_obj, 509, 0x00},
    {start_cursor_obj, 510, 0x00},  {start_cursor_obj, 511, 0x00},  {start_cursor_obj, 512, 0x00},
    {start_cursor_obj, 513, 0x00},  {start_cursor_obj, 514, 0x00},  {start_cursor_obj, 515, 0x00},
    {start_cursor_obj, 516, 0x20},  {start_cursor_obj, 517, 0x15},  {start_cursor_obj, 518, 0x00},
    {start_cursor_obj, 519, 0x38},  {start_cursor_obj, 520, 0x21},  {start_cursor_obj, 521, 0x15},
    {start_cursor_obj, 522, 0x00},  {start_cursor_obj, 523, 0x38},  {start_cursor_obj, 524, 0x00},
    {start_cursor_obj, 525, 0x00},  {start_cursor_obj, 526, 0x00},  {start_cursor_obj, 527, 0x00},
    {start_cursor_obj, 528, 0x00},  {start_cursor_obj, 529, 0x00},  {start_cursor_obj, 530, 0x00},
    {start_cursor_obj, 531, 0x00},  {start_cursor_obj, 532, 0x00},  {start_cursor_obj, 536, 0x00},
    {start_cursor_obj, 537, 0x00},  {start_cursor_obj, 538, 0x00},  {start_cursor_obj, 539, 0x00},
    {start_cursor_obj, 540, 0x00},  {start_cursor_obj, 541, 0x00},  {start_cursor_obj, 542, 0x00},
    {start_cursor_obj, 543, 0x00},  {start_cursor_obj, 544, 0x00},  {start_cursor_obj, 545, 0x00},
    {start_cursor_obj, 546, 0x00},  {start_cursor_obj, 547, 0x00},  {start_cursor_obj, 548, 0x22},
    {start_cursor_obj, 549, 0x15},  {start_cursor_obj, 550, 0x00},  {start_cursor_obj, 551, 0x38},
    {start_cursor_obj, 552, 0x23},  {start_cursor_obj, 553, 0x15},  {start_cursor_obj, 554, 0x00},
    {start_cursor_obj, 555, 0x38},  {start_cursor_obj, 556, 0x00},  {start_cursor_obj, 557, 0x00},
    {start_cursor_obj, 558, 0x00},  {start_cursor_obj, 559, 0x00},  {start_cursor_obj, 560, 0x00},
    {start_cursor_obj, 561, 0x00},  {start_cursor_obj, 562, 0x00},  {start_cursor_obj, 563, 0x00},
    {start_cursor_obj, 564, 0x00},  {start_cursor_obj, 568, 0x00},  {start_cursor_obj, 569, 0x00},
    {start_cursor_obj, 570, 0x00},  {start_cursor_obj, 571, 0x00},  {start_cursor_obj, 572, 0x00},
    {start_cursor_obj, 573, 0x00},  {start_cursor_obj, 574, 0x00},  {start_cursor_obj, 575, 0x00},
    {start_cursor_obj, 576, 0x00},  {start_cursor_obj, 577, 0x00},  {start_cursor_obj, 578, 0x00},
    {start_cursor_obj, 579, 0x00},  {start_cursor_obj, 580, 0x24},  {start_cursor_obj, 581, 0x15},
    {start_cursor_obj, 582, 0x00},  {start_cursor_obj, 583, 0x38},  {start_cursor_obj, 584, 0x25},
    {start_cursor_obj, 585, 0x15},  {start_cursor_obj, 586, 0x00},  {start_cursor_obj, 587, 0x38},
    {start_cursor_obj, 588, 0x00},  {start_cursor_obj, 589, 0x00},  {start_cursor_obj, 590, 0x00},
    {start_cursor_obj, 591, 0x00},  {start_cursor_obj, 592, 0x00},  {start_cursor_obj, 593, 0x00},
    {start_cursor_obj, 594, 0x00},  {start_cursor_obj, 595, 0x00},  {start_cursor_obj, 596, 0x00},
    {start_cursor_obj, 600, 0x00},  {start_cursor_obj, 601, 0x00},  {start_cursor_obj, 602, 0x00},
    {start_cursor_obj, 603, 0x00},  {start_cursor_obj, 604, 0x00},  {start_cursor_obj, 605, 0x00},
    {start_cursor_obj, 606, 0x00},  {start_cursor_obj, 607, 0x00},  {start_cursor_obj, 608, 0x00},
    {start_cursor_obj, 609, 0x00},  {start_cursor_obj, 610, 0x00},  {start_cursor_obj, 611, 0x00},
    {start_cursor_obj, 612, 0x26},  {start_cursor_obj, 613, 0x15},  {start_cursor_obj, 614, 0x00},
    {start_cursor_obj, 615, 0x38},  {start_cursor_obj, 616, 0x27},  {start_cursor_obj, 617, 0x15},
    {start_cursor_obj, 618, 0x00},  {start_cursor_obj, 619, 0x38},  {start_cursor_obj, 620, 0x00},
    {start_cursor_obj, 621, 0x00},  {start_cursor_obj, 622, 0x00},  {start_cursor_obj, 623, 0x00},
    {start_cursor_obj, 624, 0x00},  {start_cursor_obj, 625, 0x00},  {start_cursor_obj, 626, 0x00},
    {start_cursor_obj, 627, 0x00},  {start_cursor_obj, 628, 0x00},  {start_cursor_obj, 632, 0x00},
    {start_cursor_obj, 633, 0x00},  {start_cursor_obj, 634, 0x00},  {start_cursor_obj, 635, 0x00},
    {start_cursor_obj, 636, 0x00},  {start_cursor_obj, 637, 0x00},  {start_cursor_obj, 638, 0x00},
    {start_cursor_obj, 639, 0x00},  {start_cursor_obj, 640, 0x00},  {start_cursor_obj, 641, 0x00},
    {start_cursor_obj, 642, 0x00},  {start_cursor_obj, 643, 0x00},  {start_cursor_obj, 644, 0x28},
    {start_cursor_obj, 645, 0x15},  {start_cursor_obj, 646, 0x00},  {start_cursor_obj, 647, 0x38},
    {start_cursor_obj, 648, 0x29},  {start_cursor_obj, 649, 0x15},  {start_cursor_obj, 650, 0x00},
    {start_cursor_obj, 651, 0x38},  {start_cursor_obj, 652, 0x00},  {start_cursor_obj, 653, 0x00},
    {start_cursor_obj, 654, 0x00},  {start_cursor_obj, 655, 0x00},  {start_cursor_obj, 656, 0x00},
    {start_cursor_obj, 657, 0x00},  {start_cursor_obj, 658, 0x00},  {start_cursor_obj, 659, 0x00},
    {start_cursor_obj, 660, 0x00},  {start_cursor_obj, 664, 0x00},  {start_cursor_obj, 665, 0x00},
    {start_cursor_obj, 666, 0x00},  {start_cursor_obj, 667, 0x00},  {start_cursor_obj, 668, 0x00},
    {start_cursor_obj, 669, 0x00},  {start_cursor_obj, 670, 0x00},  {start_cursor_obj, 671, 0x00},
    {start_cursor_obj, 672, 0x00},  {start_cursor_obj, 673, 0x00},  {start_cursor_obj, 674, 0x00},
    {start_cursor_obj, 675, 0x00},  {start_cursor_obj, 676, 0x2a},  {start_cursor_obj, 677, 0x15},
    {start_cursor_obj, 678, 0x00},  {start_cursor_obj, 679, 0x38},  {start_cursor_obj, 680, 0x2b},
    {start_cursor_obj, 681, 0x15},  {start_cursor_obj, 682, 0x00},  {start_cursor_obj, 683, 0x38},
    {start_cursor_obj, 684, 0x00},  {start_cursor_obj, 685, 0x00},  {start_cursor_obj, 686, 0x00},
    {start_cursor_obj, 687, 0x00},  {start_cursor_obj, 688, 0x00},  {start_cursor_obj, 689, 0x00},
    {start_cursor_obj, 690, 0x00},  {start_cursor_obj, 691, 0x00},  {start_cursor_obj, 692, 0x00},
    {start_cursor_obj, 696, 0x00},  {start_cursor_obj, 697, 0x00},  {start_cursor_obj, 698, 0x00},
    {start_cursor_obj, 699, 0x00},  {start_cursor_obj, 700, 0x00},  {start_cursor_obj, 701, 0x00},
    {start_cursor_obj, 702, 0x00},  {start_cursor_obj, 703, 0x00},  {start_cursor_obj, 704, 0x00},
    {start_cursor_obj, 705, 0x00},  {start_cursor_obj, 706, 0x00},  {start_cursor_obj, 707, 0x00},
    {start_cursor_obj, 708, 0x2c},  {start_cursor_obj, 709, 0x15},  {start_cursor_obj, 710, 0x00},
    {start_cursor_obj, 711, 0x38},  {start_cursor_obj, 712, 0x2d},  {start_cursor_obj, 713, 0x15},
    {start_cursor_obj, 714, 0x00},  {start_cursor_obj, 715, 0x38},  {start_cursor_obj, 716, 0x00},
    {start_cursor_obj, 717, 0x00},  {start_cursor_obj, 718, 0x00},  {start_cursor_obj, 719, 0x00},
    {start_cursor_obj, 720, 0x00},  {start_cursor_obj, 721, 0x00},  {start_cursor_obj, 722, 0x00},
    {start_cursor_obj, 723, 0x00},  {start_cursor_obj, 724, 0x00},  {start_cursor_obj, 728, 0x00},
    {start_cursor_obj, 729, 0x00},  {start_cursor_obj, 730, 0x00},  {start_cursor_obj, 731, 0x00},
    {start_cursor_obj, 732, 0x00},  {start_cursor_obj, 733, 0x00},  {start_cursor_obj, 734, 0x00},
    {start_cursor_obj, 735, 0x00},  {start_cursor_obj, 736, 0x00},  {start_cursor_obj, 737, 0x00},
    {start_cursor_obj, 738, 0x00},  {start_cursor_obj, 739, 0x00},  {start_cursor_obj, 740, 0x2e},
    {start_cursor_obj, 741, 0x15},  {start_cursor_obj, 742, 0x00},  {start_cursor_obj, 743, 0x38},
    {start_cursor_obj, 744, 0x2f},  {start_cursor_obj, 745, 0x15},  {start_cursor_obj, 746, 0x00},
    {start_cursor_obj, 747, 0x38},  {start_cursor_obj, 748, 0x00},  {start_cursor_obj, 749, 0x00},
    {start_cursor_obj, 750, 0x00},  {start_cursor_obj, 751, 0x00},  {start_cursor_obj, 752, 0x00},
    {start_cursor_obj, 753, 0x00},  {start_cursor_obj, 754, 0x00},  {start_cursor_obj, 755, 0x00},
    {start_cursor_obj, 756, 0x00},  {start_cursor_obj, 760, 0x00},  {start_cursor_obj, 761, 0x00},
    {start_cursor_obj, 762, 0x00},  {start_cursor_obj, 763, 0x00},  {start_cursor_obj, 764, 0x00},
    {start_cursor_obj, 765, 0x00},  {start_cursor_obj, 766, 0x00},  {start_cursor_obj, 767, 0x00},
    {start_cursor_obj, 768, 0x00},  {start_cursor_obj, 769, 0x00},  {start_cursor_obj, 770, 0x00},
    {start_cursor_obj, 771, 0x00},  {start_cursor_obj, 772, 0x30},  {start_cursor_obj, 773, 0x15},
    {start_cursor_obj, 774, 0x00},  {start_cursor_obj, 775, 0x38},  {start_cursor_obj, 776, 0x31},
    {start_cursor_obj, 777, 0x15},  {start_cursor_obj, 778, 0x00},  {start_cursor_obj, 779, 0x38},
    {start_cursor_obj, 780, 0x00},  {start_cursor_obj, 781, 0x00},  {start_cursor_obj, 782, 0x00},
    {start_cursor_obj, 783, 0x00},  {start_cursor_obj, 784, 0x00},  {start_cursor_obj, 785, 0x00},
    {start_cursor_obj, 786, 0x00},  {start_cursor_obj, 787, 0x00},  {start_cursor_obj, 788, 0x00},
    {start_cursor_obj, 792, 0x00},  {start_cursor_obj, 793, 0x00},  {start_cursor_obj, 794, 0x00},
    {start_cursor_obj, 795, 0x00},  {start_cursor_obj, 796, 0x00},  {start_cursor_obj, 797, 0x00},
    {start_cursor_obj, 798, 0x00},  {start_cursor_obj, 799, 0x00},  {start_cursor_obj, 800, 0x00},
    {start_cursor_obj, 801, 0x00},  {start_cursor_obj, 802, 0x00},  {start_cursor_obj, 803, 0x00},
    {start_cursor_obj, 804, 0x32},  {start_cursor_obj, 805, 0x15},  {start_cursor_obj, 806, 0x00},
    {start_cursor_obj, 807, 0x38},  {start_cursor_obj, 808, 0x33},  {start_cursor_obj, 809, 0x15},
    {start_cursor_obj, 810, 0x00},  {start_cursor_obj, 811, 0x38},  {start_cursor_obj, 812, 0x00},
    {start_cursor_obj, 813, 0x00},  {start_cursor_obj, 814, 0x00},  {start_cursor_obj, 815, 0x00},
    {start_cursor_obj, 816, 0x00},  {start_cursor_obj, 817, 0x00},  {start_cursor_obj, 818, 0x00},
    {start_cursor_obj, 819, 0x00},  {start_cursor_obj, 820, 0x00},  {start_cursor_obj, 824, 0x00},
    {start_cursor_obj, 825, 0x00},  {start_cursor_obj, 826, 0x00},  {start_cursor_obj, 827, 0x00},
    {start_cursor_obj, 828, 0x00},  {start_cursor_obj, 829, 0x00},  {start_cursor_obj, 830, 0x00},
    {start_cursor_obj, 831, 0x00},  {start_cursor_obj, 832, 0x00},  {start_cursor_obj, 833, 0x00},
    {start_cursor_obj, 834, 0x00},  {start_cursor_obj, 835, 0x00},  {start_cursor_obj, 836, 0x34},
    {start_cursor_obj, 837, 0x15},  {start_cursor_obj, 838, 0x00},  {start_cursor_obj, 839, 0x38},
    {start_cursor_obj, 840, 0x35},  {start_cursor_obj, 841, 0x15},  {start_cursor_obj, 842, 0x00},
    {start_cursor_obj, 843, 0x38},  {start_cursor_obj, 844, 0x00},  {start_cursor_obj, 845, 0x00},
    {start_cursor_obj, 846, 0x00},  {start_cursor_obj, 847, 0x00},  {start_cursor_obj, 848, 0x00},
    {start_cursor_obj, 849, 0x00},  {start_cursor_obj, 850, 0x00},  {start_cursor_obj, 851, 0x00},
    {start_cursor_obj, 852, 0x00},  {start_cursor_obj, 856, 0x00},  {start_cursor_obj, 857, 0x00},
    {start_cursor_obj, 858, 0x00},  {start_cursor_obj, 859, 0x00},  {start_cursor_obj, 860, 0x00},
    {start_cursor_obj, 861, 0x00},  {start_cursor_obj, 862, 0x00},  {start_cursor_obj, 863, 0x00},
    {start_cursor_obj, 864, 0x00},  {start_cursor_obj, 865, 0x00},  {start_cursor_obj, 866, 0x00},
    {start_cursor_obj, 867, 0x00},  {start_cursor_obj, 868, 0x36},  {start_cursor_obj, 869, 0x15},
    {start_cursor_obj, 870, 0x00},  {start_cursor_obj, 871, 0x38},  {start_cursor_obj, 872, 0x37},
    {start_cursor_obj, 873, 0x15},  {start_cursor_obj, 874, 0x00},  {start_cursor_obj, 875, 0x38},
    {start_cursor_obj, 876, 0x00},  {start_cursor_obj, 877, 0x00},  {start_cursor_obj, 878, 0x00},
    {start_cursor_obj, 879, 0x00},  {start_cursor_obj, 880, 0x00},  {start_cursor_obj, 881, 0x00},
    {start_cursor_obj, 882, 0x00},  {start_cursor_obj, 883, 0x00},  {start_cursor_obj, 884, 0x00},
    {start_cursor_obj, 888, 0x00},  {start_cursor_obj, 889, 0x00},  {start_cursor_obj, 890, 0x00},
    {start_cursor_obj, 891, 0x00},  {start_cursor_obj, 892, 0x00},  {start_cursor_obj, 893, 0x00},
    {start_cursor_obj, 894, 0x00},  {start_cursor_obj, 895, 0x00},  {start_cursor_obj, 896, 0x00},
    {start_cursor_obj, 897, 0x00},  {start_cursor_obj, 898, 0x00},  {start_cursor_obj, 899, 0x00},
    {start_cursor_obj, 900, 0x38},  {start_cursor_obj, 901, 0x15},  {start_cursor_obj, 902, 0x00},
    {start_cursor_obj, 903, 0x38},  {start_cursor_obj, 904, 0x39},  {start_cursor_obj, 905, 0x15},
    {start_cursor_obj, 906, 0x00},  {start_cursor_obj, 907, 0x38},  {start_cursor_obj, 908, 0x00},
    {start_cursor_obj, 909, 0x00},  {start_cursor_obj, 910, 0x00},  {start_cursor_obj, 911, 0x00},
    {start_cursor_obj, 912, 0x00},  {start_cursor_obj, 913, 0x00},  {start_cursor_obj, 914, 0x00},
    {start_cursor_obj, 915, 0x00},  {start_cursor_obj, 916, 0x00},  {start_cursor_obj, 920, 0x00},
    {start_cursor_obj, 921, 0x00},  {start_cursor_obj, 922, 0x00},  {start_cursor_obj, 923, 0x00},
    {start_cursor_obj, 924, 0x00},  {start_cursor_obj, 925, 0x00},  {start_cursor_obj, 926, 0x00},
    {start_cursor_obj, 927, 0x00},  {start_cursor_obj, 928, 0x00},  {start_cursor_obj, 929, 0x00},
    {start_cursor_obj, 930, 0x00},  {start_cursor_obj, 931, 0x00},  {start_cursor_obj, 932, 0x3a},
    {start_cursor_obj, 933, 0x15},  {start_cursor_obj, 934, 0x00},  {start_cursor_obj, 935, 0x38},
    {start_cursor_obj, 936, 0x3b},  {start_cursor_obj, 937, 0x15},  {start_cursor_obj, 938, 0x00},
    {start_cursor_obj, 939, 0x38},  {start_cursor_obj, 940, 0x00},  {start_cursor_obj, 941, 0x00},
    {start_cursor_obj, 942, 0x00},  {start_cursor_obj, 943, 0x00},  {start_cursor_obj, 944, 0x00},
    {start_cursor_obj, 945, 0x00},  {start_cursor_obj, 946, 0x00},  {start_cursor_obj, 947, 0x00},
    {start_cursor_obj, 948, 0x00},  {start_cursor_obj, 952, 0x00},  {start_cursor_obj, 953, 0x00},
    {start_cursor_obj, 954, 0x00},  {start_cursor_obj, 955, 0x00},  {start_cursor_obj, 956, 0x00},
    {start_cursor_obj, 957, 0x00},  {start_cursor_obj, 958, 0x00},  {start_cursor_obj, 959, 0x00},
    {start_cursor_obj, 960, 0x00},  {start_cursor_obj, 961, 0x00},  {start_cursor_obj, 962, 0x00},
    {start_cursor_obj, 963, 0x00},  {start_cursor_obj, 964, 0x3c},  {start_cursor_obj, 965, 0x15},
    {start_cursor_obj, 966, 0x00},  {start_cursor_obj, 967, 0x38},  {start_cursor_obj, 968, 0x3d},
    {start_cursor_obj, 969, 0x15},  {start_cursor_obj, 970, 0x00},  {start_cursor_obj, 971, 0x38},
    {start_cursor_obj, 972, 0x00},  {start_cursor_obj, 973, 0x00},  {start_cursor_obj, 974, 0x00},
    {start_cursor_obj, 975, 0x00},  {start_cursor_obj, 976, 0x00},  {start_cursor_obj, 977, 0x00},
    {start_cursor_obj, 978, 0x00},  {start_cursor_obj, 979, 0x00},  {start_cursor_obj, 980, 0x00},
    {start_cursor_obj, 984, 0x00},  {start_cursor_obj, 985, 0x00},  {start_cursor_obj, 986, 0x00},
    {start_cursor_obj, 987, 0x00},  {start_cursor_obj, 988, 0x00},  {start_cursor_obj, 989, 0x00},
    {start_cursor_obj, 990, 0x00},  {start_cursor_obj, 991, 0x00},  {start_cursor_obj, 992, 0x00},
    {start_cursor_obj, 993, 0x00},  {start_cursor_obj, 994, 0x00},  {start_cursor_obj, 995, 0x00},
    {start_cursor_obj, 996, 0x3e},  {start_cursor_obj, 997, 0x15},  {start_cursor_obj, 998, 0x00},
    {start_cursor_obj, 999, 0x38},  {start_cursor_obj, 1000, 0x3f}, {start_cursor_obj, 1001, 0x15},
    {start_cursor_obj, 1002, 0x00}, {start_cursor_obj, 1003, 0x38}, {start_cursor_obj, 1004, 0x00},
    {start_cursor_obj, 1005, 0x00}, {start_cursor_obj, 1006, 0x00}, {start_cursor_obj, 1007, 0x00},
    {start_cursor_obj, 1008, 0x00}, {start_cursor_obj, 1009, 0x00}, {start_cursor_obj, 1010, 0x00},
    {start_cursor_obj, 1011, 0x00}, {start_cursor_obj, 1012, 0x00}, {start_cursor_obj, 1016, 0x00},
    {start_cursor_obj, 1017, 0x00}, {start_cursor_obj, 1018, 0x00}, {start_cursor_obj, 1019, 0x00},
    {start_cursor_obj, 1020, 0x00}, {start_cursor_obj, 1021, 0x00}, {start_cursor_obj, 1022, 0x00},
    {start_cursor_obj, 1023, 0x00}, {start_cursor_obj, 1024, 0x00}, {start_cursor_obj, 1025, 0x00},
    {start_cursor_obj, 1026, 0x00}, {start_cursor_obj, 1027, 0x00}, {start_cursor_obj, 1028, 0x00},
    {start_cursor_obj, 1029, 0x00}, {start_cursor_obj, 1030, 0x00}, {start_cursor_obj, 1031, 0x00},
    {start_cursor_obj, 1032, 0x00}, {start_cursor_obj, 1033, 0xff}, {start_cursor_obj, 1034, 0xff},
    {start_cursor_obj, 1035, 0xff}, {start_cursor_obj, 1036, 0xff}, {start_cursor_obj, 1037, 0xff},
    {start_cursor_obj, 1038, 0xff}, {start_cursor_obj, 1039, 0xff}, {start_cursor_obj, 1040, 0xff},
    {start_cursor_obj, 1041, 0x00}, {start_cursor_obj, 1042, 0x00}, {start_cursor_obj, 1043, 0x00},
    {start_cursor_obj, 1044, 0x00}, {start_cursor_names, 0, 0x00},  {start_cursor_names, 1, 0x00},
    {start_cursor_names, 2, 0x00},  {start_cursor_names, 3, 0x00},  {start_cursor_names, 4, 0x00},
    {start_cursor_names, 5, 0x00},  {start_cursor_names, 6, 0x00},  {start_cursor_names, 7, 0x00},
    {start_cursor_names, 8, 0x00},  {start_cursor_names, 9, 0x00},  {start_cursor_names, 10, 0x00},
    {start_cursor_names, 11, 0x00}, {start_cursor_names, 12, 0x00}, {start_cursor_names, 13, 0x00},
    {start_cursor_names, 14, 0x00}, {start_cursor_names, 15, 0x00}, {start_cursor_names, 16, 0x00},
    {start_cursor_names, 17, 0x00}, {start_cursor_names, 18, 0x00}, {start_cursor_names, 19, 0x00},
    {start_cursor_names, 20, 0x00}, {start_cursor_names, 21, 0x00}, {start_cursor_names, 22, 0x00},
    {start_cursor_names, 23, 0x00}, {start_cursor_names, 24, 0x00}, {start_cursor_names, 25, 0x00},
    {start_cursor_names, 26, 0x00}, {start_cursor_names, 27, 0x00}, {start_cursor_names, 28, 0x00},
    {start_cursor_names, 29, 0x00}, {start_cursor_names, 30, 0x00}, {start_cursor_names, 31, 0x00},
    {start_cursor_names, 32, 0x00}, {start_cursor_names, 33, 0x00}, {start_cursor_names, 34, 0x00},
    {start_cursor_names, 35, 0x00}, {start_cursor_names, 36, 0x00}, {start_cursor_names, 37, 0x00},
    {start_cursor_names, 38, 0x00}, {start_cursor_names, 39, 0x00}, {start_cursor_names, 40, 0x00},
    {start_cursor_names, 41, 0x00}, {start_cursor_names, 42, 0x00}, {start_cursor_names, 43, 0x00},
    {start_cursor_names, 44, 0x00}, {start_cursor_names, 45, 0x00}, {start_cursor_names, 46, 0x00},
    {start_cursor_names, 47, 0x00}, {start_cursor_names, 48, 0x00}, {start_cursor_names, 49, 0x00},
    {start_cursor_names, 50, 0x00}, {start_cursor_names, 51, 0x00}, {start_cursor_names, 52, 0x00},
    {start_cursor_names, 53, 0x00}, {start_cursor_names, 54, 0x00}, {start_cursor_names, 55, 0x00},
    {start_cursor_names, 56, 0x00}, {start_cursor_names, 57, 0x00}, {start_cursor_names, 58, 0x00},
    {start_cursor_names, 59, 0x00}, {start_cursor_names, 60, 0x00}, {start_cursor_names, 61, 0x00},
    {start_cursor_names, 62, 0x00}, {start_cursor_names, 63, 0x00},
};

enum StartCursorCalled : uint8_t { start_cursor_calls_alloc };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartCursorCall {
    StartCursorCalled called{};
    uint8_t argument_count{};
    StartCursorRef arguments[1]{};
    StartCursorRef result{};
};

inline constexpr StartCursorCall start_cursor_calls[] = {
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 0}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 1}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 2}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 3}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 4}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 5}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 6}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 7}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 8}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 9}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 10}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 11}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 12}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 13}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 14}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 15}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 16}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 17}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 18}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 19}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 20}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 21}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 22}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 23}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 24}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 25}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 26}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 27}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 28}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 29}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 30}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 31}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 32}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 33}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 34}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 35}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 36}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 37}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 38}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 39}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 40}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 41}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 42}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 43}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 44}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 45}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 46}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 47}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 48}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 49}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 50}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 51}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 52}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 53}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 54}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 55}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 56}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 57}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 58}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 59}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 60}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 61}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 62}},
    {start_cursor_calls_alloc, 1, {{-1, 1}}, {start_cursor_names, 63}},
};
// End of reference cases trknwvjgnh.

// Reference cases, generated: set hgrrggrwpw, 2 cases. Do not edit by hand.
enum StopBrushBuffer : int8_t { stop_brush_obj, stop_brush_colors };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StopBrushRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StopBrushCase {
    StopBrushRef self{};
    StopBrushRef obj_begin{};
    StopBrushRef obj_end{};
    StopBrushRef obj_limit{};
    /// Index into stop_brush_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stop_brush_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StopBrushCase stop_brush_cases[] = {
    {{stop_brush_obj, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0, 3, 0, 1},
    {{stop_brush_obj, 0},
     {stop_brush_colors, 0},
     {stop_brush_colors, 10},
     {stop_brush_colors, 20},
     3,
     11,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StopBrushChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StopBrushChange stop_brush_changes[] = {
    {stop_brush_obj, 0, 0xd8},
    {stop_brush_obj, 1, 0x56},
    {stop_brush_obj, 2, 0x5f},
    {stop_brush_obj, 0, 0xd8},
    {stop_brush_obj, 1, 0x56},
    {stop_brush_obj, 2, 0x5f},
    {stop_brush_obj, 9, 0x00},
    {stop_brush_obj, 11, 0x00},
    {stop_brush_obj, 12, 0x00},
    {stop_brush_obj, 13, 0x00},
    {stop_brush_obj, 15, 0x00},
    {stop_brush_obj, 16, 0x00},
    {stop_brush_obj, 17, 0x00},
    {stop_brush_obj, 19, 0x00},
};

enum StopBrushCalled : uint8_t { stop_brush_calls_dispose };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StopBrushCall {
    StopBrushCalled called{};
    uint8_t argument_count{};
    StopBrushRef arguments[1]{};
    StopBrushRef result{};
};

inline constexpr StopBrushCall stop_brush_calls[] = {
    {stop_brush_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_brush_calls_dispose, 1, {{stop_brush_colors, 0}}, {-1, 0}},
};
// End of reference cases hgrrggrwpw.

// Reference cases, generated: set qkgkvphjmk, 1 case. Do not edit by hand.
enum StopCursorBuffer : int8_t {
    stop_cursor_obj,
    stop_cursor_images,
    stop_cursor_frames,
    stop_cursor_names,
    stop_cursor_empty
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StopCursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StopCursorCase {
    StopCursorRef self{};
    StopCursorRef obj_path{};
    StopCursorRef obj_label{};
    uint32_t obj_count{};
    uint32_t obj_frame{};
    StopCursorRef obj_begin{};
    StopCursorRef obj_end{};
    StopCursorRef obj_cap{};
    StopCursorRef obj_images{};
    StopCursorRef obj_first_begin{};
    StopCursorRef obj_first_end{};
    StopCursorRef obj_first_cap{};
    int32_t frames_ids[3]{};
    /// Index into stop_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stop_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StopCursorCase stop_cursor_cases[] = {
    {{stop_cursor_obj, 0},
     {stop_cursor_names, 0},
     {stop_cursor_names, 4},
     1u,
     7u,
     {stop_cursor_frames, 0},
     {stop_cursor_frames, 12},
     {stop_cursor_frames, 16},
     {stop_cursor_images, 0},
     {stop_cursor_frames, 12},
     {stop_cursor_frames, 16},
     {stop_cursor_frames, 16},
     {87, -1, 14},
     0,
     22,
     0,
     99},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StopCursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StopCursorChange stop_cursor_changes[] = {
    {stop_cursor_obj, 0, 0xd8},    {stop_cursor_obj, 1, 0x56},    {stop_cursor_obj, 2, 0x5f},
    {stop_cursor_obj, 24, 0x00},   {stop_cursor_obj, 25, 0x00},   {stop_cursor_obj, 27, 0x00},
    {stop_cursor_obj, 28, 0x00},   {stop_cursor_obj, 29, 0x00},   {stop_cursor_obj, 31, 0x00},
    {stop_cursor_obj, 32, 0x00},   {stop_cursor_obj, 33, 0x00},   {stop_cursor_obj, 35, 0x00},
    {stop_cursor_obj, 1004, 0x00}, {stop_cursor_obj, 1008, 0x00}, {stop_cursor_obj, 1017, 0x00},
    {stop_cursor_obj, 1019, 0x00}, {stop_cursor_obj, 1020, 0x00}, {stop_cursor_obj, 1021, 0x00},
    {stop_cursor_obj, 1023, 0x00}, {stop_cursor_obj, 1024, 0x00}, {stop_cursor_obj, 1025, 0x00},
    {stop_cursor_obj, 1027, 0x00},
};

enum StopCursorCalled : uint8_t { stop_cursor_calls_drop, stop_cursor_calls_dispose };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StopCursorCall {
    StopCursorCalled called{};
    uint8_t argument_count{};
    StopCursorRef arguments[2]{};
    StopCursorRef result{};
};

inline constexpr StopCursorCall stop_cursor_calls[] = {
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_drop, 2, {{stop_cursor_images, 0}, {-1, 87}}, {-1, 0}},
    {stop_cursor_calls_drop, 2, {{stop_cursor_images, 0}, {-1, 4294967295}}, {-1, 0}},
    {stop_cursor_calls_drop, 2, {{stop_cursor_images, 0}, {-1, 14}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{stop_cursor_names, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{stop_cursor_names, 4}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{stop_cursor_frames, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{-1, 0}}, {-1, 0}},
    {stop_cursor_calls_dispose, 1, {{stop_cursor_frames, 12}}, {-1, 0}},
};
// End of reference cases qkgkvphjmk.

// Reference cases, generated: set jkmmnpvpyw, 7 cases. Do not edit by hand.
enum WriteColorBuffer : int8_t {
    write_color_obj,
    write_color_colors,
    write_color_io,
    write_color_table,
    write_color_sink
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteColorCase {
    WriteColorRef self{};
    WriteColorRef stream{};
    int32_t index{};
    WriteColorRef obj_begin{};
    WriteColorRef obj_end{};
    WriteColorRef obj_limit{};
    uint8_t colors_data[15]{};
    /// Index into write_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteColorCase write_color_cases[] = {
    {{write_color_obj, 0},
     {write_color_io, 0},
     -1,
     {write_color_colors, 0},
     {write_color_colors, 15},
     {write_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     0,
     12},
    {{write_color_obj, 0},
     {write_color_io, 0},
     0,
     {write_color_colors, 0},
     {write_color_colors, 15},
     {write_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     12,
     12},
    {{write_color_obj, 0},
     {write_color_io, 0},
     1,
     {write_color_colors, 0},
     {write_color_colors, 15},
     {write_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     24,
     12},
    {{write_color_obj, 0},
     {write_color_io, 0},
     1,
     {write_color_colors, 0},
     {write_color_colors, 15},
     {write_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 2u, 33u, 44u, 55u, 66u, 0u},
     36,
     12},
    {{write_color_obj, 0},
     {write_color_io, 0},
     2,
     {write_color_colors, 0},
     {write_color_colors, 15},
     {write_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     48,
     12},
    {{write_color_obj, 0},
     {write_color_io, 0},
     3,
     {write_color_colors, 0},
     {write_color_colors, 15},
     {write_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 191u, 85u, 42u, 128u, 0u, 33u, 44u, 55u, 66u, 0u},
     60,
     12},
    {{write_color_obj, 0},
     {write_color_io, 0},
     1,
     {write_color_colors, 0},
     {write_color_colors, 15},
     {write_color_colors, 15},
     {1u, 2u, 3u, 4u, 0u, 0u, 42u, 255u, 255u, 0u, 33u, 44u, 55u, 66u, 0u},
     72,
     12},
};

enum WriteColorCalled : uint8_t {
    write_color_calls_number,
    write_color_calls_space,
    write_color_calls_newline,
    write_color_calls_sync
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteColorCall {
    WriteColorCalled called{};
    uint8_t argument_count{};
    WriteColorRef arguments[2]{};
    WriteColorRef result{};
};

inline constexpr WriteColorCall write_color_calls[] = {
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_newline, 2, {{write_color_io, 0}, {-1, 10}}, {write_color_io, 0}},
    {write_color_calls_sync, 1, {{write_color_sink, 0}}, {-1, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 4}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 1}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 2}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_newline, 2, {{write_color_io, 0}, {-1, 10}}, {write_color_io, 0}},
    {write_color_calls_sync, 1, {{write_color_sink, 0}}, {-1, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 128}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 191}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 85}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 42}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_newline, 2, {{write_color_io, 0}, {-1, 10}}, {write_color_io, 0}},
    {write_color_calls_sync, 1, {{write_color_sink, 0}}, {-1, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_newline, 2, {{write_color_io, 0}, {-1, 10}}, {write_color_io, 0}},
    {write_color_calls_sync, 1, {{write_color_sink, 0}}, {-1, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 66}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 33}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 44}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 55}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_newline, 2, {{write_color_io, 0}, {-1, 10}}, {write_color_io, 0}},
    {write_color_calls_sync, 1, {{write_color_sink, 0}}, {-1, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_newline, 2, {{write_color_io, 0}, {-1, 10}}, {write_color_io, 0}},
    {write_color_calls_sync, 1, {{write_color_sink, 0}}, {-1, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 3}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 255}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 0}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 42}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_number, 2, {{write_color_io, 0}, {-1, 255}}, {write_color_io, 0}},
    {write_color_calls_space, 2, {{write_color_io, 0}, {-1, 32}}, {write_color_io, 0}},
    {write_color_calls_newline, 2, {{write_color_io, 0}, {-1, 10}}, {write_color_io, 0}},
    {write_color_calls_sync, 1, {{write_color_sink, 0}}, {-1, 0}},
};
// End of reference cases jkmmnpvpyw.

// Reference cases, generated: set vhngsyqpvw, 4 cases. Do not edit by hand.
enum WriteEntryBuffer : int8_t {
    write_entry_obj,
    write_entry_path,
    write_entry_label,
    write_entry_io,
    write_entry_table,
    write_entry_sink
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteEntryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteEntryCase {
    WriteEntryRef self{};
    WriteEntryRef stream{};
    int32_t index{};
    WriteEntryRef obj_path{};
    WriteEntryRef obj_label{};
    uint32_t obj_count{};
    /// Index into write_entry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteEntryCase write_entry_cases[] = {
    {{write_entry_obj, 0},
     {write_entry_io, 0},
     -1,
     {write_entry_path, 0},
     {write_entry_label, 0},
     1u,
     0,
     8},
    {{write_entry_obj, 0},
     {write_entry_io, 0},
     31,
     {write_entry_path, 0},
     {write_entry_label, 0},
     1u,
     8,
     12},
    {{write_entry_obj, 0},
     {write_entry_io, 0},
     31,
     {write_entry_path, 0},
     {write_entry_label, 0},
     0u,
     20,
     8},
    {{write_entry_obj, 0},
     {write_entry_io, 0},
     32,
     {write_entry_path, 0},
     {write_entry_label, 0},
     1u,
     28,
     8},
};

enum WriteEntryCalled : uint8_t {
    write_entry_calls_number,
    write_entry_calls_space,
    write_entry_calls_newline,
    write_entry_calls_sync,
    write_entry_calls_size,
    write_entry_calls_text
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteEntryCall {
    WriteEntryCalled called{};
    uint8_t argument_count{};
    WriteEntryRef arguments[2]{};
    WriteEntryRef result{};
};

inline constexpr WriteEntryCall write_entry_calls[] = {
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 1}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_newline, 2, {{write_entry_io, 0}, {-1, 10}}, {write_entry_io, 0}},
    {write_entry_calls_sync, 1, {{write_entry_sink, 0}}, {-1, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 1}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_size, 2, {{write_entry_io, 0}, {-1, 9}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_text, 2, {{write_entry_io, 0}, {write_entry_path, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_size, 2, {{write_entry_io, 0}, {-1, 3}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_text, 2, {{write_entry_io, 0}, {write_entry_label, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_newline, 2, {{write_entry_io, 0}, {-1, 10}}, {write_entry_io, 0}},
    {write_entry_calls_sync, 1, {{write_entry_sink, 0}}, {-1, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 1}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_newline, 2, {{write_entry_io, 0}, {-1, 10}}, {write_entry_io, 0}},
    {write_entry_calls_sync, 1, {{write_entry_sink, 0}}, {-1, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 1}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_number, 2, {{write_entry_io, 0}, {-1, 0}}, {write_entry_io, 0}},
    {write_entry_calls_space, 2, {{write_entry_io, 0}, {-1, 32}}, {write_entry_io, 0}},
    {write_entry_calls_newline, 2, {{write_entry_io, 0}, {-1, 10}}, {write_entry_io, 0}},
    {write_entry_calls_sync, 1, {{write_entry_sink, 0}}, {-1, 0}},
};
// End of reference cases vhngsyqpvw.

// The draws pass the four vertices on the stack. Each row holds the exact
// words of a corner in the order the renderer receives them.
using CornerWords = std::array<uint32_t, 8>;

constexpr CornerWords draw_frame_corners[] = {
    {0xc1100000u, 0x41700000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41f00000u, 0x41700000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41f00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xc1100000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0xc1100000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xc0e00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xc0e00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xc1100000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41e00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41f00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41f00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41e00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0xc1100000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41f00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41f00000u, 0x42180000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xc1100000u, 0x42180000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x4f000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xcf000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xcf000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x4f000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x4f000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x4f000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x4f000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x4f000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0xcf000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xcf000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xcf000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xcf000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x4f000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xcf000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xcf000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x4f000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
};
constexpr CornerWords fill_quad_corners[] = {
    {0xc0e00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41e00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41e00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xc0e00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x4f000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xcf000000u, 0xcf000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xcf000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x4f000000u, 0x4f000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0xc0e00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41e00000u, 0x41880000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41e00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xc0e00000u, 0x42100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41980000u, 0x41300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41880000u, 0x41300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41880000u, 0x41400000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41980000u, 0x41400000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
};
constexpr CornerWords fill_rect_corners[] = {
    {0xc0e00000u, 0x41880000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0x41e00000u, 0x41880000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0x41e00000u, 0x42100000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0xc0e00000u, 0x42100000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0x4f000000u, 0xcf000000u, 0, 0x3f800000u, 0x81bf552au, 0, 0, 0},
    {0xcf000000u, 0xcf000000u, 0, 0x3f800000u, 0x81bf552au, 0, 0, 0},
    {0xcf000000u, 0x4f000000u, 0, 0x3f800000u, 0x81bf552au, 0, 0, 0},
    {0x4f000000u, 0x4f000000u, 0, 0x3f800000u, 0x81bf552au, 0, 0, 0},
    {0xc0e00000u, 0x41880000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0x41e00000u, 0x41880000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0x41e00000u, 0x42100000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0xc0e00000u, 0x42100000u, 0, 0x3f800000u, 0x80bf552au, 0, 0, 0},
    {0xc0e00000u, 0x41880000u, 0, 0x3f800000u, 0x04010203u, 0, 0, 0},
    {0x41e00000u, 0x41880000u, 0, 0x3f800000u, 0x04010203u, 0, 0, 0},
    {0x41e00000u, 0x42100000u, 0, 0x3f800000u, 0x04010203u, 0, 0, 0},
    {0xc0e00000u, 0x42100000u, 0, 0x3f800000u, 0x04010203u, 0, 0, 0},
};
// Call tables are owner references. Use distinct handles for each lifetime stage.
constexpr HandlerTables tables{11, 12, 13, 14};

template <class T, class H>
T data_of(const H& object) {
    T data{};
    static_assert(sizeof(data) == sizeof(object.block_after_calls));
    std::memcpy(static_cast<void*>(&data), object.block_after_calls, sizeof data);
    return data;
}

template <class H, class T>
void set_data(H& object, const T& data) {
    static_assert(sizeof(data) == sizeof(object.block_after_calls));
    std::memcpy(object.block_after_calls, &data, sizeof data);
}

template <class T>
bool equal(const T& first, const T& second) {
    return std::memcmp(&first, &second, sizeof(T)) == 0;
}

template <class T, class Changes, class Case>
T changed(T before, const Changes& changes, const Case& row, int buffer) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& item : std::span(changes).subspan(row.first_change, row.change_count))
        if (item.buffer == buffer)
            bytes.at(item.offset) = item.value;
    return std::bit_cast<T>(bytes);
}

template <class T>
void check_selection(const T& cases, const auto& changes, auto operation) {
    for (const auto& row : cases) {
        KingdomsCursorHandler object{};
        ImageBuffers buffers;
        CursorHandler cursor{{object, buffers, tables}, {}};
        CursorData data{};
        data.slots[0].references = row.obj_first;
        data.slots[31].references = row.obj_last;
        data.active = row.obj_active;
        set_data(object, data);
        const auto expected = changed(object, changes, row, row.self.buffer);
        (cursor.*operation)(row.index);
        OA_CHECK(equal(expected, object));
    }
}

struct BrushFixture {
    KingdomsBrushHandler object{};
    ImageBuffers buffers{};
    BrushHandler brush{object, buffers, tables};

    void prepare(const auto& row) {
        if (row.obj_begin.buffer < 0)
            return;
        const auto block = buffers.allocate(static_cast<size_t>(row.obj_limit.offset));
        std::memcpy(buffers.bytes(block).data(), row.colors_data, sizeof row.colors_data);
        set_data(
            object,
            HandlerArray{
                0,
                {},
                block,
                block + static_cast<uint32_t>(row.obj_end.offset),
                block + static_cast<uint32_t>(row.obj_limit.offset)
            }
        );
    }
};

void check_brush_table() {
    for (const auto& row : start_brush_cases) {
        BrushFixture test;
        std::memset(&test.object, 0xab, sizeof test.object);
        auto expected = changed(test.object, start_brush_changes, row, start_brush_obj);
        auto& result = test.brush.construct();
        OA_CHECK(&result == &test.object && row.result.buffer == start_brush_obj);
        OA_CHECK(test.object.calls == 14);
        OA_CHECK(equal(data_of<HandlerArray>(test.object), data_of<HandlerArray>(expected)));
    }
    for (const auto& row : stop_brush_cases) {
        BrushFixture test;
        const auto block = row.obj_begin.buffer < 0 ? 0u : test.buffers.allocate(20);
        set_data(
            test.object,
            HandlerArray{
                0,
                {},
                block,
                block + static_cast<uint32_t>(row.obj_end.offset),
                block + static_cast<uint32_t>(row.obj_limit.offset)
            }
        );
        const auto expected =
            changed(KingdomsBrushHandler{}, stop_brush_changes, row, stop_brush_obj);
        test.brush.destroy();
        OA_CHECK(test.object.calls == 11);
        OA_CHECK(equal(data_of<HandlerArray>(test.object), data_of<HandlerArray>(expected)));
        if (stop_brush_calls[row.first_call].arguments[0].buffer == stop_brush_colors)
            OA_CHECK(test.buffers.allocate(1) == block);
    }
    for (const auto& row : free_color_cases) {
        BrushFixture test;
        test.prepare(row);
        const auto initial = test.object;
        const auto expected =
            changed(std::to_array(row.colors_data), free_color_changes, row, free_color_colors);
        test.brush.free_color(row.index);
        OA_CHECK(equal(initial, test.object));
        const auto list = data_of<HandlerArray>(test.object);
        if (list.begin)
            OA_CHECK(std::ranges::equal(test.buffers.bytes(list.begin), expected));
    }
    for (const auto& row : alloc_color_cases) {
        BrushFixture test;
        test.prepare(row);
        const bool growing = row.call_count != 0;
        std::array<uint8_t, 30> initial{};
        if (!growing)
            std::copy_n(row.colors_data, 15, initial.begin());
        const auto contents = changed(
            initial, alloc_color_changes, row, growing ? alloc_color_fresh : alloc_color_colors
        );
        // Only displacements within a block are meaningful across owners.
        KingdomsBrushHandler before{};
        set_data(
            before,
            HandlerArray{
                0,
                {},
                0,
                static_cast<uint32_t>(row.obj_end.offset),
                static_cast<uint32_t>(row.obj_limit.offset)
            }
        );
        const auto expected =
            data_of<HandlerArray>(changed(before, alloc_color_changes, row, alloc_color_obj));
        OA_CHECK(test.brush.alloc_color(row.red, row.green, row.blue, row.alpha) == row.result);
        const auto list = data_of<HandlerArray>(test.object);
        OA_CHECK(list.end - list.begin == expected.end - expected.begin);
        OA_CHECK(list.capacity - list.begin == expected.capacity - expected.begin);
        if (growing) {
            const auto& allocation = alloc_color_calls[row.first_call];
            OA_CHECK(allocation.called == alloc_color_calls_alloc);
            OA_CHECK(list.capacity - list.begin == allocation.arguments[0].offset);
            if (alloc_color_calls[row.first_call + 1].arguments[0].buffer == alloc_color_colors)
                OA_CHECK(test.buffers.allocate(1) == 1);
        }
        if (list.begin) {
            const auto bytes = test.buffers.bytes(list.begin);
            OA_CHECK(bytes.size() == list.capacity - list.begin);
            OA_CHECK(
                bytes.size() <= contents.size() &&
                std::equal(bytes.begin(), bytes.end(), contents.begin())
            );
        } else
            OA_CHECK(row.result == -1);
    }
}

// The three draw traces use the same sequence of operation identifiers.
// clang-format off
// Reference cases, generated: set qvjphymmqv, 8 cases. Do not edit by hand.
enum CellQuadBuffer : int8_t { cell_quad_device, cell_quad_holder, cell_quad_pixels, cell_quad_box };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CellQuadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CellQuadCase {
    const char* name{};
    CellQuadRef rect{};
    uint32_t colour{};
    int32_t box_left{};
    int32_t box_top{};
    int32_t box_right{};
    int32_t box_bottom{};
    /// Index into cell_quad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cell_quad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CellQuadCase cell_quad_cases[] = {
    {"drag 0", {cell_quad_box, 0}, 4286578688u, -3, -2, 3, 4, 0, 6, 0, 13},
    {"drag 1", {cell_quad_box, 0}, 4278222848u, 11, 21, -50, 18, 6, 3, 13, 13},
    {"drag 2", {cell_quad_box, 0}, 2147483648u, 18, 0, 18, 0, 9, 4, 26, 13},
    {"drag 3", {cell_quad_box, 0}, 2147483647u, 567, 7, 9, -8, 13, 2, 39, 13},
    {"drag 4", {cell_quad_box, 0}, 2309737967u, (-2147483647 - 1), 16777217, 2147483647, -307, 15, 12, 52, 13},
    {"drag 5", {cell_quad_box, 0}, 0u, 71, 800, 121, 850, 27, 0, 65, 13},
    {"drag 6", {cell_quad_box, 0}, 4294967295u, 31, 5, -27, 4, 27, 8, 78, 13},
    {"drag 7", {cell_quad_box, 0}, 1211528554u, 250, 274, 401, 122, 35, 2, 91, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CellQuadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CellQuadChange cell_quad_changes[] = {
    {cell_quad_pixels, 1, 0xc0},
    {cell_quad_pixels, 3, 0xc0},
    {cell_quad_pixels, 5, 0xc0},
    {cell_quad_pixels, 7, 0xc0},
    {cell_quad_pixels, 9, 0xc0},
    {cell_quad_pixels, 11, 0xc0},
    {cell_quad_pixels, 1, 0x82},
    {cell_quad_pixels, 3, 0x82},
    {cell_quad_pixels, 5, 0x82},
    {cell_quad_pixels, 1, 0x80},
    {cell_quad_pixels, 3, 0x80},
    {cell_quad_pixels, 5, 0x80},
    {cell_quad_pixels, 7, 0x80},
    {cell_quad_pixels, 0, 0xff},
    {cell_quad_pixels, 1, 0x7f},
    {cell_quad_pixels, 0, 0x3d},
    {cell_quad_pixels, 1, 0xd7},
    {cell_quad_pixels, 2, 0x3d},
    {cell_quad_pixels, 3, 0xd7},
    {cell_quad_pixels, 4, 0x3d},
    {cell_quad_pixels, 5, 0xd7},
    {cell_quad_pixels, 6, 0x3d},
    {cell_quad_pixels, 7, 0xd7},
    {cell_quad_pixels, 8, 0x3d},
    {cell_quad_pixels, 9, 0xd7},
    {cell_quad_pixels, 10, 0x3d},
    {cell_quad_pixels, 11, 0xd7},
    {cell_quad_pixels, 0, 0xff},
    {cell_quad_pixels, 1, 0xff},
    {cell_quad_pixels, 2, 0xff},
    {cell_quad_pixels, 3, 0xff},
    {cell_quad_pixels, 4, 0xff},
    {cell_quad_pixels, 5, 0xff},
    {cell_quad_pixels, 6, 0xff},
    {cell_quad_pixels, 7, 0xff},
    {cell_quad_pixels, 0, 0xcd},
    {cell_quad_pixels, 1, 0x19},
};
enum CellQuadCalled : uint8_t { cell_quad_calls_holder, cell_quad_calls_enter, cell_quad_calls_query, cell_quad_calls_alloc, cell_quad_calls_bind, cell_quad_calls_state, cell_quad_calls_draw, cell_quad_calls_release, cell_quad_calls_dispose, cell_quad_calls_leave };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CellQuadCall {
    CellQuadCalled called{};
    uint8_t argument_count{};
    CellQuadRef arguments[6]{};
    CellQuadRef result{};
};
inline constexpr CellQuadCall cell_quad_calls[] = {
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 3}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 2}},
    {cell_quad_calls_alloc, 1, {{-1, 12}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 1}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 3}},
    {cell_quad_calls_alloc, 1, {{-1, 6}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 1}, {-1, 3}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 2}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 2}},
    {cell_quad_calls_alloc, 1, {{-1, 8}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 2}, {-1, 2}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 1}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 1}},
    {cell_quad_calls_alloc, 1, {{-1, 2}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 3}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 2}},
    {cell_quad_calls_alloc, 1, {{-1, 12}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 3}, {-1, 2}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 1}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 3}},
    {cell_quad_calls_alloc, 1, {{-1, 6}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 1}, {-1, 3}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 2}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 2}},
    {cell_quad_calls_alloc, 1, {{-1, 8}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 2}, {-1, 2}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_enter, 1, {{cell_quad_holder, 0}}, {cell_quad_device, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 4}}, {-1, 0}},
    {cell_quad_calls_state, 2, {{cell_quad_device, 0}, {-1, 7}}, {-1, 0}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 9}}, {-1, 1}},
    {cell_quad_calls_query, 2, {{cell_quad_device, 0}, {-1, 10}}, {-1, 1}},
    {cell_quad_calls_alloc, 1, {{-1, 2}}, {cell_quad_pixels, 0}},
    {cell_quad_calls_bind, 6, {{cell_quad_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {cell_quad_pixels, 0}, {-1, 0}}, {-1, 777}},
    {cell_quad_calls_draw, 3, {{cell_quad_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_release, 2, {{cell_quad_device, 0}, {-2, 0}}, {-1, 0}},
    {cell_quad_calls_dispose, 1, {{cell_quad_pixels, 0}}, {-1, 0}},
    {cell_quad_calls_holder, 0, {}, {cell_quad_holder, 0}},
    {cell_quad_calls_leave, 1, {{cell_quad_holder, 0}}, {-1, 0}},
};
// End of reference cases qvjphymmqv.
// clang-format on

// clang-format off
// Reference cases, generated: set zrpqwhmtqn, 8 cases. Do not edit by hand.
enum DragLineBuffer : int8_t { drag_line_device, drag_line_holder };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DragLineRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DragLineCase {
    const char* name{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    uint32_t colour{};
    /// Index into drag_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DragLineCase drag_line_cases[] = {
    {"drag 0", -3, -2, 3, 4, 4286578688u, 0, 8},
    {"drag 1", 11, 21, -50, 18, 4278222848u, 8, 8},
    {"drag 2", 18, 0, 18, 0, 2147483648u, 16, 8},
    {"drag 3", 567, 7, 9, -8, 2147483647u, 24, 8},
    {"drag 4", (-2147483647 - 1), 16777217, 2147483647, -307, 2309737967u, 32, 8},
    {"drag 5", 71, 800, 121, 850, 0u, 40, 8},
    {"drag 6", 31, 5, -27, 4, 4294967295u, 48, 8},
    {"drag 7", 250, 274, 401, 122, 1211528554u, 56, 8},
};
enum DragLineCalled : uint8_t { drag_line_calls_holder, drag_line_calls_enter, drag_line_calls_state, drag_line_calls_leave, drag_line_calls_property, drag_line_calls_batch };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DragLineCall {
    DragLineCalled called{};
    uint8_t argument_count{};
    DragLineRef arguments[4]{};
    DragLineRef result{};
};
inline constexpr DragLineCall drag_line_calls[] = {
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_enter, 1, {{drag_line_holder, 0}}, {drag_line_device, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 4}}, {-1, 0}},
    {drag_line_calls_state, 2, {{drag_line_device, 0}, {-1, 7}}, {-1, 0}},
    {drag_line_calls_property, 3, {{drag_line_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {drag_line_calls_batch, 4, {{drag_line_device, 0}, {-1, 2}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {drag_line_calls_holder, 0, {}, {drag_line_holder, 0}},
    {drag_line_calls_leave, 1, {{drag_line_holder, 0}}, {-1, 0}},
};
// End of reference cases zrpqwhmtqn.
// clang-format on

/// The submitted vertex words, including the untextured line endpoints.
constexpr CornerWords solid_vertices[]{
    {0xc0400000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x40400000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x40400000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xc0400000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41300000u, 0x41a80000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xc2480000u, 0x41a80000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xc2480000u, 0x41900000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41300000u, 0x41900000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41900000u, 0, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x440dc000u, 0x40e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x41100000u, 0x40e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x41100000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x440dc000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0xcf000000u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x4f000000u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x4f000000u, 0xc3998000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0xcf000000u, 0xc3998000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x428e0000u, 0x44480000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42f20000u, 0x44480000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42f20000u, 0x44548000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x428e0000u, 0x44548000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x41f80000u, 0x40a00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xc1d80000u, 0x40a00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xc1d80000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x41f80000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x437a0000u, 0x43890000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x43c88000u, 0x43890000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x43c88000u, 0x42f40000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x437a0000u, 0x42f40000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
};
constexpr CornerWords drag_vertices[]{
    {0xc0400000u, 0xc0000000u, 0, 0x3f800000u, 0xff800000u, 0, 0, 0},
    {0x40400000u, 0x40800000u, 0, 0x3f800000u, 0xff800000u, 0, 0, 0},
    {0x41300000u, 0x41a80000u, 0, 0x3f800000u, 0xff008000u, 0, 0, 0},
    {0xc2480000u, 0x41900000u, 0, 0x3f800000u, 0xff008000u, 0, 0, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0x80000000u, 0, 0, 0},
    {0x41900000u, 0, 0, 0x3f800000u, 0x80000000u, 0, 0, 0},
    {0x440dc000u, 0x40e00000u, 0, 0x3f800000u, 0x7fffffffu, 0, 0, 0},
    {0x41100000u, 0xc1000000u, 0, 0x3f800000u, 0x7fffffffu, 0, 0, 0},
    {0xcf000000u, 0x4b800000u, 0, 0x3f800000u, 0x89abcdefu, 0, 0, 0},
    {0x4f000000u, 0xc3998000u, 0, 0x3f800000u, 0x89abcdefu, 0, 0, 0},
    {0x428e0000u, 0x44480000u, 0, 0x3f800000u, 0, 0, 0, 0},
    {0x42f20000u, 0x44548000u, 0, 0x3f800000u, 0, 0, 0, 0},
    {0x41f80000u, 0x40a00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xc1d80000u, 0x40800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x437a0000u, 0x43890000u, 0, 0x3f800000u, 0x4836756au, 0, 0, 0},
    {0x43c88000u, 0x42f40000u, 0, 0x3f800000u, 0x4836756au, 0, 0, 0},
};

// clang-format off
// Reference cases, generated: set twkztyzrqg, 24 cases. Do not edit by hand.
enum SceneNodeBuffer : int8_t { scene_node_device, scene_node_holder, scene_node_frame, scene_node_binding, scene_node_source, scene_node_pixels, scene_node_game, scene_node_tile, scene_node_refs, scene_node_child, scene_node_other };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SceneNodeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SceneNodeCase {
    const char* name{};
    SceneNodeRef pic{};
    int32_t x{};
    int32_t y{};
    int32_t shadow{};
    int32_t fade{};
    int32_t alpha{};
    uint16_t frame_w{};
    uint16_t frame_h{};
    int16_t frame_dx{};
    int16_t frame_dy{};
    uint8_t frame_encoding{};
    uint8_t frame_count{};
    uint8_t frame_mode{};
    SceneNodeRef frame_binding{};
    SceneNodeRef frame_list{};
    uint32_t binding_handle{};
    int32_t binding_w{};
    int32_t binding_h{};
    SceneNodeRef binding_source{};
    SceneNodeRef source_pixels{};
    SceneNodeRef game_tile{};
    SceneNodeRef refs_a{};
    SceneNodeRef refs_b{};
    uint16_t child_w{};
    uint16_t child_h{};
    int16_t child_dx{};
    int16_t child_dy{};
    uint8_t child_encoding{};
    uint8_t child_mode{};
    SceneNodeRef child_binding{};
    uint16_t other_w{};
    uint16_t other_h{};
    int16_t other_dx{};
    int16_t other_dy{};
    uint8_t other_encoding{};
    uint8_t other_mode{};
    SceneNodeRef other_binding{};
    SceneNodeRef match{};
    /// Index into scene_node_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scene_node_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SceneNodeCase scene_node_cases[] = {
    {"base", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 0, 7},
    {"shadow", {scene_node_frame, 0}, 30, -9, 1, 0, 0, 7u, 5u, -3, 4, 2u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 7, 7},
    {"fade", {scene_node_frame, 0}, 30, -9, 0, 1, 77, 7u, 5u, -3, 4, 0u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 14, 7},
    {"both", {scene_node_frame, 0}, 30, -9, 1, 2, -1, 7u, 5u, -3, 4, 3u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 21, 7},
    {"low byte", {scene_node_frame, 0}, 30, -9, 256, 256, 511, 7u, 5u, -3, 4, 6u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 28, 7},
    {"fan", {scene_node_frame, 0}, 30, -9, 1, 1, 66, 7u, 5u, -3, 4, 4u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 35, 13},
    {"fan special", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 4u, 0u, 255u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 11, 9, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 48, 13},
    {"key", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 5u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 61, 8},
    {"key shadow", {scene_node_frame, 0}, 30, -9, 1, 1, 12, 7u, 5u, -3, 4, 5u, 0u, 2u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 69, 8},
    {"key special", {scene_node_frame, 0}, 30, -9, 1, 0, 0, 7u, 5u, -3, 4, 5u, 0u, 255u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 77, 8},
    {"rounded origin", {scene_node_frame, 0}, 16777217, 16777217, 0, 0, 0, 7u, 5u, 0, 0, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 85, 7},
    {"wrap", {scene_node_frame, 0}, 2147483647, (-2147483647 - 1), 0, 0, 0, 7u, 5u, (-32767 - 1), 32767, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 7, 3, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 0, 92, 7},
    {"multiple tiles", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 4, 3, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 0, 12, 99, 14},
    {"tile exact", {scene_node_frame, 0}, 30, -9, 1, 0, 0, 6u, 4u, -3, 4, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 3, 2, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 12, 6, 113, 14},
    {"tile small", {scene_node_frame, 0}, 30, -9, 0, 1, 296, 7u, 5u, -3, 4, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 18, 35, 127, 8},
    {"tile empty", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 0u, 5u, -3, 4, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 4, 3, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 53, 0, 135, 6},
    {"tile row", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 3, 6, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 53, 15, 141, 12},
    {"tile column", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 1u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 7, 3, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 68, 21, 153, 10},
    {"fan with plane", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 4u, 0u, 255u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 89, 0, 163, 13},
    {"key with plane", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 5u, 0u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {scene_node_source, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 89, 0, 176, 8},
    {"carry shadow", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 1u, 2u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 1u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 89, 0, 184, 18},
    {"fade suppresses", {scene_node_frame, 0}, 30, -9, 0, 1, 15, 7u, 5u, -3, 4, 1u, 2u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 0u, 1u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 89, 0, 202, 18},
    {"key then base", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 1u, 2u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 5u, 255u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 89, 0, 220, 19},
    {"fan then base", {scene_node_frame, 0}, 30, -9, 0, 0, 0, 7u, 5u, -3, 4, 1u, 2u, 0u, {scene_node_binding, 0}, {scene_node_refs, 0}, 777u, 8, 8, {-1, 0}, {scene_node_pixels, 0}, {scene_node_tile, 0}, {scene_node_child, 0}, {scene_node_other, 0}, 5u, 4u, 1, -3, 4u, 0u, {scene_node_binding, 0}, 7u, 3u, -5, 1, 1u, 0u, {scene_node_binding, 0}, {scene_node_game, 0}, 89, 0, 239, 24},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SceneNodeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SceneNodeChange scene_node_changes[] = {
    {scene_node_tile, 0, 0x1a},
    {scene_node_tile, 1, 0x1b},
    {scene_node_tile, 2, 0x1c},
    {scene_node_tile, 3, 0x19},
    {scene_node_tile, 4, 0x21},
    {scene_node_tile, 5, 0x22},
    {scene_node_tile, 6, 0x23},
    {scene_node_tile, 7, 0x20},
    {scene_node_tile, 8, 0x13},
    {scene_node_tile, 9, 0x14},
    {scene_node_tile, 10, 0x15},
    {scene_node_tile, 11, 0x12},
    {scene_node_tile, 0, 0x10},
    {scene_node_tile, 1, 0x11},
    {scene_node_tile, 2, 0x12},
    {scene_node_tile, 3, 0x16},
    {scene_node_tile, 4, 0x17},
    {scene_node_tile, 5, 0x18},
    {scene_node_tile, 0, 0x01},
    {scene_node_tile, 1, 0x02},
    {scene_node_tile, 2, 0x03},
    {scene_node_tile, 3, 0x04},
    {scene_node_tile, 4, 0x05},
    {scene_node_tile, 5, 0x06},
    {scene_node_tile, 6, 0x07},
    {scene_node_tile, 8, 0x08},
    {scene_node_tile, 9, 0x09},
    {scene_node_tile, 10, 0x0a},
    {scene_node_tile, 11, 0x0b},
    {scene_node_tile, 12, 0x0c},
    {scene_node_tile, 13, 0x0d},
    {scene_node_tile, 14, 0x0e},
    {scene_node_tile, 16, 0x0f},
    {scene_node_tile, 17, 0x10},
    {scene_node_tile, 18, 0x11},
    {scene_node_tile, 19, 0x12},
    {scene_node_tile, 20, 0x13},
    {scene_node_tile, 21, 0x14},
    {scene_node_tile, 22, 0x15},
    {scene_node_tile, 24, 0x16},
    {scene_node_tile, 25, 0x17},
    {scene_node_tile, 26, 0x18},
    {scene_node_tile, 27, 0x19},
    {scene_node_tile, 28, 0x1a},
    {scene_node_tile, 29, 0x1b},
    {scene_node_tile, 30, 0x1c},
    {scene_node_tile, 32, 0x1d},
    {scene_node_tile, 33, 0x1e},
    {scene_node_tile, 34, 0x1f},
    {scene_node_tile, 35, 0x20},
    {scene_node_tile, 36, 0x21},
    {scene_node_tile, 37, 0x22},
    {scene_node_tile, 38, 0x23},
    {scene_node_tile, 0, 0x07},
    {scene_node_tile, 1, 0x05},
    {scene_node_tile, 2, 0x06},
    {scene_node_tile, 3, 0x0e},
    {scene_node_tile, 4, 0x0c},
    {scene_node_tile, 5, 0x0d},
    {scene_node_tile, 6, 0x15},
    {scene_node_tile, 7, 0x13},
    {scene_node_tile, 8, 0x14},
    {scene_node_tile, 9, 0x1c},
    {scene_node_tile, 10, 0x1a},
    {scene_node_tile, 11, 0x1b},
    {scene_node_tile, 12, 0x23},
    {scene_node_tile, 13, 0x21},
    {scene_node_tile, 14, 0x22},
    {scene_node_tile, 0, 0x16},
    {scene_node_tile, 1, 0x17},
    {scene_node_tile, 2, 0x18},
    {scene_node_tile, 3, 0x19},
    {scene_node_tile, 4, 0x1a},
    {scene_node_tile, 5, 0x1b},
    {scene_node_tile, 6, 0x1c},
    {scene_node_tile, 7, 0x1d},
    {scene_node_tile, 8, 0x1e},
    {scene_node_tile, 9, 0x1f},
    {scene_node_tile, 10, 0x20},
    {scene_node_tile, 11, 0x21},
    {scene_node_tile, 12, 0x22},
    {scene_node_tile, 13, 0x23},
    {scene_node_tile, 14, 0x0f},
    {scene_node_tile, 15, 0x10},
    {scene_node_tile, 16, 0x11},
    {scene_node_tile, 17, 0x12},
    {scene_node_tile, 18, 0x13},
    {scene_node_tile, 19, 0x14},
    {scene_node_tile, 20, 0x15},
};
enum SceneNodeCalled : uint8_t { scene_node_calls_holder, scene_node_calls_enter, scene_node_calls_state, scene_node_calls_leave, scene_node_calls_property, scene_node_calls_batch, scene_node_calls_key, scene_node_calls_refresh, scene_node_calls_sprite };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SceneNodeCall {
    SceneNodeCalled called{};
    uint8_t argument_count{};
    SceneNodeRef arguments[4]{};
    SceneNodeRef result{};
};
inline constexpr SceneNodeCall scene_node_calls[] = {
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 1}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 2}}, {-1, 0}},
    {scene_node_calls_batch, 4, {{scene_node_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 1}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_batch, 4, {{scene_node_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_key, 2, {{scene_node_device, 0}, {-1, 0}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_key, 2, {{scene_node_device, 0}, {-1, 0}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_key, 2, {{scene_node_device, 0}, {-1, 0}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_refresh, 2, {{scene_node_device, 0}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 1}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_batch, 4, {{scene_node_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_key, 2, {{scene_node_device, 0}, {-1, 0}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_key, 2, {{scene_node_device, 0}, {-1, 0}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 1}, {-1, 777}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 1}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 2}}, {-1, 0}},
    {scene_node_calls_batch, 4, {{scene_node_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {scene_node_calls_property, 3, {{scene_node_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_enter, 1, {{scene_node_holder, 0}}, {scene_node_device, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_node_calls_state, 2, {{scene_node_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_node_calls_sprite, 3, {{scene_node_device, 0}, {-1, 777}, {-2, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
    {scene_node_calls_holder, 0, {}, {scene_node_holder, 0}},
    {scene_node_calls_leave, 1, {{scene_node_holder, 0}}, {-1, 0}},
};
// End of reference cases twkztyzrqg.

/// Vertex words submitted by each recorded quad and fan.
constexpr CornerWords scene_vertices[]{
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0x4dffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f22e8bau, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f22e8bau, 0x3f0e38e4u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f0e38e4u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x4b800000u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x4b800004u, 0x4b800000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x4b800004u, 0x4b800003u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x4b800000u, 0x4b800003u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3fd55555u},
    {0xceffff00u, 0x4effff00u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3fd55555u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42140000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42140000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0x3f800000u},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42140000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f2aaaabu},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f2aaaabu},
    {0x42140000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f400000u, 0x3f2aaaabu},
    {0x42140000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f2aaaabu},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x421c0000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x421c0000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42100000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42100000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x421c0000u, 0xc1300000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x421c0000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42100000u, 0xc1100000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0x28ffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42100000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f555555u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f555555u},
    {0x42100000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x421c0000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x421c0000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f555555u},
    {0x42100000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f555555u},
    {0x421c0000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3eaaaaabu, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3eaaaaabu, 0x3f555555u},
    {0x421c0000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f555555u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f800000u},
    {0x42040000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f800000u, 0x3f2aaaabu},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f2aaaabu},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x42040000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42200000u, 0xc1500000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42200000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3f200000u},
    {0x42040000u, 0xc1000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f200000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3ec00000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xfffffffu, 0, 0, 0x3ec00000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3ec00000u},
    {0x41e80000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42080000u, 0xc0c00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0},
    {0x42080000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f200000u, 0x3f000000u},
    {0x41e80000u, 0xc0000000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3f000000u},
    {0x420c0000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0},
    {0x42280000u, 0xc1200000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0},
    {0x42280000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0x3f600000u, 0x3ec00000u},
    {0x420c0000u, 0xc0e00000u, 0, 0x3f800000u, 0xffffffffu, 0, 0, 0x3ec00000u},
};
// clang-format on

enum class DrawOp {
    holder,
    enter,
    query,
    allocate,
    bind,
    state,
    draw,
    release,
    dispose,
    leave,
    property,
    batch,
    key,
    refresh
};

DrawOp operation(SceneNodeCalled call) {
    constexpr DrawOp order[]{
        DrawOp::holder,
        DrawOp::enter,
        DrawOp::state,
        DrawOp::leave,
        DrawOp::property,
        DrawOp::batch,
        DrawOp::key,
        DrawOp::refresh,
        DrawOp::draw
    };
    return order[call];
}

/// The line has its own shorter list of drawing operations.
DrawOp operation(DragLineCalled call) {
    constexpr DrawOp order[]{
        DrawOp::holder, DrawOp::enter, DrawOp::state, DrawOp::leave, DrawOp::property, DrawOp::batch
    };
    return order[call];
}

template <class T>
DrawOp operation(T call) {
    return static_cast<DrawOp>(call);
}

template <class Call>
struct Renderer {
    std::span<const Call> calls{};
    std::span<const CornerWords> vertices{};
    KingdomsDrawHolder holder{};
    std::array<uint8_t, 12> pixels{};
    size_t pixel_bytes{};
    oa_ref32 device{};
    oa_ref32 surface{};
    int32_t depth{1};

    Call take(DrawOp kind) {
        if (calls.empty()) {
            OA_CHECK(false);
            return {};
        }
        const auto next = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(operation(next.called) == kind);
        return next;
    }

    static Renderer& get(void* context) { return *static_cast<Renderer*>(context); }

    static KingdomsDrawHolder& current(void* context) {
        auto& r = get(context);
        r.take(DrawOp::holder);
        return r.holder;
    }

    static oa_ref32 acquire(void* context, KingdomsDrawHolder& value) {
        auto& r = get(context);
        OA_CHECK(&value == &r.holder);
        const auto call = r.take(DrawOp::enter);
        r.device = static_cast<uint32_t>(call.result.buffer);
        value.backend = r.device;
        value.use_count++;
        value.flag = 1;
        return value.backend;
    }

    Call use(oa_ref32 backend, DrawOp operation) {
        const auto call = take(operation);
        OA_CHECK(backend == device && backend == static_cast<uint32_t>(call.arguments[0].buffer));
        OA_CHECK(holder.use_count == depth);
        return call;
    }

    static int32_t query(void* context, oa_ref32 backend, int32_t key) {
        const auto call = get(context).use(backend, DrawOp::query);
        OA_CHECK(call.arguments[1].offset == key);
        return static_cast<int32_t>(call.result.offset);
    }

    static oa_ref32 bind(
        void* context,
        oa_ref32 backend,
        int32_t format,
        int32_t w,
        int32_t h,
        std::span<const uint16_t> samples,
        int32_t flags
    ) {
        auto& r = get(context);
        const auto call = r.use(backend, DrawOp::bind);
        OA_CHECK(call.arguments[1].offset == format);
        OA_CHECK(call.arguments[2].offset == w);
        OA_CHECK(call.arguments[3].offset == h);
        OA_CHECK(call.arguments[5].offset == flags);
        OA_CHECK(samples.size_bytes() == r.pixel_bytes);
        OA_CHECK(samples.size_bytes() <= r.pixels.size());
        if (!samples.empty() && samples.size_bytes() <= r.pixels.size())
            std::memcpy(r.pixels.data(), samples.data(), samples.size_bytes());
        r.surface = static_cast<uint32_t>(call.result.offset);
        return r.surface;
    }

    static void state(void* context, oa_ref32 backend, int32_t mode) {
        const auto call = get(context).use(backend, DrawOp::state);
        OA_CHECK(call.arguments[1].offset == mode);
    }

    static void draw(void* context, oa_ref32 backend, oa_ref32 handle, const HandlerQuad& quad) {
        auto& r = get(context);
        const auto call = r.use(backend, DrawOp::draw);
        OA_CHECK(call.arguments[1].offset == handle);
        r.check_vertices(quad);
    }

    static void property(void* context, oa_ref32 backend, int32_t stage, oa_ref32 texture) {
        const auto call = get(context).use(backend, DrawOp::property);
        OA_CHECK(call.arguments[1].offset == stage);
        OA_CHECK(call.arguments[2].offset == texture);
    }

    static void lines(
        void* context, oa_ref32 backend, int32_t primitive, std::span<const HandlerVertex> batch
    ) {
        auto& r = get(context);
        const auto call = r.use(backend, DrawOp::batch);
        OA_CHECK(call.arguments[1].offset == primitive);
        OA_CHECK(call.arguments[3].offset == static_cast<int64_t>(batch.size()));
        r.check_vertices(batch);
    }

    void check_vertices(std::span<const HandlerVertex> batch) {
        for (const auto& v : batch) {
            if (vertices.empty()) {
                OA_CHECK(false);
                return;
            }
            OA_CHECK(std::bit_cast<CornerWords>(v) == vertices.front());
            vertices = vertices.subspan(1);
        }
    }

    static void release(void* context, oa_ref32 backend, oa_ref32& handle) {
        auto& r = get(context);
        r.use(backend, DrawOp::release);
        OA_CHECK(handle == r.surface);
        handle = 0;
    }

    static void leave(void* context, KingdomsDrawHolder& value) {
        auto& r = get(context);
        OA_CHECK(&value == &r.holder);
        r.take(DrawOp::leave);
        value.use_count--;
        value.flag = value.use_count != 0;
    }

    HandlerDrawHooks hooks() {
        return {this, current, acquire, query, bind, state, draw, release, leave};
    }
};

template <class Cases, class Calls>
void check_draws(
    const Cases& cases,
    const Calls& calls,
    const auto& changes,
    int buffer,
    std::span<const CornerWords> corners,
    auto draw
) {
    using Call = std::remove_cvref_t<decltype(calls[0])>;
    for (const auto& row : cases) {
        // Allocation and disposal belong to the recorded trace only. Check its buffer
        // identities here, then compare the observable renderer calls and actual pixel span.
        std::vector<Call> operations;
        size_t pixel_bytes = 0;
        for (const auto& call : std::span(calls).subspan(row.first_call, row.call_count)) {
            const auto kind = static_cast<DrawOp>(call.called);
            if (kind == DrawOp::allocate) {
                OA_CHECK(call.result.buffer == buffer);
                pixel_bytes = static_cast<size_t>(call.arguments[0].offset);
            } else if (kind == DrawOp::dispose) {
                OA_CHECK(call.arguments[0].buffer == buffer);
            } else {
                if (kind == DrawOp::bind)
                    OA_CHECK(call.arguments[4].buffer == buffer);
                operations.push_back(call);
            }
        }
        Renderer<Call> renderer{operations, corners};
        renderer.pixel_bytes = pixel_bytes;
        const auto expected = changed(renderer.pixels, changes, row, buffer);
        draw(row, renderer.hooks());
        OA_CHECK(renderer.calls.empty());
        OA_CHECK(renderer.holder.use_count == 0 && !renderer.holder.flag);
        OA_CHECK(renderer.pixels == expected);
        corners = renderer.vertices;
    }
    OA_CHECK(corners.empty());
}

void check_scene_pictures() {
    using Device = Renderer<SceneNodeCall>;

    struct Store {
        PictureTexture binding{};
        PictureSurface source{};
        std::array<uint8_t, 64> pixels{};
        std::array<oa_ref32, 2> refs{};
        Picture child{};
        Picture other{};
        Device* device{};
    };

    std::span<const CornerWords> vertices{scene_vertices};
    for (const auto& c : scene_node_cases) {
        Device device{std::span{scene_node_calls}.subspan(c.first_call, c.call_count), vertices};
        device.depth = c.frame_count ? 2 : 1;
        Store store{};
        store.device = &device;
        const auto ref = [](SceneNodeRef slot) -> oa_ref32 {
            return slot.buffer < 0 ? static_cast<oa_ref32>(slot.offset)
                                   : static_cast<oa_ref32>(slot.buffer);
        };
        store.binding = {c.binding_handle, c.binding_w, c.binding_h, ref(c.binding_source)};
        store.source.pixels = ref(c.source_pixels);
        std::iota(store.pixels.begin(), store.pixels.end(), uint8_t{1});
        store.refs = {ref(c.refs_a), ref(c.refs_b)};
        store.child = {
            c.child_w,
            c.child_h,
            c.child_dx,
            c.child_dy,
            0,
            c.child_encoding,
            0,
            c.child_mode,
            ref(c.child_binding)
        };
        store.other = {
            c.other_w,
            c.other_h,
            c.other_dx,
            c.other_dy,
            0,
            c.other_encoding,
            0,
            c.other_mode,
            ref(c.other_binding)
        };
        Picture frame{
            c.frame_w,
            c.frame_h,
            c.frame_dx,
            c.frame_dy,
            0,
            c.frame_encoding,
            c.frame_count,
            c.frame_mode,
            ref(c.frame_binding),
            ref(c.frame_list)
        };
        ScenePictures scene{};
        scene.access.context = &store;
        scene.access.resolve = [](void* context, oa_ref32 slot) -> uint8_t* {
            auto& active = *static_cast<Store*>(context);
            switch (slot) {
            case scene_node_refs:
                return reinterpret_cast<uint8_t*>(active.refs.data());
            case scene_node_child:
                return reinterpret_cast<uint8_t*>(&active.child);
            case scene_node_other:
                return reinterpret_cast<uint8_t*>(&active.other);
            case scene_node_binding:
                return reinterpret_cast<uint8_t*>(&active.binding);
            default:
                OA_CHECK(false);
                return nullptr;
            }
        };
        std::array<uint8_t, 64> tile{};
        auto expected = tile;
        for (const auto& change :
             std::span{scene_node_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == c.game_tile.buffer);
            expected[change.offset] = change.value;
        }
        scene.tiles.context = &store;
        scene.tiles.tile = tile;
        scene.tiles.picture = [](void* context, oa_ref32 slot) -> const PictureSurface& {
            OA_CHECK(slot == scene_node_source);
            return static_cast<Store*>(context)->source;
        };
        scene.tiles.pixels = [](void* context, oa_ref32 slot) -> std::span<const uint8_t> {
            OA_CHECK(slot == scene_node_pixels);
            return static_cast<Store*>(context)->pixels;
        };
        scene.tiles.refresh = [](void* context, oa_ref32 backend, oa_ref32 handle) {
            auto& active = *static_cast<Store*>(context);
            const auto call = active.device->use(backend, DrawOp::refresh);
            OA_CHECK(handle == call.arguments[1].offset);
        };
        scene.draw.context = &device;
        scene.draw.holder = Device::current;
        scene.draw.acquire = Device::acquire;
        scene.draw.leave = Device::leave;
        scene.draw.set_state = Device::state;
        scene.draw.bind = Device::property;
        scene.draw.lines = Device::lines;
        scene.draw.blit_sprite = Device::draw;
        scene.key = [](void* context, oa_ref32 backend, uint32_t colour) {
            const auto call = Device::get(context).use(backend, DrawOp::key);
            OA_CHECK(colour == call.arguments[1].offset);
        };
        ui_hud_draw_scene_node(
            scene,
            frame,
            {c.x, c.y},
            static_cast<uint8_t>(c.shadow),
            c.fade,
            static_cast<uint32_t>(c.alpha)
        );
        OA_CHECK(device.calls.empty());
        OA_CHECK(device.holder.use_count == 0 && !device.holder.flag);
        OA_CHECK(tile == expected);
        vertices = device.vertices;
    }
    OA_CHECK(vertices.empty());
}

void check_shapes() {
    check_scene_pictures();
    check_draws(
        cell_quad_cases,
        cell_quad_calls,
        cell_quad_changes,
        cell_quad_pixels,
        solid_vertices,
        [](const auto& row, HandlerDrawHooks hooks) {
            ui_hud_draw_cell_quad(
                hooks, {row.box_left, row.box_top, row.box_right, row.box_bottom}, row.colour
            );
        }
    );
    std::span<const CornerWords> vertices{drag_vertices};
    for (const auto& row : drag_line_cases) {
        using Line = Renderer<DragLineCall>;
        Line renderer{std::span{drag_line_calls}.subspan(row.first_call, row.call_count), vertices};
        HandlerDrawHooks hooks{};
        hooks.context = &renderer;
        hooks.holder = Line::current;
        hooks.acquire = Line::acquire;
        hooks.leave = Line::leave;
        hooks.set_state = Line::state;
        hooks.bind = Line::property;
        hooks.lines = Line::lines;
        render_draw_marker_line(hooks, {row.left, row.top}, {row.right, row.bottom}, row.colour);
        OA_CHECK(renderer.calls.empty());
        OA_CHECK(renderer.holder.use_count == 0 && !renderer.holder.flag);
        vertices = renderer.vertices;
    }
    OA_CHECK(vertices.empty());
    check_draws(
        draw_frame_cases,
        draw_frame_calls,
        draw_frame_changes,
        draw_frame_pixels,
        draw_frame_corners,
        [](const auto& row, HandlerDrawHooks hooks) {
            const KingdomsGraphicsHandler object{0, row.obj_opened, 0};
            GraphicsHandler{object, hooks}.draw_frame(row.x, row.y, row.w, row.h);
        }
    );
    check_draws(
        fill_quad_cases,
        fill_quad_calls,
        fill_quad_changes,
        fill_quad_pixels,
        fill_quad_corners,
        [](const auto& row, HandlerDrawHooks hooks) {
            const KingdomsGraphicsHandler object{0, row.obj_opened, 0};
            GraphicsHandler{object, hooks}.fill_quad(row.x, row.y, row.w, row.h);
        }
    );
    check_draws(
        fill_rect_cases,
        fill_rect_calls,
        fill_rect_changes,
        fill_rect_pixels,
        fill_rect_corners,
        [](const auto& row, HandlerDrawHooks hooks) {
            BrushFixture test;
            test.prepare(row);
            test.brush.fill_rect(row.x, row.y, row.w, row.h, row.index, row.enabled != 0, hooks);
        }
    );
}

struct CursorFixture {
    ImageBuffers buffers{};
    KingdomsCursorHandler record{};
    CursorHandler cursor{{record, buffers, tables}, {}};

    oa_ref32 name(const char* text) {
        const auto size = std::strlen(text) + 1;
        const auto ref = buffers.allocate(size);
        std::memcpy(buffers.bytes(ref).data(), text, size);
        return ref;
    }

    void check_name(oa_ref32 ref, const char* expected) const {
        const auto bytes = buffers.bytes(ref);
        OA_CHECK(bytes.size() == std::strlen(expected) + 1);
        OA_CHECK(
            bytes.size() == std::strlen(expected) + 1 &&
            std::memcmp(bytes.data(), expected, bytes.size()) == 0
        );
    }
};

void check_new_cursor() {
    for (const auto& row : start_cursor_cases) {
        CursorFixture test;
        std::memset(&test.record, 0x55, sizeof test.record);
        auto expected =
            data_of<CursorData>(changed(test.record, start_cursor_changes, row, start_cursor_obj));
        std::array<uint8_t, 64> initial{};
        initial.fill(0x55);
        const auto names = changed(initial, start_cursor_changes, row, start_cursor_names);
        const auto calls = std::span(start_cursor_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(calls.size() == names.size());
        const auto first_name = expected.slots[0].path;
        auto& result = test.cursor.construct();
        OA_CHECK(&result == &test.record && row.result.buffer == start_cursor_obj);
        OA_CHECK(result.calls == 13);
        const auto data = data_of<CursorData>(result);
        for (size_t i = 0; i < 32; ++i) {
            const auto slot = data.slots[i];
            auto& other = expected.slots[i];
            for (size_t j = 0; j < 2; ++j) {
                const auto ordinal = 2 * i + j;
                const auto& allocation = calls[ordinal];
                // Each recorded name points at the byte returned by its allocation.
                const auto relative = (j ? other.sequence : other.path) - first_name;
                OA_CHECK(allocation.result.buffer == start_cursor_names);
                OA_CHECK(relative == allocation.result.offset);
                // A fresh ImageBuffers assigns references in allocation order, starting at one.
                const auto block = j ? slot.sequence : slot.path;
                const auto reference = static_cast<oa_ref32>(ordinal + 1);
                OA_CHECK(block == reference);
                if (!block || block > names.size())
                    return;
                const auto bytes = test.buffers.bytes(block);
                OA_CHECK(bytes.size() == static_cast<size_t>(allocation.arguments[0].offset));
                OA_CHECK(!bytes.empty() && bytes.front() == names.at(relative));
                if (j)
                    other.sequence = reference;
                else
                    other.path = reference;
            }
        }
        // Compare the complete payload, including every slot's three reserved bytes.
        OA_CHECK(equal(data, expected));
        test.cursor.destroy();
        for (uint32_t i = 1; i <= 64; ++i)
            OA_CHECK(test.buffers.allocate(1) == i);
    }
}

struct ImageCalls {
    std::span<const LoadCursorCall> calls{};
    std::vector<int32_t> dropped{};
    std::vector<std::string> paths{};
    std::vector<std::string> sequences{};
    CursorFixture* owner{};
    std::array<uint8_t, 32> frames{};
    uint32_t saved{};
    oa_ref32 binding{};

    void snapshot() {
        const auto data = data_of<CursorData>(owner->record);
        const auto list = data.slots[0].frames;
        if (list.begin && list.end == list.capacity && list.end - list.begin > saved) {
            const auto bytes = owner->buffers.bytes(list.begin);
            OA_CHECK(bytes.size() == list.capacity - list.begin);
            if (saved + bytes.size() <= frames.size())
                std::memcpy(frames.data() + saved, bytes.data(), bytes.size());
            saved += static_cast<uint32_t>(bytes.size());
        }
    }

    int32_t next(
        oa_ref32 images,
        const char* path,
        const char* sequence,
        int32_t frame,
        int32_t flags,
        bool counting
    ) {
        while (!calls.empty() && (calls.front().called == load_cursor_calls_dispose ||
                                  calls.front().called == load_cursor_calls_alloc))
            calls = calls.subspan(1);
        if (calls.empty()) {
            OA_CHECK(false);
            return 0;
        }
        snapshot();
        paths.emplace_back(path);
        sequences.emplace_back(sequence);
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == (counting ? load_cursor_calls_count : load_cursor_calls_load));
        OA_CHECK(images == static_cast<uint32_t>(call.arguments[0].buffer));
        OA_CHECK(paths.back() == "A1" && sequences.back() == "Bee");
        if (!counting)
            OA_CHECK(call.arguments[3].offset == frame);
        OA_CHECK(call.arguments[counting ? 3 : 4].offset == flags);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t
    count(void* self, oa_ref32 images, const char* path, const char* sequence, int32_t flags) {
        return static_cast<ImageCalls*>(self)->next(images, path, sequence, 0, flags, true);
    }

    static int32_t load(
        void* self,
        oa_ref32 images,
        const char* path,
        const char* sequence,
        int32_t frame,
        int32_t flags
    ) {
        return static_cast<ImageCalls*>(self)->next(images, path, sequence, frame, flags, false);
    }

    static void drop(void* self, oa_ref32 images, int32_t index) {
        auto& calls = *static_cast<ImageCalls*>(self);
        OA_CHECK(images == calls.binding);
        calls.dropped.push_back(index);
    }
};

void check_loading() {
    for (const auto& row : load_cursor_cases) {
        CursorFixture test;
        test.cursor.construct();
        const std::string_view mode = row.name;
        auto data = data_of<CursorData>(test.record);
        if (row.obj_images.buffer >= 0)
            data.images = static_cast<oa_ref32>(row.obj_images.buffer);
        if (mode == "full" || mode == "slot31") {
            for (auto& slot : data.slots)
                slot.references = 1;
            if (mode == "slot31")
                data.slots[31].references = 0;
        }
        if (mode == "last" || mode == "different") {
            test.buffers.release(data.slots[31].path);
            data.slots[31].path = test.name(mode == "last" ? "a1z" : "a1");
            if (mode == "last") {
                test.buffers.release(data.slots[31].sequence);
                data.slots[31].sequence = test.name("bEE");
            }
        }
        set_data(test.record, data);
        const auto expected =
            data_of<CursorData>(changed(test.record, load_cursor_changes, row, load_cursor_obj));
        const auto copies =
            changed(std::array<char, 8>{}, load_cursor_changes, row, load_cursor_copies);
        const auto frames =
            changed(std::array<uint8_t, 32>{}, load_cursor_changes, row, load_cursor_frames);
        const auto calls = std::span(load_cursor_calls).subspan(row.first_call, row.call_count);
        ImageCalls images{calls};
        images.owner = &test;
        test.cursor.images = {&images, ImageCalls::count, ImageCalls::load, ImageCalls::drop};
        const auto* path = row.path.buffer < 0                    ? nullptr
                           : row.path.buffer == load_cursor_blank ? ""
                           : mode == "last"                       ? "A1Z"
                                                                  : "A1";
        const auto* label = row.label.buffer < 0                    ? nullptr
                            : row.label.buffer == load_cursor_blank ? ""
                                                                    : "Bee";
        OA_CHECK(test.cursor.load(path, label) == row.result);
        const auto actual = data_of<CursorData>(test.record);
        for (size_t i = 0; i < 32; ++i) {
            const auto slot = actual.slots[i];
            const auto wanted = expected.slots[i];
            if (static_cast<int32_t>(i) != row.result || !row.call_count) {
                OA_CHECK(equal(slot, wanted));
                continue;
            }
            test.check_name(slot.path, copies.data());
            test.check_name(slot.sequence, copies.data() + calls[3].result.offset);
            OA_CHECK(slot.references == wanted.references && slot.frame == wanted.frame);
            OA_CHECK(
                slot.frames.end - slot.frames.begin == wanted.frames.end - wanted.frames.begin
            );
            OA_CHECK(
                slot.frames.capacity - slot.frames.begin ==
                wanted.frames.capacity - wanted.frames.begin
            );
            if (i == 0)
                images.snapshot();
            else if (slot.frames.begin) {
                const auto bytes = test.buffers.bytes(slot.frames.begin);
                OA_CHECK(bytes.size() == 4);
                std::copy_n(bytes.begin(), 4, images.frames.begin());
            }
        }
        OA_CHECK(images.frames == frames);
        for (const auto& call : images.calls)
            OA_CHECK(
                call.called == load_cursor_calls_alloc || call.called == load_cursor_calls_dispose
            );
    }
}

void check_release(const auto& row, const auto& calls, const auto& changes, auto drop_kind) {
    CursorFixture test;
    ImageCalls images{};
    test.cursor.images = {&images, nullptr, nullptr, ImageCalls::drop};
    CursorData data{};
    data.images = static_cast<uint32_t>(row.obj_images.buffer < 0 ? 0 : row.obj_images.buffer);
    images.binding = data.images;
    auto& slot = data.slots[31];
    slot.path = test.name("abc");
    slot.sequence = test.name("xyz");
    slot.references = row.obj_count;
    slot.frame = static_cast<int32_t>(row.obj_frame);
    const auto block = test.buffers.allocate(16);
    std::memcpy(test.buffers.bytes(block).data(), row.frames_ids, sizeof row.frames_ids);
    slot.frames = {
        0,
        {},
        block,
        block + static_cast<uint32_t>(row.obj_end.offset),
        block + static_cast<uint32_t>(row.obj_cap.offset)
    };
    constexpr bool destroying = !requires { row.index; };
    if constexpr (destroying) {
        const auto spare = test.buffers.allocate(4);
        data.slots[0].frames = {0, {}, spare, spare + 4, spare + 4};
    }
    // Base positions differ between owners. Apply byte changes to relative endpoints.
    slot.frames.begin = 0;
    slot.frames.end -= block;
    slot.frames.capacity -= block;
    set_data(test.record, data);
    const auto expected = data_of<CursorData>(changed(test.record, changes, row, row.self.buffer));
    slot.frames.begin = block;
    slot.frames.end += block;
    slot.frames.capacity += block;
    set_data(test.record, data);
    if constexpr (destroying)
        test.cursor.destroy();
    else
        test.cursor.release(row.index);
    std::vector<int32_t> dropped;
    for (const auto& call : std::span(calls).subspan(row.first_call, row.call_count))
        if (call.called == drop_kind)
            dropped.push_back(static_cast<int32_t>(call.arguments[1].offset));
    OA_CHECK(images.dropped == dropped);
    const auto result = data_of<CursorData>(test.record);
    const auto last = result.slots[31];
    OA_CHECK(
        last.references == expected.slots[31].references && last.frame == expected.slots[31].frame
    );
    if constexpr (destroying) {
        OA_CHECK(test.record.calls == 11);
        for (const auto& item : result.slots) {
            OA_CHECK(!item.frames.begin && !item.frames.end && !item.frames.capacity);
        }
        for (uint32_t i = 1; i <= 4; ++i)
            OA_CHECK(test.buffers.allocate(1) == i);
    } else {
        OA_CHECK(last.frames.begin == block);
        OA_CHECK(last.frames.end - block == expected.slots[31].frames.end);
        OA_CHECK(last.frames.capacity == block + 16);
        OA_CHECK(
            std::memcmp(test.buffers.bytes(block).data(), row.frames_ids, sizeof row.frames_ids) ==
            0
        );
        const auto empty =
            changed(std::array<char, 2>{'a', 'b'}, changes, row, release_cursor_empty);
        test.check_name(last.path, row.call_count ? empty.data() : "abc");
        test.check_name(last.sequence, row.call_count ? empty.data() + 1 : "xyz");
    }
}

void check_cursors() {
    check_selection(add_ref_cases, add_ref_changes, &CursorHandler::add_ref);
    check_selection(set_active_cases, set_active_changes, &CursorHandler::set_active);
    check_new_cursor();
    check_loading();
    for (const auto& row : release_cursor_cases)
        check_release(row, release_cursor_calls, release_cursor_changes, release_cursor_calls_drop);
    for (const auto& row : stop_cursor_cases)
        check_release(row, stop_cursor_calls, stop_cursor_changes, stop_cursor_calls_drop);
}

struct Line : std::stringbuf {
    int flushes{};

    int sync() override {
        ++flushes;
        return 0;
    }
};

void check_saved_cursors() {
    for (const auto& row : write_entry_cases) {
        CursorFixture test;
        CursorData data{};
        data.slots[31].references = row.obj_count;
        data.slots[31].path = test.name("two words");
        data.slots[31].sequence = test.name("Bee");
        set_data(test.record, data);
        std::string expected;
        int flushes = 0;
        for (const auto& call :
             std::span(write_entry_calls).subspan(row.first_call, row.call_count)) {
            const auto value = call.arguments[1];
            switch (call.called) {
            case write_entry_calls_number:
            case write_entry_calls_size:
                expected += std::to_string(value.offset);
                break;
            case write_entry_calls_space:
            case write_entry_calls_newline:
                expected += static_cast<char>(value.offset);
                break;
            case write_entry_calls_sync:
                ++flushes;
                break;
            case write_entry_calls_text:
                expected += value.buffer == write_entry_path ? "two words" : "Bee";
                break;
            }
        }
        Line line;
        std::ostream output(&line);
        test.cursor.write_entry(output, row.index);
        OA_CHECK(line.str() == expected && line.flushes == flushes);
        if (row.index == 31 && row.obj_count) {
            CursorFixture copy;
            copy.cursor.construct();
            std::istringstream in(expected);
            const auto id = copy.cursor.read_entry(in);
            std::ostringstream out;
            copy.cursor.write_entry(out, id);
            OA_CHECK(out.str() == expected);
        }
    }
    for (const auto& row : read_entry_cases) {
        CursorFixture test;
        test.cursor.construct();
        const auto calls = std::span(read_entry_calls).subspan(row.first_call, row.call_count);
        const auto size = calls[3].arguments[2].offset;
        const std::string name = size == 511 ? std::string(511, 'x') : size ? row.name : "";
        const auto field = std::to_string(size) + " " + name;
        std::istringstream in("7 " + field + " " + field + "!");
        OA_CHECK(test.cursor.read_entry(in) == row.result);
        OA_CHECK(in.peek() == '!');
        if (calls.back().called == read_entry_calls_load) {
            const auto data = data_of<CursorData>(test.record);
            test.check_name(data.slots[row.result].path, name.c_str());
            test.check_name(data.slots[row.result].sequence, name.c_str());
        }
    }
    for (const auto& row : empty_sequence_cases) {
        CursorFixture test;
        test.cursor.construct();
        const auto before = test.record;
        const auto calls = std::span(empty_sequence_calls).subspan(row.first_call, row.call_count);
        std::istringstream input(std::string(row.name) + "!");
        OA_CHECK(test.cursor.read_entry(input) == row.result);
        OA_CHECK(input.good() && input.gcount() == calls.back().arguments[2].offset);
        OA_CHECK(input.peek() == '!');
        OA_CHECK(equal(test.record, before));
    }
    for (const auto& row : single_name_cases) {
        CursorFixture test;
        test.cursor.construct();
        const auto calls = std::span(single_name_calls).subspan(row.first_call, row.call_count);
        const auto count = calls.back().arguments[2].offset;
        const auto field = std::to_string(count) + " ";
        std::istringstream input(
            "3 " + field + "abc " + field + std::string(static_cast<size_t>(count), '\0') + "!"
        );
        const auto before = test.record;
        OA_CHECK(test.cursor.read_entry(input) == row.result);
        // The stream reports the size of its last unformatted read.
        const auto& read_count = single_name_changes[row.first_change];
        OA_CHECK(read_count.buffer == single_name_io && input.gcount() == read_count.value);
        OA_CHECK(input.peek() == '!');
        OA_CHECK(equal(test.record, before));
    }
    {
        CursorFixture test;
        test.cursor.construct();
        std::istringstream input("1 512 " + std::string(512, 'x') + " 1 a");
        OA_CHECK(test.cursor.read_entry(input) == -1);
        OA_CHECK(input.fail());
    }
    {
        CursorFixture test;
        test.cursor.construct();
        std::istringstream input("1 -1 x");
        OA_CHECK(test.cursor.read_entry(input) == -1);
        OA_CHECK(input.fail());
        input.clear();
        OA_CHECK(input.peek() == ' ');
    }
    for (const char* malformed : {"", "1", "1 512 x", "1 2 a", "1 1 x 1 "}) {
        CursorFixture test;
        test.cursor.construct();
        std::istringstream input(malformed);
        OA_CHECK(test.cursor.read_entry(input) == -1);
    }
}

void check_saved_colours() {
    for (const auto& row : write_color_cases) {
        BrushFixture test;
        test.prepare(row);
        std::string expected;
        int flushes = 0;
        for (const auto& call :
             std::span(write_color_calls).subspan(row.first_call, row.call_count)) {
            const auto value = call.arguments[1].offset;
            switch (call.called) {
            case write_color_calls_number:
                expected += std::to_string(value);
                break;
            case write_color_calls_space:
            case write_color_calls_newline:
                expected += static_cast<char>(value);
                break;
            case write_color_calls_sync:
                ++flushes;
                break;
            }
        }
        Line line;
        std::ostream output(&line);
        test.brush.write_color(output, row.index);
        OA_CHECK(line.str() == expected && line.flushes == flushes);
        BrushFixture copy;
        std::istringstream in(expected);
        const auto id = copy.brush.read_color(in);
        std::ostringstream out;
        copy.brush.write_color(out, id);
        OA_CHECK(out.str() == expected);
    }
    for (const auto& row : numeric_color_cases) {
        BrushFixture test;
        test.brush.construct();
        const auto before = test.object;
        const auto expected =
            data_of<HandlerArray>(changed(before, numeric_color_changes, row, numeric_color_obj));
        const auto calls = std::span(numeric_color_calls).subspan(row.first_call, row.call_count);
        const auto alloc = std::find_if(calls.begin(), calls.end(), [](const auto& call) {
            return call.called == numeric_color_calls_alloc;
        });
        std::istringstream input(std::string(row.name) + "!");
        OA_CHECK(test.brush.read_color(input) == row.result);
        OA_CHECK(input.peek() == '!');
        const auto list = data_of<HandlerArray>(test.object);
        if (alloc == calls.end()) {
            OA_CHECK(equal(test.object, before));
            // A released block still has an entry. An absent first entry means no allocation.
            bool absent = false;
            try {
                (void)test.buffers.bytes(1);
            } catch (const std::out_of_range&) {
                absent = true;
            }
            OA_CHECK(absent);
            continue;
        }
        OA_CHECK(list.begin == 1);
        OA_CHECK(list.end - list.begin == expected.end - expected.begin);
        OA_CHECK(list.capacity - list.begin == expected.capacity - expected.begin);
        if (!list.begin)
            continue;
        std::array<uint8_t, 5> initial{};
        initial.fill(0x55);
        const auto contents = changed(initial, numeric_color_changes, row, alloc->result.buffer);
        const auto bytes = test.buffers.bytes(list.begin);
        OA_CHECK(bytes.size() == static_cast<size_t>(alloc->arguments[0].offset));
        OA_CHECK(std::equal(bytes.begin(), bytes.end(), contents.begin(), contents.end()));
    }
    for (const auto& row : read_color_cases) {
        const auto calls = std::span(read_color_calls).subspan(row.first_call, row.call_count);
        std::string input;
        for (const auto& call : calls) {
            if (call.called == read_color_calls_number)
                input += std::string(row.name) + " ";
            if (call.called == read_color_calls_byte)
                input += static_cast<char>(167);
        }
        BrushFixture test;
        std::istringstream in(input + "!");
        const auto id = test.brush.read_color(in);
        OA_CHECK(id == row.result);
        OA_CHECK((in >> std::ws).peek() == '!');
        const auto last = calls.back();
        OA_CHECK(last.called == read_color_calls_create);
        const auto list = data_of<HandlerArray>(test.object);
        if (row.result < 0) {
            OA_CHECK(!list.begin);
        } else {
            const auto bytes = test.buffers.bytes(list.begin);
            OA_CHECK(bytes.size() == 5);
            for (size_t i = 0; i < 4; ++i)
                OA_CHECK(bytes[i] == last.arguments[i + 1].offset);
        }
    }
    for (const char* invalid : {"", "3", "3 80 24 65", "2 ABC", "1 AB"}) {
        BrushFixture test;
        std::istringstream input(invalid);
        OA_CHECK(test.brush.read_color(input) == -1);
    }
}
} // namespace

void check_render_core_07() {
    OA_CHECK(pending_render_core_07().empty());
    check_shapes();
    check_cursors();
    check_brush_table();
    check_saved_cursors();
    check_saved_colours();
}
