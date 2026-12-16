// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar teardown, drag selection and the local seat's control groups.
#include "oa/kingdoms/ui/hud/playfield.hpp"

#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "oa/sim/selection_shared.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
namespace orders = oa::kingdoms::sim::orders;
namespace walk = oa::kingdoms::sim::core::walk;

// clang-format off
// Reference cases, generated: set vnyggwwpgt, 4 cases. Do not edit by hand.
enum RadarSlotBuffer : int8_t { radar_slot_radar };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarSlotCase {
    uint32_t radar_background{};
    RadarSlotRef slot{};
    RadarSlotRef result{};
    /// Index into radar_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarSlotCase radar_slot_cases[] = {
    {20u, {-1, 0}, {radar_slot_radar, 0}, 0, 127, 0, 1},
    {3u, {radar_slot_radar, 0}, {radar_slot_radar, 0}, 127, 0, 1, 0},
    {186u, {-1, 0}, {-1, 0}, 127, 0, 1, 1},
    {4294967295u, {-1, 0}, {radar_slot_radar, 0}, 127, 127, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarSlotChange radar_slot_changes[] = {
    {radar_slot_radar, 0, 0x00},
    {radar_slot_radar, 1, 0x00},
    {radar_slot_radar, 2, 0x00},
    {radar_slot_radar, 3, 0x00},
    {radar_slot_radar, 4, 0x00},
    {radar_slot_radar, 5, 0x00},
    {radar_slot_radar, 6, 0x00},
    {radar_slot_radar, 7, 0x00},
    {radar_slot_radar, 8, 0x00},
    {radar_slot_radar, 9, 0x00},
    {radar_slot_radar, 10, 0x00},
    {radar_slot_radar, 11, 0x00},
    {radar_slot_radar, 12, 0x00},
    {radar_slot_radar, 13, 0x00},
    {radar_slot_radar, 14, 0x00},
    {radar_slot_radar, 15, 0x00},
    {radar_slot_radar, 32, 0x00},
    {radar_slot_radar, 33, 0x00},
    {radar_slot_radar, 34, 0x00},
    {radar_slot_radar, 35, 0x00},
    {radar_slot_radar, 36, 0x00},
    {radar_slot_radar, 37, 0x00},
    {radar_slot_radar, 38, 0x00},
    {radar_slot_radar, 39, 0x00},
    {radar_slot_radar, 40, 0x00},
    {radar_slot_radar, 41, 0x00},
    {radar_slot_radar, 42, 0x00},
    {radar_slot_radar, 43, 0x00},
    {radar_slot_radar, 44, 0x00},
    {radar_slot_radar, 45, 0x00},
    {radar_slot_radar, 46, 0x00},
    {radar_slot_radar, 47, 0x00},
    {radar_slot_radar, 48, 0x00},
    {radar_slot_radar, 49, 0x00},
    {radar_slot_radar, 50, 0x00},
    {radar_slot_radar, 51, 0x00},
    {radar_slot_radar, 52, 0x00},
    {radar_slot_radar, 53, 0x00},
    {radar_slot_radar, 54, 0x00},
    {radar_slot_radar, 55, 0x00},
    {radar_slot_radar, 56, 0x00},
    {radar_slot_radar, 57, 0x00},
    {radar_slot_radar, 58, 0x00},
    {radar_slot_radar, 59, 0x00},
    {radar_slot_radar, 60, 0x00},
    {radar_slot_radar, 61, 0x00},
    {radar_slot_radar, 62, 0x00},
    {radar_slot_radar, 63, 0x00},
    {radar_slot_radar, 64, 0x00},
    {radar_slot_radar, 65, 0x00},
    {radar_slot_radar, 66, 0x00},
    {radar_slot_radar, 67, 0x00},
    {radar_slot_radar, 68, 0x00},
    {radar_slot_radar, 69, 0x00},
    {radar_slot_radar, 70, 0x00},
    {radar_slot_radar, 71, 0x00},
    {radar_slot_radar, 72, 0x00},
    {radar_slot_radar, 73, 0x00},
    {radar_slot_radar, 74, 0x00},
    {radar_slot_radar, 75, 0x00},
    {radar_slot_radar, 76, 0x00},
    {radar_slot_radar, 77, 0x00},
    {radar_slot_radar, 78, 0x00},
    {radar_slot_radar, 79, 0x00},
    {radar_slot_radar, 80, 0x00},
    {radar_slot_radar, 81, 0x00},
    {radar_slot_radar, 82, 0x00},
    {radar_slot_radar, 83, 0x00},
    {radar_slot_radar, 84, 0x00},
    {radar_slot_radar, 85, 0x00},
    {radar_slot_radar, 86, 0x00},
    {radar_slot_radar, 87, 0x00},
    {radar_slot_radar, 88, 0x00},
    {radar_slot_radar, 89, 0x00},
    {radar_slot_radar, 90, 0x00},
    {radar_slot_radar, 91, 0x00},
    {radar_slot_radar, 92, 0x00},
    {radar_slot_radar, 93, 0x00},
    {radar_slot_radar, 94, 0x00},
    {radar_slot_radar, 95, 0x00},
    {radar_slot_radar, 96, 0x00},
    {radar_slot_radar, 97, 0x00},
    {radar_slot_radar, 98, 0x00},
    {radar_slot_radar, 99, 0x00},
    {radar_slot_radar, 100, 0x00},
    {radar_slot_radar, 101, 0x00},
    {radar_slot_radar, 102, 0x00},
    {radar_slot_radar, 103, 0x00},
    {radar_slot_radar, 104, 0x00},
    {radar_slot_radar, 105, 0x00},
    {radar_slot_radar, 106, 0x00},
    {radar_slot_radar, 107, 0x00},
    {radar_slot_radar, 108, 0x00},
    {radar_slot_radar, 109, 0x00},
    {radar_slot_radar, 110, 0x00},
    {radar_slot_radar, 111, 0x00},
    {radar_slot_radar, 112, 0x00},
    {radar_slot_radar, 113, 0x00},
    {radar_slot_radar, 114, 0x00},
    {radar_slot_radar, 115, 0x00},
    {radar_slot_radar, 116, 0x00},
    {radar_slot_radar, 117, 0x00},
    {radar_slot_radar, 118, 0x00},
    {radar_slot_radar, 119, 0x00},
    {radar_slot_radar, 120, 0x00},
    {radar_slot_radar, 121, 0x00},
    {radar_slot_radar, 122, 0x00},
    {radar_slot_radar, 123, 0x00},
    {radar_slot_radar, 124, 0x00},
    {radar_slot_radar, 125, 0x00},
    {radar_slot_radar, 126, 0x00},
    {radar_slot_radar, 127, 0x00},
    {radar_slot_radar, 128, 0x00},
    {radar_slot_radar, 129, 0x00},
    {radar_slot_radar, 130, 0x00},
    {radar_slot_radar, 131, 0x00},
    {radar_slot_radar, 132, 0x00},
    {radar_slot_radar, 133, 0x00},
    {radar_slot_radar, 134, 0x00},
    {radar_slot_radar, 135, 0x00},
    {radar_slot_radar, 136, 0x00},
    {radar_slot_radar, 137, 0x00},
    {radar_slot_radar, 138, 0x00},
    {radar_slot_radar, 139, 0x00},
    {radar_slot_radar, 140, 0x00},
    {radar_slot_radar, 141, 0x00},
    {radar_slot_radar, 142, 0x00},
    {radar_slot_radar, 0, 0x00},
    {radar_slot_radar, 1, 0x00},
    {radar_slot_radar, 2, 0x00},
    {radar_slot_radar, 3, 0x00},
    {radar_slot_radar, 4, 0x00},
    {radar_slot_radar, 5, 0x00},
    {radar_slot_radar, 6, 0x00},
    {radar_slot_radar, 7, 0x00},
    {radar_slot_radar, 8, 0x00},
    {radar_slot_radar, 9, 0x00},
    {radar_slot_radar, 10, 0x00},
    {radar_slot_radar, 11, 0x00},
    {radar_slot_radar, 12, 0x00},
    {radar_slot_radar, 13, 0x00},
    {radar_slot_radar, 14, 0x00},
    {radar_slot_radar, 15, 0x00},
    {radar_slot_radar, 32, 0x00},
    {radar_slot_radar, 33, 0x00},
    {radar_slot_radar, 34, 0x00},
    {radar_slot_radar, 35, 0x00},
    {radar_slot_radar, 36, 0x00},
    {radar_slot_radar, 37, 0x00},
    {radar_slot_radar, 38, 0x00},
    {radar_slot_radar, 39, 0x00},
    {radar_slot_radar, 40, 0x00},
    {radar_slot_radar, 41, 0x00},
    {radar_slot_radar, 42, 0x00},
    {radar_slot_radar, 43, 0x00},
    {radar_slot_radar, 44, 0x00},
    {radar_slot_radar, 45, 0x00},
    {radar_slot_radar, 46, 0x00},
    {radar_slot_radar, 47, 0x00},
    {radar_slot_radar, 48, 0x00},
    {radar_slot_radar, 49, 0x00},
    {radar_slot_radar, 50, 0x00},
    {radar_slot_radar, 51, 0x00},
    {radar_slot_radar, 52, 0x00},
    {radar_slot_radar, 53, 0x00},
    {radar_slot_radar, 54, 0x00},
    {radar_slot_radar, 55, 0x00},
    {radar_slot_radar, 56, 0x00},
    {radar_slot_radar, 57, 0x00},
    {radar_slot_radar, 58, 0x00},
    {radar_slot_radar, 59, 0x00},
    {radar_slot_radar, 60, 0x00},
    {radar_slot_radar, 61, 0x00},
    {radar_slot_radar, 62, 0x00},
    {radar_slot_radar, 63, 0x00},
    {radar_slot_radar, 64, 0x00},
    {radar_slot_radar, 65, 0x00},
    {radar_slot_radar, 66, 0x00},
    {radar_slot_radar, 67, 0x00},
    {radar_slot_radar, 68, 0x00},
    {radar_slot_radar, 69, 0x00},
    {radar_slot_radar, 70, 0x00},
    {radar_slot_radar, 71, 0x00},
    {radar_slot_radar, 72, 0x00},
    {radar_slot_radar, 73, 0x00},
    {radar_slot_radar, 74, 0x00},
    {radar_slot_radar, 75, 0x00},
    {radar_slot_radar, 76, 0x00},
    {radar_slot_radar, 77, 0x00},
    {radar_slot_radar, 78, 0x00},
    {radar_slot_radar, 79, 0x00},
    {radar_slot_radar, 80, 0x00},
    {radar_slot_radar, 81, 0x00},
    {radar_slot_radar, 82, 0x00},
    {radar_slot_radar, 83, 0x00},
    {radar_slot_radar, 84, 0x00},
    {radar_slot_radar, 85, 0x00},
    {radar_slot_radar, 86, 0x00},
    {radar_slot_radar, 87, 0x00},
    {radar_slot_radar, 88, 0x00},
    {radar_slot_radar, 89, 0x00},
    {radar_slot_radar, 90, 0x00},
    {radar_slot_radar, 91, 0x00},
    {radar_slot_radar, 92, 0x00},
    {radar_slot_radar, 93, 0x00},
    {radar_slot_radar, 94, 0x00},
    {radar_slot_radar, 95, 0x00},
    {radar_slot_radar, 96, 0x00},
    {radar_slot_radar, 97, 0x00},
    {radar_slot_radar, 98, 0x00},
    {radar_slot_radar, 99, 0x00},
    {radar_slot_radar, 100, 0x00},
    {radar_slot_radar, 101, 0x00},
    {radar_slot_radar, 102, 0x00},
    {radar_slot_radar, 103, 0x00},
    {radar_slot_radar, 104, 0x00},
    {radar_slot_radar, 105, 0x00},
    {radar_slot_radar, 106, 0x00},
    {radar_slot_radar, 107, 0x00},
    {radar_slot_radar, 108, 0x00},
    {radar_slot_radar, 109, 0x00},
    {radar_slot_radar, 110, 0x00},
    {radar_slot_radar, 111, 0x00},
    {radar_slot_radar, 112, 0x00},
    {radar_slot_radar, 113, 0x00},
    {radar_slot_radar, 114, 0x00},
    {radar_slot_radar, 115, 0x00},
    {radar_slot_radar, 116, 0x00},
    {radar_slot_radar, 117, 0x00},
    {radar_slot_radar, 118, 0x00},
    {radar_slot_radar, 119, 0x00},
    {radar_slot_radar, 120, 0x00},
    {radar_slot_radar, 121, 0x00},
    {radar_slot_radar, 122, 0x00},
    {radar_slot_radar, 123, 0x00},
    {radar_slot_radar, 124, 0x00},
    {radar_slot_radar, 125, 0x00},
    {radar_slot_radar, 126, 0x00},
    {radar_slot_radar, 127, 0x00},
    {radar_slot_radar, 128, 0x00},
    {radar_slot_radar, 129, 0x00},
    {radar_slot_radar, 130, 0x00},
    {radar_slot_radar, 131, 0x00},
    {radar_slot_radar, 132, 0x00},
    {radar_slot_radar, 133, 0x00},
    {radar_slot_radar, 134, 0x00},
    {radar_slot_radar, 135, 0x00},
    {radar_slot_radar, 136, 0x00},
    {radar_slot_radar, 137, 0x00},
    {radar_slot_radar, 138, 0x00},
    {radar_slot_radar, 139, 0x00},
    {radar_slot_radar, 140, 0x00},
    {radar_slot_radar, 141, 0x00},
    {radar_slot_radar, 142, 0x00},
};
enum RadarSlotCalled : uint8_t { radar_slot_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarSlotCall {
    RadarSlotCalled called{};
    uint8_t argument_count{};
    RadarSlotRef arguments[1]{};
    RadarSlotRef result{};
};
inline constexpr RadarSlotCall radar_slot_calls[] = {
    {radar_slot_calls_allocate, 1, {{-1, 143}}, {radar_slot_radar, 0}},
    {radar_slot_calls_allocate, 1, {{-1, 143}}, {-1, 0}},
    {radar_slot_calls_allocate, 1, {{-1, 143}}, {radar_slot_radar, 0}},
};
// End of reference cases vnyggwwpgt.
// clang-format on

// clang-format off
// Reference cases, generated: set sxjwrpwwhv, 3 cases. Do not edit by hand.
enum BlipLoadBuffer : int8_t { blip_load_map };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlipLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BlipLoadCase {
    BlipLoadRef self{};
    /// Index into blip_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blip_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BlipLoadCase blip_load_cases[] = {
    {{blip_load_map, 0}, 0, 51, 0, 13},
    {{blip_load_map, 0}, 51, 51, 13, 13},
    {{blip_load_map, 0}, 102, 51, 26, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlipLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BlipLoadChange blip_load_changes[] = {
    {blip_load_map, 72, 0x01},
    {blip_load_map, 73, 0x07},
    {blip_load_map, 74, 0x00},
    {blip_load_map, 75, 0x00},
    {blip_load_map, 76, 0x00},
    {blip_load_map, 77, 0x00},
    {blip_load_map, 78, 0x00},
    {blip_load_map, 99, 0x22},
    {blip_load_map, 100, 0x00},
    {blip_load_map, 101, 0x00},
    {blip_load_map, 102, 0x00},
    {blip_load_map, 103, 0x0b},
    {blip_load_map, 104, 0x00},
    {blip_load_map, 105, 0x00},
    {blip_load_map, 106, 0x00},
    {blip_load_map, 107, 0x0d},
    {blip_load_map, 108, 0x00},
    {blip_load_map, 109, 0x00},
    {blip_load_map, 110, 0x00},
    {blip_load_map, 111, 0x0f},
    {blip_load_map, 112, 0x00},
    {blip_load_map, 113, 0x00},
    {blip_load_map, 114, 0x00},
    {blip_load_map, 115, 0x11},
    {blip_load_map, 116, 0x00},
    {blip_load_map, 117, 0x00},
    {blip_load_map, 118, 0x00},
    {blip_load_map, 119, 0x13},
    {blip_load_map, 120, 0x00},
    {blip_load_map, 121, 0x00},
    {blip_load_map, 122, 0x00},
    {blip_load_map, 123, 0x0c},
    {blip_load_map, 124, 0x00},
    {blip_load_map, 125, 0x00},
    {blip_load_map, 126, 0x00},
    {blip_load_map, 127, 0x0e},
    {blip_load_map, 128, 0x00},
    {blip_load_map, 129, 0x00},
    {blip_load_map, 130, 0x00},
    {blip_load_map, 131, 0x10},
    {blip_load_map, 132, 0x00},
    {blip_load_map, 133, 0x00},
    {blip_load_map, 134, 0x00},
    {blip_load_map, 135, 0x12},
    {blip_load_map, 136, 0x00},
    {blip_load_map, 137, 0x00},
    {blip_load_map, 138, 0x00},
    {blip_load_map, 139, 0x14},
    {blip_load_map, 140, 0x00},
    {blip_load_map, 141, 0x00},
    {blip_load_map, 142, 0x00},
    {blip_load_map, 72, 0x01},
    {blip_load_map, 73, 0x07},
    {blip_load_map, 74, 0x00},
    {blip_load_map, 75, 0x00},
    {blip_load_map, 76, 0x00},
    {blip_load_map, 77, 0x00},
    {blip_load_map, 78, 0x00},
    {blip_load_map, 99, 0x00},
    {blip_load_map, 100, 0x00},
    {blip_load_map, 101, 0x00},
    {blip_load_map, 102, 0x00},
    {blip_load_map, 103, 0x00},
    {blip_load_map, 104, 0x00},
    {blip_load_map, 105, 0x00},
    {blip_load_map, 106, 0x00},
    {blip_load_map, 107, 0x00},
    {blip_load_map, 108, 0x00},
    {blip_load_map, 109, 0x00},
    {blip_load_map, 110, 0x00},
    {blip_load_map, 111, 0x00},
    {blip_load_map, 112, 0x00},
    {blip_load_map, 113, 0x00},
    {blip_load_map, 114, 0x00},
    {blip_load_map, 115, 0x00},
    {blip_load_map, 116, 0x00},
    {blip_load_map, 117, 0x00},
    {blip_load_map, 118, 0x00},
    {blip_load_map, 119, 0x00},
    {blip_load_map, 120, 0x00},
    {blip_load_map, 121, 0x00},
    {blip_load_map, 122, 0x00},
    {blip_load_map, 123, 0x00},
    {blip_load_map, 124, 0x00},
    {blip_load_map, 125, 0x00},
    {blip_load_map, 126, 0x00},
    {blip_load_map, 127, 0x00},
    {blip_load_map, 128, 0x00},
    {blip_load_map, 129, 0x00},
    {blip_load_map, 130, 0x00},
    {blip_load_map, 131, 0x00},
    {blip_load_map, 132, 0x00},
    {blip_load_map, 133, 0x00},
    {blip_load_map, 134, 0x00},
    {blip_load_map, 135, 0x00},
    {blip_load_map, 136, 0x00},
    {blip_load_map, 137, 0x00},
    {blip_load_map, 138, 0x00},
    {blip_load_map, 139, 0x00},
    {blip_load_map, 140, 0x00},
    {blip_load_map, 141, 0x00},
    {blip_load_map, 142, 0x00},
    {blip_load_map, 72, 0x01},
    {blip_load_map, 73, 0x07},
    {blip_load_map, 74, 0x00},
    {blip_load_map, 75, 0x00},
    {blip_load_map, 76, 0x00},
    {blip_load_map, 77, 0x00},
    {blip_load_map, 78, 0x00},
    {blip_load_map, 99, 0x01},
    {blip_load_map, 100, 0x00},
    {blip_load_map, 101, 0x00},
    {blip_load_map, 102, 0x00},
    {blip_load_map, 103, 0x00},
    {blip_load_map, 104, 0x00},
    {blip_load_map, 105, 0x00},
    {blip_load_map, 106, 0x00},
    {blip_load_map, 107, 0x02},
    {blip_load_map, 108, 0x00},
    {blip_load_map, 109, 0x00},
    {blip_load_map, 110, 0x00},
    {blip_load_map, 111, 0x04},
    {blip_load_map, 112, 0x00},
    {blip_load_map, 113, 0x00},
    {blip_load_map, 114, 0x00},
    {blip_load_map, 115, 0x06},
    {blip_load_map, 116, 0x00},
    {blip_load_map, 117, 0x00},
    {blip_load_map, 118, 0x00},
    {blip_load_map, 119, 0x00},
    {blip_load_map, 120, 0x00},
    {blip_load_map, 121, 0x00},
    {blip_load_map, 122, 0x00},
    {blip_load_map, 123, 0x03},
    {blip_load_map, 124, 0x00},
    {blip_load_map, 125, 0x00},
    {blip_load_map, 126, 0x00},
    {blip_load_map, 127, 0x00},
    {blip_load_map, 128, 0x00},
    {blip_load_map, 129, 0x00},
    {blip_load_map, 130, 0x00},
    {blip_load_map, 131, 0x03},
    {blip_load_map, 132, 0x00},
    {blip_load_map, 133, 0x00},
    {blip_load_map, 134, 0x00},
    {blip_load_map, 135, 0x05},
    {blip_load_map, 136, 0x00},
    {blip_load_map, 137, 0x00},
    {blip_load_map, 138, 0x00},
    {blip_load_map, 139, 0x08},
    {blip_load_map, 140, 0x00},
    {blip_load_map, 141, 0x00},
    {blip_load_map, 142, 0x00},
};
enum BlipLoadCalled : uint8_t { blip_load_calls_rectangles, blip_load_calls_pictures, blip_load_calls_load, blip_load_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BlipLoadCall {
    BlipLoadCalled called{};
    uint8_t argument_count{};
    BlipLoadRef arguments[2]{};
    BlipLoadRef result{};
};
inline constexpr BlipLoadCall blip_load_calls[] = {
    {blip_load_calls_rectangles, 1, {{blip_load_map, 0}}, {-1, 0}},
    {blip_load_calls_pictures, 1, {{blip_load_map, 0}}, {-1, 0}},
    {blip_load_calls_load, 1, {{-3, 0}}, {-1, 34}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 11}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 12}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 13}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 14}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 15}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 16}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 17}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 18}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 19}},
    {blip_load_calls_find, 2, {{-1, 34}, {-2, 0}}, {-1, 20}},
    {blip_load_calls_rectangles, 1, {{blip_load_map, 0}}, {-1, 0}},
    {blip_load_calls_pictures, 1, {{blip_load_map, 0}}, {-1, 0}},
    {blip_load_calls_load, 1, {{-3, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_rectangles, 1, {{blip_load_map, 0}}, {-1, 0}},
    {blip_load_calls_pictures, 1, {{blip_load_map, 0}}, {-1, 0}},
    {blip_load_calls_load, 1, {{-3, 0}}, {-1, 1}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 3}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 2}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 4}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 3}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 6}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 5}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 0}},
    {blip_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {-1, 8}},
};
// End of reference cases sxjwrpwwhv.
// clang-format on

struct MarkerLoad {
    std::span<const BlipLoadCall> calls{};
    std::size_t current{};

    BlipLoadCall take(BlipLoadCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static void rectangles(void* context, Radar& radar) {
        OA_CHECK(radar.expanded == 0);
        static_cast<MarkerLoad*>(context)->take(blip_load_calls_rectangles);
    }

    static void pictures(void* context, Radar&) {
        static_cast<MarkerLoad*>(context)->take(blip_load_calls_pictures);
    }

    static oa_ref32 load(void* context, std::string_view path) {
        OA_CHECK(path == "anims\\blips.gaf");
        return static_cast<oa_ref32>(
            static_cast<MarkerLoad*>(context)->take(blip_load_calls_load).result.offset
        );
    }

    static oa_ref32 find(void* context, oa_ref32 archive, std::string_view name) {
        constexpr std::string_view expected[] = {
            "radblips01",
            "radhilite01",
            "radblips02",
            "radhilite02",
            "radblips03",
            "radhilite03",
            "radblips04",
            "radhilite04",
            "radblips05",
            "radhilite05"
        };
        auto& self = *static_cast<MarkerLoad*>(context);
        const auto call = self.take(blip_load_calls_find);
        OA_CHECK(archive == call.arguments[0].offset);
        OA_CHECK(self.current < std::size(expected) && expected[self.current] == name);
        ++self.current;
        return static_cast<oa_ref32>(call.result.offset);
    }
};

void load_markers() {
    for (const auto& c : blip_load_cases) {
        std::array<uint8_t, sizeof(Radar)> expected{};
        expected.fill(0x55);
        auto radar = std::bit_cast<Radar>(expected);
        MarkerLoad load{std::span{blip_load_calls}.subspan(c.first_call, c.call_count)};
        render_load_radar_blips(
            radar,
            {&load,
             MarkerLoad::rectangles,
             MarkerLoad::pictures,
             MarkerLoad::load,
             MarkerLoad::find}
        );
        OA_CHECK(load.calls.empty());
        for (const auto& change :
             std::span{blip_load_changes}.subspan(c.first_change, c.change_count))
            expected[change.offset] = change.value;
        OA_CHECK(std::memcmp(&radar, expected.data(), expected.size()) == 0);
    }
}

struct RadarAllocation {
    std::unique_ptr<Radar> storage{};
    std::span<const RadarSlotCall> calls{};

    static std::unique_ptr<Radar> take(void* context) {
        auto& self = *static_cast<RadarAllocation*>(context);
        OA_CHECK(self.calls.size() == 1);
        if (self.calls.empty())
            return {};
        const auto& call = self.calls.front();
        self.calls = self.calls.subspan(1);
        OA_CHECK(call.called == radar_slot_calls_allocate);
        OA_CHECK(call.arguments[0].offset == sizeof(Radar));
        return call.result.buffer == radar_slot_radar ? std::move(self.storage) : nullptr;
    }
};

void radar_slot() {
    for (const auto& c : radar_slot_cases) {
        std::array<uint8_t, sizeof(Radar)> bytes{};
        bytes.fill(0x55);
        std::memcpy(bytes.data() + 16, &c.radar_background, sizeof c.radar_background);
        RadarAllocation allocation{
            std::make_unique<Radar>(std::bit_cast<Radar>(bytes)),
            std::span{radar_slot_calls}.subspan(c.first_call, c.call_count)
        };
        auto* storage = allocation.storage.get();
        std::unique_ptr<Radar> slot;
        if (c.slot.buffer == radar_slot_radar)
            slot = std::move(allocation.storage);
        auto* result = render_effect_singleton(slot, RadarAllocation::take, &allocation);
        OA_CHECK(result == (c.result.buffer == radar_slot_radar ? storage : nullptr));
        OA_CHECK(slot.get() == result);
        OA_CHECK(allocation.calls.empty());
        for (const auto& change :
             std::span{radar_slot_changes}.subspan(c.first_change, c.change_count))
            bytes[change.offset] = change.value;
        OA_CHECK(std::memcmp(storage, bytes.data(), bytes.size()) == 0);
    }
}

// clang-format off
// Reference cases, generated: set mxwvmgwtrx, 3 cases. Do not edit by hand.
enum RadarBuffer : int8_t { radar_panel };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarCase {
    const char* name{};
    RadarRef self{};
    uint32_t panel_archive{};
    uint32_t panel_blips[5]{};
    uint32_t panel_highlights[5]{};
    /// Index into radar_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarCase radar_cases[] = {
    {"loaded", {radar_panel, 0}, 2u, {287454020u, 2u, 3u, 4u, 5u}, {6u, 7u, 8u, 9u, 4275948731u}, 0, 29, 0, 2},
    {"no archive", {radar_panel, 0}, 0u, {9u, 8u, 7u, 6u, 5u}, {4u, 3u, 2u, 1u, 10u}, 29, 22, 2, 1},
    {"empty sequences", {radar_panel, 0}, 1u, {0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}, 51, 13, 3, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarChange radar_changes[] = {
    {radar_panel, 87, 0x00},
    {radar_panel, 88, 0x00},
    {radar_panel, 89, 0x00},
    {radar_panel, 90, 0x00},
    {radar_panel, 91, 0x00},
    {radar_panel, 92, 0x00},
    {radar_panel, 93, 0x00},
    {radar_panel, 94, 0x00},
    {radar_panel, 95, 0x00},
    {radar_panel, 96, 0x00},
    {radar_panel, 97, 0x00},
    {radar_panel, 98, 0x00},
    {radar_panel, 99, 0x00},
    {radar_panel, 103, 0x00},
    {radar_panel, 104, 0x00},
    {radar_panel, 105, 0x00},
    {radar_panel, 106, 0x00},
    {radar_panel, 107, 0x00},
    {radar_panel, 111, 0x00},
    {radar_panel, 115, 0x00},
    {radar_panel, 119, 0x00},
    {radar_panel, 123, 0x00},
    {radar_panel, 127, 0x00},
    {radar_panel, 131, 0x00},
    {radar_panel, 135, 0x00},
    {radar_panel, 139, 0x00},
    {radar_panel, 140, 0x00},
    {radar_panel, 141, 0x00},
    {radar_panel, 142, 0x00},
    {radar_panel, 87, 0x00},
    {radar_panel, 88, 0x00},
    {radar_panel, 89, 0x00},
    {radar_panel, 90, 0x00},
    {radar_panel, 91, 0x00},
    {radar_panel, 92, 0x00},
    {radar_panel, 93, 0x00},
    {radar_panel, 94, 0x00},
    {radar_panel, 95, 0x00},
    {radar_panel, 96, 0x00},
    {radar_panel, 97, 0x00},
    {radar_panel, 98, 0x00},
    {radar_panel, 103, 0x00},
    {radar_panel, 107, 0x00},
    {radar_panel, 111, 0x00},
    {radar_panel, 115, 0x00},
    {radar_panel, 119, 0x00},
    {radar_panel, 123, 0x00},
    {radar_panel, 127, 0x00},
    {radar_panel, 131, 0x00},
    {radar_panel, 135, 0x00},
    {radar_panel, 139, 0x00},
    {radar_panel, 87, 0x00},
    {radar_panel, 88, 0x00},
    {radar_panel, 89, 0x00},
    {radar_panel, 90, 0x00},
    {radar_panel, 91, 0x00},
    {radar_panel, 92, 0x00},
    {radar_panel, 93, 0x00},
    {radar_panel, 94, 0x00},
    {radar_panel, 95, 0x00},
    {radar_panel, 96, 0x00},
    {radar_panel, 97, 0x00},
    {radar_panel, 98, 0x00},
    {radar_panel, 99, 0x00},
};
enum RadarCalled : uint8_t { radar_calls_pictures, radar_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarCall {
    RadarCalled called{};
    uint8_t argument_count{};
    RadarRef arguments[1]{};
    RadarRef result{};
};
inline constexpr RadarCall radar_calls[] = {
    {radar_calls_pictures, 1, {{radar_panel, 0}}, {-1, 0}},
    {radar_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {radar_calls_pictures, 1, {{radar_panel, 0}}, {-1, 0}},
    {radar_calls_pictures, 1, {{radar_panel, 0}}, {-1, 0}},
    {radar_calls_free, 1, {{-1, 1}}, {-1, 0}},
};
// End of reference cases mxwvmgwtrx.
// Reference cases, generated: set knvpwjsmrp, 5 cases. Do not edit by hand.
enum GroupBuffer : int8_t { group_game, group_units };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroupCase {
    const char* name{};
    int32_t number{};
    uint8_t game_seat{};
    GroupRef game_first{};
    GroupRef game_last{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_group0{};
    int32_t units_group1{};
    int32_t units_group2{};
    int32_t units_group3{};
    int32_t units_group4{};
    GroupRef match{};
    /// Index into group_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GroupCase group_cases[] = {
    {"replace", 7, 1u, {group_units, 312}, {group_units, 936}, 16777232u, 16777232u, 16777216u, 16777232u, 16777232u, 1, 7, 7, 4, 3, {group_game, 0}, 0, 3},
    {"held dead and other group", 7, 1u, {group_units, 312}, {group_units, 936}, 16777232u, 16781328u, 16u, 16777216u, 16777232u, 7, 7, 7, 3, 7, {group_game, 0}, 3, 0},
    {"zero", 0, 1u, {group_units, 312}, {group_units, 936}, 0u, 16777216u, 16777232u, 16777216u, 0u, 0, 0, 6, 8, 0, {group_game, 0}, 3, 2},
    {"last only", 9, 1u, {group_units, 936}, {group_units, 936}, 0u, 16777232u, 16777232u, 16777232u, 0u, 1, 1, 1, 1, 1, {group_game, 0}, 5, 1},
    {"empty", 7, 1u, {group_units, 936}, {group_units, 624}, 16777232u, 16777232u, 16777232u, 16777232u, 16777232u, 7, 7, 7, 7, 7, {group_game, 0}, 6, 0},
};
enum GroupCalled : uint8_t { group_calls_assign };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupCall {
    GroupCalled called{};
    uint8_t argument_count{};
    GroupRef arguments[2]{};
    GroupRef result{};
};
inline constexpr GroupCall group_calls[] = {
    {group_calls_assign, 2, {{group_units, 312}, {-1, 7}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 624}, {-1, 0}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 936}, {-1, 7}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 312}, {-1, 0}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 624}, {-1, 0}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 936}, {-1, 9}}, {-1, 0}},
};
// End of reference cases knvpwjsmrp.
// Reference cases, generated: set jvtyytrymy, 13 cases. Do not edit by hand.
enum DragBuffer : int8_t { drag_game, drag_units, drag_gesture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DragRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DragCase {
    const char* name{};
    DragRef input{};
    uint8_t game_seat{};
    DragRef game_first{};
    DragRef game_last{};
    DragRef game_pool{};
    DragRef game_end{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_start[3]{};
    int32_t game_finish[3]{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_pos1[3]{};
    int32_t units_pos2[3]{};
    int32_t units_pos3[3]{};
    uint32_t units_remaining{};
    uint32_t units_follow{};
    DragRef units_carrier{};
    uint32_t gesture_flags{};
    DragRef match{};
    int32_t result{};
    /// Index into drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DragCase drag_cases[] = {
    {"both edges and last sound", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 16777248u, 16777248u, 16777248u, 16777248u, 16777248u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 2u, {drag_game, 0}, 1, 0, 2, 0, 2},
    {"replace quietly", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 16777264u, 16777248u, 16777248u, 16777264u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 0u, {drag_game, 0}, 1, 2, 4, 2, 1},
    {"toggle inside retain outside", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777264u, 16777248u, 16777264u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 5u, {drag_game, 0}, 1, 6, 2, 3, 1},
    {"toggle off", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777264u, 0u, 0u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 4u, {drag_game, 0}, 0, 8, 1, 4, 1},
    {"outside only", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 0u, 0u, 16777264u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 4u, {drag_game, 0}, 1, 9, 0, 5, 0},
    {"unfinished held and dead", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16781344u, 32u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 1056964608u, 0u, {-1, 0}, 0u, {drag_game, 0}, 0, 9, 0, 5, 0},
    {"following and disabled", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16777216u, 16777248u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 1u, {-1, 0}, 0u, {drag_game, 0}, 0, 9, 0, 5, 0},
    {"passenger", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 0u, 0u, 16777216u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {drag_units, 1248}, 0u, {drag_game, 0}, 0, 9, 0, 5, 0},
    {"airbase", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 0u, 0u, 83886080u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {drag_units, 1248}, 0u, {drag_game, 0}, 1, 9, 1, 5, 2},
    {"unordered", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 0u, 0u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 2143363909u, 0u, {-1, 0}, 0u, {drag_game, 0}, 1, 10, 1, 7, 2},
    {"empty", {drag_gesture, 0}, 1u, {drag_units, 936}, {drag_units, 624}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16777248u, 16777248u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 0u, {drag_game, 0}, 0, 11, 0, 9, 0},
    {"one pixel outside", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16777248u, 16777248u, 0u, {-262144, 0, 655360}, {0, -196608, 458752}, {458752, 327680, 1507328}, 0u, 0u, {-1, 0}, 0u, {drag_game, 0}, 0, 11, 0, 9, 0},
    {"toggle clears cycle marks", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777440u, 0u, 0u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 4u, {drag_game, 0}, 1, 11, 1, 9, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DragChange drag_changes[] = {
    {drag_units, 616, 0x30},
    {drag_units, 928, 0x30},
    {drag_units, 304, 0x20},
    {drag_units, 616, 0x30},
    {drag_units, 928, 0x30},
    {drag_units, 1240, 0x20},
    {drag_units, 616, 0x20},
    {drag_units, 928, 0x30},
    {drag_units, 616, 0x20},
    {drag_units, 616, 0x30},
    {drag_units, 616, 0x30},
    {drag_units, 616, 0x30},
};
enum DragCalled : uint8_t { drag_calls_refresh, drag_calls_sound };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DragCall {
    DragCalled called{};
    uint8_t argument_count{};
    DragRef arguments[2]{};
    DragRef result{};
};
inline constexpr DragCall drag_calls[] = {
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_sound, 2, {{drag_units, 624}, {-1, 15}}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_sound, 2, {{drag_units, 312}, {-1, 15}}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_sound, 2, {{drag_units, 312}, {-1, 15}}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases jvtyytrymy.
// clang-format on

/// Applies the recorded changes to a copy, so every other byte must stay intact.
template <class T, class Change>
T changed(T before, std::span<const Change> changes, int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : changes) {
        OA_CHECK(change.buffer == buffer && change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return before;
}

/// Consumes one call, keeping unexpected calls visible as failed checks.
template <class Call>
Call take(std::span<const Call>& calls) {
    OA_CHECK(!calls.empty());
    if (calls.empty())
        return {};
    const auto call = calls.front();
    calls = calls.subspan(1);
    return call;
}

using Archives = std::array<std::unique_ptr<uint8_t[]>, 3>;

struct Pictures {
    Radar* receiver{};
    Radar initial{};
    Archives* archives{};
    std::span<const RadarCall> calls{};
};

void release_pictures(void* context, Radar& radar) {
    auto& pictures = *static_cast<Pictures*>(context);
    const auto call = take(pictures.calls);
    OA_CHECK(call.called == radar_calls_pictures && call.argument_count == 1);
    OA_CHECK(call.arguments[0].buffer == radar_panel && call.arguments[0].offset == 0);
    OA_CHECK(pictures.receiver == &radar);
    OA_CHECK(std::memcmp(&radar, &pictures.initial, sizeof(radar)) == 0);
    for (const auto& archive : *pictures.archives)
        OA_CHECK(archive != nullptr);
    radar.picture_surface = 0;
    radar.mapped_surface = 0;
    radar.final_surface = 0;
}

void check_radar() {
    for (const auto& c : radar_cases) {
        // Watch the adjacent radar as well as the last highlight.
        std::array<uint8_t, 286> bytes{};
        bytes.fill(0xa5);
        auto panels = std::bit_cast<std::array<Radar, 2>>(bytes);
        Radar& radar = panels.front();
        radar.archive = c.panel_archive;
        for (std::size_t i = 0; i < 5; ++i) {
            radar.blips[i] = c.panel_blips[i];
            radar.highlights[i] = c.panel_highlights[i];
        }
        const auto expected = changed(
            panels, std::span(radar_changes).subspan(c.first_change, c.change_count), radar_panel
        );
        Archives archives{};
        for (auto& archive : archives)
            archive = std::make_unique<uint8_t[]>(1);
        Pictures pictures{
            &radar, radar, &archives, std::span(radar_calls).subspan(c.first_call, c.call_count)
        };
        ui_hud_release_radar(radar, archives, {&pictures, release_pictures});
        OA_CHECK(std::memcmp(&panels, &expected, sizeof(panels)) == 0);
        for (std::size_t i = 0; i < archives.size(); ++i) {
            if (archives[i])
                continue;
            const auto call = take(pictures.calls);
            OA_CHECK(call.called == radar_calls_free && call.argument_count == 1);
            OA_CHECK(
                call.arguments[0].buffer == -1 &&
                call.arguments[0].offset == static_cast<int64_t>(i)
            );
        }
        OA_CHECK(pictures.calls.empty());
    }
}

#ifndef _WIN32
void check_missing_resource(bool missing_hook) {
    const pid_t child = fork();
    OA_CHECK(child >= 0);
    if (child < 0)
        return;
    if (child == 0) {
        Radar radar{};
        RadarHooks hooks{};
        Archives archives{};
        if (!missing_hook) {
            hooks.release_pictures = [](void*, Radar&) {};
            radar.archive = 3;
        }
        ui_hud_release_radar(radar, archives, hooks);
        _exit(0);
    }
    int status{};
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

struct GroupAccess {
    static uint32_t flags(const KingdomsUnit& unit) noexcept { return unit.flags; }

    static int32_t squad(const KingdomsUnit& unit) noexcept {
        return static_cast<int32_t>(unit.squad_index);
    }
};

using Units = std::array<KingdomsUnit, 5>;
constexpr oa_ref32 pool_base = 4096;

/// Loads the local seat's inclusive unit window and the units on either side.
template <class Case>
void prepare(const Case& c, KingdomsGame& game, Units& units) {
    game.local_seat = c.game_seat;
    auto& player = game.players[game.local_seat];
    player.units_begin = pool_base + static_cast<oa_ref32>(c.game_first.offset);
    player.units_end = pool_base + static_cast<oa_ref32>(c.game_last.offset);
    units[0].flags = c.units_flags0;
    units[1].flags = c.units_flags1;
    units[2].flags = c.units_flags2;
    units[3].flags = c.units_flags3;
    units[4].flags = c.units_flags4;
}

void check_groups() {
    for (const auto& c : group_cases) {
        KingdomsGame game{};
        Units units{};
        prepare(c, game, units);
        units[0].squad_index = static_cast<uint32_t>(c.units_group0);
        units[1].squad_index = static_cast<uint32_t>(c.units_group1);
        units[2].squad_index = static_cast<uint32_t>(c.units_group2);
        units[3].squad_index = static_cast<uint32_t>(c.units_group3);
        units[4].squad_index = static_cast<uint32_t>(c.units_group4);
        const auto before = units;
        const auto& seat = game.players[game.local_seat];
        const auto first = (seat.units_begin - pool_base) / sizeof(KingdomsUnit);
        const auto last = (seat.units_end - pool_base) / sizeof(KingdomsUnit);
        auto calls = std::span(group_calls).subspan(c.first_call, c.call_count);
        oa::sim::selection_shared::assign_squad<KingdomsUnit, GroupAccess>(
            units.data() + first,
            first > last ? 0u : static_cast<uint32_t>(last - first + 1),
            c.number,
            orders::k_order_selected,
            [](const KingdomsUnit& unit) {
                return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                       (unit.flags & orders::k_order_held) == 0;
            },
            [&](KingdomsUnit& unit, int32_t number) {
                const auto call = take(calls);
                OA_CHECK(call.called == group_calls_assign && call.argument_count == 2);
                OA_CHECK(call.arguments[0].buffer == group_units);
                OA_CHECK(call.arguments[0].offset == (&unit - units.data()) * 312);
                OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == number);
            }
        );
        OA_CHECK(calls.empty());
        OA_CHECK(std::memcmp(&units, &before, sizeof(units)) == 0);
    }
}

struct DragEvents {
    std::span<const DragCall> calls{};
    bool cleared{};
};

void play_sound(void* context, int32_t id, const char* cue, int32_t, int32_t) {
    auto& events = *static_cast<DragEvents*>(context);
    const auto call = take(events.calls);
    OA_CHECK(call.called == drag_calls_sound && call.argument_count == 2);
    OA_CHECK(call.arguments[0].buffer == drag_units && call.arguments[0].offset == id * 312);
    OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == 15);
    OA_CHECK(std::string_view(cue) == "select");
}

void set_position(KingdomsUnit& unit, const int32_t (&point)[3]) {
    unit.pos_x = point[0];
    unit.pos_y = point[1];
    unit.pos_z = point[2];
}

void check_drags() {
    static Units units{};
    walk::WalkHooks lookup{};
    lookup.record_at = [](void*, walk::RecordKind kind, oa_ref32 ref) -> void* {
        OA_CHECK(kind == walk::RecordKind::unit_position);
        return &units.at((ref - pool_base) / sizeof(KingdomsUnit));
    };
    for (const auto& c : drag_cases) {
        KingdomsGame game{};
        units = {};
        prepare(c, game, units);
        game.unit_array_begin = pool_base + static_cast<oa_ref32>(c.game_pool.offset);
        game.unit_array_end = pool_base + static_cast<oa_ref32>(c.game_end.offset);
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        game.drag_x0 = c.game_start[0];
        game.drag_z0 = c.game_start[1];
        game.drag_y0 = c.game_start[2];
        game.drag_x1 = c.game_finish[0];
        game.drag_z1 = c.game_finish[1];
        game.drag_y1 = c.game_finish[2];
        set_position(units[1], c.units_pos1);
        set_position(units[2], c.units_pos2);
        set_position(units[3], c.units_pos3);
        units[1].carrier = static_cast<oa_ref32>(c.units_carrier.offset / 312);
        units[1].occupy_follow = c.units_follow;
        units[1].build_remaining = std::bit_cast<float>(c.units_remaining);
        std::array<KingdomsUnitDef, 5> types{};
        for (uint32_t i = 0; i < units.size(); ++i) {
            units[i].def = i;
            types[i].sound_class = static_cast<int32_t>(i);
        }
        const auto expected = changed(
            units, std::span(drag_changes).subspan(c.first_change, c.change_count), drag_units
        );
        const auto before = game;
        DragEvents events{std::span(drag_calls).subspan(c.first_call, c.call_count)};
        orders::DispatchHooks desktop{};
        desktop.context = &events;
        desktop.refresh_selection = [](void* context) {
            const auto call = take(static_cast<DragEvents*>(context)->calls);
            OA_CHECK(call.called == drag_calls_refresh && call.argument_count == 0);
        };
        // The dispatcher clears the panel only when the drag returns zero.
        desktop.show_desktop = [](void* context) {
            static_cast<DragEvents*>(context)->cleared = true;
        };
        orders::OrderSoundHooks sounds{};
        sounds.context = &events;
        sounds.play_named_sound = play_sound;
        orders::IssueOrderHooks issue{};
        issue.envs.sound_hooks = &sounds;
        issue.envs.sound_override = -1;
        issue.envs.sound_voice = 1;
        orders::OrderCommandWorld world{};
        world.tables.units = units.data();
        world.tables.unit_count = static_cast<uint32_t>(units.size());
        world.tables.definitions = types.data();
        world.tables.definition_count = static_cast<uint32_t>(types.size());
        orders::OrderCommandHooks commands{};
        orders::UnitList collected{}, local{};
        uint32_t state{}, seed{};
        orders::DispatchEnv env{
            game,
            world,
            commands,
            issue,
            desktop,
            collected,
            local,
            state,
            seed,
            lookup,
            walk::clear_selected_units
        };
        orders::OrderGesture gesture{};
        gesture.flags = c.gesture_flags;
        orders::sim_issue_or_select(gesture, 0, env);
        OA_CHECK(static_cast<int32_t>(!events.cleared) == c.result);
        OA_CHECK(events.calls.empty());
        OA_CHECK(std::memcmp(&game, &before, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(&units, &expected, sizeof(units)) == 0);
    }
}

} // namespace

int main() {
    radar_slot();
    load_markers();
    check_radar();
#ifndef _WIN32
    check_missing_resource(true);
    check_missing_resource(false);
#endif
    check_groups();
    check_drags();
    return oa::test::check_exit_status();
}
