// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit script threads share their live model across immediate and deferred calls.
#include "oa/kingdoms/sim/script/unit_host.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/sim/script.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace script = oa::kingdoms::sim::script;
namespace vm = oa::sim::script_vm;
namespace us = oa::sim::unit_script;
namespace state = oa::sim::script_state;

// clang-format off
// Reference cases, generated: set spzvkqngxr, 9 cases. Do not edit by hand.
enum HostAngleBuffer : int8_t { host_angle_machine, host_angle_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostAngleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostAngleCase {
    HostAngleRef self{};
    uint32_t piece{};
    uint32_t axis{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_angle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostAngleCase host_angle_cases[] = {
    {{host_angle_machine, 0}, 1u, 0u, 32u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0, 0},
    {{host_angle_machine, 0}, 1u, 1u, 4294967208u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 0, 0},
    {{host_angle_machine, 0}, 1u, 2u, 255u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 0, 0},
    {{host_angle_machine, 0}, 1u, 0u, 0u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 0, 5},
    {{host_angle_machine, 0}, 1u, 1u, 2u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 5, 6},
    {{host_angle_machine, 0}, 1u, 2u, 3u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 11, 5},
    {{host_angle_machine, 0}, 1u, 0u, 4294967295u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 16, 5},
    {{host_angle_machine, 0}, 1u, 1u, 2u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 21, 6},
    {{host_angle_machine, 0}, 1u, 2u, 305419896u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 27, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostAngleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostAngleChange host_angle_changes[] = {
    {host_angle_model, 4, 0x00},
    {host_angle_model, 8, 0x01},
    {host_angle_model, 532, 0x00},
    {host_angle_model, 556, 0x00},
    {host_angle_model, 557, 0x00},
    {host_angle_model, 4, 0x00},
    {host_angle_model, 8, 0x01},
    {host_angle_model, 534, 0x02},
    {host_angle_model, 535, 0x00},
    {host_angle_model, 556, 0x00},
    {host_angle_model, 557, 0x00},
    {host_angle_model, 4, 0x00},
    {host_angle_model, 8, 0x01},
    {host_angle_model, 536, 0x03},
    {host_angle_model, 556, 0x00},
    {host_angle_model, 557, 0x00},
    {host_angle_model, 8, 0x01},
    {host_angle_model, 532, 0xff},
    {host_angle_model, 533, 0xff},
    {host_angle_model, 556, 0x00},
    {host_angle_model, 557, 0x00},
    {host_angle_model, 4, 0x00},
    {host_angle_model, 8, 0x01},
    {host_angle_model, 534, 0x02},
    {host_angle_model, 535, 0x00},
    {host_angle_model, 556, 0x00},
    {host_angle_model, 557, 0x00},
    {host_angle_model, 8, 0x01},
    {host_angle_model, 536, 0x78},
    {host_angle_model, 537, 0x56},
    {host_angle_model, 556, 0x00},
    {host_angle_model, 557, 0x00},
};
// End of reference cases spzvkqngxr.
// Reference cases, generated: set sgvnpmhyxy, 9 cases. Do not edit by hand.
enum HostVisibleBuffer : int8_t { host_visible_machine, host_visible_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostVisibleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostVisibleCase {
    HostVisibleRef self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_visible_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostVisibleCase host_visible_cases[] = {
    {{host_visible_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0, 0},
    {{host_visible_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 0, 0},
    {{host_visible_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 0, 4},
    {{host_visible_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 4, 4},
    {{host_visible_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 8, 4},
    {{host_visible_machine, 0}, 1u, 3u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 12, 4},
    {{host_visible_machine, 0}, 1u, 4294967295u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 16, 2},
    {{host_visible_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 18, 3},
    {{host_visible_machine, 0}, 1u, 305419896u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 21, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostVisibleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostVisibleChange host_visible_changes[] = {
    {host_visible_model, 4, 0x00},
    {host_visible_model, 556, 0x00},
    {host_visible_model, 557, 0x00},
    {host_visible_model, 558, 0x03},
    {host_visible_model, 4, 0x00},
    {host_visible_model, 556, 0x00},
    {host_visible_model, 557, 0x00},
    {host_visible_model, 558, 0x02},
    {host_visible_model, 4, 0x00},
    {host_visible_model, 556, 0x00},
    {host_visible_model, 557, 0x00},
    {host_visible_model, 558, 0xfe},
    {host_visible_model, 4, 0x00},
    {host_visible_model, 556, 0x00},
    {host_visible_model, 557, 0x00},
    {host_visible_model, 558, 0xff},
    {host_visible_model, 556, 0x00},
    {host_visible_model, 557, 0x00},
    {host_visible_model, 4, 0x00},
    {host_visible_model, 556, 0x00},
    {host_visible_model, 557, 0x00},
    {host_visible_model, 556, 0x00},
    {host_visible_model, 557, 0x00},
};
// End of reference cases sgvnpmhyxy.
// Reference cases, generated: set tphmzwyvhy, 9 cases. Do not edit by hand.
enum HostCachedBuffer : int8_t { host_cached_machine, host_cached_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostCachedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostCachedCase {
    HostCachedRef self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_cached_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostCachedCase host_cached_cases[] = {
    {{host_cached_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0, 2},
    {{host_cached_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 2, 3},
    {{host_cached_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 5, 2},
    {{host_cached_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 7, 3},
    {{host_cached_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 10, 3},
    {{host_cached_machine, 0}, 1u, 3u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 13, 2},
    {{host_cached_machine, 0}, 1u, 4294967295u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 15, 3},
    {{host_cached_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 18, 3},
    {{host_cached_machine, 0}, 1u, 305419896u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 21, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostCachedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostCachedChange host_cached_changes[] = {
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 558, 0x03},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 558, 0x01},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 558, 0xfd},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 558, 0xcf},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
    {host_cached_model, 558, 0x00},
    {host_cached_model, 4, 0x00},
    {host_cached_model, 21, 0x01},
};
// End of reference cases tphmzwyvhy.
// Reference cases, generated: set kywvqzjynq, 9 cases. Do not edit by hand.
enum HostShadedBuffer : int8_t { host_shaded_machine, host_shaded_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostShadedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostShadedCase {
    HostShadedRef self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_shaded_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostShadedCase host_shaded_cases[] = {
    {{host_shaded_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0, 1},
    {{host_shaded_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 1, 2},
    {{host_shaded_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 3, 2},
    {{host_shaded_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 5, 1},
    {{host_shaded_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 6, 2},
    {{host_shaded_machine, 0}, 1u, 3u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 8, 1},
    {{host_shaded_machine, 0}, 1u, 4294967295u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 9, 1},
    {{host_shaded_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 10, 1},
    {{host_shaded_machine, 0}, 1u, 305419896u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 11, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostShadedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostShadedChange host_shaded_changes[] = {
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 558, 0x05},
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 558, 0x06},
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 558, 0xfb},
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 4, 0x00},
    {host_shaded_model, 4, 0x00},
};
// End of reference cases kywvqzjynq.
// Reference cases, generated: set kvtxshkzkx, 9 cases. Do not edit by hand.
enum HostShadowBuffer : int8_t { host_shadow_machine, host_shadow_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostShadowRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostShadowCase {
    HostShadowRef self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_shadow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostShadowCase host_shadow_cases[] = {
    {{host_shadow_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0, 1},
    {{host_shadow_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 1, 2},
    {{host_shadow_machine, 0}, 1u, 1u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 3, 2},
    {{host_shadow_machine, 0}, 1u, 0u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 5, 1},
    {{host_shadow_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 6, 2},
    {{host_shadow_machine, 0}, 1u, 3u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 8, 1},
    {{host_shadow_machine, 0}, 1u, 4294967295u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 9, 1},
    {{host_shadow_machine, 0}, 1u, 2u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 10, 1},
    {{host_shadow_machine, 0}, 1u, 305419896u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 11, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostShadowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostShadowChange host_shadow_changes[] = {
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 558, 0x09},
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 558, 0x0a},
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 558, 0xf7},
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 4, 0x00},
    {host_shadow_model, 4, 0x00},
};
// End of reference cases kvtxshkzkx.
// Reference cases, generated: set sghyvmmsmm, 9 cases. Do not edit by hand.
enum HostShownBuffer : int8_t { host_shown_machine, host_shown_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostShownRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostShownCase {
    HostShownRef self{};
    uint32_t piece{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint8_t result{};
};
inline constexpr HostShownCase host_shown_cases[] = {
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 1u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 0u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 1u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 1u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 0u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 1u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 0u},
    {{host_shown_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 0u},
};
// End of reference cases sghyvmmsmm.
// Reference cases, generated: set gmvzmygtrs, 9 cases. Do not edit by hand.
enum HostCacheBuffer : int8_t { host_cache_machine, host_cache_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostCacheRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostCacheCase {
    HostCacheRef self{};
    uint32_t piece{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint8_t result{};
};
inline constexpr HostCacheCase host_cache_cases[] = {
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 0u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 1u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 1u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 1u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 1u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 0u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 1u},
    {{host_cache_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 0u},
};
// End of reference cases gmvzmygtrs.
// Reference cases, generated: set kgytvwqkjj, 9 cases. Do not edit by hand.
enum HostShadeBuffer : int8_t { host_shade_machine, host_shade_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostShadeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostShadeCase {
    HostShadeRef self{};
    uint32_t piece{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint8_t result{};
};
inline constexpr HostShadeCase host_shade_cases[] = {
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 1u, {32, -88, 255}, 0u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 2u, {32, -88, 255}, 0u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 3u, {32, -88, 255}, 0u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 1u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 65534u, {32, -88, 255}, 1u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 43981u, {32, -88, 255}, 1u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 770u, {32, -88, 255}, 0u},
    {{host_shade_machine, 0}, 1u, 21u, 17u, 8u, 45055u, 32768u, {32, -88, 255}, 0u},
};
// End of reference cases kgytvwqkjj.
// Reference cases, generated: set zprhrtzzwp, 6 cases. Do not edit by hand.
enum HostStartBuffer : int8_t { host_start_machine, host_start_model, host_start_dispatch, host_start_entries, host_start_program, host_start_names, host_start_text, host_start_code, host_start_motions };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostStartRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostStartCase {
    HostStartRef self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    int32_t result{};
    /// Index into host_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostStartCase host_start_cases[] = {
    {{host_start_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1, 0, 22},
    {{host_start_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 1, 22, 21},
    {{host_start_machine, 0}, 0, 0u, 0u, 21u, 17u, 8u, 45055u, 7u, {32, -88, 255}, 1, 43, 7},
    {{host_start_machine, 0}, 0, 0u, 4294967295u, 21u, 17u, 8u, 45055u, 8u, {32, -88, 255}, 1, 50, 22},
    {{host_start_machine, 0}, -1, 0u, 1u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 0, 72, 0},
    {{host_start_machine, 0}, 2, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0, 72, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostStartChange host_start_changes[] = {
    {host_start_machine, 34, 0x40},
    {host_start_machine, 35, 0x02},
    {host_start_machine, 36, 0x0e},
    {host_start_machine, 40, 0xff},
    {host_start_machine, 41, 0xff},
    {host_start_machine, 42, 0xff},
    {host_start_machine, 43, 0xff},
    {host_start_machine, 44, 0x1e},
    {host_start_machine, 60, 0x01},
    {host_start_machine, 68, 0xe8},
    {host_start_machine, 69, 0x03},
    {host_start_machine, 2656, 0x01},
    {host_start_model, 4, 0x00},
    {host_start_model, 8, 0x01},
    {host_start_model, 21, 0x01},
    {host_start_model, 528, 0xff},
    {host_start_model, 529, 0xff},
    {host_start_model, 530, 0xfc},
    {host_start_model, 531, 0xff},
    {host_start_model, 556, 0x00},
    {host_start_model, 557, 0x00},
    {host_start_model, 558, 0x0b},
    {host_start_machine, 34, 0x40},
    {host_start_machine, 35, 0x02},
    {host_start_machine, 36, 0x0e},
    {host_start_machine, 40, 0xff},
    {host_start_machine, 41, 0xff},
    {host_start_machine, 42, 0xff},
    {host_start_machine, 43, 0xff},
    {host_start_machine, 44, 0x1e},
    {host_start_machine, 60, 0x01},
    {host_start_machine, 68, 0xe8},
    {host_start_machine, 69, 0x03},
    {host_start_machine, 2656, 0x01},
    {host_start_model, 4, 0x00},
    {host_start_model, 8, 0x01},
    {host_start_model, 21, 0x01},
    {host_start_model, 528, 0xff},
    {host_start_model, 529, 0xff},
    {host_start_model, 530, 0xfc},
    {host_start_model, 531, 0xff},
    {host_start_model, 556, 0x00},
    {host_start_model, 557, 0x00},
    {host_start_machine, 35, 0x01},
    {host_start_machine, 40, 0xff},
    {host_start_machine, 41, 0xff},
    {host_start_machine, 42, 0xff},
    {host_start_machine, 43, 0xff},
    {host_start_machine, 60, 0x01},
    {host_start_machine, 2656, 0x01},
    {host_start_machine, 34, 0x40},
    {host_start_machine, 35, 0x02},
    {host_start_machine, 36, 0x0e},
    {host_start_machine, 40, 0xff},
    {host_start_machine, 41, 0xff},
    {host_start_machine, 42, 0xff},
    {host_start_machine, 43, 0xff},
    {host_start_machine, 44, 0x1e},
    {host_start_machine, 60, 0x01},
    {host_start_machine, 68, 0xe8},
    {host_start_machine, 69, 0x03},
    {host_start_machine, 2656, 0x01},
    {host_start_model, 4, 0x00},
    {host_start_model, 8, 0x01},
    {host_start_model, 21, 0x01},
    {host_start_model, 528, 0xff},
    {host_start_model, 529, 0xff},
    {host_start_model, 530, 0xfc},
    {host_start_model, 531, 0xff},
    {host_start_model, 556, 0x00},
    {host_start_model, 557, 0x00},
    {host_start_model, 558, 0x0b},
};
// End of reference cases zprhrtzzwp.
// Reference cases, generated: set xxsmyqqvmh, 6 cases. Do not edit by hand.
enum HostInvokeBuffer : int8_t { host_invoke_machine, host_invoke_model, host_invoke_dispatch, host_invoke_entries, host_invoke_program, host_invoke_names, host_invoke_text, host_invoke_code, host_invoke_motions };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostInvokeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostInvokeCase {
    HostInvokeRef self{};
    HostInvokeRef query{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t count{};
    int32_t time{};
    uint32_t second{};
    uint32_t third{};
    uint32_t fourth{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    int32_t result{};
    /// Index into host_invoke_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostInvokeCase host_invoke_cases[] = {
    {{host_invoke_machine, 0}, {host_invoke_text, 8}, 0u, 1u, 1u, 500, 0u, 0u, 0u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1, 0, 17},
    {{host_invoke_machine, 0}, {host_invoke_text, 8}, 0u, 1u, 1u, -1, 0u, 0u, 0u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 1, 17, 18},
    {{host_invoke_machine, 0}, {host_invoke_text, 8}, 0u, 0u, 1u, 65536, 0u, 0u, 0u, 21u, 17u, 8u, 45055u, 7u, {32, -88, 255}, 1, 35, 5},
    {{host_invoke_machine, 0}, {host_invoke_text, 8}, 0u, 4294967295u, 1u, 32768, 0u, 0u, 0u, 21u, 17u, 8u, 45055u, 8u, {32, -88, 255}, 1, 40, 16},
    {{host_invoke_machine, 0}, {host_invoke_text, 25}, 0u, 1u, 1u, 1, 0u, 0u, 0u, 21u, 17u, 8u, 45055u, 65535u, {32, -88, 255}, 0, 56, 0},
    {{host_invoke_machine, 0}, {host_invoke_text, 42}, 0u, 1u, 1u, 11, 0u, 0u, 0u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 0, 56, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostInvokeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostInvokeChange host_invoke_changes[] = {
    {host_invoke_machine, 198, 0x40},
    {host_invoke_machine, 199, 0x02},
    {host_invoke_machine, 200, 0x1b},
    {host_invoke_machine, 208, 0x3c},
    {host_invoke_machine, 224, 0x01},
    {host_invoke_machine, 232, 0xf4},
    {host_invoke_machine, 233, 0x01},
    {host_invoke_machine, 236, 0xd0},
    {host_invoke_machine, 237, 0x07},
    {host_invoke_machine, 2656, 0x02},
    {host_invoke_model, 4, 0x00},
    {host_invoke_model, 8, 0x01},
    {host_invoke_model, 534, 0xf4},
    {host_invoke_model, 535, 0x01},
    {host_invoke_model, 556, 0x00},
    {host_invoke_model, 557, 0x00},
    {host_invoke_model, 558, 0x04},
    {host_invoke_machine, 198, 0x40},
    {host_invoke_machine, 199, 0x02},
    {host_invoke_machine, 200, 0x1b},
    {host_invoke_machine, 208, 0x3c},
    {host_invoke_machine, 224, 0x01},
    {host_invoke_machine, 232, 0xff},
    {host_invoke_machine, 233, 0xff},
    {host_invoke_machine, 234, 0xff},
    {host_invoke_machine, 235, 0xff},
    {host_invoke_machine, 236, 0xd0},
    {host_invoke_machine, 237, 0x07},
    {host_invoke_machine, 2656, 0x02},
    {host_invoke_model, 4, 0x00},
    {host_invoke_model, 8, 0x01},
    {host_invoke_model, 534, 0xff},
    {host_invoke_model, 556, 0x00},
    {host_invoke_model, 557, 0x00},
    {host_invoke_model, 558, 0xf7},
    {host_invoke_machine, 199, 0x01},
    {host_invoke_machine, 200, 0x0f},
    {host_invoke_machine, 224, 0x01},
    {host_invoke_machine, 234, 0x01},
    {host_invoke_machine, 2656, 0x02},
    {host_invoke_machine, 198, 0x40},
    {host_invoke_machine, 199, 0x02},
    {host_invoke_machine, 200, 0x1b},
    {host_invoke_machine, 208, 0x3c},
    {host_invoke_machine, 224, 0x01},
    {host_invoke_machine, 233, 0x80},
    {host_invoke_machine, 236, 0xd0},
    {host_invoke_machine, 237, 0x07},
    {host_invoke_machine, 2656, 0x02},
    {host_invoke_model, 4, 0x00},
    {host_invoke_model, 8, 0x01},
    {host_invoke_model, 534, 0x00},
    {host_invoke_model, 535, 0x80},
    {host_invoke_model, 556, 0x00},
    {host_invoke_model, 557, 0x00},
    {host_invoke_model, 558, 0x04},
};
// End of reference cases xxsmyqqvmh.
// Reference cases, generated: set rjtzyvqyvq, 6 cases. Do not edit by hand.
enum HostControlsBuffer : int8_t { host_controls_machine, host_controls_model, host_controls_dispatch, host_controls_entries, host_controls_program, host_controls_names, host_controls_text, host_controls_code, host_controls_motions, host_controls_unit, host_controls_rider, host_controls_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostControlsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostControlsCase {
    HostControlsRef self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint16_t unit_slot{};
    HostControlsRef unit_carrier{};
    HostControlsRef unit_child{};
    uint32_t unit_changed{};
    uint16_t rider_slot{};
    uint16_t child_slot{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into host_controls_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HostControlsCase host_controls_cases[] = {
    {{host_controls_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1u, {host_controls_rider, 0}, {-1, 0}, 1u, 51u, 91u, 1u, 1, true, 16807u, 0, 18},
    {{host_controls_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1u, {-1, 0}, {host_controls_child, 0}, 20u, 0u, 91u, 2u, 1, true, 33614u, 18, 17},
    {{host_controls_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1u, {host_controls_rider, 0}, {host_controls_child, 0}, 1u, 111u, 91u, 7u, 1, true, 117649u, 35, 19},
    {{host_controls_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1u, {-1, 0}, {-1, 0}, 20u, 65535u, 417u, 14u, 1, true, 235298u, 54, 16},
    {{host_controls_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1u, {host_controls_rider, 0}, {host_controls_child, 0}, 1u, 7u, 417u, 1001u, 1, true, 16823807u, 70, 18},
    {{host_controls_machine, 0}, 0, 0u, 1u, 21u, 17u, 8u, 45055u, 0u, {32, -88, 255}, 1u, {-1, 0}, {host_controls_child, 0}, 20u, 8u, 417u, 1164412773u, 1, true, 267000700u, 88, 16},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostControlsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostControlsChange host_controls_changes[] = {
    {host_controls_machine, 34, 0x40},
    {host_controls_machine, 35, 0x02},
    {host_controls_machine, 36, 0x17},
    {host_controls_machine, 40, 0x04},
    {host_controls_machine, 44, 0x1e},
    {host_controls_machine, 60, 0x01},
    {host_controls_machine, 68, 0x33},
    {host_controls_machine, 84, 0xa7},
    {host_controls_machine, 85, 0x41},
    {host_controls_machine, 88, 0xe8},
    {host_controls_machine, 89, 0x03},
    {host_controls_machine, 2656, 0x01},
    {host_controls_model, 17, 0x01},
    {host_controls_model, 18, 0x01},
    {host_controls_model, 19, 0x01},
    {host_controls_model, 26, 0x80},
    {host_controls_model, 27, 0x3f},
    {host_controls_unit, 208, 0x05},
    {host_controls_machine, 34, 0x40},
    {host_controls_machine, 35, 0x02},
    {host_controls_machine, 36, 0x17},
    {host_controls_machine, 40, 0x04},
    {host_controls_machine, 44, 0x1e},
    {host_controls_machine, 60, 0x01},
    {host_controls_machine, 72, 0x01},
    {host_controls_machine, 84, 0x4e},
    {host_controls_machine, 85, 0x03},
    {host_controls_machine, 88, 0xe8},
    {host_controls_machine, 89, 0x03},
    {host_controls_machine, 2656, 0x01},
    {host_controls_model, 17, 0x01},
    {host_controls_model, 18, 0x01},
    {host_controls_model, 19, 0x01},
    {host_controls_model, 26, 0x80},
    {host_controls_model, 27, 0x3f},
    {host_controls_machine, 34, 0x40},
    {host_controls_machine, 35, 0x02},
    {host_controls_machine, 36, 0x17},
    {host_controls_machine, 40, 0x04},
    {host_controls_machine, 44, 0x1e},
    {host_controls_machine, 60, 0x01},
    {host_controls_machine, 68, 0x6f},
    {host_controls_machine, 72, 0x01},
    {host_controls_machine, 84, 0x91},
    {host_controls_machine, 85, 0x4b},
    {host_controls_machine, 88, 0xe8},
    {host_controls_machine, 89, 0x03},
    {host_controls_machine, 2656, 0x01},
    {host_controls_model, 17, 0x01},
    {host_controls_model, 18, 0x01},
    {host_controls_model, 19, 0x01},
    {host_controls_model, 26, 0x80},
    {host_controls_model, 27, 0x3f},
    {host_controls_unit, 208, 0x05},
    {host_controls_machine, 34, 0x40},
    {host_controls_machine, 35, 0x02},
    {host_controls_machine, 36, 0x17},
    {host_controls_machine, 40, 0x04},
    {host_controls_machine, 44, 0x1e},
    {host_controls_machine, 60, 0x01},
    {host_controls_machine, 84, 0x22},
    {host_controls_machine, 85, 0x17},
    {host_controls_machine, 88, 0xe8},
    {host_controls_machine, 89, 0x03},
    {host_controls_machine, 2656, 0x01},
    {host_controls_model, 17, 0x01},
    {host_controls_model, 18, 0x01},
    {host_controls_model, 19, 0x01},
    {host_controls_model, 26, 0x80},
    {host_controls_model, 27, 0x3f},
    {host_controls_machine, 34, 0x40},
    {host_controls_machine, 35, 0x02},
    {host_controls_machine, 36, 0x17},
    {host_controls_machine, 40, 0x04},
    {host_controls_machine, 44, 0x1e},
    {host_controls_machine, 60, 0x01},
    {host_controls_machine, 68, 0x07},
    {host_controls_machine, 84, 0xff},
    {host_controls_machine, 85, 0x35},
    {host_controls_machine, 88, 0xe8},
    {host_controls_machine, 89, 0x03},
    {host_controls_machine, 2656, 0x01},
    {host_controls_model, 17, 0x01},
    {host_controls_model, 18, 0x01},
    {host_controls_model, 19, 0x01},
    {host_controls_model, 26, 0x80},
    {host_controls_model, 27, 0x3f},
    {host_controls_unit, 208, 0x05},
    {host_controls_machine, 34, 0x40},
    {host_controls_machine, 35, 0x02},
    {host_controls_machine, 36, 0x17},
    {host_controls_machine, 40, 0x04},
    {host_controls_machine, 44, 0x1e},
    {host_controls_machine, 60, 0x01},
    {host_controls_machine, 84, 0x7c},
    {host_controls_machine, 85, 0x1b},
    {host_controls_machine, 88, 0xe8},
    {host_controls_machine, 89, 0x03},
    {host_controls_machine, 2656, 0x01},
    {host_controls_model, 17, 0x01},
    {host_controls_model, 18, 0x01},
    {host_controls_model, 19, 0x01},
    {host_controls_model, 26, 0x80},
    {host_controls_model, 27, 0x3f},
};
// End of reference cases rjtzyvqyvq.
// Reference cases, generated: set wykstxtxpz, 3 cases. Do not edit by hand.
enum CobChainHasIdBuffer : int8_t { cob_chain_has_id_vm, cob_chain_has_id_table, cob_chain_has_id_units };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CobChainHasIdRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CobChainHasIdCase {
    const char* name{};
    CobChainHasIdRef machine{};
    uint32_t query{};
    CobChainHasIdRef vm_object{};
    CobChainHasIdRef table_unit{};
    uint16_t units_carrier{};
    CobChainHasIdRef units_head{};
    uint16_t units_first{};
    CobChainHasIdRef units_next{};
    uint16_t units_last{};
    uint16_t units_other{};
    uint32_t result{};
};
inline constexpr CobChainHasIdCase cob_chain_has_id_cases[] = {
    {"first", {cob_chain_has_id_vm, 0}, 2u, {cob_chain_has_id_table, 0}, {cob_chain_has_id_units, 312}, 1u, {cob_chain_has_id_units, 624}, 2u, {cob_chain_has_id_units, 936}, 3u, 4u, 1u},
    {"last", {cob_chain_has_id_vm, 0}, 3u, {cob_chain_has_id_table, 0}, {cob_chain_has_id_units, 312}, 1u, {cob_chain_has_id_units, 624}, 2u, {cob_chain_has_id_units, 936}, 3u, 4u, 1u},
    {"other", {cob_chain_has_id_vm, 0}, 4u, {cob_chain_has_id_table, 0}, {cob_chain_has_id_units, 312}, 1u, {cob_chain_has_id_units, 624}, 2u, {cob_chain_has_id_units, 936}, 3u, 4u, 0u},
};
// End of reference cases wykstxtxpz.
// clang-format on

/// A script bound before its model is installed. The two links deliberately differ.
struct Match {
    static constexpr uint32_t unit_slot_count = 5;
    KingdomsUnit storage[unit_slot_count]{};
    KingdomsUnit* units{storage};
    uint32_t seed{};
    /// The unit array starts at this place, so a carrier link names a place.
    KingdomsGame game{};
    KingdomsModelObject object{};
    std::vector<KingdomsModelPiece> pieces;
    script::UnitHost host;

    /// Creates one stable host and then installs the model.
    explicit Match(std::size_t count = 2) : pieces(count), host(storage[1], {this, model, world}) {
        game.unit_array_begin = 4096;
        game.unit_array_end = game.unit_array_begin + (unit_slot_count - 1) * sizeof(KingdomsUnit);
        storage[1].slot_index = 1;
        storage[1].script = 2;
        storage[1].script_machine = 7;
    }

    /// Resolves the single model link.
    static script::HostModel model(void* context, oa_ref32 link) {
        auto& match = *static_cast<Match*>(context);
        OA_CHECK(link == 7);
        return {match.object, match.pieces};
    }

    /// Supplies the unit pool and an empty motion table during Create.
    static script::values::ValueWorld world(void* context, KingdomsUnit& unit) {
        auto& match = *static_cast<Match*>(context);
        OA_CHECK(&unit == &match.storage[1]);
        script::values::ValueWorld result{};
        result.grid.units = match.units;
        result.grid.units_end = match.units + match.unit_slot_count - 1;
        result.grid.random_state = &match.seed;
        result.grid.game = &match.game;
        return result;
    }

    /// Sets the model fields read and written by the piece operations.
    void load(const auto& row) {
        object = {};
        object.draw_count = row.model_draw;
        object.transform_dirty = row.model_dirty;
        object.refresh_layers = row.model_refresh;
        auto& piece = pieces[1];
        piece = {};
        piece.flags = row.model_flags;
        piece.transform_stamp = row.model_stamp;
        piece.pitch = row.model_angles[0];
        piece.heading = row.model_angles[1];
        piece.bank = row.model_angles[2];
    }

    /// Puts the contiguous model records in their recorded order.
    auto bytes() const {
        std::array<uint8_t, sizeof(KingdomsModelObject) + 2 * sizeof(KingdomsModelPiece)> result{};
        std::memcpy(result.data(), &object, sizeof object);
        std::memcpy(result.data() + sizeof object, pieces.data(), 2 * sizeof(KingdomsModelPiece));
        return result;
    }
};

/// Checks a setter against every changed byte of the header and both pieces.
void writes(const auto& cases, const auto& changes, auto run) {
    for (const auto& row : cases) {
        Match match;
        match.load(row);
        auto expected = match.bytes();
        for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == 1);
            expected.at(change.offset) = change.value;
        }
        run(match.host, row);
        OA_CHECK(match.bytes() == expected);
    }
}

/// Checks that each read returns its own bit without changing the model.
void reads(const auto& cases, auto read) {
    for (const auto& row : cases) {
        Match match;
        match.load(row);
        const auto before = match.bytes();
        OA_CHECK((match.host.*read)(row.piece) == row.result);
        OA_CHECK(match.bytes() == before);
    }
}

/// Reads the full thread bank and the active count through the shared state codec.
auto threads(const vm::Vm& machine) {
    const auto saved = machine.export_state(0);
    OA_CHECK(saved.ok());
    std::array<uint8_t, state::core_size(16)> bytes{};
    if (saved.ok()) {
        const auto& value = *saved.state;
        OA_CHECK(
            state::encode_layout(
                bytes, 0, value.contexts, value.active_context_count, {}, {}, {16}
            ) == state::LayoutStatus::ok
        );
    }
    return bytes;
}

/// Starts with the empty thread bank and zeroed movement axes of a newly bound unit.
void clear_threads(vm::Vm& machine) {
    state::State initial;
    initial.contexts.resize(16);
    for (auto& thread : initial.contexts.records)
        thread.stack_pointer = 0;
    initial.pieces.resize(2);
    OA_CHECK(!machine.import_state(initial));
}

/// Checks both passengers and a bystander in the same unit array.
void carrying() {
    for (const auto& row : cob_chain_has_id_cases) {
        Match match;
        OA_CHECK(row.machine.buffer == cob_chain_has_id_vm && row.machine.offset == 0);
        OA_CHECK(row.vm_object.buffer == cob_chain_has_id_table && row.vm_object.offset == 0);
        OA_CHECK(row.table_unit.buffer == cob_chain_has_id_units);
        OA_CHECK(row.table_unit.offset == sizeof(KingdomsUnit));
        OA_CHECK(row.units_head.buffer == cob_chain_has_id_units);
        OA_CHECK(row.units_next.buffer == cob_chain_has_id_units);
        match.object.unit = 2;
        match.storage[1].slot_index = row.units_carrier;
        match.storage[1].chain =
            match.game.unit_array_begin + static_cast<oa_ref32>(row.units_head.offset);
        match.storage[2].slot_index = row.units_first;
        match.storage[2].chain_next =
            match.game.unit_array_begin + static_cast<oa_ref32>(row.units_next.offset);
        match.storage[3].slot_index = row.units_last;
        match.storage[4].slot_index = row.units_other;
        OA_CHECK(match.host.is_carrying_unit(row.query) == row.result);
    }
}

/// Exercises carry queries, the pre-motion selectors, a live model write and the match generator.
void controls() {
    constexpr uint32_t code[]{0x10045000, 0x10021001, 91,         0x10044000, 0x10021001,
                              17,         0x10042000, 0x10021001, 29,         0x10042000,
                              0x10021001, 31,         0x10021001, 0,          0x10082000,
                              0x10021001, 0,          0x10021001, 32767,      0x10041000,
                              0x10021001, 1000,       0x10013000, 0x10065000};
    constexpr uint32_t entries[]{0, 15};
    for (const auto& row : host_controls_cases) {
        Match match;
        vm::Vm machine(
            vm::Program{code, entries, 0, 2},
            match.host,
            script::machine::profile(30, match.host.hooks())
        );
        OA_CHECK(!machine.program_error());
        clear_threads(machine);
        match.load(row);
        match.object.unit = 2;
        match.seed = row.seed;
        auto& unit = match.storage[1];
        unit.slot_index = row.unit_slot;
        unit.dirty_bits = row.unit_changed;
        unit.carrier = row.unit_carrier.buffer == host_controls_rider
                           ? match.game.unit_array_begin + 2 * sizeof(KingdomsUnit)
                           : 0;
        unit.chain = row.unit_child.buffer == host_controls_child
                         ? match.game.unit_array_begin + 3 * sizeof(KingdomsUnit)
                         : 0;
        match.storage[2].slot_index = row.rider_slot;
        match.storage[3].slot_index = row.child_slot;

        auto expected_unit = unit;
        auto expected_model = match.bytes();
        auto expected_threads = threads(machine);
        for (const auto& change :
             std::span{host_controls_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == host_controls_machine)
                expected_threads.at(change.offset - 32 + state::layout::contexts_offset) =
                    change.value;
            else if (change.buffer == host_controls_model)
                expected_model.at(change.offset) = change.value;
            else {
                OA_CHECK(change.buffer == host_controls_unit);
                reinterpret_cast<uint8_t*>(&expected_unit)[change.offset] = change.value;
            }
        }
        const auto started = machine.start(static_cast<uint32_t>(row.index));
        OA_CHECK(started.ok() == (row.result != 0));
        if (started.ok() && row.immediate)
            OA_CHECK(machine.tick(0).ok());
        OA_CHECK(threads(machine) == expected_threads);
        OA_CHECK(match.bytes() == expected_model);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof unit) == 0);
        OA_CHECK(row.seed_written && match.seed == row.seed_after);
        OA_CHECK(machine.script_faults().empty());
    }
}

/// Runs the indexed entry or invokes the second entry by name on the same machine as Create.
void starts(const auto& cases, const auto& changes) {
    constexpr uint32_t code[]{0x10021001, 0xfffcffff, 0x1000b000, 1,          2,
                              0x10005000, 1,          0x10007000, 1,          0x10009000,
                              1,          0x10021001, 1000,       0x10013000, 0x10065000,
                              0x10021002, 0,          0x1000c000, 1,          1,
                              0x1000d000, 1,          0x1000a000, 1,          0x10021001,
                              2000,       0x10013000, 0x10065000};
    constexpr uint32_t entries[]{0, 15};
    constexpr const char* names[]{"Create", "SetMaxReloadTime"};
    constexpr char queries[] = "Create\0\0SetMaxReloadTime\0setMaxReloadTime\0Absent";
    for (const auto& row : cases) {
        Match match;
        vm::Vm machine(
            vm::Program{code, entries, 0, 2},
            match.host,
            script::machine::profile(30, match.host.hooks())
        );
        OA_CHECK(!machine.program_error());
        clear_threads(machine);
        if constexpr (requires { row.query; }) {
            OA_CHECK(machine.start(0).ok());
            OA_CHECK(machine.tick(0).ok());
            OA_CHECK(machine.context(0).sleep_remaining == 30);
        }
        match.load(row);
        auto expected_model = match.bytes();
        auto expected_threads = threads(machine);
        for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == row.self.buffer)
                expected_threads.at(change.offset - 32 + state::layout::contexts_offset) =
                    change.value;
            else {
                OA_CHECK(change.buffer == 1);
                expected_model.at(change.offset) = change.value;
            }
        }
        bool started{};
        if constexpr (requires { row.query; }) {
            auto* unit = &match.storage[1];
            OA_CHECK(us::unit_script_attach(&match, unit, &machine, names, {}, vm::find_script));
            const us::ScriptArgs arguments{
                {row.time,
                 vm::as_signed(row.second),
                 vm::as_signed(row.third),
                 vm::as_signed(row.fourth)},
                row.count
            };
            const auto status = us::unit_script_call_name<vm::Vm>(
                &match,
                unit,
                queries + row.query.offset,
                names,
                vm::find_script,
                arguments,
                us::CallForm::arguments,
                row.immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
            );
            us::unit_script_detach(&match, unit, &machine);
            started = status == us::ScriptCallStatus::started;
        } else {
            started = machine.start(static_cast<uint32_t>(row.index)).ok();
            if (started && row.immediate)
                OA_CHECK(machine.tick(0).ok());
        }
        OA_CHECK(started == (row.result != 0));
        OA_CHECK(threads(machine) == expected_threads);
        OA_CHECK(match.bytes() == expected_model);
        OA_CHECK(machine.script_faults().empty());
    }
}

/// Runs Create on both installed commander images, retaining each host through the named call.
void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("commander scripts"));
    store.discover(oa::kingdoms_discovery_plan());
    for (const auto* name : {"ARAKING", "TARNECRO"}) {
        const auto file = store.read(std::string("scripts/") + name + ".COB");
        const auto loaded = script::program::cob_load_script_blob(file.bytes);
        OA_CHECK(loaded.ok());
        if (!loaded.ok())
            continue;
        const auto& image = *loaded.value;
        Match match(image.header.piece_count);
        match.object.unit = 2;
        match.object.piece_count = static_cast<int32_t>(image.header.piece_count);
        char title[32]{};
        auto owner =
            script::program::cob_init_script_owner(name, title, match.host, 30, match.host.hooks());
        script::program::cob_alloc_script_state(owner, &image);
        auto& machine = owner.machine;
        OA_CHECK(!machine.program_error());
        std::vector<const char*> names;
        for (const auto& entry : image.scripts)
            names.push_back(entry.name.c_str());
        auto* unit = &match.storage[1];
        OA_CHECK(us::unit_script_attach(&match, unit, &machine, names, {}, vm::find_script));
        const auto create = us::unit_script_call_name<vm::Vm>(
            &match,
            unit,
            "Create",
            names,
            vm::find_script,
            {},
            us::CallForm::bare,
            us::ScriptRun::immediate
        );
        OA_CHECK(create == us::ScriptCallStatus::started);
        OA_CHECK(machine.active_count() == (std::string_view(name) == "ARAKING" ? 3U : 4U));
        OA_CHECK(match.object.transform_dirty == 1);
        const auto status = us::unit_script_call_name<vm::Vm>(
            &match,
            unit,
            "SetMaxReloadTime",
            names,
            vm::find_script,
            {{30}, 1},
            us::CallForm::arguments,
            us::ScriptRun::deferred
        );
        OA_CHECK(
            status == us::ScriptCallStatus::started || status == us::ScriptCallStatus::no_function
        );
        OA_CHECK(machine.script_faults().empty());
        us::unit_script_detach(&match, unit, &machine);
    }
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed();
    else {
        writes(host_angle_cases, host_angle_changes, [](auto& host, const auto& row) {
            host.set_piece_angle(row.piece, row.axis, row.value);
        });
        writes(host_visible_cases, host_visible_changes, [](auto& host, const auto& row) {
            host.set_piece_visible(row.piece, row.value);
        });
        writes(host_cached_cases, host_cached_changes, [](auto& host, const auto& row) {
            host.set_piece_cached(row.piece, row.value);
        });
        writes(host_shaded_cases, host_shaded_changes, [](auto& host, const auto& row) {
            host.set_piece_shaded(row.piece, row.value);
        });
        writes(host_shadow_cases, host_shadow_changes, [](auto& host, const auto& row) {
            const auto hooks = host.hooks();
            hooks.set_piece_flag(hooks.context, row.piece, vm::as_signed(row.value));
        });
        reads(host_shown_cases, &script::UnitHost::piece_visible);
        reads(host_cache_cases, &script::UnitHost::piece_cached);
        reads(host_shade_cases, &script::UnitHost::piece_shaded);
        carrying();
        controls();
        starts(host_start_cases, host_start_changes);
        starts(host_invoke_cases, host_invoke_changes);
    }
    return oa::test::check_exit_status();
}
