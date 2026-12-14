// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms script loading, table resolution and the initial state of a script machine.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/cob.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>

namespace {

namespace cob = oa::formats::cob;
namespace vm = oa::sim::script_vm;
namespace program_group = oa::kingdoms::sim::script::program;
using oa::base::bytes::load_le32;
using oa::base::bytes::store_le32;

// Reference cases, generated: set hyzvkyxzkg, 6 cases. Do not edit by hand.
enum ScriptLoadBuffer : int8_t {
    script_load_blob,
    script_load_path,
    script_load_root,
    script_load_node
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScriptLoadCase {
    const char* name{};
    ScriptLoadRef filename{};
    uint32_t blob_version{};
    uint32_t blob_sounds{};
    uint32_t blob_pieces{};
    uint32_t blob_statics{};
    ScriptLoadRef tree{};
    uint32_t end_node{};
    uint8_t duplicates{};
    ScriptLoadRef result{};
    /// Index into script_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into script_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScriptLoadCase script_load_cases[] = {
    {"version 6, 0 sounds",
     {script_load_path, 0},
     6u,
     0u,
     2u,
     4u,
     {script_load_root, 0},
     0u,
     0u,
     {script_load_blob, 0},
     0,
     28,
     0,
     2},
    {"version 7, 0 sounds",
     {script_load_path, 0},
     7u,
     0u,
     2u,
     4u,
     {script_load_root, 0},
     0u,
     0u,
     {-1, 0},
     28,
     0,
     2,
     2},
    {"version 4294967295, 0 sounds",
     {script_load_path, 0},
     4294967295u,
     0u,
     2u,
     4u,
     {script_load_root, 0},
     0u,
     0u,
     {script_load_blob, 0},
     28,
     22,
     4,
     2},
    {"version 6, 2 sounds",
     {script_load_path, 0},
     6u,
     2u,
     2u,
     4u,
     {script_load_root, 0},
     0u,
     0u,
     {script_load_blob, 0},
     50,
     32,
     6,
     2},
    {"missing",
     {script_load_path, 0},
     6u,
     0u,
     2u,
     4u,
     {script_load_root, 0},
     0u,
     0u,
     {-1, 0},
     82,
     0,
     8,
     1},
    {"no pieces or statics",
     {script_load_path, 0},
     6u,
     0u,
     0u,
     0u,
     {script_load_root, 0},
     0u,
     0u,
     {script_load_blob, 0},
     82,
     24,
     9,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScriptLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScriptLoadChange script_load_changes[] = {
    {script_load_blob, 25, 0x10},  {script_load_blob, 27, 0x38},  {script_load_blob, 29, 0x10},
    {script_load_blob, 31, 0x38},  {script_load_blob, 33, 0x10},  {script_load_blob, 35, 0x38},
    {script_load_blob, 37, 0x10},  {script_load_blob, 39, 0x38},  {script_load_blob, 41, 0x10},
    {script_load_blob, 43, 0x38},  {script_load_blob, 45, 0x10},  {script_load_blob, 47, 0x38},
    {script_load_blob, 73, 0x10},  {script_load_blob, 75, 0x38},  {script_load_blob, 77, 0x10},
    {script_load_blob, 79, 0x38},  {script_load_blob, 81, 0x10},  {script_load_blob, 83, 0x38},
    {script_load_blob, 85, 0x10},  {script_load_blob, 87, 0x38},  {script_load_blob, 89, 0x10},
    {script_load_blob, 91, 0x38},  {script_load_blob, 93, 0x10},  {script_load_blob, 95, 0x38},
    {script_load_node, 16, 0x91},  {script_load_node, 17, 0x13},  {script_load_node, 18, 0xe9},
    {script_load_node, 19, 0x0b},  {script_load_blob, 25, 0x10},  {script_load_blob, 27, 0x38},
    {script_load_blob, 29, 0x10},  {script_load_blob, 31, 0x38},  {script_load_blob, 33, 0x10},
    {script_load_blob, 35, 0x38},  {script_load_blob, 37, 0x10},  {script_load_blob, 39, 0x38},
    {script_load_blob, 41, 0x10},  {script_load_blob, 43, 0x38},  {script_load_blob, 73, 0x10},
    {script_load_blob, 75, 0x38},  {script_load_blob, 77, 0x10},  {script_load_blob, 79, 0x38},
    {script_load_blob, 81, 0x10},  {script_load_blob, 83, 0x38},  {script_load_blob, 85, 0x10},
    {script_load_blob, 87, 0x38},  {script_load_node, 16, 0x87},  {script_load_node, 17, 0x15},
    {script_load_node, 18, 0xd3},  {script_load_node, 19, 0xf1},  {script_load_blob, 25, 0x10},
    {script_load_blob, 27, 0x38},  {script_load_blob, 29, 0x10},  {script_load_blob, 31, 0x38},
    {script_load_blob, 33, 0x10},  {script_load_blob, 35, 0x38},  {script_load_blob, 37, 0x10},
    {script_load_blob, 39, 0x38},  {script_load_blob, 41, 0x10},  {script_load_blob, 43, 0x38},
    {script_load_blob, 45, 0x10},  {script_load_blob, 47, 0x38},  {script_load_blob, 73, 0x10},
    {script_load_blob, 75, 0x38},  {script_load_blob, 77, 0x10},  {script_load_blob, 79, 0x38},
    {script_load_blob, 81, 0x10},  {script_load_blob, 83, 0x38},  {script_load_blob, 85, 0x10},
    {script_load_blob, 87, 0x38},  {script_load_blob, 89, 0x10},  {script_load_blob, 91, 0x38},
    {script_load_blob, 93, 0x10},  {script_load_blob, 95, 0x38},  {script_load_blob, 101, 0x10},
    {script_load_blob, 103, 0x38}, {script_load_blob, 109, 0x10}, {script_load_blob, 111, 0x38},
    {script_load_node, 16, 0x93},  {script_load_node, 17, 0x11},  {script_load_node, 18, 0xeb},
    {script_load_node, 19, 0x09},  {script_load_blob, 25, 0x10},  {script_load_blob, 27, 0x38},
    {script_load_blob, 29, 0x10},  {script_load_blob, 31, 0x38},  {script_load_blob, 33, 0x10},
    {script_load_blob, 35, 0x38},  {script_load_blob, 37, 0x10},  {script_load_blob, 39, 0x38},
    {script_load_blob, 41, 0x10},  {script_load_blob, 43, 0x38},  {script_load_blob, 45, 0x10},
    {script_load_blob, 47, 0x38},  {script_load_blob, 73, 0x10},  {script_load_blob, 75, 0x38},
    {script_load_blob, 77, 0x10},  {script_load_blob, 79, 0x38},  {script_load_blob, 89, 0x10},
    {script_load_blob, 91, 0x38},  {script_load_blob, 93, 0x10},  {script_load_blob, 95, 0x38},
    {script_load_node, 16, 0x8b},  {script_load_node, 17, 0x15},  {script_load_node, 18, 0xe3},
    {script_load_node, 19, 0x0d},
};

enum ScriptLoadCalled : uint8_t {
    script_load_calls_read,
    script_load_calls_length,
    script_load_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScriptLoadCall {
    ScriptLoadCalled called{};
    uint8_t argument_count{};
    ScriptLoadRef arguments[2]{};
    ScriptLoadRef result{};
};

inline constexpr ScriptLoadCall script_load_calls[] = {
    {script_load_calls_read, 2, {{script_load_path, 0}, {-1, 0}}, {script_load_blob, 0}},
    {script_load_calls_length, 1, {{script_load_path, 0}}, {-1, 160}},
    {script_load_calls_read, 2, {{script_load_path, 0}, {-1, 0}}, {script_load_blob, 0}},
    {script_load_calls_release, 1, {{script_load_blob, 0}}, {-1, 0}},
    {script_load_calls_read, 2, {{script_load_path, 0}, {-1, 0}}, {script_load_blob, 0}},
    {script_load_calls_length, 1, {{script_load_path, 0}}, {-1, 160}},
    {script_load_calls_read, 2, {{script_load_path, 0}, {-1, 0}}, {script_load_blob, 0}},
    {script_load_calls_length, 1, {{script_load_path, 0}}, {-1, 160}},
    {script_load_calls_read, 2, {{script_load_path, 0}, {-1, 0}}, {-1, 0}},
    {script_load_calls_read, 2, {{script_load_path, 0}, {-1, 0}}, {script_load_blob, 0}},
    {script_load_calls_length, 1, {{script_load_path, 0}}, {-1, 160}},
};
// End of reference cases hyzvkyxzkg.

// Reference cases, generated: set vvkyrwhryz, 4 cases. Do not edit by hand.
enum ScriptOwnerBuffer : int8_t { script_owner_machine, script_owner_title, script_owner_copy };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptOwnerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScriptOwnerCase {
    const char* name{};
    ScriptOwnerRef self{};
    ScriptOwnerRef source{};
    uint8_t title_text[12]{};
    ScriptOwnerRef result{};
    /// Index into script_owner_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into script_owner_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScriptOwnerCase script_owner_cases[] = {
    {"busy slots",
     {script_owner_machine, 0},
     {script_owner_title, 0},
     {77u, 97u, 112u, 32u, 83u, 99u, 114u, 105u, 112u, 116u, 0u, 0u},
     {script_owner_machine, 0},
     0,
     64,
     0,
     2},
    {"title length 0",
     {script_owner_machine, 0},
     {script_owner_title, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {script_owner_machine, 0},
     64,
     54,
     2,
     2},
    {"title length 1",
     {script_owner_machine, 0},
     {script_owner_title, 0},
     {88u, 0u, 97u, 102u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {script_owner_machine, 0},
     118,
     55,
     4,
     2},
    {"title length 11",
     {script_owner_machine, 0},
     {script_owner_title, 0},
     {85u, 110u, 105u, 116u, 32u, 115u, 99u, 114u, 105u, 112u, 116u, 0u},
     {script_owner_machine, 0},
     173,
     65,
     6,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScriptOwnerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScriptOwnerChange script_owner_changes[] = {
    {script_owner_machine, 4, 0x25},    {script_owner_machine, 5, 0x00},
    {script_owner_machine, 6, 0x00},    {script_owner_machine, 7, 0x00},
    {script_owner_machine, 8, 0x00},    {script_owner_machine, 9, 0x1c},
    {script_owner_machine, 10, 0x00},   {script_owner_machine, 11, 0x38},
    {script_owner_machine, 12, 0x00},   {script_owner_machine, 13, 0x00},
    {script_owner_machine, 14, 0x00},   {script_owner_machine, 15, 0x00},
    {script_owner_machine, 20, 0x00},   {script_owner_machine, 21, 0x00},
    {script_owner_machine, 22, 0x00},   {script_owner_machine, 23, 0x00},
    {script_owner_machine, 24, 0x00},   {script_owner_machine, 25, 0x00},
    {script_owner_machine, 26, 0x00},   {script_owner_machine, 27, 0x00},
    {script_owner_machine, 32, 0x00},   {script_owner_machine, 35, 0x00},
    {script_owner_machine, 196, 0x00},  {script_owner_machine, 199, 0x00},
    {script_owner_machine, 360, 0x00},  {script_owner_machine, 363, 0x00},
    {script_owner_machine, 524, 0x00},  {script_owner_machine, 527, 0x00},
    {script_owner_machine, 688, 0x00},  {script_owner_machine, 691, 0x00},
    {script_owner_machine, 852, 0x00},  {script_owner_machine, 855, 0x00},
    {script_owner_machine, 1016, 0x00}, {script_owner_machine, 1019, 0x00},
    {script_owner_machine, 1180, 0x00}, {script_owner_machine, 1183, 0x00},
    {script_owner_machine, 1344, 0x00}, {script_owner_machine, 1347, 0x00},
    {script_owner_machine, 1508, 0x00}, {script_owner_machine, 1511, 0x00},
    {script_owner_machine, 1672, 0x00}, {script_owner_machine, 1675, 0x00},
    {script_owner_machine, 1836, 0x00}, {script_owner_machine, 1839, 0x00},
    {script_owner_machine, 2000, 0x00}, {script_owner_machine, 2003, 0x00},
    {script_owner_machine, 2164, 0x00}, {script_owner_machine, 2167, 0x00},
    {script_owner_machine, 2328, 0x00}, {script_owner_machine, 2331, 0x00},
    {script_owner_machine, 2492, 0x00}, {script_owner_machine, 2495, 0x00},
    {script_owner_machine, 2656, 0x00}, {script_owner_copy, 0, 0x4d},
    {script_owner_copy, 1, 0x61},       {script_owner_copy, 2, 0x70},
    {script_owner_copy, 3, 0x20},       {script_owner_copy, 4, 0x53},
    {script_owner_copy, 5, 0x63},       {script_owner_copy, 6, 0x72},
    {script_owner_copy, 7, 0x69},       {script_owner_copy, 8, 0x70},
    {script_owner_copy, 9, 0x74},       {script_owner_copy, 10, 0x00},
    {script_owner_machine, 4, 0x1e},    {script_owner_machine, 5, 0x00},
    {script_owner_machine, 6, 0x00},    {script_owner_machine, 7, 0x00},
    {script_owner_machine, 8, 0x00},    {script_owner_machine, 9, 0x1c},
    {script_owner_machine, 10, 0x00},   {script_owner_machine, 11, 0x38},
    {script_owner_machine, 12, 0x00},   {script_owner_machine, 13, 0x00},
    {script_owner_machine, 14, 0x00},   {script_owner_machine, 15, 0x00},
    {script_owner_machine, 20, 0x00},   {script_owner_machine, 21, 0x00},
    {script_owner_machine, 22, 0x00},   {script_owner_machine, 23, 0x00},
    {script_owner_machine, 24, 0x00},   {script_owner_machine, 25, 0x00},
    {script_owner_machine, 26, 0x00},   {script_owner_machine, 27, 0x00},
    {script_owner_machine, 32, 0x00},   {script_owner_machine, 35, 0x00},
    {script_owner_machine, 196, 0x00},  {script_owner_machine, 199, 0x00},
    {script_owner_machine, 360, 0x00},  {script_owner_machine, 363, 0x00},
    {script_owner_machine, 524, 0x00},  {script_owner_machine, 527, 0x00},
    {script_owner_machine, 688, 0x00},  {script_owner_machine, 691, 0x00},
    {script_owner_machine, 852, 0x00},  {script_owner_machine, 855, 0x00},
    {script_owner_machine, 1016, 0x00}, {script_owner_machine, 1019, 0x00},
    {script_owner_machine, 1180, 0x00}, {script_owner_machine, 1183, 0x00},
    {script_owner_machine, 1344, 0x00}, {script_owner_machine, 1347, 0x00},
    {script_owner_machine, 1508, 0x00}, {script_owner_machine, 1511, 0x00},
    {script_owner_machine, 1672, 0x00}, {script_owner_machine, 1675, 0x00},
    {script_owner_machine, 1836, 0x00}, {script_owner_machine, 1839, 0x00},
    {script_owner_machine, 2000, 0x00}, {script_owner_machine, 2003, 0x00},
    {script_owner_machine, 2164, 0x00}, {script_owner_machine, 2167, 0x00},
    {script_owner_machine, 2328, 0x00}, {script_owner_machine, 2331, 0x00},
    {script_owner_machine, 2492, 0x00}, {script_owner_machine, 2495, 0x00},
    {script_owner_machine, 2656, 0x00}, {script_owner_copy, 0, 0x00},
    {script_owner_machine, 4, 0x11},    {script_owner_machine, 5, 0x00},
    {script_owner_machine, 6, 0x00},    {script_owner_machine, 7, 0x00},
    {script_owner_machine, 8, 0x00},    {script_owner_machine, 9, 0x1c},
    {script_owner_machine, 10, 0x00},   {script_owner_machine, 11, 0x38},
    {script_owner_machine, 12, 0x00},   {script_owner_machine, 13, 0x00},
    {script_owner_machine, 14, 0x00},   {script_owner_machine, 15, 0x00},
    {script_owner_machine, 20, 0x00},   {script_owner_machine, 21, 0x00},
    {script_owner_machine, 22, 0x00},   {script_owner_machine, 23, 0x00},
    {script_owner_machine, 24, 0x00},   {script_owner_machine, 25, 0x00},
    {script_owner_machine, 26, 0x00},   {script_owner_machine, 27, 0x00},
    {script_owner_machine, 32, 0x00},   {script_owner_machine, 35, 0x00},
    {script_owner_machine, 196, 0x00},  {script_owner_machine, 199, 0x00},
    {script_owner_machine, 360, 0x00},  {script_owner_machine, 363, 0x00},
    {script_owner_machine, 524, 0x00},  {script_owner_machine, 527, 0x00},
    {script_owner_machine, 688, 0x00},  {script_owner_machine, 691, 0x00},
    {script_owner_machine, 852, 0x00},  {script_owner_machine, 855, 0x00},
    {script_owner_machine, 1016, 0x00}, {script_owner_machine, 1019, 0x00},
    {script_owner_machine, 1180, 0x00}, {script_owner_machine, 1183, 0x00},
    {script_owner_machine, 1344, 0x00}, {script_owner_machine, 1347, 0x00},
    {script_owner_machine, 1508, 0x00}, {script_owner_machine, 1511, 0x00},
    {script_owner_machine, 1672, 0x00}, {script_owner_machine, 1675, 0x00},
    {script_owner_machine, 1836, 0x00}, {script_owner_machine, 1839, 0x00},
    {script_owner_machine, 2000, 0x00}, {script_owner_machine, 2003, 0x00},
    {script_owner_machine, 2164, 0x00}, {script_owner_machine, 2167, 0x00},
    {script_owner_machine, 2328, 0x00}, {script_owner_machine, 2331, 0x00},
    {script_owner_machine, 2492, 0x00}, {script_owner_machine, 2495, 0x00},
    {script_owner_machine, 2656, 0x00}, {script_owner_copy, 0, 0x58},
    {script_owner_copy, 1, 0x00},       {script_owner_machine, 4, 0x3c},
    {script_owner_machine, 5, 0x00},    {script_owner_machine, 6, 0x00},
    {script_owner_machine, 7, 0x00},    {script_owner_machine, 8, 0x00},
    {script_owner_machine, 9, 0x1c},    {script_owner_machine, 10, 0x00},
    {script_owner_machine, 11, 0x38},   {script_owner_machine, 12, 0x00},
    {script_owner_machine, 13, 0x00},   {script_owner_machine, 14, 0x00},
    {script_owner_machine, 15, 0x00},   {script_owner_machine, 20, 0x00},
    {script_owner_machine, 21, 0x00},   {script_owner_machine, 22, 0x00},
    {script_owner_machine, 23, 0x00},   {script_owner_machine, 24, 0x00},
    {script_owner_machine, 25, 0x00},   {script_owner_machine, 26, 0x00},
    {script_owner_machine, 27, 0x00},   {script_owner_machine, 32, 0x00},
    {script_owner_machine, 35, 0x00},   {script_owner_machine, 196, 0x00},
    {script_owner_machine, 199, 0x00},  {script_owner_machine, 360, 0x00},
    {script_owner_machine, 363, 0x00},  {script_owner_machine, 524, 0x00},
    {script_owner_machine, 527, 0x00},  {script_owner_machine, 688, 0x00},
    {script_owner_machine, 691, 0x00},  {script_owner_machine, 852, 0x00},
    {script_owner_machine, 855, 0x00},  {script_owner_machine, 1016, 0x00},
    {script_owner_machine, 1019, 0x00}, {script_owner_machine, 1180, 0x00},
    {script_owner_machine, 1183, 0x00}, {script_owner_machine, 1344, 0x00},
    {script_owner_machine, 1347, 0x00}, {script_owner_machine, 1508, 0x00},
    {script_owner_machine, 1511, 0x00}, {script_owner_machine, 1672, 0x00},
    {script_owner_machine, 1675, 0x00}, {script_owner_machine, 1836, 0x00},
    {script_owner_machine, 1839, 0x00}, {script_owner_machine, 2000, 0x00},
    {script_owner_machine, 2003, 0x00}, {script_owner_machine, 2164, 0x00},
    {script_owner_machine, 2167, 0x00}, {script_owner_machine, 2328, 0x00},
    {script_owner_machine, 2331, 0x00}, {script_owner_machine, 2492, 0x00},
    {script_owner_machine, 2495, 0x00}, {script_owner_machine, 2656, 0x00},
    {script_owner_copy, 0, 0x55},       {script_owner_copy, 1, 0x6e},
    {script_owner_copy, 2, 0x69},       {script_owner_copy, 3, 0x74},
    {script_owner_copy, 4, 0x20},       {script_owner_copy, 5, 0x73},
    {script_owner_copy, 6, 0x63},       {script_owner_copy, 7, 0x72},
    {script_owner_copy, 8, 0x69},       {script_owner_copy, 9, 0x70},
    {script_owner_copy, 10, 0x74},      {script_owner_copy, 11, 0x00},
};

enum ScriptOwnerCalled : uint8_t { script_owner_calls_allocate, script_owner_calls_rate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScriptOwnerCall {
    ScriptOwnerCalled called{};
    uint8_t argument_count{};
    ScriptOwnerRef arguments[2]{};
    ScriptOwnerRef result{};
};

inline constexpr ScriptOwnerCall script_owner_calls[] = {
    {script_owner_calls_allocate, 2, {{-3, 0}, {-1, 11}}, {script_owner_copy, 0}},
    {script_owner_calls_rate, 0, {}, {-1, 37}},
    {script_owner_calls_allocate, 2, {{-3, 0}, {-1, 1}}, {script_owner_copy, 0}},
    {script_owner_calls_rate, 0, {}, {-1, 30}},
    {script_owner_calls_allocate, 2, {{-3, 0}, {-1, 2}}, {script_owner_copy, 0}},
    {script_owner_calls_rate, 0, {}, {-1, 17}},
    {script_owner_calls_allocate, 2, {{-3, 0}, {-1, 12}}, {script_owner_copy, 0}},
    {script_owner_calls_rate, 0, {}, {-1, 60}},
};
// End of reference cases vvkyrwhryz.

// Reference cases, generated: set gwmwswzsvj, 3 cases. Do not edit by hand.
enum ScriptStorageBuffer : int8_t {
    script_storage_machine,
    script_storage_header,
    script_storage_pieces,
    script_storage_statics
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptStorageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScriptStorageCase {
    const char* name{};
    ScriptStorageRef self{};
    ScriptStorageRef image{};
    ScriptStorageRef machine_program{};
    uint32_t machine_identity{};
    ScriptStorageRef machine_variables{};
    ScriptStorageRef machine_motions{};
    uint32_t header_pieces{};
    uint32_t header_statics{};
    /// Index into script_storage_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into script_storage_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScriptStorageCase script_storage_cases[] = {
    {"two pieces",
     {script_storage_machine, 0},
     {script_storage_header, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     2u,
     4u,
     0,
     48,
     0,
     3},
    {"empty",
     {script_storage_machine, 0},
     {script_storage_header, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     48,
     6,
     3,
     3},
    {"detach",
     {script_storage_machine, 0},
     {-1, 0},
     {script_storage_header, 0},
     199824273u,
     {script_storage_statics, 0},
     {script_storage_pieces, 0},
     0u,
     0u,
     54,
     2,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScriptStorageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScriptStorageChange script_storage_changes[] = {
    {script_storage_machine, 13, 0x11}, {script_storage_machine, 15, 0x38},
    {script_storage_machine, 16, 0x91}, {script_storage_machine, 17, 0x13},
    {script_storage_machine, 18, 0xe9}, {script_storage_machine, 19, 0x0b},
    {script_storage_machine, 21, 0x13}, {script_storage_machine, 23, 0x38},
    {script_storage_machine, 25, 0x12}, {script_storage_machine, 27, 0x38},
    {script_storage_pieces, 0, 0x00},   {script_storage_pieces, 4, 0x00},
    {script_storage_pieces, 8, 0x00},   {script_storage_pieces, 12, 0x00},
    {script_storage_pieces, 16, 0x00},  {script_storage_pieces, 20, 0x00},
    {script_storage_pieces, 24, 0x00},  {script_storage_pieces, 28, 0x00},
    {script_storage_pieces, 32, 0x00},  {script_storage_pieces, 36, 0x00},
    {script_storage_pieces, 40, 0x00},  {script_storage_pieces, 44, 0x00},
    {script_storage_pieces, 48, 0x00},  {script_storage_pieces, 52, 0x00},
    {script_storage_pieces, 56, 0x00},  {script_storage_pieces, 60, 0x00},
    {script_storage_pieces, 64, 0x00},  {script_storage_pieces, 68, 0x00},
    {script_storage_pieces, 72, 0x00},  {script_storage_pieces, 76, 0x00},
    {script_storage_pieces, 80, 0x00},  {script_storage_pieces, 84, 0x00},
    {script_storage_pieces, 88, 0x00},  {script_storage_pieces, 92, 0x00},
    {script_storage_pieces, 96, 0x00},  {script_storage_pieces, 100, 0x00},
    {script_storage_pieces, 104, 0x00}, {script_storage_pieces, 108, 0x00},
    {script_storage_pieces, 112, 0x00}, {script_storage_pieces, 116, 0x00},
    {script_storage_pieces, 120, 0x00}, {script_storage_pieces, 124, 0x00},
    {script_storage_pieces, 128, 0x00}, {script_storage_pieces, 132, 0x00},
    {script_storage_pieces, 136, 0x00}, {script_storage_pieces, 140, 0x00},
    {script_storage_pieces, 144, 0x00}, {script_storage_pieces, 148, 0x00},
    {script_storage_machine, 13, 0x11}, {script_storage_machine, 15, 0x38},
    {script_storage_machine, 16, 0x8b}, {script_storage_machine, 17, 0x15},
    {script_storage_machine, 18, 0xe3}, {script_storage_machine, 19, 0x0d},
    {script_storage_machine, 13, 0x00}, {script_storage_machine, 15, 0x00},
};

enum ScriptStorageCalled : uint8_t { script_storage_calls_identity, script_storage_calls_resize };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScriptStorageCall {
    ScriptStorageCalled called{};
    uint8_t argument_count{};
    ScriptStorageRef arguments[3]{};
    ScriptStorageRef result{};
};

inline constexpr ScriptStorageCall script_storage_calls[] = {
    {script_storage_calls_identity, 1, {{script_storage_header, 0}}, {-1, 199824273}},
    {script_storage_calls_resize, 3, {{-1, 0}, {-3, 0}, {-1, 152}}, {script_storage_pieces, 0}},
    {script_storage_calls_resize, 3, {{-1, 0}, {-3, 0}, {-1, 16}}, {script_storage_statics, 0}},
    {script_storage_calls_identity, 1, {{script_storage_header, 0}}, {-1, 232985995}},
    {script_storage_calls_resize, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {script_storage_calls_resize, 3, {{-1, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gwmwswzsvj.

// Reference cases, generated: set zzpqyxvkvv, 6 cases. Do not edit by hand.
enum ScriptTablesBuffer : int8_t { script_tables_blob };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptTablesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScriptTablesCase {
    const char* name{};
    ScriptTablesRef image{};
    uint32_t blob_version{};
    uint32_t blob_sounds{};
    /// Index into script_tables_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ScriptTablesCase script_tables_cases[] = {
    {"version 4, 0 sounds", {script_tables_blob, 0}, 4u, 0u, 0, 18},
    {"version 5, 0 sounds", {script_tables_blob, 0}, 5u, 0u, 18, 24},
    {"version 6, 0 sounds", {script_tables_blob, 0}, 6u, 0u, 42, 24},
    {"version 4294967295, 0 sounds", {script_tables_blob, 0}, 4294967295u, 0u, 66, 18},
    {"version 6, 2 sounds", {script_tables_blob, 0}, 6u, 2u, 84, 28},
    {"version 4, 1 sound", {script_tables_blob, 0}, 4u, 1u, 112, 20},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScriptTablesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScriptTablesChange script_tables_changes[] = {
    {script_tables_blob, 25, 0x10},  {script_tables_blob, 27, 0x38},
    {script_tables_blob, 29, 0x10},  {script_tables_blob, 31, 0x38},
    {script_tables_blob, 33, 0x10},  {script_tables_blob, 35, 0x38},
    {script_tables_blob, 37, 0x10},  {script_tables_blob, 39, 0x38},
    {script_tables_blob, 41, 0x10},  {script_tables_blob, 43, 0x38},
    {script_tables_blob, 73, 0x10},  {script_tables_blob, 75, 0x38},
    {script_tables_blob, 77, 0x10},  {script_tables_blob, 79, 0x38},
    {script_tables_blob, 81, 0x10},  {script_tables_blob, 83, 0x38},
    {script_tables_blob, 85, 0x10},  {script_tables_blob, 87, 0x38},
    {script_tables_blob, 25, 0x10},  {script_tables_blob, 27, 0x38},
    {script_tables_blob, 29, 0x10},  {script_tables_blob, 31, 0x38},
    {script_tables_blob, 33, 0x10},  {script_tables_blob, 35, 0x38},
    {script_tables_blob, 37, 0x10},  {script_tables_blob, 39, 0x38},
    {script_tables_blob, 41, 0x10},  {script_tables_blob, 43, 0x38},
    {script_tables_blob, 45, 0x10},  {script_tables_blob, 47, 0x38},
    {script_tables_blob, 73, 0x10},  {script_tables_blob, 75, 0x38},
    {script_tables_blob, 77, 0x10},  {script_tables_blob, 79, 0x38},
    {script_tables_blob, 81, 0x10},  {script_tables_blob, 83, 0x38},
    {script_tables_blob, 85, 0x10},  {script_tables_blob, 87, 0x38},
    {script_tables_blob, 89, 0x10},  {script_tables_blob, 91, 0x38},
    {script_tables_blob, 93, 0x10},  {script_tables_blob, 95, 0x38},
    {script_tables_blob, 25, 0x10},  {script_tables_blob, 27, 0x38},
    {script_tables_blob, 29, 0x10},  {script_tables_blob, 31, 0x38},
    {script_tables_blob, 33, 0x10},  {script_tables_blob, 35, 0x38},
    {script_tables_blob, 37, 0x10},  {script_tables_blob, 39, 0x38},
    {script_tables_blob, 41, 0x10},  {script_tables_blob, 43, 0x38},
    {script_tables_blob, 45, 0x10},  {script_tables_blob, 47, 0x38},
    {script_tables_blob, 73, 0x10},  {script_tables_blob, 75, 0x38},
    {script_tables_blob, 77, 0x10},  {script_tables_blob, 79, 0x38},
    {script_tables_blob, 81, 0x10},  {script_tables_blob, 83, 0x38},
    {script_tables_blob, 85, 0x10},  {script_tables_blob, 87, 0x38},
    {script_tables_blob, 89, 0x10},  {script_tables_blob, 91, 0x38},
    {script_tables_blob, 93, 0x10},  {script_tables_blob, 95, 0x38},
    {script_tables_blob, 25, 0x10},  {script_tables_blob, 27, 0x38},
    {script_tables_blob, 29, 0x10},  {script_tables_blob, 31, 0x38},
    {script_tables_blob, 33, 0x10},  {script_tables_blob, 35, 0x38},
    {script_tables_blob, 37, 0x10},  {script_tables_blob, 39, 0x38},
    {script_tables_blob, 41, 0x10},  {script_tables_blob, 43, 0x38},
    {script_tables_blob, 73, 0x10},  {script_tables_blob, 75, 0x38},
    {script_tables_blob, 77, 0x10},  {script_tables_blob, 79, 0x38},
    {script_tables_blob, 81, 0x10},  {script_tables_blob, 83, 0x38},
    {script_tables_blob, 85, 0x10},  {script_tables_blob, 87, 0x38},
    {script_tables_blob, 25, 0x10},  {script_tables_blob, 27, 0x38},
    {script_tables_blob, 29, 0x10},  {script_tables_blob, 31, 0x38},
    {script_tables_blob, 33, 0x10},  {script_tables_blob, 35, 0x38},
    {script_tables_blob, 37, 0x10},  {script_tables_blob, 39, 0x38},
    {script_tables_blob, 41, 0x10},  {script_tables_blob, 43, 0x38},
    {script_tables_blob, 45, 0x10},  {script_tables_blob, 47, 0x38},
    {script_tables_blob, 73, 0x10},  {script_tables_blob, 75, 0x38},
    {script_tables_blob, 77, 0x10},  {script_tables_blob, 79, 0x38},
    {script_tables_blob, 81, 0x10},  {script_tables_blob, 83, 0x38},
    {script_tables_blob, 85, 0x10},  {script_tables_blob, 87, 0x38},
    {script_tables_blob, 89, 0x10},  {script_tables_blob, 91, 0x38},
    {script_tables_blob, 93, 0x10},  {script_tables_blob, 95, 0x38},
    {script_tables_blob, 101, 0x10}, {script_tables_blob, 103, 0x38},
    {script_tables_blob, 109, 0x10}, {script_tables_blob, 111, 0x38},
    {script_tables_blob, 25, 0x10},  {script_tables_blob, 27, 0x38},
    {script_tables_blob, 29, 0x10},  {script_tables_blob, 31, 0x38},
    {script_tables_blob, 33, 0x10},  {script_tables_blob, 35, 0x38},
    {script_tables_blob, 37, 0x10},  {script_tables_blob, 39, 0x38},
    {script_tables_blob, 41, 0x10},  {script_tables_blob, 43, 0x38},
    {script_tables_blob, 73, 0x10},  {script_tables_blob, 75, 0x38},
    {script_tables_blob, 77, 0x10},  {script_tables_blob, 79, 0x38},
    {script_tables_blob, 81, 0x10},  {script_tables_blob, 83, 0x38},
    {script_tables_blob, 85, 0x10},  {script_tables_blob, 87, 0x38},
    {script_tables_blob, 101, 0x10}, {script_tables_blob, 103, 0x38},
};
// End of reference cases zzpqyxvkvv.

/// Selects the rows for a single case from a recorded table.
template <class Row, std::size_t N>
auto changes(const Row (&rows)[N], const auto& test) {
    return std::span(rows).subspan(test.first_change, test.change_count);
}

using Image = std::array<uint8_t, 160>;

/// Builds the same two-script file for each version and sound count.
Image script_image(uint32_t version, uint32_t sounds, uint32_t pieces = 2, uint32_t statics = 4) {
    constexpr uint32_t code_at = 52;
    constexpr uint32_t entries_at = 64;
    constexpr uint32_t script_names_at = 72;
    constexpr uint32_t piece_names_at = 80;
    constexpr uint32_t strings_at = 88;
    constexpr uint32_t pool_at = 96;
    constexpr std::size_t text_at = 112;
    const uint32_t words[] = {
        version,
        2,
        pieces,
        3,
        statics,
        sounds,
        entries_at,
        script_names_at,
        piece_names_at,
        code_at,
        pool_at,
        strings_at,
        2,
        0x10001000U,
        0x10002002U,
        0x10003000U,
        0,
        2,
        112,
        115,
        120,
        125,
        132,
        137,
        31,
        141,
        37,
        146
    };
    Image bytes{};
    for (std::size_t i = 0; i < std::size(words); ++i)
        store_le32(bytes.data() + 4 * i, words[i]);
    constexpr char text[] = "Go\0Stop\0base\0turret\0boom\0hit\0bell\0ring";
    std::memcpy(bytes.data() + text_at, text, sizeof text);
    return bytes;
}

constexpr cob::ParseLimits kingdoms_rules{.rules = cob::Rules::kingdoms};

/// Checks the code, names and indexed strings copied out of the file.
void expect_body(
    const cob::CobProgram& program, bool with_strings, uint32_t pieces = 2, uint32_t statics = 4
) {
    OA_CHECK(program.header.script_count == 2);
    OA_CHECK(program.header.piece_count == pieces);
    OA_CHECK(program.header.static_variable_count == statics);
    OA_CHECK(program.code.size() == 3);
    OA_CHECK(program.code.at(0) == 0x10001000U);
    OA_CHECK(program.code.at(1) == 0x10002002U);
    OA_CHECK(program.code.at(2) == 0x10003000U);
    OA_CHECK(program.entry_points.size() == 2);
    OA_CHECK(program.entry_points.at(0) == 0);
    OA_CHECK(program.entry_points.at(1) == 2);
    OA_CHECK(program.scripts.size() == 2);
    OA_CHECK(program.scripts.at(0).name == "Go");
    OA_CHECK(program.scripts.at(0).entry_word == 0);
    OA_CHECK(program.scripts.at(1).name == "Stop");
    OA_CHECK(program.scripts.at(1).entry_word == 2);
    OA_CHECK(program.piece_names.size() == pieces);
    if (pieces != 0) {
        OA_CHECK(program.piece_names.at(0) == "base");
        OA_CHECK(program.piece_names.at(1) == "turret");
    }
    if (with_strings) {
        OA_CHECK(program.header.string_count == 2);
        OA_CHECK(program.header.string_table_offset == 88);
        OA_CHECK(program.strings.size() == 2);
        OA_CHECK(program.strings.at(0) == "boom");
        OA_CHECK(program.strings.at(1) == "hit");
    } else {
        OA_CHECK(program.header.string_count == 0);
        OA_CHECK(program.header.string_table_offset == 0);
        OA_CHECK(program.strings.empty());
    }
}

/// Compares resolved file offsets and names with the tables in a loaded image.
/// The reader stores relative offsets and owns each string separately.
void check_tables(const cob::CobProgram& program, const Image& loaded) {
    const auto word = [&](std::size_t at) { return load_le32(loaded.data() + at); };
    const auto base = word(24) - 64;
    OA_CHECK(base != 0);
    const auto offset = [&](std::size_t at) { return word(at) - base; };
    const auto text = [&](std::size_t at) {
        const auto start = offset(at);
        OA_CHECK(start < loaded.size());
        if (start >= loaded.size())
            return std::string_view{};
        const auto* first = reinterpret_cast<const char*>(loaded.data() + start);
        const auto* last = first + (loaded.size() - start);
        return std::string_view(first, std::find(first, last, '\0'));
    };
    OA_CHECK(program.header.sound_count == word(20));
    OA_CHECK(program.sounds.size() == word(20));
    for (std::size_t i = 0; i < word(20); ++i) {
        OA_CHECK(program.sounds.at(i).number == word(96 + 8 * i));
        OA_CHECK(program.sounds.at(i).name == text(100 + 8 * i));
    }
    const auto& header = program.header;
    OA_CHECK(header.version_signature == word(0));
    OA_CHECK(header.script_entry_offset == offset(24));
    OA_CHECK(header.script_name_offset_table == offset(28));
    OA_CHECK(header.piece_name_offset_table == offset(32));
    OA_CHECK(header.code_offset == offset(36));
    OA_CHECK(header.name_pool_offset == offset(40));
    const bool strings = word(44) != 88;
    expect_body(program, strings, word(8), word(16));
    if (strings)
        OA_CHECK(header.string_table_offset == offset(44));
    for (std::size_t i = 0; i < 2; ++i) {
        OA_CHECK(program.scripts.at(i).entry_word == word(64 + 4 * i));
        OA_CHECK(program.scripts.at(i).name == text(72 + 4 * i));
        if (i < word(8))
            OA_CHECK(program.piece_names.at(i) == text(80 + 4 * i));
        if (strings)
            OA_CHECK(program.strings.at(i) == text(88 + 4 * i));
    }
}

/// Supplies zero transforms and flags so the saved motion belongs to the machine alone.
struct RestingPieces final : vm::Host {
    int32_t piece_position(uint32_t, uint32_t) const override { return 0; }

    int32_t piece_angle(uint32_t, uint32_t) const override { return 0; }

    uint32_t piece_visible(uint32_t) const override { return 0; }

    uint32_t piece_cached(uint32_t) const override { return 0; }

    uint32_t piece_shaded(uint32_t) const override { return 0; }

    void set_piece_position(uint32_t, uint32_t, int32_t value) override { OA_CHECK(value == 0); }

    void set_piece_angle(uint32_t, uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    void set_piece_visible(uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    void set_piece_cached(uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    void set_piece_shaded(uint32_t, uint32_t value) override { OA_CHECK(value == 0); }

    void emit_sfx(uint32_t, int32_t) override { OA_CHECK(false); }

    void explode(uint32_t, int32_t) override { OA_CHECK(false); }

    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override {
        OA_CHECK(false);
        return 0;
    }

    void set_unit_value(int32_t, int32_t) override { OA_CHECK(false); }

    void attach_unit(int32_t, int32_t, int32_t) override { OA_CHECK(false); }

    void drop_unit(int32_t) override { OA_CHECK(false); }

    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override { OA_CHECK(false); }

    void dont_shadow(uint32_t) override { OA_CHECK(false); }

    uint32_t is_carrying_unit(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }

    uint32_t carrier_unit_id() override {
        OA_CHECK(false);
        return 0;
    }

    uint32_t random_bounded(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }
};

/// Checks the version limit, file identity before table resolution and failure paths.
void check_load(const ScriptLoadCase& test) {
    const auto calls = std::span(script_load_calls).subspan(test.first_call, test.call_count);
    const auto& read = calls.front();
    OA_CHECK(read.called == script_load_calls_read);
    OA_CHECK(read.arguments[0].buffer == test.filename.buffer);
    OA_CHECK(read.arguments[1].offset == 0);
    if (read.result.buffer != script_load_blob) {
        OA_CHECK(calls.size() == 1);
        OA_CHECK(test.result.buffer == -1 && test.result.offset == 0);
        OA_CHECK(test.change_count == 0);
        OA_CHECK(!program_group::cob_load_script_blob({}).ok());
        return;
    }
    auto file =
        script_image(test.blob_version, test.blob_sounds, test.blob_pieces, test.blob_statics);
    const auto parsed = program_group::cob_load_script_blob(file);
    OA_CHECK(calls.size() == 2);
    if (test.result.buffer != script_load_blob) {
        OA_CHECK(test.result.offset == 0);
        OA_CHECK(test.change_count == 0);
        OA_CHECK(calls.back().called == script_load_calls_release);
        OA_CHECK(calls.back().arguments[0].buffer == script_load_blob);
        OA_CHECK(!parsed.ok());
        OA_CHECK(parsed.error.code == oa::base::bytes::DecodeCode::unsupported_version);
        OA_CHECK(parsed.error.offset == 0);
        return;
    }
    OA_CHECK(calls.back().called == script_load_calls_length);
    OA_CHECK(calls.back().arguments[0].buffer == test.filename.buffer);
    OA_CHECK(calls.back().result.offset == 160);
    auto loaded = file;
    std::array<uint8_t, 24> node{};
    for (const auto& row : changes(script_load_changes, test)) {
        if (row.buffer == script_load_node)
            node.at(row.offset) = row.value;
        else {
            OA_CHECK(row.buffer == script_load_blob);
            loaded.at(row.offset) = row.value;
        }
    }
    OA_CHECK(parsed.ok());
    if (!parsed.ok())
        return;
    const auto hash = load_le32(node.data() + 16);
    file.fill(0);
    check_tables(*parsed.value, loaded);
    OA_CHECK(cob::script_identity(*parsed.value) == hash);
    RestingPieces host;
    char storage[5]{};
    auto owner = program_group::cob_init_script_owner("Unit", storage, host, 30, {});
    program_group::cob_alloc_script_state(owner, &*parsed.value);
    OA_CHECK(!owner.machine.program_error());
    OA_CHECK(owner.machine.program().prepared);
    OA_CHECK(owner.machine.program().code.data() == parsed.value->code.data());
    OA_CHECK(owner.machine.program().entry_points.data() == parsed.value->entry_points.data());
    OA_CHECK(owner.machine.program().opcodes[0].word == 0x10009000U);
    const auto saved = owner.machine.export_state();
    OA_CHECK(saved.ok() && saved.state->script_identity_token == hash);
}

/// Checks each initial thread state and measures the clock through a one-second sleep.
void check_owner(const ScriptOwnerCase& test) {
    const auto calls = std::span(script_owner_calls).subspan(test.first_call, test.call_count);
    OA_CHECK(test.result.buffer == test.self.buffer);
    OA_CHECK(calls.size() == 2);
    OA_CHECK(calls.front().called == script_owner_calls_allocate);
    OA_CHECK(calls.front().result.buffer == script_owner_copy);
    OA_CHECK(calls.back().called == script_owner_calls_rate);
    std::array<uint8_t, 12> title{};
    title.fill(0xcc);
    std::array<uint8_t, 2660> expected{};
    expected.fill(0xa5);
    constexpr std::size_t threads_at = 32;
    constexpr std::size_t thread_bytes = 164;
    constexpr std::size_t count_at = 2656;
    for (std::size_t i = 0; i < 16; ++i)
        store_le32(expected.data() + threads_at + thread_bytes * i, 0x02000001);
    store_le32(expected.data() + count_at, 16);
    for (const auto& row : changes(script_owner_changes, test)) {
        if (row.buffer == script_owner_copy)
            title.at(row.offset) = row.value;
        else {
            OA_CHECK(row.buffer == script_owner_machine);
            expected.at(row.offset) = row.value;
        }
    }
    const auto bytes = static_cast<std::size_t>(calls.front().arguments[1].offset);
    RestingPieces host;
    std::array<char, 12> storage{};
    storage.fill(static_cast<char>(0xcc));
    std::array<char, 12> source{};
    std::memcpy(source.data(), test.title_text, source.size());
    auto owner = program_group::cob_init_script_owner(
        source.data(), storage, host, static_cast<int32_t>(calls.back().result.offset), {}
    );
    source.fill('!');
    OA_CHECK(owner.title.size() + 1 == bytes);
    OA_CHECK(owner.title.data() == storage.data());
    OA_CHECK(std::memcmp(storage.data(), title.data(), title.size()) == 0);
    OA_CHECK(owner.title.data()[owner.title.size()] == 0);
    OA_CHECK(load_le32(expected.data() + 8) != 0);
    OA_CHECK(load_le32(expected.data() + 12) == 0);
    OA_CHECK(load_le32(expected.data() + 20) == 0);
    OA_CHECK(load_le32(expected.data() + 24) == 0);
    auto& instance = owner.machine;
    OA_CHECK(instance.program().code.empty());
    OA_CHECK(instance.program().entry_points.empty());
    OA_CHECK(!instance.program_error());
    OA_CHECK(instance.thread_count() == 16);
    OA_CHECK(instance.active_count() == load_le32(expected.data() + count_at));
    for (std::size_t i = 0; i < 16; ++i) {
        const auto* thread = expected.data() + threads_at + thread_bytes * i;
        OA_CHECK(static_cast<uint32_t>(instance.context(i).state) == load_le32(thread));
        OA_CHECK(std::all_of(thread + 4, thread + thread_bytes, [](uint8_t b) {
            return b == 0xa5;
        }));
    }
    cob::CobProgram sleep;
    sleep.code = {0x10021001, 1000, 0x10013000};
    sleep.entry_points = {0};
    program_group::cob_alloc_script_state(owner, &sleep);
    OA_CHECK(std::memcmp(owner.title.data(), title.data(), bytes) == 0);
    OA_CHECK(instance.start(0).ok());
    OA_CHECK(instance.tick(0).ok());
    OA_CHECK(instance.context(0).state == vm::ContextState::sleeping);
    OA_CHECK(instance.context(0).sleep_remaining == vm::as_signed(load_le32(expected.data() + 4)));
}

/// Checks the saved identity, the two allocation sizes and all six motion fields per axis.
void check_storage(const ScriptStorageCase& test) {
    RestingPieces host;
    char storage[5]{};
    auto script = program_group::cob_init_script_owner("Unit", storage, host, 30, {});
    auto& instance = script.machine;
    if (test.image.buffer != script_storage_header) {
        // A detached machine retains even nonzero statics and motion.
        OA_CHECK(test.machine_program.buffer == script_storage_header);
        OA_CHECK(test.machine_variables.buffer == script_storage_statics);
        OA_CHECK(test.machine_motions.buffer == script_storage_pieces);
        OA_CHECK(test.call_count == 0);
        OA_CHECK(test.change_count == 2);
        for (const auto& row : changes(script_storage_changes, test)) {
            OA_CHECK(row.buffer == script_storage_machine);
            OA_CHECK(row.offset >= 12 && row.offset < 16 && row.value == 0);
        }
        auto image = program_group::cob_load_script_blob(script_image(6, 0));
        OA_CHECK(image.ok());
        if (!image.ok())
            return;
        program_group::cob_alloc_script_state(script, &*image.value);
        auto before = instance.export_state();
        OA_CHECK(before.ok());
        if (!before.ok())
            return;
        OA_CHECK(before.state->script_identity_token == test.machine_identity);
        before.state->statics.at(3) = 42;
        before.state->pieces.at(0).axes[1].turn_speed_per_tick = 11;
        before.state->pieces.at(1).axes[0].turn_speed_per_tick = 17;
        before.state->pieces.at(1).axes[2].turn_speed_per_tick = 35;
        OA_CHECK(!instance.import_state(*before.state));
        OA_CHECK(instance.turn_speed(1, 2) == 35);
        const auto revision = instance.turn_revision();
        program_group::cob_alloc_script_state(script, nullptr);
        image.value.reset();
        OA_CHECK(instance.program().code.empty() && instance.program().entry_points.empty());
        OA_CHECK(!instance.start(0).ok());
        OA_CHECK(instance.static_value(3) == 42);
        OA_CHECK(instance.turn_speed(1, 2) == 35);
        OA_CHECK(instance.turn_speeds(1)[2] == 35);
        OA_CHECK(instance.turn_speed(2, 0) == 0);
        OA_CHECK(instance.turn_speed(0, 3) == 0);
        OA_CHECK(instance.turn_speeds(2)[2] == 0);
        OA_CHECK(instance.turn_revision() == revision);
        const auto detached = instance.export_state();
        OA_CHECK(detached.ok() && *detached.state == *before.state);
        // A shorter replacement must not expose a removed piece's previous rates.
        const auto next = program_group::cob_load_script_blob(script_image(6, 2, 1));
        OA_CHECK(next.ok());
        if (!next.ok())
            return;
        program_group::cob_alloc_script_state(script, &*next.value);
        OA_CHECK(instance.turn_revision() != revision);
        OA_CHECK(instance.turn_speed(0, 1) == 0);
        OA_CHECK(instance.turn_speed(1, 2) == 0);
        OA_CHECK(instance.turn_speeds(1)[2] == 0);
        OA_CHECK(instance.static_value(3) == 42);
        const auto rebound = instance.export_state();
        OA_CHECK(
            rebound.ok() &&
            rebound.state->script_identity_token == cob::script_identity(*next.value)
        );
        return;
    }

    const auto calls = std::span(script_storage_calls).subspan(test.first_call, test.call_count);
    OA_CHECK(calls.size() == 3);
    OA_CHECK(calls[0].called == script_storage_calls_identity);
    OA_CHECK(calls[0].arguments[0].buffer == test.image.buffer);
    OA_CHECK(calls[1].called == script_storage_calls_resize);
    OA_CHECK(calls[2].called == script_storage_calls_resize);
    OA_CHECK(calls[1].arguments[0].buffer == test.machine_motions.buffer);
    OA_CHECK(calls[2].arguments[0].buffer == test.machine_variables.buffer);
    std::array<uint8_t, 28> owner{};
    std::array<uint8_t, 156> motions{};
    for (std::size_t i = 0; i < motions.size(); i += 4)
        store_le32(motions.data() + i, 1);
    for (const auto& row : changes(script_storage_changes, test)) {
        if (row.buffer == script_storage_machine)
            owner.at(row.offset) = row.value;
        else {
            OA_CHECK(row.buffer == script_storage_pieces);
            motions.at(row.offset) = row.value;
        }
    }
    OA_CHECK(load_le32(owner.data() + 12) != 0);
    OA_CHECK(
        (load_le32(owner.data() + 24) != 0) == (calls[1].result.buffer == script_storage_pieces)
    );
    OA_CHECK(
        (load_le32(owner.data() + 20) != 0) == (calls[2].result.buffer == script_storage_statics)
    );
    const auto image = program_group::cob_load_script_blob(
        script_image(6, 0, test.header_pieces, test.header_statics)
    );
    OA_CHECK(image.ok());
    if (!image.ok())
        return;
    OA_CHECK(cob::script_identity(*image.value) == calls[0].result.offset);
    program_group::cob_alloc_script_state(script, &*image.value);
    OA_CHECK(!instance.program_error());
    const auto saved = instance.export_state();
    OA_CHECK(saved.ok());
    if (!saved.ok())
        return;
    const auto& state = *saved.state;
    OA_CHECK(state.script_identity_token == load_le32(owner.data() + 16));
    constexpr std::size_t motion_bytes = 76;
    OA_CHECK(
        state.pieces.size() * motion_bytes == static_cast<std::size_t>(calls[1].arguments[2].offset)
    );
    OA_CHECK(state.statics.size() * 4 == static_cast<std::size_t>(calls[2].arguments[2].offset));
    OA_CHECK(!instance.static_value(test.header_statics));
    if (test.header_statics != 0) {
        OA_CHECK(instance.set_static(test.header_statics - 1, 42));
        OA_CHECK(instance.static_value(test.header_statics - 1) == 42);
    }
    for (std::size_t i = 0; i < state.pieces.size(); ++i) {
        const auto* piece = motions.data() + i * motion_bytes;
        OA_CHECK(load_le32(piece) == 0);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const auto& motion = state.pieces[i].axes[axis];
            const auto* first = piece + 4 + axis * 4;
            OA_CHECK(motion.move_target == vm::as_signed(load_le32(first)));
            OA_CHECK(motion.move_speed_per_tick == vm::as_signed(load_le32(first + 12)));
            OA_CHECK(motion.turn_target == load_le32(first + 24));
            OA_CHECK(motion.turn_speed_per_tick == vm::as_signed(load_le32(first + 36)));
            OA_CHECK(motion.spin_target_speed_per_tick == vm::as_signed(load_le32(first + 48)));
            OA_CHECK(motion.spin_acceleration_per_update == vm::as_signed(load_le32(first + 60)));
        }
    }
    OA_CHECK(load_le32(motions.data() + test.header_pieces * motion_bytes) == 1);
}

/// Keeps the sound table inside the file and every name outside the pairs.
void check_sound_bounds() {
    using oa::base::bytes::DecodeCode;
    const auto file = script_image(6, 2);
    const auto refused = [](const auto& parsed, DecodeCode code, std::size_t offset) {
        OA_CHECK(!parsed.ok());
        OA_CHECK(parsed.error.code == code);
        OA_CHECK(parsed.error.offset == offset);
    };
    refused(cob::parse_cob(file), DecodeCode::unsupported_version, 20);
    auto limits = kingdoms_rules;
    OA_CHECK(limits.max_sounds == 65536);
    limits.max_sounds = 2;
    OA_CHECK(cob::parse_cob(file, limits).ok());
    limits.max_sounds = 1;
    refused(cob::parse_cob(file, limits), DecodeCode::limit_exceeded, 20);
    limits = kingdoms_rules;
    limits.max_total_name_bytes = 23;
    refused(cob::parse_cob(file, limits), DecodeCode::limit_exceeded, 108);
    limits.max_total_name_bytes = 31;
    OA_CHECK(cob::parse_cob(file, limits).ok());
    for (const auto pool : {145U, 160U, 161U, 0xffffffffU}) {
        auto bad = file;
        store_le32(bad.data() + 40, pool);
        refused(cob::parse_cob(bad, kingdoms_rules), DecodeCode::out_of_range, 40);
    }
    auto bad = script_image(6, 1);
    store_le32(bad.data() + 100, 103);
    refused(cob::parse_cob(bad, kingdoms_rules), DecodeCode::out_of_range, 100);
    bad = script_image(6, 1);
    store_le32(bad.data() + 44, 92);
    refused(cob::parse_cob(bad, kingdoms_rules), DecodeCode::out_of_range, 44);
    bad = file;
    store_le32(bad.data() + 44, 92);
    refused(cob::parse_cob(bad, kingdoms_rules), DecodeCode::out_of_range, 44);
    for (const auto at : {72U, 80U, 88U, 100U, 108U}) {
        bad = file;
        store_le32(bad.data() + at, 111);
        refused(cob::parse_cob(bad, kingdoms_rules), DecodeCode::out_of_range, at);
    }
    bad = file;
    store_le32(bad.data() + 108, 160);
    refused(cob::parse_cob(bad, kingdoms_rules), DecodeCode::out_of_range, 108);
    bad = file;
    bad.back() = 'x';
    store_le32(bad.data() + 100, 159);
    refused(cob::parse_cob(bad, kingdoms_rules), DecodeCode::out_of_range, 100);

    // An image may end exactly at the end of its pairs, leaving no room for a name.
    Image pairs{};
    store_le32(pairs.data(), 4);
    store_le32(pairs.data() + 20, 2);
    for (const auto at : {24U, 28U, 32U, 36U, 40U})
        store_le32(pairs.data() + at, 144);
    refused(cob::parse_cob(pairs, kingdoms_rules), DecodeCode::out_of_range, 148);
}

/// A refusal must not prevent a later valid image from using a deeper stack.
void check_replacement() {
    RestingPieces host;
    char storage[5]{};
    auto owner = program_group::cob_init_script_owner("Unit", storage, host, 30, {});
    cob::CobProgram image;
    vm::MachineProfile invalid;
    invalid.thread_count = 0;
    vm::Vm refused(host, invalid);
    OA_CHECK(
        refused.program_error() && refused.program_error()->code == vm::ErrorCode::invalid_state
    );
    const uint32_t code[] = {0x10065000};
    const uint32_t entries[] = {0};
    refused.bind_program(vm::Program{code, entries}, 0);
    OA_CHECK(
        refused.program_error() && refused.program_error()->code == vm::ErrorCode::invalid_state
    );
    refused.bind_program(vm::Program{}, 0);
    OA_CHECK(
        refused.program_error() && refused.program_error()->code == vm::ErrorCode::invalid_program
    );
    refused.bind_program(vm::Program{code, entries}, 0);
    OA_CHECK(
        refused.program_error() && refused.program_error()->code == vm::ErrorCode::invalid_state
    );
    program_group::cob_alloc_script_state(owner, &image);
    OA_CHECK(
        owner.machine.program_error() &&
        owner.machine.program_error()->code == vm::ErrorCode::invalid_program
    );
    if (const auto& error = owner.machine.program_error()) {
        OA_CHECK(error->context == 16);
        OA_CHECK(error->pc == 0);
        OA_CHECK(error->opcode == 0);
    }
    image.entry_points = {0};
    for (int i = 0; i < 40; ++i)
        image.code.insert(image.code.end(), {0x10021001, 1000});
    image.code.push_back(0x10013000);
    program_group::cob_alloc_script_state(owner, &image);
    OA_CHECK(!owner.machine.program_error());
    OA_CHECK(owner.machine.stack_slots() == 44);
    OA_CHECK(owner.machine.start(0).ok());
    OA_CHECK(owner.machine.tick(0).ok());
    OA_CHECK(owner.machine.context(0).state == vm::ContextState::sleeping);
}

} // namespace

#ifndef _WIN32
/// Supplies room for the letters but none for the terminator.
void exhaust_owner_title() {
    RestingPieces host;
    char storage[4]{};
    (void)program_group::cob_init_script_owner("Unit", storage, host, 30, {});
}
#endif

/// Checks script setup and loading with the Kingdoms machine and file rules.
void check_program() {
    const auto pending = oa::kingdoms::sim::script::not_implemented_routines();
    OA_CHECK(program_group::not_implemented_routines().empty());
    for (const auto* name :
         {"cob_init_script_owner",
          "cob_alloc_script_state",
          "cob_load_script_blob",
          "cob_rebase_script_tables"})
        OA_CHECK(std::ranges::find(pending, name) == pending.end());
    for (const auto& test : script_owner_cases)
        check_owner(test);
    for (const auto& test : script_storage_cases)
        check_storage(test);
    for (const auto& test : script_load_cases)
        check_load(test);
    for (const auto& test : script_tables_cases) {
        const auto file = script_image(test.blob_version, test.blob_sounds);
        auto loaded = file;
        for (const auto& row : changes(script_tables_changes, test)) {
            OA_CHECK(row.buffer == test.image.buffer);
            loaded.at(row.offset) = row.value;
        }
        const auto parsed = cob::parse_cob(file, kingdoms_rules);
        OA_CHECK(parsed.ok());
        if (parsed.ok())
            check_tables(*parsed.value, loaded);
    }

    check_sound_bounds();
    check_replacement();
    OA_CHECK(cob::version_kingdoms == 6);
    OA_CHECK(cob::version_ta == 4);
    OA_CHECK(cob::ParseLimits{}.rules == cob::Rules::total_annihilation);
    for (const auto version : {6U, 7U}) {
        const auto other = cob::parse_cob(script_image(version, 0));
        OA_CHECK(other.ok());
        if (other.ok()) {
            OA_CHECK(other.value->header.version_signature == version);
            expect_body(*other.value, false);
        }
    }
}
