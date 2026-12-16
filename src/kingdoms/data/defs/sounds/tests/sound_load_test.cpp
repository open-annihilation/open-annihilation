// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mounted sound classes and the sample registry during a muted start.
#include "oa/kingdoms/data/defs_sounds.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace sounds = oa::kingdoms::data::defs_sounds;

// clang-format off
// Reference cases, generated: set yxtjnznhkg, 11 cases. Do not edit by hand.
enum SoundLoadBuffer : int8_t { sound_load_game, sound_load_list, sound_load_rows, sound_load_pools, sound_load_ids, sound_load_weights, sound_load_key, sound_load_value, sound_load_knobs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SoundLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SoundLoadCase {
    uint32_t game_count{};
    uint32_t game_handle{};
    uint8_t game_key{};
    uint32_t list_slots[3]{};
    uint8_t knobs_prioritized{};
    uint8_t knobs_defer{};
    uint8_t knobs_choices{};
    uint8_t knobs_files{};
    SoundLoadRef game_ref{};
    uint8_t disabled{};
    uint32_t count{};
    SoundLoadRef classes{};
    bool disabled_written{};
    uint8_t disabled_after{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into sound_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sound_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SoundLoadCase sound_load_cases[] = {
    {0u, 99u, 77u, {0u, 0u, 0u}, 0u, 0u, 0u, 0u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, false, 0, 0, 0, 0, 2},
    {0u, 99u, 77u, {1u, 0u, 0u}, 0u, 0u, 1u, 1u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 0, 26, 2, 27},
    {0u, 99u, 77u, {1u, 0u, 0u}, 0u, 0u, 2u, 1u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 26, 27, 29, 30},
    {0u, 99u, 77u, {1u, 0u, 0u}, 0u, 1u, 2u, 1u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 53, 22, 59, 32},
    {0u, 99u, 77u, {1u, 0u, 0u}, 1u, 0u, 1u, 1u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 75, 26, 91, 27},
    {2u, 99u, 77u, {0u, 1u, 0u}, 0u, 0u, 1u, 2u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 101, 25, 118, 33},
    {0u, 99u, 77u, {1u, 0u, 1u}, 0u, 0u, 3u, 3u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 2u, 126, 55, 151, 70},
    {0u, 99u, 77u, {1u, 0u, 0u}, 0u, 0u, 0u, 1u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 181, 13, 221, 24},
    {1023u, 99u, 77u, {1u, 0u, 0u}, 0u, 0u, 1u, 1u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 194, 19, 245, 27},
    {1022u, 99u, 77u, {1u, 0u, 0u}, 0u, 0u, 1u, 1u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 1u, 213, 26, 272, 27},
    {0u, 99u, 77u, {1u, 1u, 0u}, 1u, 1u, 1u, 2u, {sound_load_game, 0}, 1u, 0u, {-1, 0}, false, 0, true, 2u, 239, 42, 299, 54},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SoundLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SoundLoadChange sound_load_changes[] = {
    {sound_load_game, 15992, 0x01},
    {sound_load_game, 15996, 0x00},
    {sound_load_game, 20092, 0x00},
    {sound_load_game, 52860, 0x42},
    {sound_load_game, 52861, 0x65},
    {sound_load_game, 52862, 0x65},
    {sound_load_game, 52863, 0x70},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 0, 0x01},
    {sound_load_pools, 6, 0x80},
    {sound_load_pools, 7, 0x3f},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_ids, 0, 0x01},
    {sound_load_weights, 2, 0x80},
    {sound_load_weights, 3, 0x3f},
    {sound_load_game, 15992, 0x01},
    {sound_load_game, 15996, 0x00},
    {sound_load_game, 20092, 0x00},
    {sound_load_game, 52860, 0x42},
    {sound_load_game, 52861, 0x65},
    {sound_load_game, 52862, 0x65},
    {sound_load_game, 52863, 0x70},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 0, 0x02},
    {sound_load_pools, 7, 0x40},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_ids, 0, 0x02},
    {sound_load_weights, 2, 0x80},
    {sound_load_weights, 3, 0x3f},
    {sound_load_weights, 6, 0x80},
    {sound_load_weights, 7, 0x3f},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 0, 0x02},
    {sound_load_pools, 7, 0x40},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_ids, 0, 0x02},
    {sound_load_ids, 4, 0x04},
    {sound_load_ids, 12, 0x04},
    {sound_load_weights, 2, 0x80},
    {sound_load_weights, 3, 0x3f},
    {sound_load_weights, 6, 0x80},
    {sound_load_weights, 7, 0x3f},
    {sound_load_game, 15992, 0x01},
    {sound_load_game, 15996, 0x00},
    {sound_load_game, 20092, 0x00},
    {sound_load_game, 52860, 0x42},
    {sound_load_game, 52861, 0x65},
    {sound_load_game, 52862, 0x65},
    {sound_load_game, 52863, 0x70},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 0, 0x01},
    {sound_load_pools, 6, 0x20},
    {sound_load_pools, 7, 0x3f},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_ids, 0, 0x01},
    {sound_load_weights, 2, 0x20},
    {sound_load_weights, 3, 0x3f},
    {sound_load_game, 15992, 0x03},
    {sound_load_game, 52924, 0x42},
    {sound_load_game, 52925, 0x65},
    {sound_load_game, 52926, 0x65},
    {sound_load_game, 52927, 0x70},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 0, 0x01},
    {sound_load_pools, 6, 0x80},
    {sound_load_pools, 7, 0x3f},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_ids, 0, 0x01},
    {sound_load_ids, 8, 0x02},
    {sound_load_weights, 2, 0x80},
    {sound_load_weights, 3, 0x3f},
    {sound_load_game, 15992, 0x01},
    {sound_load_game, 15996, 0x00},
    {sound_load_game, 20092, 0x00},
    {sound_load_game, 52860, 0x42},
    {sound_load_game, 52861, 0x65},
    {sound_load_game, 52862, 0x65},
    {sound_load_game, 52863, 0x70},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_rows, 12, 0x04},
    {sound_load_rows, 16, 0x01},
    {sound_load_rows, 20, 0x14},
    {sound_load_rows, 21, 0xb2},
    {sound_load_rows, 22, 0x01},
    {sound_load_rows, 23, 0x38},
    {sound_load_pools, 0, 0x03},
    {sound_load_pools, 6, 0x40},
    {sound_load_pools, 7, 0x40},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_pools, 20, 0x03},
    {sound_load_pools, 26, 0x40},
    {sound_load_pools, 27, 0x40},
    {sound_load_pools, 28, 0x04},
    {sound_load_pools, 32, 0x10},
    {sound_load_pools, 33, 0xb4},
    {sound_load_pools, 34, 0x01},
    {sound_load_pools, 35, 0x38},
    {sound_load_pools, 36, 0x28},
    {sound_load_pools, 37, 0xb3},
    {sound_load_pools, 38, 0x01},
    {sound_load_pools, 39, 0x38},
    {sound_load_ids, 0, 0x03},
    {sound_load_ids, 36, 0x03},
    {sound_load_weights, 2, 0x80},
    {sound_load_weights, 3, 0x3f},
    {sound_load_weights, 6, 0x80},
    {sound_load_weights, 7, 0x3f},
    {sound_load_weights, 10, 0x80},
    {sound_load_weights, 11, 0x3f},
    {sound_load_weights, 18, 0x80},
    {sound_load_weights, 19, 0x3f},
    {sound_load_weights, 22, 0x80},
    {sound_load_weights, 23, 0x3f},
    {sound_load_weights, 26, 0x80},
    {sound_load_weights, 27, 0x3f},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 0, 0x01},
    {sound_load_pools, 6, 0x80},
    {sound_load_pools, 7, 0x3f},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_ids, 0, 0x01},
    {sound_load_weights, 2, 0x80},
    {sound_load_weights, 3, 0x3f},
    {sound_load_game, 15992, 0xff},
    {sound_load_game, 85564, 0x42},
    {sound_load_game, 85565, 0x65},
    {sound_load_game, 85566, 0x65},
    {sound_load_game, 85567, 0x70},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_pools, 0, 0x01},
    {sound_load_pools, 6, 0x80},
    {sound_load_pools, 7, 0x3f},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_ids, 0, 0x01},
    {sound_load_ids, 8, 0xfe},
    {sound_load_ids, 9, 0x03},
    {sound_load_weights, 2, 0x80},
    {sound_load_weights, 3, 0x3f},
    {sound_load_rows, 0, 0x04},
    {sound_load_rows, 4, 0x01},
    {sound_load_rows, 9, 0xb2},
    {sound_load_rows, 10, 0x01},
    {sound_load_rows, 11, 0x38},
    {sound_load_rows, 12, 0x04},
    {sound_load_rows, 16, 0x01},
    {sound_load_rows, 20, 0x14},
    {sound_load_rows, 21, 0xb2},
    {sound_load_rows, 22, 0x01},
    {sound_load_rows, 23, 0x38},
    {sound_load_pools, 0, 0x01},
    {sound_load_pools, 6, 0x20},
    {sound_load_pools, 7, 0x3f},
    {sound_load_pools, 8, 0x04},
    {sound_load_pools, 13, 0xb4},
    {sound_load_pools, 14, 0x01},
    {sound_load_pools, 15, 0x38},
    {sound_load_pools, 16, 0x04},
    {sound_load_pools, 17, 0xb3},
    {sound_load_pools, 18, 0x01},
    {sound_load_pools, 19, 0x38},
    {sound_load_pools, 20, 0x01},
    {sound_load_pools, 26, 0x20},
    {sound_load_pools, 27, 0x3f},
    {sound_load_pools, 28, 0x04},
    {sound_load_pools, 32, 0x10},
    {sound_load_pools, 33, 0xb4},
    {sound_load_pools, 34, 0x01},
    {sound_load_pools, 35, 0x38},
    {sound_load_pools, 36, 0x28},
    {sound_load_pools, 37, 0xb3},
    {sound_load_pools, 38, 0x01},
    {sound_load_pools, 39, 0x38},
    {sound_load_ids, 0, 0x01},
    {sound_load_ids, 4, 0x04},
    {sound_load_ids, 36, 0x01},
    {sound_load_ids, 40, 0x04},
    {sound_load_weights, 2, 0x20},
    {sound_load_weights, 3, 0x3f},
    {sound_load_weights, 18, 0x20},
    {sound_load_weights, 19, 0x3f},
};
enum SoundLoadCalled : uint8_t { sound_load_calls_scan, sound_load_calls_join, sound_load_calls_path, sound_load_calls_init, sound_load_calls_read, sound_load_calls_class_at, sound_load_calls_prioritized, sound_load_calls_grow, sound_load_calls_name, sound_load_calls_copy, sound_load_calls_child_count, sound_load_calls_claim, sound_load_calls_child_at, sound_load_calls_choices, sound_load_calls_alloc, sound_load_calls_key, sound_load_calls_value, sound_load_calls_defer, sound_load_calls_leave, sound_load_calls_close, sound_load_calls_release, sound_load_calls_drop, sound_load_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SoundLoadCall {
    SoundLoadCalled called{};
    uint8_t argument_count{};
    SoundLoadRef arguments[5]{};
    SoundLoadRef result{};
};
inline constexpr SoundLoadCall sound_load_calls[] = {
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 1}},
    {sound_load_calls_alloc, 1, {{-1, 12}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 4}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 2}},
    {sound_load_calls_alloc, 1, {{-1, 20}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 8}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 1}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 2}},
    {sound_load_calls_alloc, 1, {{-1, 20}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 8}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 1}},
    {sound_load_calls_copy, 1, {{sound_load_value, 0}}, {-1, 4}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 1}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 1}},
    {sound_load_calls_copy, 1, {{sound_load_value, 0}}, {-1, 4}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 1}},
    {sound_load_calls_alloc, 1, {{-1, 12}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 4}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 1}},
    {sound_load_calls_alloc, 1, {{-1, 12}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 4}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 4}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 3}},
    {sound_load_calls_alloc, 1, {{-1, 28}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 12}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 1}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 2}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{sound_load_rows, 0}, {-3, 0}, {-1, 24}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 20}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 3}},
    {sound_load_calls_alloc, 1, {{-1, 28}}, {sound_load_ids, 36}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 12}}, {sound_load_weights, 16}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 1}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 2}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 4}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 8}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 0}},
    {sound_load_calls_alloc, 1, {{-1, 4}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 0}}, {sound_load_weights, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 1}},
    {sound_load_calls_alloc, 1, {{-1, 12}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 4}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 1}},
    {sound_load_calls_alloc, 1, {{-1, 12}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 4}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 0}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 0}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 1}},
    {sound_load_calls_alloc, 1, {{-1, 12}}, {sound_load_ids, 0}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 4}}, {sound_load_weights, 0}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 1}},
    {sound_load_calls_copy, 1, {{sound_load_key, 0}}, {-1, 4}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_join, 0, {}, {-1, 0}},
    {sound_load_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {sound_load_calls_init, 1, {{-2, 0}}, {-1, 3141600}},
    {sound_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_prioritized, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {sound_load_calls_grow, 3, {{sound_load_rows, 0}, {-3, 0}, {-1, 24}}, {sound_load_rows, 0}},
    {sound_load_calls_name, 1, {{-1, 0}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_child_count, 1, {{-1, 0}}, {-1, 1}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 20}}, {sound_load_pools, 20}},
    {sound_load_calls_child_at, 2, {{-1, 0}, {-1, 0}}, {-1, 8}},
    {sound_load_calls_name, 1, {{-1, 8}}, {-1, 7}},
    {sound_load_calls_copy, 1, {{-1, 7}}, {-1, 4}},
    {sound_load_calls_choices, 1, {{-1, 8}}, {-1, 1}},
    {sound_load_calls_alloc, 1, {{-1, 12}}, {sound_load_ids, 36}},
    {sound_load_calls_claim, 2, {{-3, 0}, {-1, 4}}, {sound_load_weights, 16}},
    {sound_load_calls_key, 2, {{-1, 8}, {-1, 0}}, {sound_load_key, 0}},
    {sound_load_calls_value, 2, {{-1, 8}, {sound_load_key, 0}}, {sound_load_value, 0}},
    {sound_load_calls_defer, 0, {}, {-1, 1}},
    {sound_load_calls_copy, 1, {{sound_load_key, 0}}, {-1, 4}},
    {sound_load_calls_leave, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {sound_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 0}}, {-1, 0}},
    {sound_load_calls_drop, 1, {{sound_load_list, 4}}, {-1, 0}},
    {sound_load_calls_free, 1, {{sound_load_list, 0}}, {-1, 0}},
};
// End of reference cases yxtjnznhkg.
// clang-format on

// Decode the reference's three separately allocated arrays. Pointer values
// describe presence only. The engine owns names and choices directly.
struct ClassRow {
    uint32_t name{};
    int32_t children{};
    uint32_t pools{};
};

struct PoolRow {
    int32_t count{};
    float total{};
    uint32_t name{};
    uint32_t weights{};
    uint32_t choices{};
};

struct Choice {
    uint32_t deferred{};
    uint32_t id{};
};

struct IdArray {
    int32_t count{};
    Choice slots[4]{};
};

static_assert(sizeof(ClassRow) == 12 && sizeof(PoolRow) == 20 && sizeof(IdArray) == 36);

void add(oa::MutatorLayerSpec& layer, std::string path, const std::string& text) {
    auto& file = layer.entries.emplace_back();
    file.path = std::move(path);
    file.owner = "sounds";
    file.kind = oa::MutatorSourceKind::contents;
    file.contents = std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
}

void compare(const SoundLoadCase& c) {
    oa::AssetStore store("empty-sound-directory");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    add(layer, "gamedata/soundclasses/ignored.txt", "[skip]{}");
    add(layer, "gamedata/soundclasses/nested/ignored.tdf", "[skip]{}");
    std::vector<std::string> accepted;
    unsigned index = 0;
    for (const auto& call : std::span{sound_load_calls}.subspan(c.first_call, c.call_count)) {
        if (call.called != sound_load_calls_read)
            continue;
        OA_CHECK(call.result.offset == c.list_slots[index]);
        const auto number = std::to_string(index++);
        std::string text;
        if (call.result.offset) {
            accepted.push_back("Class" + number);
            text = "[" + accepted.back() + "]{prioritized=" + std::to_string(c.knobs_prioritized) +
                   ";[play]{";
            for (unsigned j = 0; j < c.knobs_choices; ++j)
                text += c.knobs_prioritized ? "Beep=0.625;" : "k" + std::to_string(j) + "=Beep;";
            text += "}}";
        }
        add(layer, "gamedata/soundclasses/" + number + ".tdf", text);
    }
    OA_CHECK(index == c.knobs_files);
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));

    oa::kingdoms::KingdomsGame game{};
    game.sound_count = static_cast<int32_t>(c.game_count);
    game.sound_handle[0] = c.game_handle;
    game.sound_key[0][0] = static_cast<char>(c.game_key);
    auto expected = game;
    ClassRow rows[4]{};
    PoolRow pools[4]{};
    IdArray ids[3]{};
    float weights[3][4]{};
    for (const auto& change :
         std::span{sound_load_changes}.subspan(c.first_change, c.change_count)) {
        void* out = nullptr;
        switch (change.buffer) {
        case sound_load_game:
            out = &expected;
            break;
        case sound_load_rows:
            out = rows;
            break;
        case sound_load_pools:
            out = pools;
            break;
        case sound_load_ids:
            out = ids;
            break;
        case sound_load_weights:
            out = weights;
            break;
        default:
            OA_CHECK(false);
            continue;
        }
        static_cast<uint8_t*>(out)[change.offset] = change.value;
    }
    sounds::SoundClassTable table;
    sounds::load_sound_classes(
        store,
        table,
        {.game = game, .defer_sounds = c.knobs_defer != 0, .disabled = c.disabled != 0}
    );
    OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    OA_CHECK(table.count == static_cast<int32_t>(c.count_after));
    OA_CHECK(table.count == static_cast<int32_t>(accepted.size()));
    for (int32_t i = 0; i < table.count && i < static_cast<int32_t>(accepted.size()); ++i) {
        const auto& row = table.classes[i];
        OA_CHECK(accepted[static_cast<std::size_t>(i)] == row.name);
        OA_CHECK(row.pool_count == rows[i].children);
        if (!row.pool_count)
            continue;
        const auto& pool = row.pools[0];
        OA_CHECK(std::strcmp(pool.name, "play") == 0);
        OA_CHECK(pool.count == pools[i].count);
        OA_CHECK(pool.count == ids[i].count);
        OA_CHECK(pool.weight_total == pools[i].total);
        for (int32_t j = 0; j < pool.count && j < ids[i].count; ++j) {
            const auto& choice = pool.choices[j];
            OA_CHECK(choice.weight == weights[i][j]);
            OA_CHECK(choice.sound_id == ids[i].slots[j].id);
            OA_CHECK((choice.deferred_name != nullptr) == (ids[i].slots[j].deferred != 0));
            if (choice.deferred_name)
                OA_CHECK(std::strcmp(choice.deferred_name, "Beep") == 0);
        }
    }
    sounds::reset(&table);
}

} // namespace

int main() {
    for (const auto& sample : sound_load_cases)
        compare(sample);
    return oa::test::check_exit_status();
}
