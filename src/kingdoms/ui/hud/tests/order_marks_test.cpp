// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the marks of queued orders against cases recorded from the program:
// the screen edge codes, the circle round a point, the ring round a target,
// the pips along a path, the cursor at an order's target and a unit's
// range circles.
#include "oa/kingdoms/ui/hud/order_marks.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/order_marks.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace view = oa::kingdoms::present::view;
namespace hud = oa::kingdoms::ui::hud;
using Vertex = present::core::HandlerVertex;
using Point = sim::map::CellPoint;

// clang-format off
// Reference cases, generated: set nsrmvwknwp, 7 cases. Do not edit by hand.
enum OutcodeBuffer : int8_t { outcode_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OutcodeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OutcodeCase {
    const char* name{};
    int32_t x{};
    int32_t y{};
    int32_t game_right{};
    int32_t game_bottom{};
    OutcodeRef match_slot{};
    uint32_t result{};
};
inline constexpr OutcodeCase outcode_cases[] = {
    {"inside", 10, 20, 639, 431, {outcode_game, 0}, 0u},
    {"corners inclusive", 639, 431, 639, 431, {outcode_game, 0}, 0u},
    {"left and above", -1, -1, 639, 431, {outcode_game, 0}, 5u},
    {"right and below", 640, 432, 639, 431, {outcode_game, 0}, 10u},
    {"left only", -5, 0, 639, 431, {outcode_game, 0}, 1u},
    {"below only", 0, 500, 639, 431, {outcode_game, 0}, 8u},
    {"negative right", 0, 0, -1, -1, {outcode_game, 0}, 10u},
};
// End of reference cases nsrmvwknwp.
// Reference cases, generated: set wprsgnpkqy, 4 cases. Do not edit by hand.
enum TargetRingBuffer : int8_t { target_ring_frame, target_ring_order, target_ring_point, target_ring_unit, target_ring_defs, target_ring_holder, target_ring_device, target_ring_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TargetRingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TargetRingCase {
    const char* name{};
    TargetRingRef frame_ref{};
    TargetRingRef order_ref{};
    TargetRingRef point_ref{};
    uint32_t style{};
    int32_t frame_x{};
    int32_t frame_z{};
    TargetRingRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    TargetRingRef unit_def{};
    int32_t defs_width{};
    TargetRingRef device_methods{};
    uint32_t methods_submit{};
    uint32_t methods_state{};
    /// Index into target_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into target_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TargetRingCase target_ring_cases[] = {
    {"order point", {target_ring_frame, 0}, {target_ring_order, 0}, {target_ring_point, 0}, 1u, 100, 50, {-1, 0}, 19660800, 1310720, 13107200, 0, 0, 0, {-1, 0}, 0, {target_ring_methods, 0}, 12225808u, 10700560u, 0, 12, 0, 7},
    {"target unit", {target_ring_frame, 0}, {target_ring_order, 0}, {target_ring_point, 0}, 1u, 100, 50, {target_ring_unit, 0}, 7, 8, 9, 26219060, 2031616, 16384000, {target_ring_defs, 0}, 2981888, {target_ring_methods, 0}, 12225808u, 10700560u, 12, 12, 7, 7},
    {"negative width", {target_ring_frame, 0}, {target_ring_order, 0}, {target_ring_point, 0}, 1u, 0, 0, {target_ring_unit, 0}, 0, 0, 0, 655360, -196608, 1310720, {target_ring_defs, 0}, -393216, {target_ring_methods, 0}, 12225808u, 10700560u, 24, 12, 14, 7},
    {"out of view", {target_ring_frame, 0}, {target_ring_order, 0}, {target_ring_point, 0}, 1u, 100, 50, {-1, 0}, 19660800, 1310720, 13107200, 0, 0, 0, {-1, 0}, 0, {target_ring_methods, 0}, 12225808u, 10700560u, 36, 12, 21, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TargetRingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TargetRingChange target_ring_changes[] = {
    {target_ring_point, 0, 0x00},
    {target_ring_point, 1, 0x00},
    {target_ring_point, 2, 0x2c},
    {target_ring_point, 3, 0x01},
    {target_ring_point, 4, 0x00},
    {target_ring_point, 5, 0x00},
    {target_ring_point, 6, 0x14},
    {target_ring_point, 7, 0x00},
    {target_ring_point, 8, 0x00},
    {target_ring_point, 9, 0x00},
    {target_ring_point, 10, 0xc8},
    {target_ring_point, 11, 0x00},
    {target_ring_point, 0, 0x34},
    {target_ring_point, 1, 0x12},
    {target_ring_point, 2, 0x90},
    {target_ring_point, 3, 0x01},
    {target_ring_point, 4, 0x00},
    {target_ring_point, 5, 0x00},
    {target_ring_point, 6, 0x1f},
    {target_ring_point, 7, 0x00},
    {target_ring_point, 8, 0x00},
    {target_ring_point, 9, 0x00},
    {target_ring_point, 10, 0xfa},
    {target_ring_point, 11, 0x00},
    {target_ring_point, 0, 0x00},
    {target_ring_point, 1, 0x00},
    {target_ring_point, 2, 0x0a},
    {target_ring_point, 3, 0x00},
    {target_ring_point, 4, 0x00},
    {target_ring_point, 5, 0x00},
    {target_ring_point, 6, 0xfd},
    {target_ring_point, 7, 0xff},
    {target_ring_point, 8, 0x00},
    {target_ring_point, 9, 0x00},
    {target_ring_point, 10, 0x14},
    {target_ring_point, 11, 0x00},
    {target_ring_point, 0, 0x00},
    {target_ring_point, 1, 0x00},
    {target_ring_point, 2, 0x2c},
    {target_ring_point, 3, 0x01},
    {target_ring_point, 4, 0x00},
    {target_ring_point, 5, 0x00},
    {target_ring_point, 6, 0x14},
    {target_ring_point, 7, 0x00},
    {target_ring_point, 8, 0x00},
    {target_ring_point, 9, 0x00},
    {target_ring_point, 10, 0xc8},
    {target_ring_point, 11, 0x00},
};
enum TargetRingCalled : uint8_t { target_ring_calls_visible, target_ring_calls_holder, target_ring_calls_acquire, target_ring_calls_leave, target_ring_calls_state, target_ring_calls_submit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TargetRingCall {
    TargetRingCalled called{};
    uint8_t argument_count{};
    TargetRingRef arguments[4]{};
    TargetRingRef result{};
};
inline constexpr TargetRingCall target_ring_calls[] = {
    {target_ring_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {target_ring_calls_holder, 0, {}, {target_ring_holder, 0}},
    {target_ring_calls_acquire, 1, {{target_ring_holder, 0}}, {target_ring_device, 0}},
    {target_ring_calls_state, 3, {{target_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {target_ring_calls_submit, 4, {{target_ring_device, 0}, {-1, 3}, {-2, 0}, {-1, 17}}, {-1, 0}},
    {target_ring_calls_holder, 0, {}, {target_ring_holder, 0}},
    {target_ring_calls_leave, 1, {{target_ring_holder, 0}}, {-1, 0}},
    {target_ring_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {target_ring_calls_holder, 0, {}, {target_ring_holder, 0}},
    {target_ring_calls_acquire, 1, {{target_ring_holder, 0}}, {target_ring_device, 0}},
    {target_ring_calls_state, 3, {{target_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {target_ring_calls_submit, 4, {{target_ring_device, 0}, {-1, 3}, {-2, 0}, {-1, 17}}, {-1, 0}},
    {target_ring_calls_holder, 0, {}, {target_ring_holder, 0}},
    {target_ring_calls_leave, 1, {{target_ring_holder, 0}}, {-1, 0}},
    {target_ring_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {target_ring_calls_holder, 0, {}, {target_ring_holder, 0}},
    {target_ring_calls_acquire, 1, {{target_ring_holder, 0}}, {target_ring_device, 0}},
    {target_ring_calls_state, 3, {{target_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {target_ring_calls_submit, 4, {{target_ring_device, 0}, {-1, 3}, {-2, 0}, {-1, 17}}, {-1, 0}},
    {target_ring_calls_holder, 0, {}, {target_ring_holder, 0}},
    {target_ring_calls_leave, 1, {{target_ring_holder, 0}}, {-1, 0}},
    {target_ring_calls_visible, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases wprsgnpkqy.
/// The seventeen vertices each drawn ring's submit received in the same recording, x and y.
constexpr std::array<std::array<float, 2>, 17> target_ring_vertices[] = {
    {{{232.0f, 140.0f}, {230.0f, 151.0f}, {223.0f, 160.0f}, {212.0f, 166.0f}, {200.0f, 168.0f}, {188.0f, 166.0f}, {177.0f, 160.0f}, {170.0f, 151.0f}, {168.0f, 140.0f}, {170.0f, 129.0f}, {177.0f, 120.0f}, {188.0f, 114.0f}, {200.0f, 112.0f}, {212.0f, 114.0f}, {223.0f, 120.0f}, {230.0f, 129.0f}, {232.0f, 140.0f}}},
    {{{345.0f, 185.0f}, {342.0f, 200.0f}, {332.0f, 213.0f}, {317.0f, 222.0f}, {300.0f, 225.0f}, {283.0f, 222.0f}, {268.0f, 213.0f}, {258.0f, 200.0f}, {255.0f, 185.0f}, {258.0f, 170.0f}, {268.0f, 157.0f}, {283.0f, 148.0f}, {300.0f, 145.0f}, {317.0f, 148.0f}, {332.0f, 157.0f}, {342.0f, 170.0f}, {345.0f, 185.0f}}},
    {{{4.0f, 22.0f}, {4.0f, 20.0f}, {6.0f, 18.0f}, {8.0f, 17.0f}, {10.0f, 17.0f}, {12.0f, 17.0f}, {14.0f, 18.0f}, {16.0f, 20.0f}, {16.0f, 22.0f}, {16.0f, 24.0f}, {14.0f, 26.0f}, {12.0f, 27.0f}, {10.0f, 27.0f}, {8.0f, 27.0f}, {6.0f, 26.0f}, {4.0f, 24.0f}, {4.0f, 22.0f}}},
};
// Reference cases, generated: set spspzwmktq, 7 cases. Do not edit by hand.
enum RangeRingBuffer : int8_t { range_ring_frame, range_ring_centre, range_ring_label, range_ring_game, range_ring_verts, range_ring_holder, range_ring_device, range_ring_methods, range_ring_fonts, range_ring_ui };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RangeRingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RangeRingCase {
    const char* name{};
    RangeRingRef frame_ref{};
    RangeRingRef centre_ref{};
    int32_t radius{};
    uint32_t colour{};
    RangeRingRef label_ref{};
    int32_t place{};
    int32_t frame_x{};
    int32_t frame_z{};
    int32_t centre_x{};
    int32_t centre_y{};
    int32_t centre_z{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_right{};
    int32_t game_bottom{};
    RangeRingRef device_methods{};
    uint32_t methods_submit{};
    uint32_t methods_state{};
    RangeRingRef match_slot{};
    /// Index into range_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into range_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RangeRingCase range_ring_cases[] = {
    {"ground below the centre", {range_ring_frame, 0}, {range_ring_centre, 0}, 16, 4294901760u, {-1, 0}, 0, 100, 50, 19660800, 1310720, 13107200, 0, 0, 639, 431, {range_ring_methods, 0}, 12225808u, 10700560u, {range_ring_game, 0}, 0, 192, 0, 33},
    {"ground above, labelled", {range_ring_frame, 0}, {range_ring_centre, 0}, 24, 4294967040u, {range_ring_label, 0}, 1, 100, 50, 19660800, 1310720, 13107200, 0, 0, 639, 431, {range_ring_methods, 0}, 12225808u, 10700560u, {range_ring_game, 0}, 192, 324, 33, 86},
    {"clipped, label past the middle", {range_ring_frame, 0}, {range_ring_centre, 0}, 30, 4286578816u, {range_ring_label, 0}, 4, 100, 50, 19660800, 1310720, 13107200, 0, 0, 205, 431, {range_ring_methods, 0}, 12225808u, 10700560u, {range_ring_game, 0}, 516, 252, 119, 60},
    {"clipped, label placed", {range_ring_frame, 0}, {range_ring_centre, 0}, 30, 4286578816u, {range_ring_label, 0}, 1, 100, 50, 19660800, 1310720, 13107200, 0, 0, 205, 431, {range_ring_methods, 0}, 12225808u, 10700560u, {range_ring_game, 0}, 768, 252, 179, 60},
    {"label outside", {range_ring_frame, 0}, {range_ring_centre, 0}, 20, 4294967295u, {range_ring_label, 0}, 2, 100, 50, 19660800, 1310720, 13107200, 0, 0, 639, 160, {range_ring_methods, 0}, 12225808u, 10700560u, {range_ring_game, 0}, 1020, 300, 239, 44},
    {"nothing kept", {range_ring_frame, 0}, {range_ring_centre, 0}, 20, 4294967295u, {range_ring_label, 0}, 0, 100, 50, 19660800, 1310720, 13107200, 0, 0, 10, 10, {range_ring_methods, 0}, 12225808u, 10700560u, {range_ring_game, 0}, 1320, 0, 283, 33},
    {"too small", {range_ring_frame, 0}, {range_ring_centre, 0}, 1, 4294967295u, {range_ring_label, 0}, 0, 100, 50, 19660800, 1310720, 13107200, 0, 0, 639, 431, {range_ring_methods, 0}, 12225808u, 10700560u, {range_ring_game, 0}, 1320, 0, 316, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RangeRingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RangeRingChange range_ring_changes[] = {
    {range_ring_verts, 2, 0x48},
    {range_ring_verts, 3, 0x43},
    {range_ring_verts, 6, 0x1c},
    {range_ring_verts, 7, 0x43},
    {range_ring_verts, 14, 0x80},
    {range_ring_verts, 15, 0x3f},
    {range_ring_verts, 18, 0xff},
    {range_ring_verts, 19, 0xff},
    {range_ring_verts, 34, 0x4f},
    {range_ring_verts, 35, 0x43},
    {range_ring_verts, 38, 0x19},
    {range_ring_verts, 39, 0x43},
    {range_ring_verts, 46, 0x80},
    {range_ring_verts, 47, 0x3f},
    {range_ring_verts, 50, 0xff},
    {range_ring_verts, 51, 0xff},
    {range_ring_verts, 66, 0x4f},
    {range_ring_verts, 67, 0x43},
    {range_ring_verts, 70, 0x19},
    {range_ring_verts, 71, 0x43},
    {range_ring_verts, 78, 0x80},
    {range_ring_verts, 79, 0x3f},
    {range_ring_verts, 82, 0xff},
    {range_ring_verts, 83, 0xff},
    {range_ring_verts, 98, 0x55},
    {range_ring_verts, 99, 0x43},
    {range_ring_verts, 102, 0x14},
    {range_ring_verts, 103, 0x43},
    {range_ring_verts, 110, 0x80},
    {range_ring_verts, 111, 0x3f},
    {range_ring_verts, 114, 0xff},
    {range_ring_verts, 115, 0xff},
    {range_ring_verts, 130, 0x55},
    {range_ring_verts, 131, 0x43},
    {range_ring_verts, 134, 0x14},
    {range_ring_verts, 135, 0x43},
    {range_ring_verts, 142, 0x80},
    {range_ring_verts, 143, 0x3f},
    {range_ring_verts, 146, 0xff},
    {range_ring_verts, 147, 0xff},
    {range_ring_verts, 162, 0x58},
    {range_ring_verts, 163, 0x43},
    {range_ring_verts, 166, 0x0c},
    {range_ring_verts, 167, 0x43},
    {range_ring_verts, 174, 0x80},
    {range_ring_verts, 175, 0x3f},
    {range_ring_verts, 178, 0xff},
    {range_ring_verts, 179, 0xff},
    {range_ring_verts, 194, 0x58},
    {range_ring_verts, 195, 0x43},
    {range_ring_verts, 198, 0x0c},
    {range_ring_verts, 199, 0x43},
    {range_ring_verts, 206, 0x80},
    {range_ring_verts, 207, 0x3f},
    {range_ring_verts, 210, 0xff},
    {range_ring_verts, 211, 0xff},
    {range_ring_verts, 226, 0x55},
    {range_ring_verts, 227, 0x43},
    {range_ring_verts, 230, 0x04},
    {range_ring_verts, 231, 0x43},
    {range_ring_verts, 238, 0x80},
    {range_ring_verts, 239, 0x3f},
    {range_ring_verts, 242, 0xff},
    {range_ring_verts, 243, 0xff},
    {range_ring_verts, 258, 0x55},
    {range_ring_verts, 259, 0x43},
    {range_ring_verts, 262, 0x04},
    {range_ring_verts, 263, 0x43},
    {range_ring_verts, 270, 0x80},
    {range_ring_verts, 271, 0x3f},
    {range_ring_verts, 274, 0xff},
    {range_ring_verts, 275, 0xff},
    {range_ring_verts, 290, 0x50},
    {range_ring_verts, 291, 0x43},
    {range_ring_verts, 294, 0xfc},
    {range_ring_verts, 295, 0x42},
    {range_ring_verts, 302, 0x80},
    {range_ring_verts, 303, 0x3f},
    {range_ring_verts, 306, 0xff},
    {range_ring_verts, 307, 0xff},
    {range_ring_verts, 322, 0x50},
    {range_ring_verts, 323, 0x43},
    {range_ring_verts, 326, 0xfc},
    {range_ring_verts, 327, 0x42},
    {range_ring_verts, 334, 0x80},
    {range_ring_verts, 335, 0x3f},
    {range_ring_verts, 338, 0xff},
    {range_ring_verts, 339, 0xff},
    {range_ring_verts, 354, 0x48},
    {range_ring_verts, 355, 0x43},
    {range_ring_verts, 358, 0xf8},
    {range_ring_verts, 359, 0x42},
    {range_ring_verts, 366, 0x80},
    {range_ring_verts, 367, 0x3f},
    {range_ring_verts, 370, 0xff},
    {range_ring_verts, 371, 0xff},
    {range_ring_verts, 386, 0x48},
    {range_ring_verts, 387, 0x43},
    {range_ring_verts, 390, 0xf8},
    {range_ring_verts, 391, 0x42},
    {range_ring_verts, 398, 0x80},
    {range_ring_verts, 399, 0x3f},
    {range_ring_verts, 402, 0xff},
    {range_ring_verts, 403, 0xff},
    {range_ring_verts, 418, 0x40},
    {range_ring_verts, 419, 0x43},
    {range_ring_verts, 422, 0xfc},
    {range_ring_verts, 423, 0x42},
    {range_ring_verts, 430, 0x80},
    {range_ring_verts, 431, 0x3f},
    {range_ring_verts, 434, 0xff},
    {range_ring_verts, 435, 0xff},
    {range_ring_verts, 450, 0x40},
    {range_ring_verts, 451, 0x43},
    {range_ring_verts, 454, 0xfc},
    {range_ring_verts, 455, 0x42},
    {range_ring_verts, 462, 0x80},
    {range_ring_verts, 463, 0x3f},
    {range_ring_verts, 466, 0xff},
    {range_ring_verts, 467, 0xff},
    {range_ring_verts, 482, 0x3a},
    {range_ring_verts, 483, 0x43},
    {range_ring_verts, 486, 0x03},
    {range_ring_verts, 487, 0x43},
    {range_ring_verts, 494, 0x80},
    {range_ring_verts, 495, 0x3f},
    {range_ring_verts, 498, 0xff},
    {range_ring_verts, 499, 0xff},
    {range_ring_verts, 514, 0x3a},
    {range_ring_verts, 515, 0x43},
    {range_ring_verts, 518, 0x03},
    {range_ring_verts, 519, 0x43},
    {range_ring_verts, 526, 0x80},
    {range_ring_verts, 527, 0x3f},
    {range_ring_verts, 530, 0xff},
    {range_ring_verts, 531, 0xff},
    {range_ring_verts, 546, 0x38},
    {range_ring_verts, 547, 0x43},
    {range_ring_verts, 550, 0x0c},
    {range_ring_verts, 551, 0x43},
    {range_ring_verts, 558, 0x80},
    {range_ring_verts, 559, 0x3f},
    {range_ring_verts, 562, 0xff},
    {range_ring_verts, 563, 0xff},
    {range_ring_verts, 578, 0x38},
    {range_ring_verts, 579, 0x43},
    {range_ring_verts, 582, 0x0c},
    {range_ring_verts, 583, 0x43},
    {range_ring_verts, 590, 0x80},
    {range_ring_verts, 591, 0x3f},
    {range_ring_verts, 594, 0xff},
    {range_ring_verts, 595, 0xff},
    {range_ring_verts, 610, 0x3a},
    {range_ring_verts, 611, 0x43},
    {range_ring_verts, 614, 0x13},
    {range_ring_verts, 615, 0x43},
    {range_ring_verts, 622, 0x80},
    {range_ring_verts, 623, 0x3f},
    {range_ring_verts, 626, 0xff},
    {range_ring_verts, 627, 0xff},
    {range_ring_verts, 642, 0x3a},
    {range_ring_verts, 643, 0x43},
    {range_ring_verts, 646, 0x13},
    {range_ring_verts, 647, 0x43},
    {range_ring_verts, 654, 0x80},
    {range_ring_verts, 655, 0x3f},
    {range_ring_verts, 658, 0xff},
    {range_ring_verts, 659, 0xff},
    {range_ring_verts, 674, 0x3f},
    {range_ring_verts, 675, 0x43},
    {range_ring_verts, 678, 0x19},
    {range_ring_verts, 679, 0x43},
    {range_ring_verts, 686, 0x80},
    {range_ring_verts, 687, 0x3f},
    {range_ring_verts, 690, 0xff},
    {range_ring_verts, 691, 0xff},
    {range_ring_verts, 706, 0x3f},
    {range_ring_verts, 707, 0x43},
    {range_ring_verts, 710, 0x19},
    {range_ring_verts, 711, 0x43},
    {range_ring_verts, 718, 0x80},
    {range_ring_verts, 719, 0x3f},
    {range_ring_verts, 722, 0xff},
    {range_ring_verts, 723, 0xff},
    {range_ring_verts, 738, 0x48},
    {range_ring_verts, 739, 0x43},
    {range_ring_verts, 742, 0x1c},
    {range_ring_verts, 743, 0x43},
    {range_ring_verts, 750, 0x80},
    {range_ring_verts, 751, 0x3f},
    {range_ring_verts, 754, 0xff},
    {range_ring_verts, 755, 0xff},
    {range_ring_verts, 2, 0x48},
    {range_ring_verts, 3, 0x43},
    {range_ring_verts, 6, 0x1a},
    {range_ring_verts, 7, 0x43},
    {range_ring_verts, 14, 0x80},
    {range_ring_verts, 15, 0x3f},
    {range_ring_verts, 17, 0xff},
    {range_ring_verts, 18, 0xff},
    {range_ring_verts, 19, 0xff},
    {range_ring_verts, 34, 0x50},
    {range_ring_verts, 35, 0x43},
    {range_ring_verts, 38, 0x18},
    {range_ring_verts, 39, 0x43},
    {range_ring_verts, 46, 0x80},
    {range_ring_verts, 47, 0x3f},
    {range_ring_verts, 49, 0xff},
    {range_ring_verts, 50, 0xff},
    {range_ring_verts, 51, 0xff},
    {range_ring_verts, 66, 0x50},
    {range_ring_verts, 67, 0x43},
    {range_ring_verts, 70, 0x18},
    {range_ring_verts, 71, 0x43},
    {range_ring_verts, 78, 0x80},
    {range_ring_verts, 79, 0x3f},
    {range_ring_verts, 81, 0xff},
    {range_ring_verts, 82, 0xff},
    {range_ring_verts, 83, 0xff},
    {range_ring_verts, 98, 0x57},
    {range_ring_verts, 99, 0x43},
    {range_ring_verts, 102, 0x14},
    {range_ring_verts, 103, 0x43},
    {range_ring_verts, 110, 0x80},
    {range_ring_verts, 111, 0x3f},
    {range_ring_verts, 113, 0xff},
    {range_ring_verts, 114, 0xff},
    {range_ring_verts, 115, 0xff},
    {range_ring_verts, 130, 0x57},
    {range_ring_verts, 131, 0x43},
    {range_ring_verts, 134, 0x14},
    {range_ring_verts, 135, 0x43},
    {range_ring_verts, 142, 0x80},
    {range_ring_verts, 143, 0x3f},
    {range_ring_verts, 145, 0xff},
    {range_ring_verts, 146, 0xff},
    {range_ring_verts, 147, 0xff},
    {range_ring_verts, 162, 0x5c},
    {range_ring_verts, 163, 0x43},
    {range_ring_verts, 166, 0x0e},
    {range_ring_verts, 167, 0x43},
    {range_ring_verts, 174, 0x80},
    {range_ring_verts, 175, 0x3f},
    {range_ring_verts, 177, 0xff},
    {range_ring_verts, 178, 0xff},
    {range_ring_verts, 179, 0xff},
    {range_ring_verts, 194, 0x5c},
    {range_ring_verts, 195, 0x43},
    {range_ring_verts, 198, 0x0e},
    {range_ring_verts, 199, 0x43},
    {range_ring_verts, 206, 0x80},
    {range_ring_verts, 207, 0x3f},
    {range_ring_verts, 209, 0xff},
    {range_ring_verts, 210, 0xff},
    {range_ring_verts, 211, 0xff},
    {range_ring_verts, 226, 0x5f},
    {range_ring_verts, 227, 0x43},
    {range_ring_verts, 230, 0x06},
    {range_ring_verts, 231, 0x43},
    {range_ring_verts, 238, 0x80},
    {range_ring_verts, 239, 0x3f},
    {range_ring_verts, 241, 0xff},
    {range_ring_verts, 242, 0xff},
    {range_ring_verts, 243, 0xff},
    {range_ring_verts, 258, 0x5f},
    {range_ring_verts, 259, 0x43},
    {range_ring_verts, 262, 0x06},
    {range_ring_verts, 263, 0x43},
    {range_ring_verts, 270, 0x80},
    {range_ring_verts, 271, 0x3f},
    {range_ring_verts, 273, 0xff},
    {range_ring_verts, 274, 0xff},
    {range_ring_verts, 275, 0xff},
    {range_ring_verts, 290, 0x5f},
    {range_ring_verts, 291, 0x43},
    {range_ring_verts, 294, 0xfa},
    {range_ring_verts, 295, 0x42},
    {range_ring_verts, 302, 0x80},
    {range_ring_verts, 303, 0x3f},
    {range_ring_verts, 305, 0xff},
    {range_ring_verts, 306, 0xff},
    {range_ring_verts, 307, 0xff},
    {range_ring_verts, 322, 0x5f},
    {range_ring_verts, 323, 0x43},
    {range_ring_verts, 326, 0xfa},
    {range_ring_verts, 327, 0x42},
    {range_ring_verts, 334, 0x80},
    {range_ring_verts, 335, 0x3f},
    {range_ring_verts, 337, 0xff},
    {range_ring_verts, 338, 0xff},
    {range_ring_verts, 339, 0xff},
    {range_ring_verts, 354, 0x5c},
    {range_ring_verts, 355, 0x43},
    {range_ring_verts, 358, 0xec},
    {range_ring_verts, 359, 0x42},
    {range_ring_verts, 366, 0x80},
    {range_ring_verts, 367, 0x3f},
    {range_ring_verts, 369, 0xff},
    {range_ring_verts, 370, 0xff},
    {range_ring_verts, 371, 0xff},
    {range_ring_verts, 386, 0x5c},
    {range_ring_verts, 387, 0x43},
    {range_ring_verts, 390, 0xec},
    {range_ring_verts, 391, 0x42},
    {range_ring_verts, 398, 0x80},
    {range_ring_verts, 399, 0x3f},
    {range_ring_verts, 401, 0xff},
    {range_ring_verts, 402, 0xff},
    {range_ring_verts, 403, 0xff},
    {range_ring_verts, 418, 0x57},
    {range_ring_verts, 419, 0x43},
    {range_ring_verts, 422, 0xde},
    {range_ring_verts, 423, 0x42},
    {range_ring_verts, 430, 0x80},
    {range_ring_verts, 431, 0x3f},
    {range_ring_verts, 433, 0xff},
    {range_ring_verts, 434, 0xff},
    {range_ring_verts, 435, 0xff},
    {range_ring_verts, 450, 0x57},
    {range_ring_verts, 451, 0x43},
    {range_ring_verts, 454, 0xde},
    {range_ring_verts, 455, 0x42},
    {range_ring_verts, 462, 0x80},
    {range_ring_verts, 463, 0x3f},
    {range_ring_verts, 465, 0xff},
    {range_ring_verts, 466, 0xff},
    {range_ring_verts, 467, 0xff},
    {range_ring_verts, 482, 0x50},
    {range_ring_verts, 483, 0x43},
    {range_ring_verts, 486, 0xd6},
    {range_ring_verts, 487, 0x42},
    {range_ring_verts, 494, 0x80},
    {range_ring_verts, 495, 0x3f},
    {range_ring_verts, 497, 0xff},
    {range_ring_verts, 498, 0xff},
    {range_ring_verts, 499, 0xff},
    {range_ring_verts, 514, 0x50},
    {range_ring_verts, 515, 0x43},
    {range_ring_verts, 518, 0xd6},
    {range_ring_verts, 519, 0x42},
    {range_ring_verts, 526, 0x80},
    {range_ring_verts, 527, 0x3f},
    {range_ring_verts, 529, 0xff},
    {range_ring_verts, 530, 0xff},
    {range_ring_verts, 531, 0xff},
    {range_ring_verts, 546, 0x48},
    {range_ring_verts, 547, 0x43},
    {range_ring_verts, 550, 0xd4},
    {range_ring_verts, 551, 0x42},
    {range_ring_verts, 558, 0x80},
    {range_ring_verts, 559, 0x3f},
    {range_ring_verts, 561, 0xff},
    {range_ring_verts, 562, 0xff},
    {range_ring_verts, 563, 0xff},
    {range_ring_verts, 578, 0x48},
    {range_ring_verts, 579, 0x43},
    {range_ring_verts, 582, 0xd4},
    {range_ring_verts, 583, 0x42},
    {range_ring_verts, 590, 0x80},
    {range_ring_verts, 591, 0x3f},
    {range_ring_verts, 593, 0xff},
    {range_ring_verts, 594, 0xff},
    {range_ring_verts, 595, 0xff},
    {range_ring_verts, 610, 0x3f},
    {range_ring_verts, 611, 0x43},
    {range_ring_verts, 614, 0xd6},
    {range_ring_verts, 615, 0x42},
    {range_ring_verts, 622, 0x80},
    {range_ring_verts, 623, 0x3f},
    {range_ring_verts, 625, 0xff},
    {range_ring_verts, 626, 0xff},
    {range_ring_verts, 627, 0xff},
    {range_ring_verts, 642, 0x3f},
    {range_ring_verts, 643, 0x43},
    {range_ring_verts, 646, 0xd6},
    {range_ring_verts, 647, 0x42},
    {range_ring_verts, 654, 0x80},
    {range_ring_verts, 655, 0x3f},
    {range_ring_verts, 657, 0xff},
    {range_ring_verts, 658, 0xff},
    {range_ring_verts, 659, 0xff},
    {range_ring_verts, 674, 0x38},
    {range_ring_verts, 675, 0x43},
    {range_ring_verts, 678, 0xde},
    {range_ring_verts, 679, 0x42},
    {range_ring_verts, 686, 0x80},
    {range_ring_verts, 687, 0x3f},
    {range_ring_verts, 689, 0xff},
    {range_ring_verts, 690, 0xff},
    {range_ring_verts, 691, 0xff},
    {range_ring_verts, 706, 0x38},
    {range_ring_verts, 707, 0x43},
    {range_ring_verts, 710, 0xde},
    {range_ring_verts, 711, 0x42},
    {range_ring_verts, 718, 0x80},
    {range_ring_verts, 719, 0x3f},
    {range_ring_verts, 721, 0xff},
    {range_ring_verts, 722, 0xff},
    {range_ring_verts, 723, 0xff},
    {range_ring_verts, 738, 0x33},
    {range_ring_verts, 739, 0x43},
    {range_ring_verts, 742, 0xea},
    {range_ring_verts, 743, 0x42},
    {range_ring_verts, 750, 0x80},
    {range_ring_verts, 751, 0x3f},
    {range_ring_verts, 753, 0xff},
    {range_ring_verts, 754, 0xff},
    {range_ring_verts, 755, 0xff},
    {range_ring_verts, 770, 0x33},
    {range_ring_verts, 771, 0x43},
    {range_ring_verts, 774, 0xea},
    {range_ring_verts, 775, 0x42},
    {range_ring_verts, 782, 0x80},
    {range_ring_verts, 783, 0x3f},
    {range_ring_verts, 785, 0xff},
    {range_ring_verts, 786, 0xff},
    {range_ring_verts, 787, 0xff},
    {range_ring_verts, 802, 0x30},
    {range_ring_verts, 803, 0x43},
    {range_ring_verts, 806, 0xfa},
    {range_ring_verts, 807, 0x42},
    {range_ring_verts, 814, 0x80},
    {range_ring_verts, 815, 0x3f},
    {range_ring_verts, 817, 0xff},
    {range_ring_verts, 818, 0xff},
    {range_ring_verts, 819, 0xff},
    {range_ring_verts, 834, 0x30},
    {range_ring_verts, 835, 0x43},
    {range_ring_verts, 838, 0xfa},
    {range_ring_verts, 839, 0x42},
    {range_ring_verts, 846, 0x80},
    {range_ring_verts, 847, 0x3f},
    {range_ring_verts, 849, 0xff},
    {range_ring_verts, 850, 0xff},
    {range_ring_verts, 851, 0xff},
    {range_ring_verts, 866, 0x30},
    {range_ring_verts, 867, 0x43},
    {range_ring_verts, 870, 0x06},
    {range_ring_verts, 871, 0x43},
    {range_ring_verts, 878, 0x80},
    {range_ring_verts, 879, 0x3f},
    {range_ring_verts, 881, 0xff},
    {range_ring_verts, 882, 0xff},
    {range_ring_verts, 883, 0xff},
    {range_ring_verts, 898, 0x30},
    {range_ring_verts, 899, 0x43},
    {range_ring_verts, 902, 0x06},
    {range_ring_verts, 903, 0x43},
    {range_ring_verts, 910, 0x80},
    {range_ring_verts, 911, 0x3f},
    {range_ring_verts, 913, 0xff},
    {range_ring_verts, 914, 0xff},
    {range_ring_verts, 915, 0xff},
    {range_ring_verts, 930, 0x33},
    {range_ring_verts, 931, 0x43},
    {range_ring_verts, 934, 0x0d},
    {range_ring_verts, 935, 0x43},
    {range_ring_verts, 942, 0x80},
    {range_ring_verts, 943, 0x3f},
    {range_ring_verts, 945, 0xff},
    {range_ring_verts, 946, 0xff},
    {range_ring_verts, 947, 0xff},
    {range_ring_verts, 962, 0x33},
    {range_ring_verts, 963, 0x43},
    {range_ring_verts, 966, 0x0d},
    {range_ring_verts, 967, 0x43},
    {range_ring_verts, 974, 0x80},
    {range_ring_verts, 975, 0x3f},
    {range_ring_verts, 977, 0xff},
    {range_ring_verts, 978, 0xff},
    {range_ring_verts, 979, 0xff},
    {range_ring_verts, 994, 0x38},
    {range_ring_verts, 995, 0x43},
    {range_ring_verts, 998, 0x14},
    {range_ring_verts, 999, 0x43},
    {range_ring_verts, 1006, 0x80},
    {range_ring_verts, 1007, 0x3f},
    {range_ring_verts, 1009, 0xff},
    {range_ring_verts, 1010, 0xff},
    {range_ring_verts, 1011, 0xff},
    {range_ring_verts, 1026, 0x38},
    {range_ring_verts, 1027, 0x43},
    {range_ring_verts, 1030, 0x14},
    {range_ring_verts, 1031, 0x43},
    {range_ring_verts, 1038, 0x80},
    {range_ring_verts, 1039, 0x3f},
    {range_ring_verts, 1041, 0xff},
    {range_ring_verts, 1042, 0xff},
    {range_ring_verts, 1043, 0xff},
    {range_ring_verts, 1058, 0x3f},
    {range_ring_verts, 1059, 0x43},
    {range_ring_verts, 1062, 0x18},
    {range_ring_verts, 1063, 0x43},
    {range_ring_verts, 1070, 0x80},
    {range_ring_verts, 1071, 0x3f},
    {range_ring_verts, 1073, 0xff},
    {range_ring_verts, 1074, 0xff},
    {range_ring_verts, 1075, 0xff},
    {range_ring_verts, 1090, 0x3f},
    {range_ring_verts, 1091, 0x43},
    {range_ring_verts, 1094, 0x18},
    {range_ring_verts, 1095, 0x43},
    {range_ring_verts, 1102, 0x80},
    {range_ring_verts, 1103, 0x3f},
    {range_ring_verts, 1105, 0xff},
    {range_ring_verts, 1106, 0xff},
    {range_ring_verts, 1107, 0xff},
    {range_ring_verts, 1122, 0x48},
    {range_ring_verts, 1123, 0x43},
    {range_ring_verts, 1126, 0x1a},
    {range_ring_verts, 1127, 0x43},
    {range_ring_verts, 1134, 0x80},
    {range_ring_verts, 1135, 0x3f},
    {range_ring_verts, 1137, 0xff},
    {range_ring_verts, 1138, 0xff},
    {range_ring_verts, 1139, 0xff},
    {range_ring_verts, 2, 0x48},
    {range_ring_verts, 3, 0x43},
    {range_ring_verts, 6, 0x2a},
    {range_ring_verts, 7, 0x43},
    {range_ring_verts, 14, 0x80},
    {range_ring_verts, 15, 0x3f},
    {range_ring_verts, 16, 0x80},
    {range_ring_verts, 18, 0x80},
    {range_ring_verts, 19, 0xff},
    {range_ring_verts, 34, 0x50},
    {range_ring_verts, 35, 0x43},
    {range_ring_verts, 38, 0x28},
    {range_ring_verts, 39, 0x43},
    {range_ring_verts, 46, 0x80},
    {range_ring_verts, 47, 0x3f},
    {range_ring_verts, 48, 0x80},
    {range_ring_verts, 50, 0x80},
    {range_ring_verts, 51, 0xff},
    {range_ring_verts, 66, 0x54},
    {range_ring_verts, 67, 0x43},
    {range_ring_verts, 70, 0xe0},
    {range_ring_verts, 71, 0x42},
    {range_ring_verts, 78, 0x80},
    {range_ring_verts, 79, 0x3f},
    {range_ring_verts, 80, 0x80},
    {range_ring_verts, 82, 0x80},
    {range_ring_verts, 83, 0xff},
    {range_ring_verts, 98, 0x4c},
    {range_ring_verts, 99, 0x43},
    {range_ring_verts, 102, 0xdc},
    {range_ring_verts, 103, 0x42},
    {range_ring_verts, 110, 0x80},
    {range_ring_verts, 111, 0x3f},
    {range_ring_verts, 112, 0x80},
    {range_ring_verts, 114, 0x80},
    {range_ring_verts, 115, 0xff},
    {range_ring_verts, 130, 0x4c},
    {range_ring_verts, 131, 0x43},
    {range_ring_verts, 134, 0xdc},
    {range_ring_verts, 135, 0x42},
    {range_ring_verts, 142, 0x80},
    {range_ring_verts, 143, 0x3f},
    {range_ring_verts, 144, 0x80},
    {range_ring_verts, 146, 0x80},
    {range_ring_verts, 147, 0xff},
    {range_ring_verts, 162, 0x43},
    {range_ring_verts, 163, 0x43},
    {range_ring_verts, 166, 0xdc},
    {range_ring_verts, 167, 0x42},
    {range_ring_verts, 174, 0x80},
    {range_ring_verts, 175, 0x3f},
    {range_ring_verts, 176, 0x80},
    {range_ring_verts, 178, 0x80},
    {range_ring_verts, 179, 0xff},
    {range_ring_verts, 194, 0x43},
    {range_ring_verts, 195, 0x43},
    {range_ring_verts, 198, 0xdc},
    {range_ring_verts, 199, 0x42},
    {range_ring_verts, 206, 0x80},
    {range_ring_verts, 207, 0x3f},
    {range_ring_verts, 208, 0x80},
    {range_ring_verts, 210, 0x80},
    {range_ring_verts, 211, 0xff},
    {range_ring_verts, 226, 0x3c},
    {range_ring_verts, 227, 0x43},
    {range_ring_verts, 230, 0xe0},
    {range_ring_verts, 231, 0x42},
    {range_ring_verts, 238, 0x80},
    {range_ring_verts, 239, 0x3f},
    {range_ring_verts, 240, 0x80},
    {range_ring_verts, 242, 0x80},
    {range_ring_verts, 243, 0xff},
    {range_ring_verts, 258, 0x3c},
    {range_ring_verts, 259, 0x43},
    {range_ring_verts, 262, 0xe0},
    {range_ring_verts, 263, 0x42},
    {range_ring_verts, 270, 0x80},
    {range_ring_verts, 271, 0x3f},
    {range_ring_verts, 272, 0x80},
    {range_ring_verts, 274, 0x80},
    {range_ring_verts, 275, 0xff},
    {range_ring_verts, 290, 0x35},
    {range_ring_verts, 291, 0x43},
    {range_ring_verts, 294, 0xe8},
    {range_ring_verts, 295, 0x42},
    {range_ring_verts, 302, 0x80},
    {range_ring_verts, 303, 0x3f},
    {range_ring_verts, 304, 0x80},
    {range_ring_verts, 306, 0x80},
    {range_ring_verts, 307, 0xff},
    {range_ring_verts, 322, 0x35},
    {range_ring_verts, 323, 0x43},
    {range_ring_verts, 326, 0xe8},
    {range_ring_verts, 327, 0x42},
    {range_ring_verts, 334, 0x80},
    {range_ring_verts, 335, 0x3f},
    {range_ring_verts, 336, 0x80},
    {range_ring_verts, 338, 0x80},
    {range_ring_verts, 339, 0xff},
    {range_ring_verts, 354, 0x2f},
    {range_ring_verts, 355, 0x43},
    {range_ring_verts, 358, 0xf4},
    {range_ring_verts, 359, 0x42},
    {range_ring_verts, 366, 0x80},
    {range_ring_verts, 367, 0x3f},
    {range_ring_verts, 368, 0x80},
    {range_ring_verts, 370, 0x80},
    {range_ring_verts, 371, 0xff},
    {range_ring_verts, 386, 0x2f},
    {range_ring_verts, 387, 0x43},
    {range_ring_verts, 390, 0xf4},
    {range_ring_verts, 391, 0x42},
    {range_ring_verts, 398, 0x80},
    {range_ring_verts, 399, 0x3f},
    {range_ring_verts, 400, 0x80},
    {range_ring_verts, 402, 0x80},
    {range_ring_verts, 403, 0xff},
    {range_ring_verts, 418, 0x2b},
    {range_ring_verts, 419, 0x43},
    {range_ring_verts, 422, 0x01},
    {range_ring_verts, 423, 0x43},
    {range_ring_verts, 430, 0x80},
    {range_ring_verts, 431, 0x3f},
    {range_ring_verts, 432, 0x80},
    {range_ring_verts, 434, 0x80},
    {range_ring_verts, 435, 0xff},
    {range_ring_verts, 450, 0x2b},
    {range_ring_verts, 451, 0x43},
    {range_ring_verts, 454, 0x01},
    {range_ring_verts, 455, 0x43},
    {range_ring_verts, 462, 0x80},
    {range_ring_verts, 463, 0x3f},
    {range_ring_verts, 464, 0x80},
    {range_ring_verts, 466, 0x80},
    {range_ring_verts, 467, 0xff},
    {range_ring_verts, 482, 0x2a},
    {range_ring_verts, 483, 0x43},
    {range_ring_verts, 486, 0x09},
    {range_ring_verts, 487, 0x43},
    {range_ring_verts, 494, 0x80},
    {range_ring_verts, 495, 0x3f},
    {range_ring_verts, 496, 0x80},
    {range_ring_verts, 498, 0x80},
    {range_ring_verts, 499, 0xff},
    {range_ring_verts, 514, 0x2a},
    {range_ring_verts, 515, 0x43},
    {range_ring_verts, 518, 0x09},
    {range_ring_verts, 519, 0x43},
    {range_ring_verts, 526, 0x80},
    {range_ring_verts, 527, 0x3f},
    {range_ring_verts, 528, 0x80},
    {range_ring_verts, 530, 0x80},
    {range_ring_verts, 531, 0xff},
    {range_ring_verts, 546, 0x2a},
    {range_ring_verts, 547, 0x43},
    {range_ring_verts, 550, 0x11},
    {range_ring_verts, 551, 0x43},
    {range_ring_verts, 558, 0x80},
    {range_ring_verts, 559, 0x3f},
    {range_ring_verts, 560, 0x80},
    {range_ring_verts, 562, 0x80},
    {range_ring_verts, 563, 0xff},
    {range_ring_verts, 578, 0x2a},
    {range_ring_verts, 579, 0x43},
    {range_ring_verts, 582, 0x11},
    {range_ring_verts, 583, 0x43},
    {range_ring_verts, 590, 0x80},
    {range_ring_verts, 591, 0x3f},
    {range_ring_verts, 592, 0x80},
    {range_ring_verts, 594, 0x80},
    {range_ring_verts, 595, 0xff},
    {range_ring_verts, 610, 0x2d},
    {range_ring_verts, 611, 0x43},
    {range_ring_verts, 614, 0x19},
    {range_ring_verts, 615, 0x43},
    {range_ring_verts, 622, 0x80},
    {range_ring_verts, 623, 0x3f},
    {range_ring_verts, 624, 0x80},
    {range_ring_verts, 626, 0x80},
    {range_ring_verts, 627, 0xff},
    {range_ring_verts, 642, 0x2d},
    {range_ring_verts, 643, 0x43},
    {range_ring_verts, 646, 0x19},
    {range_ring_verts, 647, 0x43},
    {range_ring_verts, 654, 0x80},
    {range_ring_verts, 655, 0x3f},
    {range_ring_verts, 656, 0x80},
    {range_ring_verts, 658, 0x80},
    {range_ring_verts, 659, 0xff},
    {range_ring_verts, 674, 0x32},
    {range_ring_verts, 675, 0x43},
    {range_ring_verts, 678, 0x20},
    {range_ring_verts, 679, 0x43},
    {range_ring_verts, 686, 0x80},
    {range_ring_verts, 687, 0x3f},
    {range_ring_verts, 688, 0x80},
    {range_ring_verts, 690, 0x80},
    {range_ring_verts, 691, 0xff},
    {range_ring_verts, 706, 0x32},
    {range_ring_verts, 707, 0x43},
    {range_ring_verts, 710, 0x20},
    {range_ring_verts, 711, 0x43},
    {range_ring_verts, 718, 0x80},
    {range_ring_verts, 719, 0x3f},
    {range_ring_verts, 720, 0x80},
    {range_ring_verts, 722, 0x80},
    {range_ring_verts, 723, 0xff},
    {range_ring_verts, 738, 0x38},
    {range_ring_verts, 739, 0x43},
    {range_ring_verts, 742, 0x25},
    {range_ring_verts, 743, 0x43},
    {range_ring_verts, 750, 0x80},
    {range_ring_verts, 751, 0x3f},
    {range_ring_verts, 752, 0x80},
    {range_ring_verts, 754, 0x80},
    {range_ring_verts, 755, 0xff},
    {range_ring_verts, 770, 0x38},
    {range_ring_verts, 771, 0x43},
    {range_ring_verts, 774, 0x25},
    {range_ring_verts, 775, 0x43},
    {range_ring_verts, 782, 0x80},
    {range_ring_verts, 783, 0x3f},
    {range_ring_verts, 784, 0x80},
    {range_ring_verts, 786, 0x80},
    {range_ring_verts, 787, 0xff},
    {range_ring_verts, 802, 0x3f},
    {range_ring_verts, 803, 0x43},
    {range_ring_verts, 806, 0x28},
    {range_ring_verts, 807, 0x43},
    {range_ring_verts, 814, 0x80},
    {range_ring_verts, 815, 0x3f},
    {range_ring_verts, 816, 0x80},
    {range_ring_verts, 818, 0x80},
    {range_ring_verts, 819, 0xff},
    {range_ring_verts, 834, 0x3f},
    {range_ring_verts, 835, 0x43},
    {range_ring_verts, 838, 0x28},
    {range_ring_verts, 839, 0x43},
    {range_ring_verts, 846, 0x80},
    {range_ring_verts, 847, 0x3f},
    {range_ring_verts, 848, 0x80},
    {range_ring_verts, 850, 0x80},
    {range_ring_verts, 851, 0xff},
    {range_ring_verts, 866, 0x48},
    {range_ring_verts, 867, 0x43},
    {range_ring_verts, 870, 0x2a},
    {range_ring_verts, 871, 0x43},
    {range_ring_verts, 878, 0x80},
    {range_ring_verts, 879, 0x3f},
    {range_ring_verts, 880, 0x80},
    {range_ring_verts, 882, 0x80},
    {range_ring_verts, 883, 0xff},
    {range_ring_verts, 2, 0x48},
    {range_ring_verts, 3, 0x43},
    {range_ring_verts, 6, 0x2a},
    {range_ring_verts, 7, 0x43},
    {range_ring_verts, 14, 0x80},
    {range_ring_verts, 15, 0x3f},
    {range_ring_verts, 16, 0x80},
    {range_ring_verts, 18, 0x80},
    {range_ring_verts, 19, 0xff},
    {range_ring_verts, 34, 0x50},
    {range_ring_verts, 35, 0x43},
    {range_ring_verts, 38, 0x28},
    {range_ring_verts, 39, 0x43},
    {range_ring_verts, 46, 0x80},
    {range_ring_verts, 47, 0x3f},
    {range_ring_verts, 48, 0x80},
    {range_ring_verts, 50, 0x80},
    {range_ring_verts, 51, 0xff},
    {range_ring_verts, 66, 0x54},
    {range_ring_verts, 67, 0x43},
    {range_ring_verts, 70, 0xe0},
    {range_ring_verts, 71, 0x42},
    {range_ring_verts, 78, 0x80},
    {range_ring_verts, 79, 0x3f},
    {range_ring_verts, 80, 0x80},
    {range_ring_verts, 82, 0x80},
    {range_ring_verts, 83, 0xff},
    {range_ring_verts, 98, 0x4c},
    {range_ring_verts, 99, 0x43},
    {range_ring_verts, 102, 0xdc},
    {range_ring_verts, 103, 0x42},
    {range_ring_verts, 110, 0x80},
    {range_ring_verts, 111, 0x3f},
    {range_ring_verts, 112, 0x80},
    {range_ring_verts, 114, 0x80},
    {range_ring_verts, 115, 0xff},
    {range_ring_verts, 130, 0x4c},
    {range_ring_verts, 131, 0x43},
    {range_ring_verts, 134, 0xdc},
    {range_ring_verts, 135, 0x42},
    {range_ring_verts, 142, 0x80},
    {range_ring_verts, 143, 0x3f},
    {range_ring_verts, 144, 0x80},
    {range_ring_verts, 146, 0x80},
    {range_ring_verts, 147, 0xff},
    {range_ring_verts, 162, 0x43},
    {range_ring_verts, 163, 0x43},
    {range_ring_verts, 166, 0xdc},
    {range_ring_verts, 167, 0x42},
    {range_ring_verts, 174, 0x80},
    {range_ring_verts, 175, 0x3f},
    {range_ring_verts, 176, 0x80},
    {range_ring_verts, 178, 0x80},
    {range_ring_verts, 179, 0xff},
    {range_ring_verts, 194, 0x43},
    {range_ring_verts, 195, 0x43},
    {range_ring_verts, 198, 0xdc},
    {range_ring_verts, 199, 0x42},
    {range_ring_verts, 206, 0x80},
    {range_ring_verts, 207, 0x3f},
    {range_ring_verts, 208, 0x80},
    {range_ring_verts, 210, 0x80},
    {range_ring_verts, 211, 0xff},
    {range_ring_verts, 226, 0x3c},
    {range_ring_verts, 227, 0x43},
    {range_ring_verts, 230, 0xe0},
    {range_ring_verts, 231, 0x42},
    {range_ring_verts, 238, 0x80},
    {range_ring_verts, 239, 0x3f},
    {range_ring_verts, 240, 0x80},
    {range_ring_verts, 242, 0x80},
    {range_ring_verts, 243, 0xff},
    {range_ring_verts, 258, 0x3c},
    {range_ring_verts, 259, 0x43},
    {range_ring_verts, 262, 0xe0},
    {range_ring_verts, 263, 0x42},
    {range_ring_verts, 270, 0x80},
    {range_ring_verts, 271, 0x3f},
    {range_ring_verts, 272, 0x80},
    {range_ring_verts, 274, 0x80},
    {range_ring_verts, 275, 0xff},
    {range_ring_verts, 290, 0x35},
    {range_ring_verts, 291, 0x43},
    {range_ring_verts, 294, 0xe8},
    {range_ring_verts, 295, 0x42},
    {range_ring_verts, 302, 0x80},
    {range_ring_verts, 303, 0x3f},
    {range_ring_verts, 304, 0x80},
    {range_ring_verts, 306, 0x80},
    {range_ring_verts, 307, 0xff},
    {range_ring_verts, 322, 0x35},
    {range_ring_verts, 323, 0x43},
    {range_ring_verts, 326, 0xe8},
    {range_ring_verts, 327, 0x42},
    {range_ring_verts, 334, 0x80},
    {range_ring_verts, 335, 0x3f},
    {range_ring_verts, 336, 0x80},
    {range_ring_verts, 338, 0x80},
    {range_ring_verts, 339, 0xff},
    {range_ring_verts, 354, 0x2f},
    {range_ring_verts, 355, 0x43},
    {range_ring_verts, 358, 0xf4},
    {range_ring_verts, 359, 0x42},
    {range_ring_verts, 366, 0x80},
    {range_ring_verts, 367, 0x3f},
    {range_ring_verts, 368, 0x80},
    {range_ring_verts, 370, 0x80},
    {range_ring_verts, 371, 0xff},
    {range_ring_verts, 386, 0x2f},
    {range_ring_verts, 387, 0x43},
    {range_ring_verts, 390, 0xf4},
    {range_ring_verts, 391, 0x42},
    {range_ring_verts, 398, 0x80},
    {range_ring_verts, 399, 0x3f},
    {range_ring_verts, 400, 0x80},
    {range_ring_verts, 402, 0x80},
    {range_ring_verts, 403, 0xff},
    {range_ring_verts, 418, 0x2b},
    {range_ring_verts, 419, 0x43},
    {range_ring_verts, 422, 0x01},
    {range_ring_verts, 423, 0x43},
    {range_ring_verts, 430, 0x80},
    {range_ring_verts, 431, 0x3f},
    {range_ring_verts, 432, 0x80},
    {range_ring_verts, 434, 0x80},
    {range_ring_verts, 435, 0xff},
    {range_ring_verts, 450, 0x2b},
    {range_ring_verts, 451, 0x43},
    {range_ring_verts, 454, 0x01},
    {range_ring_verts, 455, 0x43},
    {range_ring_verts, 462, 0x80},
    {range_ring_verts, 463, 0x3f},
    {range_ring_verts, 464, 0x80},
    {range_ring_verts, 466, 0x80},
    {range_ring_verts, 467, 0xff},
    {range_ring_verts, 482, 0x2a},
    {range_ring_verts, 483, 0x43},
    {range_ring_verts, 486, 0x09},
    {range_ring_verts, 487, 0x43},
    {range_ring_verts, 494, 0x80},
    {range_ring_verts, 495, 0x3f},
    {range_ring_verts, 496, 0x80},
    {range_ring_verts, 498, 0x80},
    {range_ring_verts, 499, 0xff},
    {range_ring_verts, 514, 0x2a},
    {range_ring_verts, 515, 0x43},
    {range_ring_verts, 518, 0x09},
    {range_ring_verts, 519, 0x43},
    {range_ring_verts, 526, 0x80},
    {range_ring_verts, 527, 0x3f},
    {range_ring_verts, 528, 0x80},
    {range_ring_verts, 530, 0x80},
    {range_ring_verts, 531, 0xff},
    {range_ring_verts, 546, 0x2a},
    {range_ring_verts, 547, 0x43},
    {range_ring_verts, 550, 0x11},
    {range_ring_verts, 551, 0x43},
    {range_ring_verts, 558, 0x80},
    {range_ring_verts, 559, 0x3f},
    {range_ring_verts, 560, 0x80},
    {range_ring_verts, 562, 0x80},
    {range_ring_verts, 563, 0xff},
    {range_ring_verts, 578, 0x2a},
    {range_ring_verts, 579, 0x43},
    {range_ring_verts, 582, 0x11},
    {range_ring_verts, 583, 0x43},
    {range_ring_verts, 590, 0x80},
    {range_ring_verts, 591, 0x3f},
    {range_ring_verts, 592, 0x80},
    {range_ring_verts, 594, 0x80},
    {range_ring_verts, 595, 0xff},
    {range_ring_verts, 610, 0x2d},
    {range_ring_verts, 611, 0x43},
    {range_ring_verts, 614, 0x19},
    {range_ring_verts, 615, 0x43},
    {range_ring_verts, 622, 0x80},
    {range_ring_verts, 623, 0x3f},
    {range_ring_verts, 624, 0x80},
    {range_ring_verts, 626, 0x80},
    {range_ring_verts, 627, 0xff},
    {range_ring_verts, 642, 0x2d},
    {range_ring_verts, 643, 0x43},
    {range_ring_verts, 646, 0x19},
    {range_ring_verts, 647, 0x43},
    {range_ring_verts, 654, 0x80},
    {range_ring_verts, 655, 0x3f},
    {range_ring_verts, 656, 0x80},
    {range_ring_verts, 658, 0x80},
    {range_ring_verts, 659, 0xff},
    {range_ring_verts, 674, 0x32},
    {range_ring_verts, 675, 0x43},
    {range_ring_verts, 678, 0x20},
    {range_ring_verts, 679, 0x43},
    {range_ring_verts, 686, 0x80},
    {range_ring_verts, 687, 0x3f},
    {range_ring_verts, 688, 0x80},
    {range_ring_verts, 690, 0x80},
    {range_ring_verts, 691, 0xff},
    {range_ring_verts, 706, 0x32},
    {range_ring_verts, 707, 0x43},
    {range_ring_verts, 710, 0x20},
    {range_ring_verts, 711, 0x43},
    {range_ring_verts, 718, 0x80},
    {range_ring_verts, 719, 0x3f},
    {range_ring_verts, 720, 0x80},
    {range_ring_verts, 722, 0x80},
    {range_ring_verts, 723, 0xff},
    {range_ring_verts, 738, 0x38},
    {range_ring_verts, 739, 0x43},
    {range_ring_verts, 742, 0x25},
    {range_ring_verts, 743, 0x43},
    {range_ring_verts, 750, 0x80},
    {range_ring_verts, 751, 0x3f},
    {range_ring_verts, 752, 0x80},
    {range_ring_verts, 754, 0x80},
    {range_ring_verts, 755, 0xff},
    {range_ring_verts, 770, 0x38},
    {range_ring_verts, 771, 0x43},
    {range_ring_verts, 774, 0x25},
    {range_ring_verts, 775, 0x43},
    {range_ring_verts, 782, 0x80},
    {range_ring_verts, 783, 0x3f},
    {range_ring_verts, 784, 0x80},
    {range_ring_verts, 786, 0x80},
    {range_ring_verts, 787, 0xff},
    {range_ring_verts, 802, 0x3f},
    {range_ring_verts, 803, 0x43},
    {range_ring_verts, 806, 0x28},
    {range_ring_verts, 807, 0x43},
    {range_ring_verts, 814, 0x80},
    {range_ring_verts, 815, 0x3f},
    {range_ring_verts, 816, 0x80},
    {range_ring_verts, 818, 0x80},
    {range_ring_verts, 819, 0xff},
    {range_ring_verts, 834, 0x3f},
    {range_ring_verts, 835, 0x43},
    {range_ring_verts, 838, 0x28},
    {range_ring_verts, 839, 0x43},
    {range_ring_verts, 846, 0x80},
    {range_ring_verts, 847, 0x3f},
    {range_ring_verts, 848, 0x80},
    {range_ring_verts, 850, 0x80},
    {range_ring_verts, 851, 0xff},
    {range_ring_verts, 866, 0x48},
    {range_ring_verts, 867, 0x43},
    {range_ring_verts, 870, 0x2a},
    {range_ring_verts, 871, 0x43},
    {range_ring_verts, 878, 0x80},
    {range_ring_verts, 879, 0x3f},
    {range_ring_verts, 880, 0x80},
    {range_ring_verts, 882, 0x80},
    {range_ring_verts, 883, 0xff},
    {range_ring_verts, 2, 0x48},
    {range_ring_verts, 3, 0x43},
    {range_ring_verts, 6, 0x20},
    {range_ring_verts, 7, 0x43},
    {range_ring_verts, 14, 0x80},
    {range_ring_verts, 15, 0x3f},
    {range_ring_verts, 16, 0xff},
    {range_ring_verts, 17, 0xff},
    {range_ring_verts, 18, 0xff},
    {range_ring_verts, 19, 0xff},
    {range_ring_verts, 34, 0x50},
    {range_ring_verts, 35, 0x43},
    {range_ring_verts, 38, 0x1e},
    {range_ring_verts, 39, 0x43},
    {range_ring_verts, 46, 0x80},
    {range_ring_verts, 47, 0x3f},
    {range_ring_verts, 48, 0xff},
    {range_ring_verts, 49, 0xff},
    {range_ring_verts, 50, 0xff},
    {range_ring_verts, 51, 0xff},
    {range_ring_verts, 66, 0x50},
    {range_ring_verts, 67, 0x43},
    {range_ring_verts, 70, 0x1e},
    {range_ring_verts, 71, 0x43},
    {range_ring_verts, 78, 0x80},
    {range_ring_verts, 79, 0x3f},
    {range_ring_verts, 80, 0xff},
    {range_ring_verts, 81, 0xff},
    {range_ring_verts, 82, 0xff},
    {range_ring_verts, 83, 0xff},
    {range_ring_verts, 98, 0x56},
    {range_ring_verts, 99, 0x43},
    {range_ring_verts, 102, 0x19},
    {range_ring_verts, 103, 0x43},
    {range_ring_verts, 110, 0x80},
    {range_ring_verts, 111, 0x3f},
    {range_ring_verts, 112, 0xff},
    {range_ring_verts, 113, 0xff},
    {range_ring_verts, 114, 0xff},
    {range_ring_verts, 115, 0xff},
    {range_ring_verts, 130, 0x56},
    {range_ring_verts, 131, 0x43},
    {range_ring_verts, 134, 0x19},
    {range_ring_verts, 135, 0x43},
    {range_ring_verts, 142, 0x80},
    {range_ring_verts, 143, 0x3f},
    {range_ring_verts, 144, 0xff},
    {range_ring_verts, 145, 0xff},
    {range_ring_verts, 146, 0xff},
    {range_ring_verts, 147, 0xff},
    {range_ring_verts, 162, 0x5a},
    {range_ring_verts, 163, 0x43},
    {range_ring_verts, 166, 0x12},
    {range_ring_verts, 167, 0x43},
    {range_ring_verts, 174, 0x80},
    {range_ring_verts, 175, 0x3f},
    {range_ring_verts, 176, 0xff},
    {range_ring_verts, 177, 0xff},
    {range_ring_verts, 178, 0xff},
    {range_ring_verts, 179, 0xff},
    {range_ring_verts, 194, 0x5a},
    {range_ring_verts, 195, 0x43},
    {range_ring_verts, 198, 0x12},
    {range_ring_verts, 199, 0x43},
    {range_ring_verts, 206, 0x80},
    {range_ring_verts, 207, 0x3f},
    {range_ring_verts, 208, 0xff},
    {range_ring_verts, 209, 0xff},
    {range_ring_verts, 210, 0xff},
    {range_ring_verts, 211, 0xff},
    {range_ring_verts, 226, 0x5b},
    {range_ring_verts, 227, 0x43},
    {range_ring_verts, 230, 0x0a},
    {range_ring_verts, 231, 0x43},
    {range_ring_verts, 238, 0x80},
    {range_ring_verts, 239, 0x3f},
    {range_ring_verts, 240, 0xff},
    {range_ring_verts, 241, 0xff},
    {range_ring_verts, 242, 0xff},
    {range_ring_verts, 243, 0xff},
    {range_ring_verts, 258, 0x5b},
    {range_ring_verts, 259, 0x43},
    {range_ring_verts, 262, 0x0a},
    {range_ring_verts, 263, 0x43},
    {range_ring_verts, 270, 0x80},
    {range_ring_verts, 271, 0x3f},
    {range_ring_verts, 272, 0xff},
    {range_ring_verts, 273, 0xff},
    {range_ring_verts, 274, 0xff},
    {range_ring_verts, 275, 0xff},
    {range_ring_verts, 290, 0x59},
    {range_ring_verts, 291, 0x43},
    {range_ring_verts, 294, 0x02},
    {range_ring_verts, 295, 0x43},
    {range_ring_verts, 302, 0x80},
    {range_ring_verts, 303, 0x3f},
    {range_ring_verts, 304, 0xff},
    {range_ring_verts, 305, 0xff},
    {range_ring_verts, 306, 0xff},
    {range_ring_verts, 307, 0xff},
    {range_ring_verts, 322, 0x59},
    {range_ring_verts, 323, 0x43},
    {range_ring_verts, 326, 0x02},
    {range_ring_verts, 327, 0x43},
    {range_ring_verts, 334, 0x80},
    {range_ring_verts, 335, 0x3f},
    {range_ring_verts, 336, 0xff},
    {range_ring_verts, 337, 0xff},
    {range_ring_verts, 338, 0xff},
    {range_ring_verts, 339, 0xff},
    {range_ring_verts, 354, 0x53},
    {range_ring_verts, 355, 0x43},
    {range_ring_verts, 358, 0xf6},
    {range_ring_verts, 359, 0x42},
    {range_ring_verts, 366, 0x80},
    {range_ring_verts, 367, 0x3f},
    {range_ring_verts, 368, 0xff},
    {range_ring_verts, 369, 0xff},
    {range_ring_verts, 370, 0xff},
    {range_ring_verts, 371, 0xff},
    {range_ring_verts, 386, 0x53},
    {range_ring_verts, 387, 0x43},
    {range_ring_verts, 390, 0xf6},
    {range_ring_verts, 391, 0x42},
    {range_ring_verts, 398, 0x80},
    {range_ring_verts, 399, 0x3f},
    {range_ring_verts, 400, 0xff},
    {range_ring_verts, 401, 0xff},
    {range_ring_verts, 402, 0xff},
    {range_ring_verts, 403, 0xff},
    {range_ring_verts, 418, 0x4c},
    {range_ring_verts, 419, 0x43},
    {range_ring_verts, 422, 0xf0},
    {range_ring_verts, 423, 0x42},
    {range_ring_verts, 430, 0x80},
    {range_ring_verts, 431, 0x3f},
    {range_ring_verts, 432, 0xff},
    {range_ring_verts, 433, 0xff},
    {range_ring_verts, 434, 0xff},
    {range_ring_verts, 435, 0xff},
    {range_ring_verts, 450, 0x4c},
    {range_ring_verts, 451, 0x43},
    {range_ring_verts, 454, 0xf0},
    {range_ring_verts, 455, 0x42},
    {range_ring_verts, 462, 0x80},
    {range_ring_verts, 463, 0x3f},
    {range_ring_verts, 464, 0xff},
    {range_ring_verts, 465, 0xff},
    {range_ring_verts, 466, 0xff},
    {range_ring_verts, 467, 0xff},
    {range_ring_verts, 482, 0x43},
    {range_ring_verts, 483, 0x43},
    {range_ring_verts, 486, 0xf0},
    {range_ring_verts, 487, 0x42},
    {range_ring_verts, 494, 0x80},
    {range_ring_verts, 495, 0x3f},
    {range_ring_verts, 496, 0xff},
    {range_ring_verts, 497, 0xff},
    {range_ring_verts, 498, 0xff},
    {range_ring_verts, 499, 0xff},
    {range_ring_verts, 514, 0x43},
    {range_ring_verts, 515, 0x43},
    {range_ring_verts, 518, 0xf0},
    {range_ring_verts, 519, 0x42},
    {range_ring_verts, 526, 0x80},
    {range_ring_verts, 527, 0x3f},
    {range_ring_verts, 528, 0xff},
    {range_ring_verts, 529, 0xff},
    {range_ring_verts, 530, 0xff},
    {range_ring_verts, 531, 0xff},
    {range_ring_verts, 546, 0x3c},
    {range_ring_verts, 547, 0x43},
    {range_ring_verts, 550, 0xf6},
    {range_ring_verts, 551, 0x42},
    {range_ring_verts, 558, 0x80},
    {range_ring_verts, 559, 0x3f},
    {range_ring_verts, 560, 0xff},
    {range_ring_verts, 561, 0xff},
    {range_ring_verts, 562, 0xff},
    {range_ring_verts, 563, 0xff},
    {range_ring_verts, 578, 0x3c},
    {range_ring_verts, 579, 0x43},
    {range_ring_verts, 582, 0xf6},
    {range_ring_verts, 583, 0x42},
    {range_ring_verts, 590, 0x80},
    {range_ring_verts, 591, 0x3f},
    {range_ring_verts, 592, 0xff},
    {range_ring_verts, 593, 0xff},
    {range_ring_verts, 594, 0xff},
    {range_ring_verts, 595, 0xff},
    {range_ring_verts, 610, 0x36},
    {range_ring_verts, 611, 0x43},
    {range_ring_verts, 614, 0x01},
    {range_ring_verts, 615, 0x43},
    {range_ring_verts, 622, 0x80},
    {range_ring_verts, 623, 0x3f},
    {range_ring_verts, 624, 0xff},
    {range_ring_verts, 625, 0xff},
    {range_ring_verts, 626, 0xff},
    {range_ring_verts, 627, 0xff},
    {range_ring_verts, 642, 0x36},
    {range_ring_verts, 643, 0x43},
    {range_ring_verts, 646, 0x01},
    {range_ring_verts, 647, 0x43},
    {range_ring_verts, 654, 0x80},
    {range_ring_verts, 655, 0x3f},
    {range_ring_verts, 656, 0xff},
    {range_ring_verts, 657, 0xff},
    {range_ring_verts, 658, 0xff},
    {range_ring_verts, 659, 0xff},
    {range_ring_verts, 674, 0x34},
    {range_ring_verts, 675, 0x43},
    {range_ring_verts, 678, 0x09},
    {range_ring_verts, 679, 0x43},
    {range_ring_verts, 686, 0x80},
    {range_ring_verts, 687, 0x3f},
    {range_ring_verts, 688, 0xff},
    {range_ring_verts, 689, 0xff},
    {range_ring_verts, 690, 0xff},
    {range_ring_verts, 691, 0xff},
    {range_ring_verts, 706, 0x34},
    {range_ring_verts, 707, 0x43},
    {range_ring_verts, 710, 0x09},
    {range_ring_verts, 711, 0x43},
    {range_ring_verts, 718, 0x80},
    {range_ring_verts, 719, 0x3f},
    {range_ring_verts, 720, 0xff},
    {range_ring_verts, 721, 0xff},
    {range_ring_verts, 722, 0xff},
    {range_ring_verts, 723, 0xff},
    {range_ring_verts, 738, 0x34},
    {range_ring_verts, 739, 0x43},
    {range_ring_verts, 742, 0x12},
    {range_ring_verts, 743, 0x43},
    {range_ring_verts, 750, 0x80},
    {range_ring_verts, 751, 0x3f},
    {range_ring_verts, 752, 0xff},
    {range_ring_verts, 753, 0xff},
    {range_ring_verts, 754, 0xff},
    {range_ring_verts, 755, 0xff},
    {range_ring_verts, 770, 0x34},
    {range_ring_verts, 771, 0x43},
    {range_ring_verts, 774, 0x12},
    {range_ring_verts, 775, 0x43},
    {range_ring_verts, 782, 0x80},
    {range_ring_verts, 783, 0x3f},
    {range_ring_verts, 784, 0xff},
    {range_ring_verts, 785, 0xff},
    {range_ring_verts, 786, 0xff},
    {range_ring_verts, 787, 0xff},
    {range_ring_verts, 802, 0x39},
    {range_ring_verts, 803, 0x43},
    {range_ring_verts, 806, 0x19},
    {range_ring_verts, 807, 0x43},
    {range_ring_verts, 814, 0x80},
    {range_ring_verts, 815, 0x3f},
    {range_ring_verts, 816, 0xff},
    {range_ring_verts, 817, 0xff},
    {range_ring_verts, 818, 0xff},
    {range_ring_verts, 819, 0xff},
    {range_ring_verts, 834, 0x39},
    {range_ring_verts, 835, 0x43},
    {range_ring_verts, 838, 0x19},
    {range_ring_verts, 839, 0x43},
    {range_ring_verts, 846, 0x80},
    {range_ring_verts, 847, 0x3f},
    {range_ring_verts, 848, 0xff},
    {range_ring_verts, 849, 0xff},
    {range_ring_verts, 850, 0xff},
    {range_ring_verts, 851, 0xff},
    {range_ring_verts, 866, 0x3f},
    {range_ring_verts, 867, 0x43},
    {range_ring_verts, 870, 0x1e},
    {range_ring_verts, 871, 0x43},
    {range_ring_verts, 878, 0x80},
    {range_ring_verts, 879, 0x3f},
    {range_ring_verts, 880, 0xff},
    {range_ring_verts, 881, 0xff},
    {range_ring_verts, 882, 0xff},
    {range_ring_verts, 883, 0xff},
    {range_ring_verts, 898, 0x3f},
    {range_ring_verts, 899, 0x43},
    {range_ring_verts, 902, 0x1e},
    {range_ring_verts, 903, 0x43},
    {range_ring_verts, 910, 0x80},
    {range_ring_verts, 911, 0x3f},
    {range_ring_verts, 912, 0xff},
    {range_ring_verts, 913, 0xff},
    {range_ring_verts, 914, 0xff},
    {range_ring_verts, 915, 0xff},
    {range_ring_verts, 930, 0x48},
    {range_ring_verts, 931, 0x43},
    {range_ring_verts, 934, 0x20},
    {range_ring_verts, 935, 0x43},
    {range_ring_verts, 942, 0x80},
    {range_ring_verts, 943, 0x3f},
    {range_ring_verts, 944, 0xff},
    {range_ring_verts, 945, 0xff},
    {range_ring_verts, 946, 0xff},
    {range_ring_verts, 947, 0xff},
};
enum RangeRingCalled : uint8_t { range_ring_calls_ground, range_ring_calls_allocate, range_ring_calls_construct, range_ring_calls_release, range_ring_calls_holder, range_ring_calls_acquire, range_ring_calls_leave, range_ring_calls_state, range_ring_calls_submit, range_ring_calls_fonts, range_ring_calls_lock, range_ring_calls_text, range_ring_calls_unlock };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RangeRingCall {
    RangeRingCalled called{};
    uint8_t argument_count{};
    RangeRingRef arguments[6]{};
    RangeRingRef result{};
};
inline constexpr RangeRingCall range_ring_calls[] = {
    {range_ring_calls_allocate, 1, {{-1, 768}}, {range_ring_verts, 0}},
    {range_ring_calls_construct, 4, {{range_ring_verts, 0}, {-1, 32}, {-1, 24}, {-3, 0}}, {-1, 0}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_acquire, 1, {{range_ring_holder, 0}}, {range_ring_device, 0}},
    {range_ring_calls_state, 3, {{range_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {range_ring_calls_submit, 4, {{range_ring_device, 0}, {-1, 2}, {range_ring_verts, 0}, {-1, 24}}, {-1, 0}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_leave, 1, {{range_ring_holder, 0}}, {-1, 0}},
    {range_ring_calls_release, 1, {{range_ring_verts, 0}}, {-1, 0}},
    {range_ring_calls_allocate, 1, {{-1, 1152}}, {range_ring_verts, 0}},
    {range_ring_calls_construct, 4, {{range_ring_verts, 0}, {-1, 32}, {-1, 36}, {-3, 0}}, {-1, 0}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 40}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_acquire, 1, {{range_ring_holder, 0}}, {range_ring_device, 0}},
    {range_ring_calls_state, 3, {{range_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {range_ring_calls_submit, 4, {{range_ring_device, 0}, {-1, 2}, {range_ring_verts, 0}, {-1, 36}}, {-1, 0}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_leave, 1, {{range_ring_holder, 0}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_lock, 1, {{range_ring_fonts, 0}}, {range_ring_ui, 0}},
    {range_ring_calls_text, 6, {{range_ring_ui, 0}, {-1, 215}, {-1, 148}, {range_ring_label, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_unlock, 1, {{range_ring_fonts, 0}}, {-1, 0}},
    {range_ring_calls_release, 1, {{range_ring_verts, 0}}, {-1, 0}},
    {range_ring_calls_allocate, 1, {{-1, 1472}}, {range_ring_verts, 0}},
    {range_ring_calls_construct, 4, {{range_ring_verts, 0}, {-1, 32}, {-1, 46}, {-3, 0}}, {-1, 0}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_acquire, 1, {{range_ring_holder, 0}}, {range_ring_device, 0}},
    {range_ring_calls_state, 3, {{range_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {range_ring_calls_submit, 4, {{range_ring_device, 0}, {-1, 2}, {range_ring_verts, 0}, {-1, 28}}, {-1, 0}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_leave, 1, {{range_ring_holder, 0}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_lock, 1, {{range_ring_fonts, 0}}, {range_ring_ui, 0}},
    {range_ring_calls_text, 6, {{range_ring_ui, 0}, {-1, 175}, {-1, 122}, {range_ring_label, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_unlock, 1, {{range_ring_fonts, 0}}, {-1, 0}},
    {range_ring_calls_release, 1, {{range_ring_verts, 0}}, {-1, 0}},
    {range_ring_calls_allocate, 1, {{-1, 1472}}, {range_ring_verts, 0}},
    {range_ring_calls_construct, 4, {{range_ring_verts, 0}, {-1, 32}, {-1, 46}, {-3, 0}}, {-1, 0}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_acquire, 1, {{range_ring_holder, 0}}, {range_ring_device, 0}},
    {range_ring_calls_state, 3, {{range_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {range_ring_calls_submit, 4, {{range_ring_device, 0}, {-1, 2}, {range_ring_verts, 0}, {-1, 28}}, {-1, 0}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_leave, 1, {{range_ring_holder, 0}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_lock, 1, {{range_ring_fonts, 0}}, {range_ring_ui, 0}},
    {range_ring_calls_text, 6, {{range_ring_ui, 0}, {-1, 204}, {-1, 110}, {range_ring_label, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_unlock, 1, {{range_ring_fonts, 0}}, {-1, 0}},
    {range_ring_calls_release, 1, {{range_ring_verts, 0}}, {-1, 0}},
    {range_ring_calls_allocate, 1, {{-1, 960}}, {range_ring_verts, 0}},
    {range_ring_calls_construct, 4, {{range_ring_verts, 0}, {-1, 32}, {-1, 30}, {-3, 0}}, {-1, 0}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_acquire, 1, {{range_ring_holder, 0}}, {range_ring_device, 0}},
    {range_ring_calls_state, 3, {{range_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {range_ring_calls_submit, 4, {{range_ring_device, 0}, {-1, 2}, {range_ring_verts, 0}, {-1, 30}}, {-1, 0}},
    {range_ring_calls_holder, 0, {}, {range_ring_holder, 0}},
    {range_ring_calls_leave, 1, {{range_ring_holder, 0}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_lock, 1, {{range_ring_fonts, 0}}, {range_ring_ui, 0}},
    {range_ring_calls_text, 6, {{range_ring_ui, 0}, {-1, 218}, {-1, 146}, {range_ring_label, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {range_ring_calls_fonts, 0, {}, {range_ring_fonts, 0}},
    {range_ring_calls_unlock, 1, {{range_ring_fonts, 0}}, {-1, 0}},
    {range_ring_calls_release, 1, {{range_ring_verts, 0}}, {-1, 0}},
    {range_ring_calls_allocate, 1, {{-1, 960}}, {range_ring_verts, 0}},
    {range_ring_calls_construct, 4, {{range_ring_verts, 0}, {-1, 32}, {-1, 30}, {-3, 0}}, {-1, 0}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_ground, 1, {{-2, 0}}, {-1, 5}},
    {range_ring_calls_release, 1, {{range_ring_verts, 0}}, {-1, 0}},
};
// End of reference cases spspzwmktq.
// Reference cases, generated: set qtzkkywxxp, 7 cases. Do not edit by hand.
enum CursorPathBuffer : int8_t { cursor_path_frame, cursor_path_order, cursor_path_point, cursor_path_game, cursor_path_pips, cursor_path_pictures };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CursorPathRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CursorPathCase {
    const char* name{};
    CursorPathRef frame_ref{};
    CursorPathRef order_ref{};
    CursorPathRef point_ref{};
    uint32_t animate{};
    int32_t frame_x{};
    int32_t frame_z{};
    uint32_t order_opened{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    CursorPathRef game_pips{};
    uint32_t game_tick{};
    uint16_t pips_count{};
    CursorPathRef pips_frame0{};
    uint16_t pips_rate{};
    CursorPathRef pips_frame1{};
    CursorPathRef pips_frame2{};
    CursorPathRef match_slot{};
    /// Index into cursor_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cursor_path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CursorPathCase cursor_path_cases[] = {
    {"straight run", {cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, 1u, 100, 50, 1000u, 6553600, 0, 6553600, {cursor_path_pips, 0}, 1045u, 3u, {cursor_path_pictures, 0}, 2u, {cursor_path_pictures, 16}, {cursor_path_pictures, 32}, {cursor_path_game, 0}, 0, 2, 0, 9},
    {"slope with height", {cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, 1u, 100, 50, 20u, 6553600, 655360, 6553600, {cursor_path_pips, 0}, 77u, 3u, {cursor_path_pictures, 0}, 1u, {cursor_path_pictures, 16}, {cursor_path_pictures, 32}, {cursor_path_game, 0}, 2, 4, 9, 7},
    {"hidden pips", {cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, 1u, 100, 50, 1000u, 6553600, 0, 6553600, {cursor_path_pips, 0}, 1000u, 3u, {cursor_path_pictures, 0}, 3u, {cursor_path_pictures, 16}, {cursor_path_pictures, 32}, {cursor_path_game, 0}, 6, 2, 16, 9},
    {"not animated", {cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, 0u, 100, 50, 1000u, 6553600, 0, 6553600, {cursor_path_pips, 0}, 1045u, 3u, {cursor_path_pictures, 0}, 2u, {cursor_path_pictures, 16}, {cursor_path_pictures, 32}, {cursor_path_game, 0}, 8, 2, 25, 1},
    {"under a pixel", {cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, 1u, 100, 50, 1000u, 6553600, 0, 6553600, {cursor_path_pips, 0}, 1045u, 3u, {cursor_path_pictures, 0}, 2u, {cursor_path_pictures, 16}, {cursor_path_pictures, 32}, {cursor_path_game, 0}, 10, 2, 26, 1},
    {"zero rate", {cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, 1u, 100, 50, 0u, 0, 0, 0, {cursor_path_pips, 0}, 4u, 3u, {cursor_path_pictures, 0}, 0u, {cursor_path_pictures, 16}, {cursor_path_pictures, 32}, {cursor_path_game, 0}, 12, 1, 27, 11},
    {"tick before the order", {cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, 1u, 100, 50, 20u, 0, 0, 0, {cursor_path_pips, 0}, 5u, 3u, {cursor_path_pictures, 0}, 1u, {cursor_path_pictures, 16}, {cursor_path_pictures, 32}, {cursor_path_game, 0}, 13, 1, 38, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CursorPathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CursorPathChange cursor_path_changes[] = {
    {cursor_path_point, 2, 0x2c},
    {cursor_path_point, 3, 0x01},
    {cursor_path_point, 2, 0xb4},
    {cursor_path_point, 6, 0x32},
    {cursor_path_point, 10, 0x04},
    {cursor_path_point, 11, 0x01},
    {cursor_path_point, 2, 0x2c},
    {cursor_path_point, 3, 0x01},
    {cursor_path_point, 2, 0x2c},
    {cursor_path_point, 3, 0x01},
    {cursor_path_point, 0, 0xff},
    {cursor_path_point, 1, 0xff},
    {cursor_path_point, 10, 0xc8},
    {cursor_path_point, 2, 0x5a},
};
enum CursorPathCalled : uint8_t { cursor_path_calls_target, cursor_path_calls_visible, cursor_path_calls_blit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CursorPathCall {
    CursorPathCalled called{};
    uint8_t argument_count{};
    CursorPathRef arguments[6]{};
    CursorPathRef result{};
};
inline constexpr CursorPathCall cursor_path_calls[] = {
    {cursor_path_calls_target, 4, {{cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, {-1, 1}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 16}, {-1, 23}, {-1, 50}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 32}, {-1, 71}, {-1, 50}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 0}, {-1, 119}, {-1, 50}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 16}, {-1, 167}, {-1, 50}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_target, 4, {{cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, {-1, 1}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 0}, {-1, 18}, {-1, 78}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 16}, {-1, 39}, {-1, 115}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 32}, {-1, 60}, {-1, 151}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_target, 4, {{cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, {-1, 1}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 0}, {-1, 0}, {-1, 50}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 16}, {-1, 95}, {-1, 50}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 32}, {-1, 191}, {-1, 50}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_target, 4, {{cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_target, 4, {{cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, {-1, 1}}, {-1, 0}},
    {cursor_path_calls_target, 4, {{cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, {-1, 1}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 16}, {-1, 4294967196}, {-1, 4294967252}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 32}, {-1, 4294967196}, {-1, 4}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 0}, {-1, 4294967196}, {-1, 52}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 16}, {-1, 4294967196}, {-1, 100}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 32}, {-1, 4294967196}, {-1, 148}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_target, 4, {{cursor_path_frame, 0}, {cursor_path_order, 0}, {cursor_path_point, 0}, {-1, 1}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 0}, {-1, 4294967172}, {-1, 4294967246}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 16}, {-1, 4294967219}, {-1, 4294967246}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {cursor_path_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {cursor_path_calls_blit, 6, {{cursor_path_pictures, 32}, {-1, 4294967267}, {-1, 4294967246}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qtzkkywxxp.
// Reference cases, generated: set jwwkhqmksm, 9 cases. Do not edit by hand.
enum WeaponOverlayBuffer : int8_t { weapon_overlay_frame, weapon_overlay_order, weapon_overlay_point, weapon_overlay_unit, weapon_overlay_victim, weapon_overlay_defs, weapon_overlay_weapon_a, weapon_overlay_weapon_b, weapon_overlay_kinds, weapon_overlay_game, weapon_overlay_picture, weapon_overlay_pictures, weapon_overlay_holder, weapon_overlay_device, weapon_overlay_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WeaponOverlayRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WeaponOverlayCase {
    const char* name{};
    WeaponOverlayRef frame_ref{};
    WeaponOverlayRef order_ref{};
    WeaponOverlayRef point_ref{};
    uint32_t style{};
    int32_t frame_x{};
    int32_t frame_z{};
    uint8_t order_kind{};
    WeaponOverlayRef order_bound{};
    WeaponOverlayRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int16_t order_seen_x{};
    int16_t order_seen_z{};
    int32_t order_a{};
    int32_t order_b{};
    int32_t order_c{};
    int32_t order_d{};
    int32_t order_e{};
    int32_t order_f{};
    uint32_t order_marks{};
    WeaponOverlayRef unit_weapon0{};
    WeaponOverlayRef unit_weapon1{};
    WeaponOverlayRef unit_weapon2{};
    WeaponOverlayRef unit_def{};
    uint32_t unit_seat{};
    int32_t victim_x{};
    int32_t victim_y{};
    int32_t victim_z{};
    int16_t defs_attack{};
    uint16_t weapon_a_area{};
    int32_t weapon_a_coverage{};
    uint16_t weapon_b_area{};
    int32_t weapon_b_coverage{};
    uint32_t kinds_flags{};
    uint8_t kinds_cursor{};
    uint32_t game_ranges{};
    uint32_t game_tick{};
    WeaponOverlayRef game_cursor1{};
    WeaponOverlayRef game_cursor14{};
    uint16_t picture_count{};
    WeaponOverlayRef picture_frame0{};
    uint16_t picture_rate{};
    WeaponOverlayRef picture_frame1{};
    WeaponOverlayRef picture_frame2{};
    WeaponOverlayRef device_methods{};
    uint32_t methods_set_state{};
    WeaponOverlayRef match_slot{};
    WeaponOverlayRef kind_table{};
    /// Index into weapon_overlay_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into weapon_overlay_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WeaponOverlayCase weapon_overlay_cases[] = {
    {"order point", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {-1, 0}, 19660800, 1310720, 13107200, 0, 0, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {weapon_overlay_defs, 0}, 4660u, 0, 0, 0, -5, 0u, 0, 0u, 0, 0u, 14u, 0u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 0, 12, 0, 7},
    {"middle of the span", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {-1, 0}, 19660800, 1310720, 13107200, 0, 0, -7, 10, 3, 2, -4, 6, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {weapon_overlay_defs, 0}, 4660u, 0, 0, 0, -5, 0u, 0, 0u, 0, 32u, 14u, 0u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 12, 12, 7, 7},
    {"target in sight", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {weapon_overlay_victim, 0}, 19660800, 1310720, 13107200, 0, 0, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {weapon_overlay_defs, 0}, 4660u, 26902528, 786432, -196613, -5, 0u, 0, 0u, 0, 0u, 14u, 0u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 24, 17, 14, 8},
    {"target last seen", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {weapon_overlay_victim, 0}, 19660800, 1310720, 13107200, -12, 77, 0, 0, 0, 0, 0, 0, 1048640u, {-1, 0}, {-1, 0}, {-1, 0}, {weapon_overlay_defs, 0}, 4660u, 26902528, 786432, -196613, -5, 0u, 0, 0u, 0, 0u, 14u, 0u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 41, 12, 22, 8},
    {"target never seen", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {weapon_overlay_victim, 0}, 19660800, 1310720, 13107200, 0, 0, 0, 0, 0, 0, 0, 0, 64u, {-1, 0}, {-1, 0}, {-1, 0}, {weapon_overlay_defs, 0}, 4660u, 26902528, 786432, -196613, -5, 0u, 0, 0u, 0, 0u, 14u, 0u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 53, 17, 30, 8},
    {"no cursor", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {weapon_overlay_victim, 0}, 19660800, 1310720, 13107200, 0, 0, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {weapon_overlay_defs, 0}, 4660u, 26902528, 786432, -196613, -5, 0u, 0, 0u, 0, 0u, 0u, 0u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 70, 17, 38, 1},
    {"out of view", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {-1, 0}, 19660800, 1310720, 13107200, 0, 0, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {weapon_overlay_defs, 0}, 4660u, 0, 0, 0, -5, 0u, 0, 0u, 0, 0u, 14u, 0u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 87, 12, 39, 1},
    {"ranges round an attack", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {-1, 0}, 19660800, 1310720, 13107200, 0, 0, 0, 0, 0, 0, 0, 0, 0u, {weapon_overlay_weapon_a, 0}, {-1, 0}, {weapon_overlay_weapon_b, 0}, {weapon_overlay_defs, 0}, 4660u, 0, 0, 0, -5, 9u, 30, 0u, 0, 0u, 1u, 1u, 1007u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 99, 12, 40, 10},
    {"ranges on an even tick", {weapon_overlay_frame, 0}, {weapon_overlay_order, 0}, {weapon_overlay_point, 0}, 1u, 100, 50, 3u, {weapon_overlay_unit, 0}, {-1, 0}, 19660800, 1310720, 13107200, 0, 0, 0, 0, 0, 0, 0, 0, 0u, {weapon_overlay_weapon_a, 0}, {-1, 0}, {weapon_overlay_weapon_b, 0}, {weapon_overlay_defs, 0}, 4660u, 0, 0, 0, -5, 9u, 30, 0u, 0, 0u, 1u, 1u, 1008u, {weapon_overlay_picture, 0}, {weapon_overlay_picture, 0}, 3u, {weapon_overlay_pictures, 0}, 2u, {weapon_overlay_pictures, 16}, {weapon_overlay_pictures, 32}, {weapon_overlay_methods, 0}, 10700560u, {weapon_overlay_game, 0}, {weapon_overlay_kinds, 0}, 111, 12, 50, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WeaponOverlayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WeaponOverlayChange weapon_overlay_changes[] = {
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x00},
    {weapon_overlay_point, 2, 0x2c},
    {weapon_overlay_point, 3, 0x01},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x14},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0x00},
    {weapon_overlay_point, 9, 0x00},
    {weapon_overlay_point, 10, 0xc8},
    {weapon_overlay_point, 11, 0x00},
    {weapon_overlay_point, 0, 0xfe},
    {weapon_overlay_point, 1, 0xff},
    {weapon_overlay_point, 2, 0xff},
    {weapon_overlay_point, 3, 0xff},
    {weapon_overlay_point, 4, 0x03},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x00},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0x04},
    {weapon_overlay_point, 9, 0x00},
    {weapon_overlay_point, 10, 0x00},
    {weapon_overlay_point, 11, 0x00},
    {weapon_overlay_order, 50, 0x9a},
    {weapon_overlay_order, 51, 0x01},
    {weapon_overlay_order, 52, 0xfc},
    {weapon_overlay_order, 53, 0xff},
    {weapon_overlay_order, 92, 0x10},
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x80},
    {weapon_overlay_point, 2, 0x9a},
    {weapon_overlay_point, 3, 0x01},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x0c},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0xfb},
    {weapon_overlay_point, 9, 0xff},
    {weapon_overlay_point, 10, 0xfc},
    {weapon_overlay_point, 11, 0xff},
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x00},
    {weapon_overlay_point, 2, 0xf4},
    {weapon_overlay_point, 3, 0xff},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x0c},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0x00},
    {weapon_overlay_point, 9, 0x00},
    {weapon_overlay_point, 10, 0x4d},
    {weapon_overlay_point, 11, 0x00},
    {weapon_overlay_order, 50, 0x9a},
    {weapon_overlay_order, 51, 0x01},
    {weapon_overlay_order, 52, 0xfc},
    {weapon_overlay_order, 53, 0xff},
    {weapon_overlay_order, 92, 0x10},
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x80},
    {weapon_overlay_point, 2, 0x9a},
    {weapon_overlay_point, 3, 0x01},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x0c},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0xfb},
    {weapon_overlay_point, 9, 0xff},
    {weapon_overlay_point, 10, 0xfc},
    {weapon_overlay_point, 11, 0xff},
    {weapon_overlay_order, 50, 0x9a},
    {weapon_overlay_order, 51, 0x01},
    {weapon_overlay_order, 52, 0xfc},
    {weapon_overlay_order, 53, 0xff},
    {weapon_overlay_order, 92, 0x10},
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x80},
    {weapon_overlay_point, 2, 0x9a},
    {weapon_overlay_point, 3, 0x01},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x0c},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0xfb},
    {weapon_overlay_point, 9, 0xff},
    {weapon_overlay_point, 10, 0xfc},
    {weapon_overlay_point, 11, 0xff},
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x00},
    {weapon_overlay_point, 2, 0x2c},
    {weapon_overlay_point, 3, 0x01},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x14},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0x00},
    {weapon_overlay_point, 9, 0x00},
    {weapon_overlay_point, 10, 0xc8},
    {weapon_overlay_point, 11, 0x00},
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x00},
    {weapon_overlay_point, 2, 0x2c},
    {weapon_overlay_point, 3, 0x01},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x14},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0x00},
    {weapon_overlay_point, 9, 0x00},
    {weapon_overlay_point, 10, 0xc8},
    {weapon_overlay_point, 11, 0x00},
    {weapon_overlay_point, 0, 0x00},
    {weapon_overlay_point, 1, 0x00},
    {weapon_overlay_point, 2, 0x2c},
    {weapon_overlay_point, 3, 0x01},
    {weapon_overlay_point, 4, 0x00},
    {weapon_overlay_point, 5, 0x00},
    {weapon_overlay_point, 6, 0x14},
    {weapon_overlay_point, 7, 0x00},
    {weapon_overlay_point, 8, 0x00},
    {weapon_overlay_point, 9, 0x00},
    {weapon_overlay_point, 10, 0xc8},
    {weapon_overlay_point, 11, 0x00},
};
enum WeaponOverlayCalled : uint8_t { weapon_overlay_calls_sight, weapon_overlay_calls_visible, weapon_overlay_calls_ring, weapon_overlay_calls_holder, weapon_overlay_calls_acquire, weapon_overlay_calls_leave, weapon_overlay_calls_set_state, weapon_overlay_calls_blit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WeaponOverlayCall {
    WeaponOverlayCalled called{};
    uint8_t argument_count{};
    WeaponOverlayRef arguments[6]{};
    WeaponOverlayRef result{};
};
inline constexpr WeaponOverlayCall weapon_overlay_calls[] = {
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_acquire, 1, {{weapon_overlay_holder, 0}}, {weapon_overlay_device, 0}},
    {weapon_overlay_calls_set_state, 2, {{weapon_overlay_device, 0}, {-1, 8}}, {-1, 0}},
    {weapon_overlay_calls_blit, 6, {{weapon_overlay_pictures, 32}, {-1, 200}, {-1, 140}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_leave, 1, {{weapon_overlay_holder, 0}}, {-1, 0}},
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_acquire, 1, {{weapon_overlay_holder, 0}}, {weapon_overlay_device, 0}},
    {weapon_overlay_calls_set_state, 2, {{weapon_overlay_device, 0}, {-1, 8}}, {-1, 0}},
    {weapon_overlay_calls_blit, 6, {{weapon_overlay_pictures, 32}, {-1, 4294967195}, {-1, 4294967246}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_leave, 1, {{weapon_overlay_holder, 0}}, {-1, 0}},
    {weapon_overlay_calls_sight, 2, {{-1, 4660}, {weapon_overlay_victim, 0}}, {-1, 1}},
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_acquire, 1, {{weapon_overlay_holder, 0}}, {weapon_overlay_device, 0}},
    {weapon_overlay_calls_set_state, 2, {{weapon_overlay_device, 0}, {-1, 8}}, {-1, 0}},
    {weapon_overlay_calls_blit, 6, {{weapon_overlay_pictures, 32}, {-1, 310}, {-1, 4294967236}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_leave, 1, {{weapon_overlay_holder, 0}}, {-1, 0}},
    {weapon_overlay_calls_sight, 2, {{-1, 4660}, {weapon_overlay_victim, 0}}, {-1, 0}},
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_acquire, 1, {{weapon_overlay_holder, 0}}, {weapon_overlay_device, 0}},
    {weapon_overlay_calls_set_state, 2, {{weapon_overlay_device, 0}, {-1, 8}}, {-1, 0}},
    {weapon_overlay_calls_blit, 6, {{weapon_overlay_pictures, 32}, {-1, 4294967184}, {-1, 21}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_leave, 1, {{weapon_overlay_holder, 0}}, {-1, 0}},
    {weapon_overlay_calls_sight, 2, {{-1, 4660}, {weapon_overlay_victim, 0}}, {-1, 0}},
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_acquire, 1, {{weapon_overlay_holder, 0}}, {weapon_overlay_device, 0}},
    {weapon_overlay_calls_set_state, 2, {{weapon_overlay_device, 0}, {-1, 8}}, {-1, 0}},
    {weapon_overlay_calls_blit, 6, {{weapon_overlay_pictures, 32}, {-1, 310}, {-1, 4294967236}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_leave, 1, {{weapon_overlay_holder, 0}}, {-1, 0}},
    {weapon_overlay_calls_sight, 2, {{-1, 4660}, {weapon_overlay_victim, 0}}, {-1, 1}},
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 0}},
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {weapon_overlay_calls_ring, 6, {{weapon_overlay_frame, 0}, {-2, 0}, {-1, 4}, {-1, 4286578688}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_ring, 6, {{weapon_overlay_frame, 0}, {-2, 0}, {-1, 30}, {-1, 4286578688}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {weapon_overlay_calls_ring, 6, {{weapon_overlay_frame, 0}, {-2, 0}, {-1, 65531}, {-1, 4286578688}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_acquire, 1, {{weapon_overlay_holder, 0}}, {weapon_overlay_device, 0}},
    {weapon_overlay_calls_set_state, 2, {{weapon_overlay_device, 0}, {-1, 8}}, {-1, 0}},
    {weapon_overlay_calls_blit, 6, {{weapon_overlay_pictures, 32}, {-1, 200}, {-1, 140}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_leave, 1, {{weapon_overlay_holder, 0}}, {-1, 0}},
    {weapon_overlay_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {weapon_overlay_calls_ring, 6, {{weapon_overlay_frame, 0}, {-2, 0}, {-1, 4}, {-1, 4294901760}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_ring, 6, {{weapon_overlay_frame, 0}, {-2, 0}, {-1, 30}, {-1, 4294901760}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {weapon_overlay_calls_ring, 6, {{weapon_overlay_frame, 0}, {-2, 0}, {-1, 65531}, {-1, 4294901760}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_acquire, 1, {{weapon_overlay_holder, 0}}, {weapon_overlay_device, 0}},
    {weapon_overlay_calls_set_state, 2, {{weapon_overlay_device, 0}, {-1, 8}}, {-1, 0}},
    {weapon_overlay_calls_blit, 6, {{weapon_overlay_pictures, 0}, {-1, 200}, {-1, 140}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {weapon_overlay_calls_holder, 0, {}, {weapon_overlay_holder, 0}},
    {weapon_overlay_calls_leave, 1, {{weapon_overlay_holder, 0}}, {-1, 0}},
};
// End of reference cases jwwkhqmksm.
// clang-format on

// clang-format off
// Reference cases, generated: set tzzxmkynqy, 3 cases. Do not edit by hand.
enum CirclesBuffer : int8_t {
    circles_order,
    circles_unit,
    circles_defs,
    circles_blast,
    circles_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CirclesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CirclesCase {
    uint32_t view{};
    CirclesRef order_ref{};
    CirclesRef order_owner{};
    CirclesRef unit_definition{};
    uint32_t unit_motion{};
    uint8_t unit_activity{};
    int16_t defs_cloak{};
    uint32_t defs_flags{};
    CirclesRef defs_explode{};
    uint16_t defs_reach{};
    int16_t defs_sight{};
    uint16_t blast_area{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    CirclesRef world{};
    /// Index into circles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CirclesCase circles_cases[] = {
    {471u,
     {circles_order, 0},
     {circles_unit, 0},
     {circles_defs, 0},
     0u,
     4u,
     75,
     268435456u,
     {circles_blast, 0},
     41000u,
     -17,
     87u,
     0u,
     0u,
     {circles_game, 0},
     0,
     3},
    {471u,
     {circles_order, 0},
     {circles_unit, 0},
     {circles_defs, 0},
     1u,
     4u,
     75,
     268435456u,
     {circles_blast, 0},
     41000u,
     -17,
     87u,
     61u,
     0u,
     {circles_game, 0},
     3,
     3},
    {471u,
     {circles_order, 0},
     {circles_unit, 0},
     {circles_defs, 0},
     1u,
     4u,
     75,
     268435456u,
     {circles_blast, 0},
     41000u,
     -17,
     87u,
     37u,
     0u,
     {circles_game, 0},
     6,
     3},
};

enum CirclesCalled : uint8_t { circles_calls_circle };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CirclesCall {
    CirclesCalled called{};
    uint8_t argument_count{};
    CirclesRef arguments[6]{};
    CirclesRef result{};
};

inline constexpr CirclesCall circles_calls[] = {
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 75}, {-1, 4294967295}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 8}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 4294967279}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 75}, {-1, 4294967295}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 8}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 41000}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 75}, {-1, 4294967295}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 43}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 41000}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};

// End of reference cases tzzxmkynqy.
// Reference cases, generated: set rkvmvvzsrv, 3 cases. Do not edit by hand.
enum UnitRangesBuffer : int8_t { unit_ranges_unit, unit_ranges_defs, unit_ranges_weapon_a, unit_ranges_weapon_b, unit_ranges_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitRangesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitRangesCase {
    const char* name{};
    uint32_t frame{};
    UnitRangesRef unit_ref{};
    UnitRangesRef unit_weapon0{};
    UnitRangesRef unit_weapon1{};
    UnitRangesRef unit_weapon2{};
    UnitRangesRef unit_def{};
    int32_t defs_armor{};
    int32_t defs_attack{};
    int32_t defs_joy{};
    int16_t defs_sight{};
    int16_t defs_radar{};
    int16_t defs_cloak{};
    int16_t defs_build{};
    int16_t defs_leash{};
    int16_t defs_kamikaze{};
    int16_t defs_transport{};
    int32_t weapon_a_range{};
    int32_t weapon_b_range{};
    uint32_t game_tick{};
    UnitRangesRef match_slot{};
    /// Index into unit_ranges_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnitRangesCase unit_ranges_cases[] = {
    {"every distance", 471u, {unit_ranges_unit, 0}, {unit_ranges_weapon_a, 0}, {unit_ranges_weapon_b, 0}, {unit_ranges_weapon_a, 0}, {unit_ranges_defs, 0}, 90, -1, 64, 300, -2, -3, -4, -6, 7, 40, 250, 0, 3u, {unit_ranges_game, 0}, 0, 12},
    {"gaps take no place", 471u, {unit_ranges_unit, 0}, {-1, 0}, {unit_ranges_weapon_a, 0}, {-1, 0}, {unit_ranges_defs, 0}, 0, 0, 33, 120, 0, 0, 80, 0, 0, 0, 250, 0, 8u, {unit_ranges_game, 0}, 12, 4},
    {"nothing", 471u, {unit_ranges_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_ranges_defs, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 250, 0, 0u, {unit_ranges_game, 0}, 16, 0},
};
enum UnitRangesCalled : uint8_t { unit_ranges_calls_ring };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitRangesCall {
    UnitRangesCalled called{};
    uint8_t argument_count{};
    UnitRangesRef arguments[6]{};
    UnitRangesRef result{};
};
inline constexpr UnitRangesCall unit_ranges_calls[] = {
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 4294967293}, {-1, 4294967040}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 300}, {-1, 4294967040}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 4294967294}, {-1, 4294967040}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 65532}, {-1, 4294967040}, {-3, 0}, {-1, 3}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 40}, {-1, 4294967040}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 65530}, {-1, 4294967040}, {-3, 0}, {-1, 5}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 7}, {-1, 4294967040}, {-3, 0}, {-1, 6}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 90}, {-1, 4286578816}, {-3, 0}, {-1, 7}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 4294967295}, {-1, 4294902015}, {-3, 0}, {-1, 8}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 64}, {-1, 4294901760}, {-3, 0}, {-1, 9}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 250}, {-1, 4286578688}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 250}, {-1, 4286578688}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 120}, {-1, 4294967040}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 80}, {-1, 4294967040}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 33}, {-1, 4294901760}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {unit_ranges_calls_ring, 6, {{-1, 471}, {unit_ranges_unit, 104}, {-1, 250}, {-1, 4294901760}, {-3, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases rkvmvvzsrv.
// clang-format on

/// Hands out recorded answers and logs what the marks asked of the match.
struct Fake {
    KingdomsGame game{};
    std::vector<sim::map::MapPlot> plots{};
    KingdomsUnit unit{};
    KingdomsUnit victim{};
    KingdomsUnitDef type{};
    KingdomsWeapon weapons[2]{};
    uint32_t kind_flags{};
    uint8_t kind_cursor{};
    int32_t sight{};
    std::vector<int32_t> visible{};
    size_t visible_used{};
    oa::formats::gaf::Sequence picture{};
    KingdomsDrawHolder holder{};

    /// What was drawn, in order.
    struct Event {
        enum Kind { state, set_state, submit, blit, label } kind{};

        std::vector<int64_t> values{};
        std::vector<Vertex> vertices{};
        std::string text{};
    };

    std::vector<Event> events{};

    static Fake& from(void* p) { return *static_cast<Fake*>(p); }

    hud::MarkView marks(oa::Rect32 clip) {
        hud::MarkView view{game, plots, clip};
        auto& h = view.hooks;
        h.context = this;
        h.visible = [](void* p, const Point&) -> int32_t {
            auto& f = from(p);
            OA_CHECK(f.visible_used < f.visible.size());
            return f.visible_used < f.visible.size() ? f.visible[f.visible_used++] : 0;
        };
        h.kind_flags = [](void* p, uint8_t) { return from(p).kind_flags; };
        h.kind_cursor = [](void* p, uint8_t) { return from(p).kind_cursor; };
        h.unit = [](void* p, oa_ref32 ref) -> const KingdomsUnit& {
            OA_CHECK(ref == 1 || ref == 2);
            return ref == 2 ? from(p).victim : from(p).unit;
        };
        h.definition = [](void* p, oa_ref32) -> const KingdomsUnitDef& { return from(p).type; };
        h.weapon = [](void* p, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == 1 || ref == 2);
            return from(p).weapons[ref == 2 ? 1 : 0];
        };
        h.in_sight = [](void* p, oa_ref32 seat, const KingdomsUnit& target) {
            OA_CHECK(seat == from(p).unit.seat && &target == &from(p).victim);
            return from(p).sight;
        };
        h.label = [](void* p, int32_t x, int32_t y, const char* text, int32_t slot, int32_t limit) {
            from(p).events.push_back({Event::label, {x, y, slot, limit}, {}, text});
        };
        h.draw.context = this;
        h.draw.holder = [](void* p) -> KingdomsDrawHolder& { return from(p).holder; };
        h.draw.acquire = [](void* p, KingdomsDrawHolder& held) {
            OA_CHECK(&held == &from(p).holder);
            return oa_ref32{9};
        };
        h.draw.leave = [](void* p, KingdomsDrawHolder& held) {
            OA_CHECK(&held == &from(p).holder);
        };
        h.draw.set_state = [](void* p, oa_ref32 backend, int32_t state) {
            OA_CHECK(backend == 9);
            from(p).events.push_back({Event::set_state, {state}});
        };
        h.state = [](void* p, oa_ref32 backend, uint32_t mode, uint32_t value) {
            OA_CHECK(backend == 9);
            from(p).events.push_back({Event::state, {mode, value}});
        };
        h.submit = [](void* p, oa_ref32 backend, uint32_t primitive, std::span<const Vertex> list) {
            OA_CHECK(backend == 9);
            from(p).events.push_back({Event::submit, {primitive}, {list.begin(), list.end()}});
        };
        h.sprites.context = this;
        h.sprites.sequence = [](void* p, oa_ref32 ref) -> const oa::formats::gaf::Sequence& {
            OA_CHECK(ref == 5);
            return from(p).picture;
        };
        h.sprites.draw = [](void* p,
                            const oa::formats::gaf::Frame* frame,
                            int32_t x,
                            int32_t y,
                            uint8_t blend,
                            int32_t tint,
                            uint32_t alpha) {
            const auto index = frame - from(p).picture.frames.data();
            from(p).events.push_back({Event::blit, {index, x, y, blend, tint, alpha}});
        };
        return view;
    }

    /// A picture of `count` frames whose first frame lasts `rate` ticks.
    void pictures(uint16_t count, uint16_t rate) {
        picture.frames.resize(count);
        if (count)
            picture.frames[0].duration = rate;
    }

    /// A 32 by 32 cell map of one height.
    void ground(uint8_t height) {
        game.map_tiles_x = 32;
        game.map_tiles_y = 32;
        plots.assign(32 * 32, {});
        for (auto& plot : plots)
            plot.height = height;
    }
};

/// The bytes of a run of vertices as the program lays them out.
std::vector<uint8_t> bytes_of(std::span<const Vertex> vertices) {
    std::vector<uint8_t> out(vertices.size() * sizeof(Vertex));
    if (!out.empty())
        std::memcpy(out.data(), vertices.data(), out.size());
    return out;
}

/// The bytes of a buffer after a case's changes, starting from `fill`.
template <class Change>
std::vector<uint8_t>
after(std::span<const Change> changes, int8_t buffer, size_t size, uint8_t fill) {
    std::vector<uint8_t> out(size, fill);
    for (const auto& change : changes)
        if (change.buffer == buffer && change.offset < size)
            out[change.offset] = change.value;
    return out;
}

Point point_of(const std::vector<uint8_t>& bytes) {
    Point p{};
    std::memcpy(&p, bytes.data(), sizeof p);
    return p;
}

void check_outcode() {
    for (const auto& c : outcode_cases)
        OA_CHECK(
            oa::present::drawing::clip_outcode(
                0, 0, int64_t{c.game_right} + 1, int64_t{c.game_bottom} + 1, c.x, c.y
            ) == c.result
        );
}

void check_range_ring() {
    for (const auto& c : range_ring_cases) {
        Fake f{};
        const auto calls = std::span(range_ring_calls).subspan(c.first_call, c.call_count);
        // Every call to the ground in a case answers the same height.
        for (const auto& call : calls)
            if (call.called == range_ring_calls_ground)
                f.ground(static_cast<uint8_t>(call.result.offset));
        const auto marks = f.marks({c.game_left, c.game_top, c.game_right, c.game_bottom});
        const char* labels[] = {
            nullptr, "sight", "radar", "maneuver", "mincloak", "sight", "sight"
        };
        const auto index = static_cast<size_t>(&c - range_ring_cases);
        const char* label = c.label_ref.buffer == range_ring_label ? labels[index] : nullptr;
        hud::render_draw_range_ring(
            marks,
            {{}, c.frame_x, c.frame_z},
            {c.centre_x, c.centre_y, c.centre_z},
            c.radius,
            c.colour,
            label,
            c.place
        );
        const auto changes = std::span(range_ring_changes).subspan(c.first_change, c.change_count);
        const auto expected = after(changes, range_ring_verts, 4096, 0);
        size_t event = 0;
        for (const auto& call : calls) {
            if (call.called == range_ring_calls_state) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::state);
                if (event < f.events.size())
                    OA_CHECK(f.events[event].values == (std::vector<int64_t>{1, 0}));
                ++event;
            } else if (call.called == range_ring_calls_submit) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::submit);
                if (event < f.events.size()) {
                    const auto& drawn = f.events[event];
                    OA_CHECK(drawn.values[0] == call.arguments[1].offset);
                    OA_CHECK(int64_t(drawn.vertices.size()) == call.arguments[3].offset);
                    const auto got = bytes_of(drawn.vertices);
                    OA_CHECK(std::equal(got.begin(), got.end(), expected.begin()));
                }
                ++event;
            } else if (call.called == range_ring_calls_text) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::label);
                if (event < f.events.size()) {
                    const auto& drawn = f.events[event];
                    OA_CHECK(drawn.values[0] == call.arguments[1].offset);
                    OA_CHECK(drawn.values[1] == call.arguments[2].offset);
                    OA_CHECK(drawn.text == label);
                    OA_CHECK(uint32_t(drawn.values[2]) == uint32_t(call.arguments[4].offset));
                    OA_CHECK(drawn.values[3] == call.arguments[5].offset);
                }
                ++event;
            }
        }
        OA_CHECK(event == f.events.size());
    }
}

void check_target_ring() {
    for (const auto& c : target_ring_cases) {
        Fake f{};
        const auto calls = std::span(target_ring_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == target_ring_calls_visible)
                f.visible.push_back(int32_t(call.result.offset));
        f.victim.pos_x = c.unit_x;
        f.victim.pos_y = c.unit_y;
        f.victim.pos_z = c.unit_z;
        f.type.extent_width_x = c.defs_width;
        sim::orders::KingdomsOrder order{};
        order.target = c.order_target.buffer == target_ring_unit ? 2 : 0;
        order.pos_x = c.order_x;
        order.pos_y = c.order_y;
        order.pos_z = c.order_z;
        Point point{-1, -1, -1};
        hud::render_draw_target_ring(f.marks({}), {{}, c.frame_x, c.frame_z}, order, point);
        const auto changes = std::span(target_ring_changes).subspan(c.first_change, c.change_count);
        const auto expected = point_of(after(changes, target_ring_point, 12, 0xee));
        OA_CHECK(point.x == expected.x && point.y == expected.y && point.z == expected.z);
        OA_CHECK(f.visible_used == f.visible.size());
        size_t event = 0;
        for (const auto& call : calls) {
            if (call.called == target_ring_calls_state) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::state);
                ++event;
            } else if (call.called == target_ring_calls_submit) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::submit);
                if (event < f.events.size()) {
                    const auto& drawn = f.events[event];
                    OA_CHECK(drawn.values[0] == call.arguments[1].offset);
                    OA_CHECK(int64_t(drawn.vertices.size()) == call.arguments[3].offset);
                    const auto index = static_cast<size_t>(&c - target_ring_cases);
                    if (index < std::size(target_ring_vertices)) {
                        const auto& want = target_ring_vertices[index];
                        for (size_t i = 0; i < drawn.vertices.size() && i < want.size(); ++i) {
                            OA_CHECK(drawn.vertices[i].x == want[i][0]);
                            OA_CHECK(drawn.vertices[i].y == want[i][1]);
                            OA_CHECK(drawn.vertices[i].colour == 0xffff0000u);
                        }
                    }
                }
                ++event;
            }
        }
        OA_CHECK(event == f.events.size());
    }
}

void check_cursor_path() {
    for (const auto& c : cursor_path_cases) {
        Fake f{};
        const auto calls = std::span(cursor_path_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == cursor_path_calls_visible)
                f.visible.push_back(int32_t(call.result.offset));
        f.game.sim_tick = c.game_tick;
        f.game.cursor_path = 5;
        f.pictures(c.pips_count, c.pips_rate);
        // The order's own point is the target: no target unit and no cursor at it.
        const auto changes = std::span(cursor_path_changes).subspan(c.first_change, c.change_count);
        std::vector<uint8_t> start(12);
        std::memcpy(start.data(), &c.point_x, 4);
        std::memcpy(start.data() + 4, &c.point_y, 4);
        std::memcpy(start.data() + 8, &c.point_z, 4);
        auto end = start;
        for (const auto& change : changes)
            if (change.buffer == cursor_path_point)
                end[change.offset] = change.value;
        const auto target = point_of(end);
        sim::orders::KingdomsOrder order{};
        order.bound = 1;
        order.opened_tick = c.order_opened;
        order.pos_x = target.x;
        order.pos_y = target.y;
        order.pos_z = target.z;
        Point point = point_of(start);
        hud::render_draw_cursor_path(
            f.marks({}), {{}, c.frame_x, c.frame_z}, order, point, c.animate
        );
        OA_CHECK(point.x == target.x && point.y == target.y && point.z == target.z);
        OA_CHECK(f.visible_used == f.visible.size());
        size_t event = 0;
        for (const auto& call : calls) {
            if (call.called != cursor_path_calls_blit)
                continue;
            OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::blit);
            if (event < f.events.size()) {
                const auto& v = f.events[event].values;
                OA_CHECK(v[0] == call.arguments[0].offset / 16);
                for (size_t i = 1; i < 6; ++i)
                    OA_CHECK(uint32_t(v[i]) == uint32_t(call.arguments[i].offset));
            }
            ++event;
        }
        OA_CHECK(event == f.events.size());
    }
}

void check_weapon_overlay() {
    for (const auto& c : weapon_overlay_cases) {
        Fake f{};
        const auto calls = std::span(weapon_overlay_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls) {
            if (call.called == weapon_overlay_calls_visible)
                f.visible.push_back(int32_t(call.result.offset));
            if (call.called == weapon_overlay_calls_sight)
                f.sight = int32_t(call.result.offset);
        }
        f.game.sim_tick = c.game_tick;
        f.game.cursor_attack = 5;
        f.game.cursor_move = 5;
        f.pictures(c.picture_count, c.picture_rate);
        f.kind_flags = c.kinds_flags;
        f.kind_cursor = c.kinds_cursor;
        f.unit.seat = c.unit_seat;
        f.unit.weapons[0].weapon = c.unit_weapon0.buffer == weapon_overlay_weapon_a ? 1 : 0;
        f.unit.weapons[1].weapon = c.unit_weapon1.buffer == weapon_overlay_weapon_a ? 1 : 0;
        f.unit.weapons[2].weapon = c.unit_weapon2.buffer == weapon_overlay_weapon_b ? 2 : 0;
        f.type.attack_run_length = static_cast<uint16_t>(c.defs_attack);
        f.weapons[0].area_of_effect = c.weapon_a_area;
        f.weapons[0].coverage = c.weapon_a_coverage;
        f.weapons[1].area_of_effect = c.weapon_b_area;
        f.weapons[1].coverage = c.weapon_b_coverage;
        f.victim.pos_x = c.victim_x;
        f.victim.pos_y = c.victim_y;
        f.victim.pos_z = c.victim_z;
        sim::orders::KingdomsOrder order{};
        order.kind = c.order_kind;
        order.bound = 1;
        order.target = c.order_target.buffer == weapon_overlay_victim ? 2 : 0;
        order.pos_x = c.order_x;
        order.pos_y = c.order_y;
        order.pos_z = c.order_z;
        order.carried_pair = static_cast<uint16_t>(c.order_seen_x) |
                             (uint32_t(static_cast<uint16_t>(c.order_seen_z)) << 16);
        order.span_a = c.order_a;
        order.span_b = c.order_b;
        order.span_c = c.order_c;
        order.span_d = c.order_d;
        order.span_e = c.order_e;
        order.span_f = c.order_f;
        order.marks = c.order_marks;
        const auto before = order;
        Point point{};
        constexpr int32_t far = 1 << 20;
        auto marks = f.marks({-far, -far, far, far});
        marks.show_ranges = c.game_ranges;
        hud::render_draw_weapon_overlay(marks, {{}, c.frame_x, c.frame_z}, order, point);
        const auto changes =
            std::span(weapon_overlay_changes).subspan(c.first_change, c.change_count);
        const auto expected = point_of(after(changes, weapon_overlay_point, 12, 0xee));
        OA_CHECK(point.x == expected.x && point.y == expected.y && point.z == expected.z);
        std::vector<uint8_t> was(sizeof before);
        std::memcpy(was.data(), &before, sizeof before);
        for (const auto& change : changes)
            if (change.buffer == weapon_overlay_order && change.offset < was.size())
                was[change.offset] = change.value;
        OA_CHECK(std::memcmp(was.data(), &order, sizeof order) == 0);
        OA_CHECK(f.visible_used == f.visible.size());
        size_t event = 0;
        size_t ring = 0;
        const char* labels[] = {
            "weapon 0 - area of effect", "weapon 0 - coverage", "attack length"
        };
        for (const auto& call : calls) {
            if (call.called == weapon_overlay_calls_ring) {
                // The circle draws its segments, all on the battlefield here, then its label.
                const auto radius = static_cast<int32_t>(call.arguments[2].offset);
                const auto segments = oa::ui::order_marks::circle_segments(radius);
                OA_CHECK(event + 2 < f.events.size());
                if (event + 2 >= f.events.size())
                    break;
                OA_CHECK(f.events[event++].kind == Fake::Event::state);
                const auto& drawn = f.events[event++];
                OA_CHECK(drawn.kind == Fake::Event::submit);
                OA_CHECK(drawn.vertices.size() == size_t(segments) * 2);
                OA_CHECK(drawn.vertices[0].colour == uint32_t(call.arguments[3].offset));
                const auto& text = f.events[event++];
                OA_CHECK(text.kind == Fake::Event::label && ring < 3 && text.text == labels[ring]);
                ++ring;
            } else if (call.called == weapon_overlay_calls_set_state) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::set_state);
                if (event < f.events.size())
                    OA_CHECK(f.events[event].values[0] == call.arguments[1].offset);
                ++event;
            } else if (call.called == weapon_overlay_calls_blit) {
                OA_CHECK(event < f.events.size() && f.events[event].kind == Fake::Event::blit);
                if (event < f.events.size()) {
                    const auto& v = f.events[event].values;
                    OA_CHECK(v[0] == call.arguments[0].offset / 16);
                    for (size_t i = 1; i < 6; ++i)
                        OA_CHECK(uint32_t(v[i]) == uint32_t(call.arguments[i].offset));
                }
                ++event;
            }
        }
        OA_CHECK(event == f.events.size());
    }
}

/// The circles the order's bound unit gets, drawn by the view's circle drawing.
struct RingCapture {
    KingdomsUnit unit{};
    KingdomsUnitDef row{};
    KingdomsWeapon blast{};
    KingdomsDrawHolder holder{};
    /// Colour and vertex count of each batch submitted.
    std::vector<std::pair<uint32_t, size_t>> batches{};

    static RingCapture& from(void* p) { return *static_cast<RingCapture*>(p); }

    hud::MarkHooks hooks() {
        hud::MarkHooks h{};
        h.context = this;
        h.unit = [](void* p, oa_ref32 ref) -> const KingdomsUnit& {
            OA_CHECK(ref == 7);
            return from(p).unit;
        };
        h.definition = [](void* p, oa_ref32) -> const KingdomsUnitDef& { return from(p).row; };
        h.weapon = [](void* p, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == 1);
            return from(p).blast;
        };
        h.draw.context = this;
        h.draw.holder = [](void* p) -> KingdomsDrawHolder& { return from(p).holder; };
        h.draw.acquire = [](void*, KingdomsDrawHolder&) { return oa_ref32{5}; };
        h.draw.leave = [](void*, KingdomsDrawHolder&) {};
        h.state = [](void*, oa_ref32 backend, uint32_t mode, uint32_t value) {
            OA_CHECK(backend == 5 && mode == 1 && value == 0);
        };
        h.submit = [](void* p, oa_ref32, uint32_t primitive, std::span<const Vertex> vertices) {
            OA_CHECK(primitive == 2 && !vertices.empty());
            from(p).batches.emplace_back(vertices.front().colour, vertices.size());
        };
        return h;
    }
};

/// The program's own label of each listed range, in its order.
constexpr std::string_view range_labels[] = {
    "mincloak",
    "sight",
    "radar",
    "build distance",
    "transport distance",
    "maneuver",
    "kamikazedistance",
    "armor adjustment",
    "attack adjustment",
    "joy adjustment",
};

/// Each labelled range drawn by the view's circle drawing, all on the battlefield.
void check_unit_ranges() {
    for (const auto& c : unit_ranges_cases) {
        struct Capture : RingCapture {
            std::vector<std::string> labels{};
        } capture{};

        auto& row = capture.row;
        row.adjust_armor.radius = c.defs_armor;
        row.adjust_attack.radius = c.defs_attack;
        row.adjust_joy.radius = c.defs_joy;
        row.sight_distance = c.defs_sight;
        row.radar_distance = c.defs_radar;
        row.min_cloak_distance = c.defs_cloak;
        row.build_distance = static_cast<uint16_t>(c.defs_build);
        row.maneuver_leash = static_cast<uint16_t>(c.defs_leash);
        row.kamikaze_distance = static_cast<uint16_t>(c.defs_kamikaze);
        row.transport_distance = static_cast<uint16_t>(c.defs_transport);
        KingdomsWeapon ranged[2]{};
        ranged[0].range = c.weapon_a_range;
        ranged[1].range = c.weapon_b_range;
        const auto slot = [](UnitRangesRef ref) -> oa_ref32 {
            return ref.buffer == unit_ranges_weapon_a   ? 1
                   : ref.buffer == unit_ranges_weapon_b ? 2
                                                        : 0;
        };
        auto& unit = capture.unit;
        unit.weapons[0].weapon = slot(c.unit_weapon0);
        unit.weapons[1].weapon = slot(c.unit_weapon1);
        unit.weapons[2].weapon = slot(c.unit_weapon2);
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        constexpr int32_t far = 1 << 20;
        auto hooks = capture.hooks();
        static KingdomsWeapon* weapons{};
        weapons = ranged;
        hooks.weapon = [](void*, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == 1 || ref == 2);
            return weapons[ref == 2 ? 1 : 0];
        };
        hooks.label = [](void* p, int32_t, int32_t, const char* text, int32_t font, int32_t limit) {
            OA_CHECK(font == -1 && limit == 0x200);
            static_cast<Capture*>(static_cast<RingCapture*>(p))->labels.emplace_back(text);
        };
        hud::MarkView marks{game, {}, {-far, -far, far, far}, 0, hooks};
        hud::sim_load_unit_ranges(marks, view::OrderFrame{}, unit);
        size_t batch = 0;
        size_t text = 0;
        for (const auto& call : std::span(unit_ranges_calls).subspan(c.first_call, c.call_count)) {
            const auto radius = static_cast<int32_t>(call.arguments[2].offset);
            const auto segments = oa::ui::order_marks::circle_segments(radius);
            if (segments <= 0)
                continue;
            OA_CHECK(batch < capture.batches.size());
            if (batch >= capture.batches.size())
                break;
            OA_CHECK(capture.batches[batch].first == uint32_t(call.arguments[3].offset));
            OA_CHECK(capture.batches[batch].second == size_t(segments) * 2);
            ++batch;
            OA_CHECK(text < capture.labels.size());
            ++text;
        }
        OA_CHECK(batch == capture.batches.size() && text == capture.labels.size());
        // The labels follow the program's list, and the weapons theirs.
        size_t listed = 0;
        for (const auto& label : capture.labels) {
            if (label.starts_with("weapon"))
                continue;
            while (listed < std::size(range_labels) && range_labels[listed] != label)
                ++listed;
            OA_CHECK(listed < std::size(range_labels));
        }
    }
}

void check_ranges() {
    for (const auto& c : circles_cases) {
        RingCapture capture{};
        auto& unit = capture.unit;
        unit.motion = c.unit_motion;
        unit.activity = c.unit_activity;
        auto& row = capture.row;
        row.sight_distance = c.defs_sight;
        row.min_cloak_distance = c.defs_cloak;
        row.kamikaze_distance = c.defs_reach;
        row.trait_flags = c.defs_flags;
        row.explode_as = 1;
        capture.blast.area_of_effect = c.blast_area;
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        constexpr int32_t far = 1 << 30;
        hud::MarkView marks{game, {}, {-far, -far, far, far}, 0, capture.hooks()};
        sim::orders::KingdomsOrder order{};
        order.bound = 7;
        hud::render_draw_range_rings(marks, view::OrderFrame{}, order);
        // Every circle of a positive radius is one batch of two vertices a segment, all inside.
        size_t batch = 0;
        for (const auto& call : std::span(circles_calls).subspan(c.first_call, c.call_count)) {
            const auto radius = static_cast<int32_t>(call.arguments[2].offset);
            const auto segments = oa::ui::order_marks::circle_segments(radius);
            if (segments <= 0)
                continue;
            OA_CHECK(batch < capture.batches.size());
            if (batch >= capture.batches.size())
                break;
            OA_CHECK(capture.batches[batch].first == uint32_t(call.arguments[3].offset));
            OA_CHECK(capture.batches[batch].second == size_t(segments) * 2);
            ++batch;
        }
        OA_CHECK(batch == capture.batches.size());
    }
}

} // namespace

int main() {
    check_outcode();
    check_range_ring();
    check_target_ring();
    check_cursor_path();
    check_weapon_overlay();
    check_ranges();
    check_unit_ranges();
    return oa::test::check_exit_status();
}
