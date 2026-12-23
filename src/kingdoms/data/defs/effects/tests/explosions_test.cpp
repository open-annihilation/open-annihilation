// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Explosion choices, shared animation slots and renderer picture selection.
#include "oa/kingdoms/data/defs_effects/animations.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <string>
#include <utility>

namespace {

namespace effects = oa::kingdoms::data::defs_effects;
namespace disk = oa::formats::gaf::on_disk;
using oa::base::bytes::store_le16;
using oa::base::bytes::store_le32;
using oa::kingdoms::oa_ref32;

// clang-format off
// Reference cases, generated: set pkysvsgqmn, 10 cases. Do not edit by hand.
enum ExplosionLoadBuffer : int8_t { explosion_load_list, explosion_load_classes, explosion_load_slots, explosion_load_sequences, explosion_load_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExplosionLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ExplosionLoadCase {
    uint8_t source_files{};
    int8_t source_classes[3]{};
    uint8_t source_counts[3]{};
    uint8_t source_pictures[8]{};
    int32_t count{};
    ExplosionLoadRef link{};
    bool count_written{};
    int32_t count_after{};
    /// Index into explosion_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into explosion_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ExplosionLoadCase explosion_load_cases[] = {
    {0u, {0, 0, 0}, {0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, false, 0, 0, 0, 0, 2},
    {1u, {0, 0, 0}, {0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, false, 0, 0, 0, 2, 10},
    {1u, {1, 0, 0}, {0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, true, 1, 0, 3, 12, 17},
    {1u, {1, 0, 0}, {1u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, true, 1, 3, 7, 29, 22},
    {1u, {1, 0, 0}, {3u, 0u, 0u}, {0u, 1u, 2u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, true, 1, 10, 15, 51, 32},
    {1u, {3, 0, 0}, {2u, 0u, 3u}, {0u, 1u, 2u, 3u, 4u, 0u, 0u, 0u}, 0, {-1, 0}, true, 3, 25, 32, 83, 56},
    {3u, {-1, 1, 1}, {2u, 1u, 0u}, {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, true, 2, 57, 18, 139, 55},
    {3u, {1, -1, 2}, {1u, 0u, 2u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, true, 3, 75, 20, 194, 62},
    {3u, {2, 1, -1}, {2u, 0u, 3u}, {0u, 1u, 0u, 1u, 2u, 0u, 0u, 0u}, 0, {-1, 0}, true, 3, 95, 29, 256, 72},
    {1u, {-1, 0, 0}, {0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, {-1, 0}, false, 0, 124, 0, 328, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExplosionLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ExplosionLoadChange explosion_load_changes[] = {
    {explosion_load_classes, 0, 0x14},
    {explosion_load_classes, 9, 0x12},
    {explosion_load_classes, 11, 0x38},
    {explosion_load_classes, 0, 0x14},
    {explosion_load_classes, 4, 0x01},
    {explosion_load_classes, 9, 0x12},
    {explosion_load_classes, 11, 0x38},
    {explosion_load_slots, 1, 0x13},
    {explosion_load_slots, 3, 0x38},
    {explosion_load_sequences, 2, 0x00},
    {explosion_load_classes, 0, 0x14},
    {explosion_load_classes, 4, 0x03},
    {explosion_load_classes, 9, 0x12},
    {explosion_load_classes, 11, 0x38},
    {explosion_load_slots, 1, 0x13},
    {explosion_load_slots, 3, 0x38},
    {explosion_load_slots, 4, 0x08},
    {explosion_load_slots, 5, 0x13},
    {explosion_load_slots, 7, 0x38},
    {explosion_load_slots, 8, 0x10},
    {explosion_load_slots, 9, 0x13},
    {explosion_load_slots, 11, 0x38},
    {explosion_load_sequences, 2, 0x00},
    {explosion_load_sequences, 10, 0x00},
    {explosion_load_sequences, 18, 0x00},
    {explosion_load_classes, 0, 0x14},
    {explosion_load_classes, 4, 0x02},
    {explosion_load_classes, 9, 0x12},
    {explosion_load_classes, 11, 0x38},
    {explosion_load_classes, 12, 0x15},
    {explosion_load_classes, 20, 0x20},
    {explosion_load_classes, 21, 0x12},
    {explosion_load_classes, 23, 0x38},
    {explosion_load_classes, 24, 0x16},
    {explosion_load_classes, 28, 0x03},
    {explosion_load_classes, 32, 0x40},
    {explosion_load_classes, 33, 0x12},
    {explosion_load_classes, 35, 0x38},
    {explosion_load_slots, 1, 0x13},
    {explosion_load_slots, 3, 0x38},
    {explosion_load_slots, 4, 0x08},
    {explosion_load_slots, 5, 0x13},
    {explosion_load_slots, 7, 0x38},
    {explosion_load_slots, 64, 0x10},
    {explosion_load_slots, 65, 0x13},
    {explosion_load_slots, 67, 0x38},
    {explosion_load_slots, 68, 0x18},
    {explosion_load_slots, 69, 0x13},
    {explosion_load_slots, 71, 0x38},
    {explosion_load_slots, 72, 0x20},
    {explosion_load_slots, 73, 0x13},
    {explosion_load_slots, 75, 0x38},
    {explosion_load_sequences, 2, 0x00},
    {explosion_load_sequences, 10, 0x00},
    {explosion_load_sequences, 18, 0x00},
    {explosion_load_sequences, 26, 0x00},
    {explosion_load_sequences, 34, 0x00},
    {explosion_load_classes, 0, 0x14},
    {explosion_load_classes, 4, 0x02},
    {explosion_load_classes, 9, 0x12},
    {explosion_load_classes, 11, 0x38},
    {explosion_load_classes, 12, 0x15},
    {explosion_load_classes, 16, 0x01},
    {explosion_load_classes, 20, 0x20},
    {explosion_load_classes, 21, 0x12},
    {explosion_load_classes, 23, 0x38},
    {explosion_load_slots, 1, 0x13},
    {explosion_load_slots, 3, 0x38},
    {explosion_load_slots, 4, 0x08},
    {explosion_load_slots, 5, 0x13},
    {explosion_load_slots, 7, 0x38},
    {explosion_load_slots, 33, 0x13},
    {explosion_load_slots, 35, 0x38},
    {explosion_load_sequences, 2, 0x00},
    {explosion_load_sequences, 10, 0x00},
    {explosion_load_classes, 0, 0x14},
    {explosion_load_classes, 4, 0x01},
    {explosion_load_classes, 9, 0x12},
    {explosion_load_classes, 11, 0x38},
    {explosion_load_classes, 12, 0x15},
    {explosion_load_classes, 20, 0x20},
    {explosion_load_classes, 21, 0x12},
    {explosion_load_classes, 23, 0x38},
    {explosion_load_classes, 24, 0x16},
    {explosion_load_classes, 28, 0x02},
    {explosion_load_classes, 32, 0x40},
    {explosion_load_classes, 33, 0x12},
    {explosion_load_classes, 35, 0x38},
    {explosion_load_slots, 1, 0x13},
    {explosion_load_slots, 3, 0x38},
    {explosion_load_slots, 65, 0x13},
    {explosion_load_slots, 67, 0x38},
    {explosion_load_slots, 69, 0x13},
    {explosion_load_slots, 71, 0x38},
    {explosion_load_sequences, 2, 0x00},
    {explosion_load_classes, 0, 0x14},
    {explosion_load_classes, 4, 0x02},
    {explosion_load_classes, 9, 0x12},
    {explosion_load_classes, 11, 0x38},
    {explosion_load_classes, 12, 0x15},
    {explosion_load_classes, 20, 0x20},
    {explosion_load_classes, 21, 0x12},
    {explosion_load_classes, 23, 0x38},
    {explosion_load_classes, 24, 0x16},
    {explosion_load_classes, 28, 0x03},
    {explosion_load_classes, 32, 0x40},
    {explosion_load_classes, 33, 0x12},
    {explosion_load_classes, 35, 0x38},
    {explosion_load_slots, 1, 0x13},
    {explosion_load_slots, 3, 0x38},
    {explosion_load_slots, 4, 0x08},
    {explosion_load_slots, 5, 0x13},
    {explosion_load_slots, 7, 0x38},
    {explosion_load_slots, 65, 0x13},
    {explosion_load_slots, 67, 0x38},
    {explosion_load_slots, 68, 0x08},
    {explosion_load_slots, 69, 0x13},
    {explosion_load_slots, 71, 0x38},
    {explosion_load_slots, 72, 0x10},
    {explosion_load_slots, 73, 0x13},
    {explosion_load_slots, 75, 0x38},
    {explosion_load_sequences, 2, 0x00},
    {explosion_load_sequences, 10, 0x00},
    {explosion_load_sequences, 18, 0x00},
};
enum ExplosionLoadCalled : uint8_t { explosion_load_calls_scan, explosion_load_calls_join, explosion_load_calls_path, explosion_load_calls_init, explosion_load_calls_read, explosion_load_calls_class_at, explosion_load_calls_grow, explosion_load_calls_name, explosion_load_calls_copy, explosion_load_calls_children, explosion_load_calls_allocate, explosion_load_calls_child, explosion_load_calls_get, explosion_load_calls_archive, explosion_load_calls_find, explosion_load_calls_root, explosion_load_calls_close, explosion_load_calls_release, explosion_load_calls_drop, explosion_load_calls_free, explosion_load_calls_format, explosion_load_calls_error };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExplosionLoadCall {
    ExplosionLoadCalled called{};
    uint8_t argument_count{};
    ExplosionLoadRef arguments[5]{};
    ExplosionLoadRef result{};
};
inline constexpr ExplosionLoadCall explosion_load_calls[] = {
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 20}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 0}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {explosion_load_slots, 0}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 20}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 4}}, {explosion_load_slots, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 20}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 3}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {explosion_load_slots, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 2}},
    {explosion_load_calls_find, 2, {{-1, 2}, {-2, 0}}, {explosion_load_sequences, 8}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 2}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 3}},
    {explosion_load_calls_find, 2, {{-1, 3}, {-2, 0}}, {explosion_load_sequences, 16}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 20}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 2}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {explosion_load_slots, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 2}},
    {explosion_load_calls_find, 2, {{-1, 2}, {-2, 0}}, {explosion_load_sequences, 8}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{explosion_load_classes, 0}, {-3, 0}, {-1, 24}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 21}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 0}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {explosion_load_slots, 32}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 2}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{explosion_load_classes, 0}, {-3, 0}, {-1, 36}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 22}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 3}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {explosion_load_slots, 64}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 3}},
    {explosion_load_calls_find, 2, {{-1, 3}, {-2, 0}}, {explosion_load_sequences, 16}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 4}},
    {explosion_load_calls_find, 2, {{-1, 4}, {-2, 0}}, {explosion_load_sequences, 24}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 2}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 5}},
    {explosion_load_calls_find, 2, {{-1, 5}, {-2, 0}}, {explosion_load_sequences, 32}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 3}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {explosion_load_calls_format, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_error, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 20}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 2}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {explosion_load_slots, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 2}},
    {explosion_load_calls_find, 2, {{-1, 2}, {-2, 0}}, {explosion_load_sequences, 8}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{explosion_load_classes, 0}, {-3, 0}, {-1, 24}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 21}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 4}}, {explosion_load_slots, 32}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 4}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 8}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 20}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 4}}, {explosion_load_slots, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {explosion_load_calls_format, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_error, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{explosion_load_classes, 0}, {-3, 0}, {-1, 24}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 21}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 0}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {explosion_load_slots, 32}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{explosion_load_classes, 0}, {-3, 0}, {-1, 36}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 22}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 2}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {explosion_load_slots, 64}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 2}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 4}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 8}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{-1, 0}, {-3, 0}, {-1, 12}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 20}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 2}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {explosion_load_slots, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 2}},
    {explosion_load_calls_find, 2, {{-1, 2}, {-2, 0}}, {explosion_load_sequences, 8}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{explosion_load_classes, 0}, {-3, 0}, {-1, 24}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 21}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 0}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {explosion_load_slots, 32}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 2}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_grow, 3, {{explosion_load_classes, 0}, {-3, 0}, {-1, 36}}, {explosion_load_classes, 0}},
    {explosion_load_calls_name, 1, {{-1, 0}}, {-1, 1}},
    {explosion_load_calls_copy, 1, {{-1, 1}}, {-1, 22}},
    {explosion_load_calls_children, 1, {{-1, 0}}, {-1, 3}},
    {explosion_load_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {explosion_load_slots, 64}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 1}},
    {explosion_load_calls_find, 2, {{-1, 1}, {-2, 0}}, {explosion_load_sequences, 0}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 2}},
    {explosion_load_calls_find, 2, {{-1, 2}, {-2, 0}}, {explosion_load_sequences, 8}},
    {explosion_load_calls_child, 2, {{-1, 0}, {-1, 2}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_get, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 260}, {-3, 0}}, {-1, 1}},
    {explosion_load_calls_archive, 1, {{-2, 0}}, {-1, 3}},
    {explosion_load_calls_find, 2, {{-1, 3}, {-2, 0}}, {explosion_load_sequences, 16}},
    {explosion_load_calls_root, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_class_at, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {explosion_load_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {explosion_load_calls_format, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_error, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 4}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 8}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_scan, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_join, 0, {}, {-1, 1}},
    {explosion_load_calls_path, 5, {{-1, 1}, {-2, 0}, {-3, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_read, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {explosion_load_calls_format, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {explosion_load_calls_error, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {explosion_load_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {explosion_load_calls_drop, 1, {{explosion_load_list, 0}}, {-1, 0}},
    {explosion_load_calls_free, 1, {{explosion_load_list, 0}}, {-1, 0}},
};
// End of reference cases pkysvsgqmn.
// Reference cases, generated: set sgpmwhsjtr, 6 cases. Do not edit by hand.
enum EffectArtBuffer : int8_t { effect_art_game, effect_art_config, effect_art_device, effect_art_table, effect_art_file, effect_art_source, effect_art_loaded, effect_art_frames, effect_art_pixels, effect_art_temporary, effect_art_textures, effect_art_archive, effect_art_sequence };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EffectArtRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EffectArtCase {
    EffectArtRef picture{};
    EffectArtRef game_settings{};
    EffectArtRef game_temporary{};
    int32_t config_memory{};
    EffectArtRef device_dispatch{};
    uint16_t source_count{};
    EffectArtRef source_sequence{};
    uint16_t loaded_frame_count{};
    EffectArtRef loaded_frame0{};
    uint16_t loaded_duration0{};
    EffectArtRef loaded_frame1{};
    uint16_t loaded_duration1{};
    EffectArtRef loaded_frame2{};
    uint16_t loaded_duration2{};
    uint16_t frames_width0{};
    uint16_t frames_height0{};
    EffectArtRef frames_pixels0{};
    uint16_t frames_width1{};
    uint16_t frames_height1{};
    EffectArtRef frames_pixels1{};
    uint16_t frames_width2{};
    uint16_t frames_height2{};
    EffectArtRef frames_pixels2{};
    uint16_t sequence_output{};
    EffectArtRef world{};
    EffectArtRef result{};
    /// Index into effect_art_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into effect_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EffectArtCase effect_art_cases[] = {
    {{effect_art_file, 0}, {effect_art_config, 0}, {effect_art_temporary, 0}, 68157440, {effect_art_table, 0}, 1u, {effect_art_loaded, 0}, 3u, {effect_art_frames, 0}, 33000u, {effect_art_frames, 24}, 7u, {effect_art_frames, 48}, 9u, 1u, 1u, {effect_art_pixels, 0}, 1u, 1u, {effect_art_pixels, 2}, 1u, 1u, {effect_art_pixels, 4}, 0u, {effect_art_game, 0}, {effect_art_archive, 0}, 0, 37, 0, 18},
    {{effect_art_file, 0}, {effect_art_config, 0}, {effect_art_temporary, 0}, 68157439, {effect_art_table, 0}, 1u, {effect_art_loaded, 0}, 3u, {effect_art_frames, 0}, 33000u, {effect_art_frames, 24}, 7u, {effect_art_frames, 48}, 9u, 1u, 1u, {effect_art_pixels, 0}, 1u, 1u, {effect_art_pixels, 2}, 1u, 1u, {effect_art_pixels, 4}, 0u, {effect_art_game, 0}, {effect_art_archive, 0}, 37, 25, 18, 15},
    {{effect_art_file, 0}, {effect_art_config, 0}, {effect_art_temporary, 0}, 67108864, {effect_art_table, 0}, 1u, {effect_art_loaded, 0}, 2u, {effect_art_frames, 0}, 33000u, {effect_art_frames, 24}, 7u, {effect_art_frames, 48}, 9u, 1u, 1u, {effect_art_pixels, 0}, 1u, 1u, {effect_art_pixels, 2}, 1u, 1u, {effect_art_pixels, 4}, 0u, {effect_art_game, 0}, {effect_art_archive, 0}, 62, 13, 33, 12},
    {{effect_art_file, 0}, {effect_art_config, 0}, {effect_art_temporary, 0}, 134217728, {effect_art_table, 0}, 1u, {effect_art_loaded, 0}, 2u, {effect_art_frames, 0}, 33000u, {effect_art_frames, 24}, 7u, {effect_art_frames, 48}, 9u, 1u, 1u, {effect_art_pixels, 0}, 1u, 1u, {effect_art_pixels, 2}, 1u, 1u, {effect_art_pixels, 4}, 0u, {effect_art_game, 0}, {effect_art_archive, 0}, 75, 25, 45, 15},
    {{effect_art_file, 0}, {effect_art_config, 0}, {effect_art_temporary, 0}, -1, {effect_art_table, 0}, 1u, {effect_art_loaded, 0}, 1u, {effect_art_frames, 0}, 33000u, {effect_art_frames, 24}, 7u, {effect_art_frames, 48}, 9u, 1u, 1u, {effect_art_pixels, 0}, 1u, 1u, {effect_art_pixels, 2}, 1u, 1u, {effect_art_pixels, 4}, 0u, {effect_art_game, 0}, {effect_art_archive, 0}, 100, 13, 60, 12},
    {{effect_art_file, 0}, {effect_art_config, 0}, {effect_art_temporary, 0}, 0, {effect_art_table, 0}, 1u, {effect_art_loaded, 0}, 1u, {effect_art_frames, 0}, 33000u, {effect_art_frames, 24}, 7u, {effect_art_frames, 48}, 9u, 1u, 1u, {effect_art_pixels, 0}, 1u, 1u, {effect_art_pixels, 2}, 1u, 1u, {effect_art_pixels, 4}, 0u, {effect_art_game, 0}, {effect_art_archive, 0}, 113, 13, 72, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EffectArtChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EffectArtChange effect_art_changes[] = {
    {effect_art_sequence, 0, 0x03},
    {effect_art_sequence, 40, 0x40},
    {effect_art_sequence, 41, 0x96},
    {effect_art_sequence, 42, 0x01},
    {effect_art_sequence, 43, 0x38},
    {effect_art_sequence, 44, 0xe8},
    {effect_art_sequence, 45, 0x80},
    {effect_art_sequence, 48, 0x58},
    {effect_art_sequence, 49, 0x96},
    {effect_art_sequence, 50, 0x01},
    {effect_art_sequence, 51, 0x38},
    {effect_art_sequence, 52, 0x07},
    {effect_art_sequence, 56, 0x70},
    {effect_art_sequence, 57, 0x96},
    {effect_art_sequence, 58, 0x01},
    {effect_art_sequence, 59, 0x38},
    {effect_art_sequence, 60, 0x09},
    {effect_art_sequence, 64, 0x01},
    {effect_art_sequence, 66, 0x01},
    {effect_art_sequence, 73, 0x05},
    {effect_art_sequence, 77, 0x94},
    {effect_art_sequence, 78, 0x01},
    {effect_art_sequence, 79, 0x38},
    {effect_art_sequence, 88, 0x01},
    {effect_art_sequence, 90, 0x01},
    {effect_art_sequence, 97, 0x05},
    {effect_art_sequence, 100, 0x11},
    {effect_art_sequence, 101, 0x94},
    {effect_art_sequence, 102, 0x01},
    {effect_art_sequence, 103, 0x38},
    {effect_art_sequence, 112, 0x01},
    {effect_art_sequence, 114, 0x01},
    {effect_art_sequence, 121, 0x05},
    {effect_art_sequence, 124, 0x22},
    {effect_art_sequence, 125, 0x94},
    {effect_art_sequence, 126, 0x01},
    {effect_art_sequence, 127, 0x38},
    {effect_art_sequence, 0, 0x02},
    {effect_art_sequence, 40, 0x38},
    {effect_art_sequence, 41, 0x96},
    {effect_art_sequence, 42, 0x01},
    {effect_art_sequence, 43, 0x38},
    {effect_art_sequence, 44, 0xd0},
    {effect_art_sequence, 45, 0x01},
    {effect_art_sequence, 48, 0x50},
    {effect_art_sequence, 49, 0x96},
    {effect_art_sequence, 50, 0x01},
    {effect_art_sequence, 51, 0x38},
    {effect_art_sequence, 52, 0x12},
    {effect_art_sequence, 56, 0x01},
    {effect_art_sequence, 58, 0x01},
    {effect_art_sequence, 65, 0x05},
    {effect_art_sequence, 69, 0x94},
    {effect_art_sequence, 70, 0x01},
    {effect_art_sequence, 71, 0x38},
    {effect_art_sequence, 80, 0x01},
    {effect_art_sequence, 82, 0x01},
    {effect_art_sequence, 89, 0x05},
    {effect_art_sequence, 92, 0x11},
    {effect_art_sequence, 93, 0x94},
    {effect_art_sequence, 94, 0x01},
    {effect_art_sequence, 95, 0x38},
    {effect_art_sequence, 0, 0x01},
    {effect_art_sequence, 40, 0x30},
    {effect_art_sequence, 41, 0x96},
    {effect_art_sequence, 42, 0x01},
    {effect_art_sequence, 43, 0x38},
    {effect_art_sequence, 44, 0xd0},
    {effect_art_sequence, 45, 0x01},
    {effect_art_sequence, 48, 0x01},
    {effect_art_sequence, 50, 0x01},
    {effect_art_sequence, 57, 0x04},
    {effect_art_sequence, 61, 0x94},
    {effect_art_sequence, 62, 0x01},
    {effect_art_sequence, 63, 0x38},
    {effect_art_sequence, 0, 0x02},
    {effect_art_sequence, 40, 0x38},
    {effect_art_sequence, 41, 0x96},
    {effect_art_sequence, 42, 0x01},
    {effect_art_sequence, 43, 0x38},
    {effect_art_sequence, 44, 0xe8},
    {effect_art_sequence, 45, 0x80},
    {effect_art_sequence, 48, 0x50},
    {effect_art_sequence, 49, 0x96},
    {effect_art_sequence, 50, 0x01},
    {effect_art_sequence, 51, 0x38},
    {effect_art_sequence, 52, 0x07},
    {effect_art_sequence, 56, 0x01},
    {effect_art_sequence, 58, 0x01},
    {effect_art_sequence, 65, 0x04},
    {effect_art_sequence, 69, 0x94},
    {effect_art_sequence, 70, 0x01},
    {effect_art_sequence, 71, 0x38},
    {effect_art_sequence, 80, 0x01},
    {effect_art_sequence, 82, 0x01},
    {effect_art_sequence, 89, 0x04},
    {effect_art_sequence, 92, 0x11},
    {effect_art_sequence, 93, 0x94},
    {effect_art_sequence, 94, 0x01},
    {effect_art_sequence, 95, 0x38},
    {effect_art_sequence, 0, 0x01},
    {effect_art_sequence, 40, 0x30},
    {effect_art_sequence, 41, 0x96},
    {effect_art_sequence, 42, 0x01},
    {effect_art_sequence, 43, 0x38},
    {effect_art_sequence, 44, 0xd0},
    {effect_art_sequence, 45, 0x01},
    {effect_art_sequence, 48, 0x01},
    {effect_art_sequence, 50, 0x01},
    {effect_art_sequence, 57, 0x05},
    {effect_art_sequence, 61, 0x94},
    {effect_art_sequence, 62, 0x01},
    {effect_art_sequence, 63, 0x38},
    {effect_art_sequence, 0, 0x01},
    {effect_art_sequence, 40, 0x30},
    {effect_art_sequence, 41, 0x96},
    {effect_art_sequence, 42, 0x01},
    {effect_art_sequence, 43, 0x38},
    {effect_art_sequence, 44, 0xd0},
    {effect_art_sequence, 45, 0x01},
    {effect_art_sequence, 48, 0x01},
    {effect_art_sequence, 50, 0x01},
    {effect_art_sequence, 57, 0x04},
    {effect_art_sequence, 61, 0x94},
    {effect_art_sequence, 62, 0x01},
    {effect_art_sequence, 63, 0x38},
};
enum EffectArtCalled : uint8_t { effect_art_calls_hold, effect_art_calls_renderer, effect_art_calls_supports, effect_art_calls_open, effect_art_calls_size, effect_art_calls_texture, effect_art_calls_surface, effect_art_calls_allocate, effect_art_calls_free, effect_art_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EffectArtCall {
    EffectArtCalled called{};
    uint8_t argument_count{};
    EffectArtRef arguments[7]{};
    EffectArtRef result{};
};
inline constexpr EffectArtCall effect_art_calls[] = {
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_renderer, 0, {}, {effect_art_device, 0}},
    {effect_art_calls_supports, 2, {{effect_art_device, 0}, {-1, 4}}, {-1, 0}},
    {effect_art_calls_open, 3, {{effect_art_game, 95376}, {-2, 0}, {-3, 0}}, {effect_art_source, 0}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 0}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 17}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 2}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 34}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 3}},
    {effect_art_calls_allocate, 1, {{-1, 16}}, {effect_art_archive, 0}},
    {effect_art_calls_allocate, 1, {{-1, 136}}, {effect_art_sequence, 0}},
    {effect_art_calls_free, 1, {{effect_art_source, 0}}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_release, 0, {}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_renderer, 0, {}, {effect_art_device, 0}},
    {effect_art_calls_supports, 2, {{effect_art_device, 0}, {-1, 4}}, {-1, 0}},
    {effect_art_calls_open, 3, {{effect_art_game, 95376}, {-2, 0}, {-3, 0}}, {effect_art_source, 0}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 0}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 17}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 2}},
    {effect_art_calls_allocate, 1, {{-1, 16}}, {effect_art_archive, 0}},
    {effect_art_calls_allocate, 1, {{-1, 104}}, {effect_art_sequence, 0}},
    {effect_art_calls_free, 1, {{effect_art_source, 0}}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_release, 0, {}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_renderer, 0, {}, {effect_art_device, 0}},
    {effect_art_calls_supports, 2, {{effect_art_device, 0}, {-1, 4}}, {-1, 1}},
    {effect_art_calls_open, 3, {{effect_art_game, 95376}, {-2, 0}, {-3, 0}}, {effect_art_source, 0}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 0}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 3}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {effect_art_calls_allocate, 1, {{-1, 16}}, {effect_art_archive, 0}},
    {effect_art_calls_allocate, 1, {{-1, 72}}, {effect_art_sequence, 0}},
    {effect_art_calls_free, 1, {{effect_art_source, 0}}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_release, 0, {}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_renderer, 0, {}, {effect_art_device, 0}},
    {effect_art_calls_supports, 2, {{effect_art_device, 0}, {-1, 4}}, {-1, 1}},
    {effect_art_calls_open, 3, {{effect_art_game, 95376}, {-2, 0}, {-3, 0}}, {effect_art_source, 0}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 0}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 3}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 17}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 3}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 2}},
    {effect_art_calls_allocate, 1, {{-1, 16}}, {effect_art_archive, 0}},
    {effect_art_calls_allocate, 1, {{-1, 104}}, {effect_art_sequence, 0}},
    {effect_art_calls_free, 1, {{effect_art_source, 0}}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_release, 0, {}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_renderer, 0, {}, {effect_art_device, 0}},
    {effect_art_calls_supports, 2, {{effect_art_device, 0}, {-1, 4}}, {-1, 0}},
    {effect_art_calls_open, 3, {{effect_art_game, 95376}, {-2, 0}, {-3, 0}}, {effect_art_source, 0}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 0}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {effect_art_calls_allocate, 1, {{-1, 16}}, {effect_art_archive, 0}},
    {effect_art_calls_allocate, 1, {{-1, 72}}, {effect_art_sequence, 0}},
    {effect_art_calls_free, 1, {{effect_art_source, 0}}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_release, 0, {}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_renderer, 0, {}, {effect_art_device, 0}},
    {effect_art_calls_supports, 2, {{effect_art_device, 0}, {-1, 4}}, {-1, 1}},
    {effect_art_calls_open, 3, {{effect_art_game, 95376}, {-2, 0}, {-3, 0}}, {effect_art_source, 0}},
    {effect_art_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {effect_art_calls_texture, 1, {{-1, 17}}, {effect_art_textures, 0}},
    {effect_art_calls_surface, 7, {{effect_art_device, 0}, {-1, 3}, {-1, 1}, {-1, 1}, {effect_art_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {effect_art_calls_allocate, 1, {{-1, 16}}, {effect_art_archive, 0}},
    {effect_art_calls_allocate, 1, {{-1, 72}}, {effect_art_sequence, 0}},
    {effect_art_calls_free, 1, {{effect_art_source, 0}}, {-1, 0}},
    {effect_art_calls_hold, 0, {}, {-1, 0}},
    {effect_art_calls_release, 0, {}, {-1, 0}},
};
// End of reference cases sgpmwhsjtr.
// Reference cases, generated: set nhvgpqppsy, 4 cases. Do not edit by hand.
enum PaletteArtBuffer : int8_t { palette_art_game, palette_art_name, palette_art_archive, palette_art_table, palette_art_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PaletteArtRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PaletteArtCase {
    PaletteArtRef file{};
    uint32_t palette{};
    uint16_t archive_used{};
    PaletteArtRef archive_binding{};
    uint32_t table_handle{};
    PaletteArtRef world{};
    PaletteArtRef result{};
    /// Index into palette_art_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into palette_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PaletteArtCase palette_art_cases[] = {
    {{palette_art_name, 0}, 111u, 0u, {-1, 0}, 0u, {palette_art_game, 0}, {palette_art_archive, 0}, 0, 11, 0, 4},
    {{palette_art_name, 0}, 23u, 1u, {palette_art_table, 0}, 75u, {palette_art_game, 0}, {palette_art_archive, 0}, 11, 0, 4, 1},
    {{palette_art_name, 0}, 0u, 0u, {-1, 0}, 0u, {palette_art_game, 0}, {palette_art_archive, 0}, 11, 10, 5, 4},
    {{palette_art_name, 0}, 9u, 0u, {-1, 0}, 0u, {palette_art_game, 0}, {-1, 0}, 21, 0, 9, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PaletteArtChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PaletteArtChange palette_art_changes[] = {
    {palette_art_archive, 6, 0x01},
    {palette_art_archive, 9, 0x13},
    {palette_art_archive, 11, 0x38},
    {palette_art_table, 0, 0x6f},
    {palette_art_table, 4, 0x38},
    {palette_art_table, 5, 0x38},
    {palette_art_table, 8, 0x18},
    {palette_art_table, 9, 0x14},
    {palette_art_table, 11, 0x38},
    {palette_art_table, 13, 0x14},
    {palette_art_table, 15, 0x38},
    {palette_art_archive, 6, 0x01},
    {palette_art_archive, 9, 0x13},
    {palette_art_archive, 11, 0x38},
    {palette_art_table, 4, 0x38},
    {palette_art_table, 5, 0x38},
    {palette_art_table, 8, 0x18},
    {palette_art_table, 9, 0x14},
    {palette_art_table, 11, 0x38},
    {palette_art_table, 13, 0x14},
    {palette_art_table, 15, 0x38},
};
enum PaletteArtCalled : uint8_t { palette_art_calls_open, palette_art_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PaletteArtCall {
    PaletteArtCalled called{};
    uint8_t argument_count{};
    PaletteArtRef arguments[3]{};
    PaletteArtRef result{};
};
inline constexpr PaletteArtCall palette_art_calls[] = {
    {palette_art_calls_open, 3, {{-1, 939623552}, {palette_art_name, 0}, {-3, 0}}, {palette_art_archive, 0}},
    {palette_art_calls_allocate, 1, {{-1, 24}}, {palette_art_table, 0}},
    {palette_art_calls_allocate, 1, {{-1, 24}}, {palette_art_nodes, 0}},
    {palette_art_calls_allocate, 1, {{-1, 24}}, {palette_art_nodes, 24}},
    {palette_art_calls_open, 3, {{-1, 939623552}, {palette_art_name, 0}, {-3, 0}}, {palette_art_archive, 0}},
    {palette_art_calls_open, 3, {{-1, 939623552}, {palette_art_name, 0}, {-3, 0}}, {palette_art_archive, 0}},
    {palette_art_calls_allocate, 1, {{-1, 24}}, {palette_art_table, 0}},
    {palette_art_calls_allocate, 1, {{-1, 24}}, {palette_art_nodes, 0}},
    {palette_art_calls_allocate, 1, {{-1, 24}}, {palette_art_nodes, 24}},
    {palette_art_calls_open, 3, {{-1, 939623552}, {palette_art_name, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases nhvgpqppsy.
// Reference cases, generated: set ksnnmzsysg, 6 cases. Do not edit by hand.
enum PictureFindBuffer : int8_t { picture_find_archive, picture_find_key, picture_find_sequences };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PictureFindRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PictureFindCase {
    PictureFindRef file{};
    PictureFindRef name{};
    uint16_t archive_count{};
    uint16_t archive_palette{};
    uint32_t archive_binding{};
    PictureFindRef archive_links[2]{};
    uint8_t key_letters[10]{};
    PictureFindRef result{};
    /// Index into picture_find_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PictureFindCase picture_find_cases[] = {
    {{picture_find_archive, 0}, {picture_find_key, 0}, 2u, 0u, 111u, {{picture_find_sequences, 0}, {picture_find_sequences, 40}}, {115u, 109u, 111u, 107u, 101u, 0u, 0u, 0u, 0u, 0u}, {picture_find_sequences, 0}, 0, 0},
    {{picture_find_archive, 0}, {picture_find_key, 0}, 2u, 0u, 111u, {{picture_find_sequences, 0}, {picture_find_sequences, 40}}, {102u, 105u, 114u, 101u, 0u, 0u, 0u, 0u, 0u, 0u}, {picture_find_sequences, 40}, 0, 0},
    {{picture_find_archive, 0}, {picture_find_key, 0}, 1u, 0u, 111u, {{picture_find_sequences, 0}, {picture_find_sequences, 40}}, {102u, 105u, 114u, 101u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, 0, 0},
    {{picture_find_archive, 0}, {picture_find_key, 0}, 2u, 0u, 111u, {{picture_find_sequences, 0}, {picture_find_sequences, 40}}, {117u, 110u, 107u, 110u, 111u, 119u, 110u, 0u, 0u, 0u}, {-1, 0}, 0, 0},
    {{picture_find_archive, 0}, {picture_find_key, 0}, 2u, 1u, 111u, {{picture_find_sequences, 0}, {picture_find_sequences, 40}}, {70u, 73u, 82u, 69u, 0u, 0u, 0u, 0u, 0u, 0u}, {picture_find_sequences, 40}, 0, 1},
    {{picture_find_archive, 0}, {picture_find_key, 0}, 2u, 1u, 111u, {{picture_find_sequences, 0}, {picture_find_sequences, 40}}, {115u, 77u, 111u, 75u, 101u, 0u, 0u, 0u, 0u, 0u}, {picture_find_sequences, 0}, 1, 1},
};
enum PictureFindCalled : uint8_t { picture_find_calls_prepare };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PictureFindCall {
    PictureFindCalled called{};
    uint8_t argument_count{};
    PictureFindRef arguments[2]{};
    PictureFindRef result{};
};
inline constexpr PictureFindCall picture_find_calls[] = {
    {picture_find_calls_prepare, 2, {{picture_find_sequences, 40}, {-1, 111}}, {-1, 0}},
    {picture_find_calls_prepare, 2, {{picture_find_sequences, 0}, {-1, 111}}, {-1, 0}},
};
// End of reference cases ksnnmzsysg.
// clang-format on

using Bytes = std::vector<uint8_t>;

/// Adds a single file to the mounted test data.
void add(oa::MutatorLayerSpec& layer, std::string path, Bytes bytes) {
    auto& entry = layer.entries.emplace_back();
    entry.owner = "pictures";
    entry.kind = oa::MutatorSourceKind::contents;
    entry.path = std::move(path);
    entry.contents = std::make_shared<const Bytes>(std::move(bytes));
}

/// Builds one-pixel frames whose low bytes distinguish alternate pictures.
Bytes picture(
    uint8_t format,
    uint16_t sequence_count = 1,
    uint16_t frame_count = 1,
    std::array<uint16_t, 3> durations = {1, 1, 1}
) {
    Bytes bytes(512);
    store_le32(bytes.data(), 0x10100);
    store_le32(bytes.data() + 4, sequence_count);
    for (uint16_t i = 0; i < sequence_count; ++i) {
        const uint32_t offset = 20u + 200u * i;
        store_le32(bytes.data() + 12 + 4 * i, offset);
        auto* header = bytes.data() + offset;
        store_le16(header, frame_count);
        store_le16(header + 2, 0x5555);
        std::memcpy(header + 8, i == 0 ? "Smoke" : "Fire", i == 0 ? 6u : 5u);
        for (uint16_t j = 0; j < frame_count; ++j) {
            const uint32_t frame = offset + 64u + 24u * j;
            const uint32_t pixels = offset + 144u + 2u * j;
            store_le32(header + 40 + 8 * j, frame);
            store_le16(header + 44 + 8 * j, durations[j]);
            store_le16(bytes.data() + frame, 1);
            store_le16(bytes.data() + frame + 2, 1);
            bytes[frame + 9] = format;
            store_le32(bytes.data() + frame + 16, pixels);
            bytes[pixels] = static_cast<uint8_t>(1 + 2 * j);
        }
    }
    return bytes;
}

/// Checks the colour suffix, memory threshold and frame durations.
void compare(const EffectArtCase& c) {
    bool alpha = false;
    uint32_t surfaces = 0;
    for (const auto& call : std::span{effect_art_calls}.subspan(c.first_call, c.call_count)) {
        if (call.called == effect_art_calls_supports)
            alpha = call.result.offset != 0;
        if (call.called == effect_art_calls_surface)
            ++surfaces;
    }
    oa::AssetStore store("empty-picture-folder");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    const std::array durations{c.loaded_duration0, c.loaded_duration1, c.loaded_duration2};
    add(layer,
        alpha ? "anims/test_4444.TAF" : "anims/test_1555.TAF",
        picture(alpha ? 4 : 5, c.source_count, c.loaded_frame_count, durations));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
    effects::AnimationCache pictures(alpha, c.config_memory);

    struct Display {
        const oa::formats::gaf::Sequence* sequence{};
        bool mode{};
    } display;

    pictures.bind_display(
        &display, [](void* owner, const oa::formats::gaf::Sequence& loaded, bool argb4444) {
            auto& device = *static_cast<Display*>(owner);
            OA_CHECK(!device.sequence);
            device.sequence = &loaded;
            device.mode = argb4444;
        }
    );
    const auto archive = pictures.open_taf(store, "test");
    OA_CHECK(archive && archive == pictures.open_taf(store, "TEST"));
    const auto* sequence = pictures.sequence(pictures.find(archive, "smoke"));
    OA_CHECK(sequence);
    if (!sequence)
        return;

    std::array<uint8_t, 136> expected{};
    for (const auto& change :
         std::span{effect_art_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == effect_art_sequence);
        expected.at(change.offset) = change.value;
    }
    disk::SequenceHeader header{};
    std::memcpy(&header, expected.data(), sizeof header);
    OA_CHECK(sequence->frames.size() == header.frame_count);
    OA_CHECK(display.sequence == sequence);
    OA_CHECK(display.mode == alpha);
    OA_CHECK(sequence->frames.size() == surfaces);
    auto* entries = expected.data() + sizeof header;
    const auto* records = entries + header.frame_count * sizeof(disk::FrameListItem);
    for (std::size_t i = 0; i < sequence->frames.size() && i < header.frame_count; ++i) {
        disk::FrameListItem item{};
        disk::FrameInfo info{};
        std::memcpy(&item, entries + i * sizeof item, sizeof item);
        std::memcpy(&info, records + i * sizeof info, sizeof info);
        const auto& frame = sequence->frames[i];
        OA_CHECK(frame.width == info.width && frame.height == info.height);
        OA_CHECK(frame.duration == item.duration);
        OA_CHECK(frame.format_byte == info.format);
        OA_CHECK(frame.pixels.size() == 2);
        const std::array<uint8_t, 3> loaded_pixels{1, 3, 5};
        const auto source_index = header.frame_count == c.loaded_frame_count ? i : 2 * i;
        OA_CHECK(frame.pixels.at(0) == loaded_pixels.at(source_index));
    }
}

/// Checks that reopening a picture preserves its original palette.
void compare(const PaletteArtCase& c) {
    oa::AssetStore store("empty-palette-folder");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    const auto& open = palette_art_calls[c.first_call];
    add(layer,
        open.result.buffer == palette_art_archive ? "anims/test.gaf" : "anims/other.gaf",
        picture(0));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
    effects::AnimationCache pictures;
    if (c.archive_used)
        OA_CHECK(pictures.open_gaf(store, "test", c.table_handle));
    const auto archive = pictures.open_gaf(store, "TEST", c.palette);
    OA_CHECK((archive != 0) == (c.result.buffer == palette_art_archive));
    if (!archive)
        return;
    uint32_t expected = c.table_handle;
    for (const auto& change :
         std::span{palette_art_changes}.subspan(c.first_change, c.change_count)) {
        if (change.buffer == palette_art_table && change.offset < sizeof expected)
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    const auto* sequence = pictures.sequence(pictures.find(archive, "Smoke"));
    OA_CHECK(sequence && sequence->frames.at(0).palette_handle == expected);
}

/// Checks name matching and the palette attached to each selected sequence.
void compare(const PictureFindCase& c) {
    oa::AssetStore store("empty-lookup-folder");
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    add(layer,
        c.archive_palette ? "anims/test.gaf" : "anims/test_1555.taf",
        picture(c.archive_palette ? 0 : 5, c.archive_count));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
    effects::AnimationCache pictures;
    const auto archive = c.archive_palette ? pictures.open_gaf(store, "test", c.archive_binding)
                                           : pictures.open_taf(store, "test");
    OA_CHECK(archive);
    const auto found = pictures.find(archive, reinterpret_cast<const char*>(c.key_letters));
    OA_CHECK((found != 0) == (c.result.buffer == picture_find_sequences));
    if (!found)
        return;
    OA_CHECK(found == 1 + c.result.offset / 40);
    for (const auto& call : std::span{picture_find_calls}.subspan(c.first_call, c.call_count)) {
        OA_CHECK(call.arguments[0].offset == c.result.offset);
        const auto* sequence = pictures.sequence(found);
        OA_CHECK(sequence && sequence->frames.at(0).palette_handle == call.arguments[1].offset);
        // Each of its frames is found in it again, and a copy of one is not.
        if (!sequence)
            continue;
        for (const auto& frame : sequence->frames)
            OA_CHECK(pictures.sequence_of(frame) == sequence);
        const auto copy = sequence->frames.at(0);
        OA_CHECK(pictures.sequence_of(copy) == nullptr);
    }
}

/// Creates each input file and its required animations.
void mount_classes(oa::AssetStore& store, const ExplosionLoadCase& c) {
    oa::MutatorLayerSpec layer;
    layer.label = "Match";
    add(layer, "gamedata/explosions/ignored.txt", {'[', ']', '{', '}'});
    add(layer, "gamedata/explosions/nested/ignored.tdf", {'[', ']', '{', '}'});
    unsigned row = 0;
    unsigned choice = 0;
    unsigned files = 0;
    for (unsigned f = 0; f < c.source_files; ++f) {
        std::string text = c.source_classes[f] < 0 ? "" : " ";
        for (int i = 0; i < c.source_classes[f]; ++i) {
            text += "[Class" + std::to_string(row) + "]{";
            for (unsigned j = 0; j < c.source_counts[row]; ++j) {
                const unsigned number = c.source_pictures[choice++];
                if (number >= files) {
                    add(layer, "anims/picture" + std::to_string(number) + "_1555.taf", picture(5));
                    ++files;
                }
                text += "[" + std::to_string(j) + "]{gaf=picture" + std::to_string(number) +
                        ";anim=Smoke;}";
            }
            ++row;
            text += "}";
        }
        add(layer,
            "gamedata/explosions/" + std::to_string(f) + ".tdf",
            Bytes(text.begin(), text.end()));
    }
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
}

/// Checks class and choice order, reused sequences and cleared repeat flags.
void compare(const ExplosionLoadCase& c) {
    oa::AssetStore store("empty-explosions-folder");
    mount_classes(store, c);
    effects::AnimationCache pictures;
    effects::ExplosionClasses classes;
    const auto errors = effects::tdf_load_explosions(store, classes, pictures);
    oa::kingdoms::KingdomsExplosionClass rows[4]{};
    oa_ref32 slots[3][8]{};
    disk::SequenceHeader sequences[8]{};
    for (auto& entry : sequences)
        entry.repeat_flags = 0x5555;
    for (const auto& change :
         std::span{explosion_load_changes}.subspan(c.first_change, c.change_count)) {
        void* dest = nullptr;
        switch (change.buffer) {
        case explosion_load_classes:
            dest = rows;
            break;
        case explosion_load_slots:
            dest = slots;
            break;
        case explosion_load_sequences:
            dest = &sequences[change.offset / 8];
            static_cast<uint8_t*>(dest)[change.offset % 8] = change.value;
            continue;
        default:
            OA_CHECK(false);
            continue;
        }
        static_cast<uint8_t*>(dest)[change.offset] = change.value;
    }
    uint32_t unreadable = 0;
    unsigned grows = 0;
    unsigned lookups = 0;
    for (const auto& call : std::span{explosion_load_calls}.subspan(c.first_call, c.call_count)) {
        if (call.called == explosion_load_calls_error)
            ++unreadable;
        if (call.called == explosion_load_calls_grow) {
            ++grows;
            OA_CHECK(call.arguments[2].offset == 12 * grows);
        }
        if (call.called == explosion_load_calls_find) {
            OA_CHECK(call.arguments[0].offset == c.source_pictures[lookups] + 1);
            ++lookups;
        }
    }
    OA_CHECK(errors == unreadable);
    OA_CHECK(classes.count == c.count_after);
    OA_CHECK(classes.names.size() == grows && classes.sequences.size() == grows);
    unsigned chosen = 0;
    oa_ref32 first_picture = 0;
    for (unsigned i = 0; i < grows && i < static_cast<unsigned>(classes.count); ++i) {
        const auto row = classes.rows[i];
        const oa_ref32 name = row.name;
        const oa_ref32 list = row.sequences;
        OA_CHECK(row.child_count == rows[i].child_count);
        OA_CHECK("Class" + std::to_string(rows[i].name - 20) == classes.names.at(name).get());
        OA_CHECK((rows[i].sequences - rows[0].sequences) == i * 32);
        const auto& links = classes.sequences.at(list);
        for (int32_t j = 0; j < row.child_count && j < rows[i].child_count; ++j) {
            const auto ref = links[static_cast<std::size_t>(j)];
            if (!chosen)
                first_picture = slots[i][j];
            const auto* animation = pictures.sequence(ref);
            OA_CHECK(animation && animation->name == "Smoke");
            OA_CHECK(ref == 1u + c.source_pictures[chosen]);
            OA_CHECK(slots[i][j] - first_picture == (ref - 1) * 8);
            if (animation)
                OA_CHECK(animation->repeat_flags == sequences[ref - 1].repeat_flags);
            ++chosen;
        }
    }
    OA_CHECK(chosen == lookups);
}

/// Loads every installed explosion with each truecolour format.
void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("explosion classes"));
    store.discover(oa::kingdoms_discovery_plan());
    for (const bool alpha : {false, true}) {
        effects::AnimationCache pictures(alpha);
        effects::ExplosionClasses classes;
        OA_CHECK(effects::tdf_load_explosions(store, classes, pictures) == 0);
        OA_CHECK(classes.count == 31);
        OA_CHECK(effects::find_explosion(classes, nullptr) == -1);
        OA_CHECK(effects::find_explosion(classes, "absent class") == -1);
        const int strike = effects::find_explosion(classes, "FLAMESTRIKE");
        OA_CHECK(strike >= 0 && strike == effects::find_explosion(classes, "flamestrike"));
        for (int32_t i = 0; i < classes.count; ++i) {
            const auto row = classes.rows[static_cast<std::size_t>(i)];
            const oa_ref32 name = row.name;
            OA_CHECK(effects::find_explosion(classes, classes.names.at(name).get()) == i);
            const oa_ref32 list = row.sequences;
            const auto& links = classes.sequences.at(list);
            for (int32_t j = 0; j < row.child_count; ++j) {
                const auto* sequence = pictures.sequence(links[static_cast<std::size_t>(j)]);
                OA_CHECK(sequence && !sequence->frames.empty());
                OA_CHECK(sequence && (sequence->repeat_flags & 255) == 0);
            }
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed();
    else {
        for (const auto& c : effect_art_cases)
            compare(c);
        for (const auto& c : palette_art_cases)
            compare(c);
        for (const auto& c : picture_find_cases)
            compare(c);
        for (const auto& c : explosion_load_cases)
            compare(c);
    }
    return oa::test::check_exit_status();
}
