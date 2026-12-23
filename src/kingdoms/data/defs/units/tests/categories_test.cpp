// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms::data::defs_units;

// clang-format off
// Reference cases, generated: set xptsqnvtxm, 4 cases. Do not edit by hand.
enum ProfileMaskBuffer : int8_t { profile_mask_mask, profile_mask_text, profile_mask_single, profile_mask_group };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProfileMaskRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ProfileMaskCase {
    const char* name{};
    ProfileMaskRef mask_ref{};
    ProfileMaskRef text_ref{};
    ProfileMaskRef single_ref{};
    uint32_t mask_bits[16]{};
    uint8_t text_key[4]{};
    uint32_t single_flag{};
    uint32_t group_words[16]{};
    /// Index into profile_mask_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into profile_mask_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ProfileMaskCase profile_mask_cases[] = {
    {"first", {profile_mask_mask, 0}, {profile_mask_text, 0}, {profile_mask_single, 0}, {4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u}, {65u, 0u, 0u, 0u}, 7u, {1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u}, 0, 2, 0, 1},
    {"high", {profile_mask_mask, 0}, {profile_mask_text, 0}, {profile_mask_single, 0}, {4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u}, {65u, 0u, 0u, 0u}, 7u, {1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u}, 2, 2, 1, 1},
    {"group", {profile_mask_mask, 0}, {profile_mask_text, 0}, {profile_mask_single, 0}, {4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u}, {65u, 0u, 0u, 0u}, 7u, {1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u}, 4, 16, 2, 2},
    {"word", {profile_mask_mask, 0}, {profile_mask_text, 0}, {profile_mask_single, 0}, {4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u}, {65u, 0u, 0u, 0u}, 7u, {1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u}, 20, 2, 4, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProfileMaskChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ProfileMaskChange profile_mask_changes[] = {
    {profile_mask_mask, 0, 0x06},
    {profile_mask_single, 0, 0x01},
    {profile_mask_mask, 63, 0x80},
    {profile_mask_single, 0, 0x01},
    {profile_mask_mask, 0, 0x05},
    {profile_mask_mask, 4, 0x06},
    {profile_mask_mask, 12, 0x0c},
    {profile_mask_mask, 16, 0x14},
    {profile_mask_mask, 20, 0x24},
    {profile_mask_mask, 24, 0x44},
    {profile_mask_mask, 28, 0x84},
    {profile_mask_mask, 33, 0x01},
    {profile_mask_mask, 37, 0x02},
    {profile_mask_mask, 41, 0x04},
    {profile_mask_mask, 45, 0x08},
    {profile_mask_mask, 49, 0x10},
    {profile_mask_mask, 53, 0x20},
    {profile_mask_mask, 57, 0x40},
    {profile_mask_mask, 61, 0x80},
    {profile_mask_single, 0, 0x00},
    {profile_mask_mask, 4, 0x05},
    {profile_mask_single, 0, 0x01},
};
enum ProfileMaskCalled : uint8_t { profile_mask_calls_unit, profile_mask_calls_category };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProfileMaskCall {
    ProfileMaskCalled called{};
    uint8_t argument_count{};
    ProfileMaskRef arguments[1]{};
    ProfileMaskRef result{};
};
inline constexpr ProfileMaskCall profile_mask_calls[] = {
    {profile_mask_calls_unit, 1, {{profile_mask_text, 0}}, {-1, 1}},
    {profile_mask_calls_unit, 1, {{profile_mask_text, 0}}, {-1, 511}},
    {profile_mask_calls_unit, 1, {{profile_mask_text, 0}}, {-1, 0}},
    {profile_mask_calls_category, 1, {{profile_mask_text, 0}}, {profile_mask_group, 0}},
    {profile_mask_calls_unit, 1, {{profile_mask_text, 0}}, {-1, 32}},
};
// End of reference cases xptsqnvtxm.

// Reference cases, generated: set wngjzxhxjs, 20 cases. Do not edit by hand.
enum CategoryKeyBuffer : int8_t { category_key_text, category_key_canonical, category_key_operators, category_key_heap, category_key_result_node, category_key_miss, category_key_index, category_key_existing, category_key_new_mask };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CategoryKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CategoryKeyCase {
    CategoryKeyRef name_ref{};
    uint8_t text_chars[16]{};
    uint8_t operators_chars[8]{};
    CategoryKeyRef result_node_mask{};
    CategoryKeyRef index_node{};
    CategoryKeyRef ops{};
    uint32_t ops_size{};
    CategoryKeyRef end{};
    CategoryKeyRef expression_end{};
    CategoryKeyRef result{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    /// Index into category_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CategoryKeyCase category_key_cases[] = {
    {{category_key_text, 0}, {70u, 108u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 512}, false, 0, 0, 4, 0, 15},
    {{category_key_text, 0}, {70u, 108u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 4, 3, 15, 7},
    {{category_key_text, 0}, {87u, 105u, 110u, 100u, 32u, 79u, 82u, 32u, 65u, 73u, 82u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 7, 13, 22, 18},
    {{category_key_text, 0}, {87u, 105u, 110u, 100u, 32u, 79u, 82u, 32u, 65u, 73u, 82u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 20, 11, 40, 17},
    {{category_key_text, 0}, {33u, 71u, 82u, 79u, 85u, 78u, 68u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 31, 9, 57, 18},
    {{category_key_text, 0}, {33u, 71u, 82u, 79u, 85u, 78u, 68u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 40, 7, 75, 17},
    {{category_key_text, 0}, {65u, 40u, 66u, 41u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 47, 6, 92, 18},
    {{category_key_text, 0}, {65u, 40u, 66u, 41u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 53, 4, 110, 17},
    {{category_key_text, 0}, {102u, 111u, 111u, 45u, 98u, 97u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 57, 9, 127, 18},
    {{category_key_text, 0}, {102u, 111u, 111u, 45u, 98u, 97u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 66, 7, 145, 17},
    {{category_key_text, 0}, {65u, 105u, 114u, 94u, 69u, 97u, 114u, 116u, 104u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 73, 11, 162, 18},
    {{category_key_text, 0}, {65u, 105u, 114u, 94u, 69u, 97u, 114u, 116u, 104u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 84, 9, 180, 17},
    {{category_key_text, 0}, {102u, 111u, 111u, 124u, 66u, 65u, 82u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 93, 9, 197, 18},
    {{category_key_text, 0}, {102u, 111u, 111u, 124u, 66u, 65u, 82u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 102, 7, 215, 17},
    {{category_key_text, 0}, {97u, 38u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 109, 5, 232, 18},
    {{category_key_text, 0}, {97u, 38u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 114, 3, 250, 17},
    {{category_key_text, 0}, {126u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 640}, false, 0, 117, 4, 267, 18},
    {{category_key_text, 0}, {126u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 121, 2, 285, 17},
    {{category_key_text, 0}, {102u, 111u, 111u, 9u, 98u, 97u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_heap, 512}, false, 0, 123, 8, 302, 15},
    {{category_key_text, 0}, {102u, 111u, 111u, 9u, 98u, 97u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_key_existing, 0}, {category_key_result_node, 0}, {category_key_operators, 0}, 8u, {-1, 0}, {-1, 0}, {category_key_existing, 0}, false, 0, 131, 7, 317, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CategoryKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CategoryKeyChange category_key_changes[] = {
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4c},
    {category_key_canonical, 6, 0x59},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4c},
    {category_key_canonical, 6, 0x59},
    {category_key_canonical, 4, 0x57},
    {category_key_canonical, 5, 0x49},
    {category_key_canonical, 6, 0x4e},
    {category_key_canonical, 7, 0x44},
    {category_key_canonical, 8, 0x20},
    {category_key_canonical, 9, 0x4f},
    {category_key_canonical, 10, 0x52},
    {category_key_canonical, 11, 0x20},
    {category_key_canonical, 12, 0x41},
    {category_key_canonical, 13, 0x49},
    {category_key_canonical, 14, 0x52},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x57},
    {category_key_canonical, 5, 0x49},
    {category_key_canonical, 6, 0x4e},
    {category_key_canonical, 7, 0x44},
    {category_key_canonical, 8, 0x20},
    {category_key_canonical, 9, 0x4f},
    {category_key_canonical, 10, 0x52},
    {category_key_canonical, 11, 0x20},
    {category_key_canonical, 12, 0x41},
    {category_key_canonical, 13, 0x49},
    {category_key_canonical, 14, 0x52},
    {category_key_canonical, 4, 0x21},
    {category_key_canonical, 5, 0x47},
    {category_key_canonical, 6, 0x52},
    {category_key_canonical, 7, 0x4f},
    {category_key_canonical, 8, 0x55},
    {category_key_canonical, 9, 0x4e},
    {category_key_canonical, 10, 0x44},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x21},
    {category_key_canonical, 5, 0x47},
    {category_key_canonical, 6, 0x52},
    {category_key_canonical, 7, 0x4f},
    {category_key_canonical, 8, 0x55},
    {category_key_canonical, 9, 0x4e},
    {category_key_canonical, 10, 0x44},
    {category_key_canonical, 4, 0x41},
    {category_key_canonical, 5, 0x28},
    {category_key_canonical, 6, 0x42},
    {category_key_canonical, 7, 0x29},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x41},
    {category_key_canonical, 5, 0x28},
    {category_key_canonical, 6, 0x42},
    {category_key_canonical, 7, 0x29},
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4f},
    {category_key_canonical, 6, 0x4f},
    {category_key_canonical, 7, 0x2d},
    {category_key_canonical, 8, 0x42},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4f},
    {category_key_canonical, 6, 0x4f},
    {category_key_canonical, 7, 0x2d},
    {category_key_canonical, 8, 0x42},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
    {category_key_canonical, 4, 0x41},
    {category_key_canonical, 5, 0x49},
    {category_key_canonical, 6, 0x52},
    {category_key_canonical, 7, 0x5e},
    {category_key_canonical, 8, 0x45},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
    {category_key_canonical, 11, 0x54},
    {category_key_canonical, 12, 0x48},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x41},
    {category_key_canonical, 5, 0x49},
    {category_key_canonical, 6, 0x52},
    {category_key_canonical, 7, 0x5e},
    {category_key_canonical, 8, 0x45},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
    {category_key_canonical, 11, 0x54},
    {category_key_canonical, 12, 0x48},
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4f},
    {category_key_canonical, 6, 0x4f},
    {category_key_canonical, 7, 0x7c},
    {category_key_canonical, 8, 0x42},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4f},
    {category_key_canonical, 6, 0x4f},
    {category_key_canonical, 7, 0x7c},
    {category_key_canonical, 8, 0x42},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
    {category_key_canonical, 4, 0x41},
    {category_key_canonical, 5, 0x26},
    {category_key_canonical, 6, 0x42},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x41},
    {category_key_canonical, 5, 0x26},
    {category_key_canonical, 6, 0x42},
    {category_key_canonical, 4, 0x7e},
    {category_key_canonical, 5, 0x58},
    {category_key_result_node, 28, 0x80},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x7e},
    {category_key_canonical, 5, 0x58},
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4f},
    {category_key_canonical, 6, 0x4f},
    {category_key_canonical, 7, 0x09},
    {category_key_canonical, 8, 0x42},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
    {category_key_result_node, 29, 0x15},
    {category_key_canonical, 4, 0x46},
    {category_key_canonical, 5, 0x4f},
    {category_key_canonical, 6, 0x4f},
    {category_key_canonical, 7, 0x09},
    {category_key_canonical, 8, 0x42},
    {category_key_canonical, 9, 0x41},
    {category_key_canonical, 10, 0x52},
};
enum CategoryKeyCalled : uint8_t { category_key_calls_allocate, category_key_calls_release, category_key_calls_new_text, category_key_calls_free_text, category_key_calls_find, category_key_calls_insert };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CategoryKeyCall {
    CategoryKeyCalled called{};
    uint8_t argument_count{};
    CategoryKeyRef arguments[3]{};
    CategoryKeyRef result{};
};
inline constexpr CategoryKeyCall category_key_calls[] = {
    {category_key_calls_new_text, 1, {{-1, 8}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 512}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 8}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 16}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 16}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 9}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 9}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 14}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 14}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 8}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 8}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 7}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 640}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 768}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 768}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 7}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 512}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 512}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_miss, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 256}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 384}},
    {category_key_calls_release, 1, {{category_key_heap, 384}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 256}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 64}}, {category_key_heap, 512}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 640}},
    {category_key_calls_insert, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 640}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
    {category_key_calls_new_text, 1, {{-1, 12}}, {category_key_canonical, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 0}},
    {category_key_calls_free_text, 1, {{category_key_canonical, 0}}, {-1, 0}},
    {category_key_calls_allocate, 1, {{-1, 33}}, {category_key_heap, 128}},
    {category_key_calls_find, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_key_index, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 128}}, {-1, 0}},
    {category_key_calls_release, 1, {{category_key_heap, 0}}, {-1, 0}},
};
// End of reference cases wngjzxhxjs.
// Reference cases, generated: set jphsmyxtrt, 8 cases. Do not edit by hand.
enum CategoryMemberBuffer : int8_t { category_member_cache, category_member_label, category_member_group, category_member_all };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CategoryMemberRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CategoryMemberCase {
    CategoryMemberRef object{};
    CategoryMemberRef categories{};
    uint16_t cache_id{};
    uint8_t label_text[12]{};
    uint32_t group_words[16]{};
    uint32_t all_words[16]{};
    /// Index into category_member_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_member_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CategoryMemberCase category_member_cases[] = {
    {{category_member_cache, 0}, {category_member_label, 0}, 1u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {632598891u, 1976785562u, 2816297729u, 791412057u, 1243306843u, 1119920752u, 3379590617u, 792679107u, 3487408939u, 3529924981u, 2983642104u, 663070007u, 3414525859u, 4091702104u, 1958390072u, 2480447924u}, {4071416247u, 637813065u, 1610231757u, 2984017745u, 909587899u, 3792198604u, 3077708871u, 1627714498u, 2388889689u, 2613246068u, 3953461516u, 2727171176u, 2425340731u, 2056114206u, 775353052u, 3237005070u}, 0, 0, 0, 2},
    {{category_member_cache, 0}, {category_member_label, 0}, 31u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {109645600u, 2594096923u, 1207395159u, 509801454u, 3741906700u, 2550932532u, 1131260161u, 1737815822u, 3106275058u, 1008404583u, 1439574559u, 1021277579u, 2473475637u, 2982908052u, 2950663853u, 1943336170u}, {624523313u, 371537149u, 3933202437u, 1801536530u, 3392313892u, 2402768042u, 1539985357u, 2098063304u, 2883772976u, 2432512245u, 3755372517u, 156525462u, 2038206209u, 3136526865u, 4205282899u, 360194175u}, 0, 2, 2, 2},
    {{category_member_cache, 0}, {category_member_label, 0}, 32u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {2469396032u, 1511594139u, 1068857441u, 2880641435u, 745876857u, 2609224280u, 1136936678u, 2718575126u, 2752986368u, 1084185203u, 4251046621u, 3442620079u, 3918786457u, 379847055u, 3305700825u, 4253195627u}, {2767694716u, 3657657308u, 3696549825u, 3831594014u, 2067081785u, 3152998981u, 2500979535u, 1845829143u, 1038509568u, 853204434u, 3422794965u, 3590477094u, 679495868u, 4107359005u, 3393172281u, 3621377262u}, 2, 1, 4, 2},
    {{category_member_cache, 0}, {category_member_label, 0}, 33u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {3371404200u, 2652605144u, 3193050646u, 4264104811u, 71746395u, 1613868835u, 3971935186u, 2947958730u, 536016184u, 3801139702u, 4211458793u, 3949575361u, 2319063589u, 1240804721u, 148481358u, 4054382329u}, {553311814u, 1512465648u, 1319185925u, 3346196045u, 2052890773u, 1576751992u, 2438524503u, 3802762874u, 1087654490u, 4168398419u, 1717590918u, 1537690671u, 2382710690u, 928846972u, 743178674u, 3810742987u}, 3, 2, 6, 2},
    {{category_member_cache, 0}, {category_member_label, 0}, 256u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {2278034931u, 1963695374u, 1778320586u, 3781759128u, 3695748383u, 3588076407u, 4195799348u, 3917382185u, 1587061132u, 3970027910u, 2592860272u, 2439524273u, 3723990696u, 258474109u, 528895997u, 4093398978u}, {1022080729u, 3367982666u, 974440607u, 519358653u, 698272204u, 825030774u, 1235805594u, 2833630414u, 1401983539u, 3485758288u, 785920201u, 3965567973u, 1196771966u, 3636137134u, 3432221744u, 1989860849u}, 5, 1, 8, 2},
    {{category_member_cache, 0}, {category_member_label, 0}, 301u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {3135044725u, 589961334u, 1426774162u, 1054736415u, 4186432291u, 1877518332u, 3655890838u, 2940064132u, 728625962u, 3907041245u, 1543632895u, 3975322984u, 3588402024u, 3503780688u, 2591512400u, 1129682908u}, {2005730639u, 3165664408u, 1179488834u, 500689774u, 4068289605u, 3236717040u, 4110407385u, 1555216168u, 1348387992u, 293318531u, 2336089973u, 1481240895u, 481192117u, 3618867332u, 3921011566u, 325957280u}, 6, 0, 10, 2},
    {{category_member_cache, 0}, {category_member_label, 0}, 480u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {1570080803u, 3527543172u, 3940923273u, 3170275055u, 2157143056u, 4108429456u, 3090790318u, 1392108280u, 912090569u, 3827713785u, 405206447u, 3267313032u, 850403527u, 3506231276u, 894857330u, 314758818u}, {2307138474u, 2240204888u, 1221140806u, 1294317387u, 860199658u, 131979656u, 1422756887u, 839912186u, 2937062558u, 3120598787u, 1221219389u, 3882668662u, 2486858886u, 1009945938u, 1254883824u, 3522667685u}, 6, 1, 12, 2},
    {{category_member_cache, 0}, {category_member_label, 0}, 511u, {70u, 108u, 121u, 105u, 110u, 103u, 0u, 0u, 0u, 0u, 0u, 0u}, {379209802u, 2537124131u, 246433940u, 420017066u, 732468606u, 1190162867u, 1053759599u, 189179657u, 422979456u, 306806373u, 1728890405u, 3036077007u, 3477865134u, 3030559320u, 3866635359u, 3861298252u}, {2619481565u, 3719514062u, 3974452759u, 4009690683u, 3301953322u, 2060609299u, 2101205462u, 2632497085u, 2371554999u, 2112599048u, 837519258u, 1927806583u, 3935900824u, 3579694219u, 318425306u, 1000670702u}, 7, 1, 14, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CategoryMemberChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CategoryMemberChange category_member_changes[] = {
    {category_member_group, 3, 0x86},
    {category_member_all, 3, 0xa5},
    {category_member_all, 4, 0xdd},
    {category_member_group, 4, 0xda},
    {category_member_all, 4, 0xf2},
    {category_member_group, 32, 0x8d},
    {category_member_group, 60, 0xa3},
    {category_member_all, 63, 0xbb},
};
enum CategoryMemberCalled : uint8_t { category_member_calls_lookup };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CategoryMemberCall {
    CategoryMemberCalled called{};
    uint8_t argument_count{};
    CategoryMemberRef arguments[1]{};
    CategoryMemberRef result{};
};
inline constexpr CategoryMemberCall category_member_calls[] = {
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
    {category_member_calls_lookup, 1, {{-2, 0}}, {category_member_group, 0}},
    {category_member_calls_lookup, 1, {{-3, 0}}, {category_member_all, 0}},
};
// End of reference cases jphsmyxtrt.
// Reference cases, generated: set xhxjkpkzjh, 4 cases. Do not edit by hand.
enum CategoryNamedBuffer : int8_t { category_named_text, category_named_operators, category_named_position, category_named_all, category_named_heap, category_named_row, category_named_root, category_named_nil, category_named_mask, category_named_found, category_named_write_pos, category_named_entry };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CategoryNamedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CategoryNamedCase {
    uint8_t text_chars[48]{};
    uint8_t operators_chars[8]{};
    CategoryNamedRef position_found{};
    CategoryNamedRef position_mask{};
    uint32_t all_mask[16]{};
    CategoryNamedRef row_expression{};
    uint32_t row_length{};
    uint32_t row_room{};
    CategoryNamedRef root_first{};
    CategoryNamedRef root_base{};
    CategoryNamedRef root_last{};
    uint8_t nil_flag{};
    CategoryNamedRef found_place{};
    CategoryNamedRef write_pos_place{};
    CategoryNamedRef ops{};
    uint32_t ops_size{};
    CategoryNamedRef end{};
    CategoryNamedRef tree{};
    CategoryNamedRef leaf{};
    uint32_t count{};
    CategoryNamedRef begin_rows{};
    CategoryNamedRef end_rows{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into category_named_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CategoryNamedCase category_named_cases[] = {
    {{33u, 85u, 78u, 73u, 84u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_named_position, 4}, {category_named_all, 0}, {2260679742u, 3183830988u, 3818391048u, 3998235932u, 1334102047u, 810446023u, 2405363798u, 1778144244u, 2747345619u, 691290217u, 2285085579u, 1518603971u, 109670265u, 155483352u, 3428323434u, 209697202u}, {category_named_text, 1}, 5u, 5u, {category_named_root, 0}, {category_named_nil, 0}, {category_named_root, 0}, 1u, {-1, 0}, {category_named_entry, 0}, {category_named_operators, 0}, 8u, {-1, 0}, {category_named_root, 0}, {category_named_nil, 0}, 0u, {category_named_row, 0}, {-1, 939542304}, false, 0, false, 0, 0, 71, 0, 24},
    {{33u, 85u, 78u, 73u, 84u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_named_position, 4}, {category_named_all, 0}, {2685306935u, 4287923929u, 3844584204u, 797016984u, 2229275203u, 3180733248u, 2339449789u, 4078062647u, 2530361685u, 2086883460u, 1359766634u, 411180516u, 3119401505u, 3485920436u, 3778593321u, 3775842278u}, {category_named_text, 1}, 5u, 5u, {category_named_root, 0}, {category_named_nil, 0}, {category_named_root, 0}, 1u, {category_named_entry, 0}, {category_named_entry, 0}, {category_named_operators, 0}, 8u, {-1, 0}, {category_named_root, 0}, {category_named_nil, 0}, 0u, {category_named_row, 0}, {-1, 939542304}, false, 0, false, 0, 71, 5, 24, 2},
    {{33u, 85u, 78u, 73u, 84u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_named_position, 4}, {category_named_all, 0}, {173636044u, 543632810u, 26153135u, 2165638504u, 1924968712u, 4242359974u, 1046648084u, 3850521297u, 1989767771u, 2353642675u, 1207464869u, 3127515478u, 653815275u, 4029336995u, 258921289u, 2755920218u}, {category_named_text, 1}, 5u, 5u, {category_named_root, 0}, {category_named_nil, 0}, {category_named_root, 0}, 1u, {-1, 0}, {category_named_entry, 0}, {category_named_operators, 0}, 8u, {-1, 0}, {category_named_root, 0}, {category_named_nil, 0}, 0u, {category_named_row, 0}, {-1, 939542304}, false, 0, false, 0, 76, 70, 26, 24},
    {{33u, 85u, 78u, 73u, 84u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_named_position, 4}, {category_named_all, 0}, {2578608120u, 602336808u, 4286991401u, 162135685u, 427088806u, 3432107199u, 2121418150u, 2693827865u, 3607477376u, 714439693u, 1179230910u, 3469158206u, 1591407038u, 3017231332u, 6410732u, 3610273115u}, {category_named_text, 1}, 5u, 5u, {category_named_root, 0}, {category_named_nil, 0}, {category_named_root, 0}, 1u, {category_named_entry, 0}, {category_named_entry, 0}, {category_named_operators, 0}, 8u, {-1, 0}, {category_named_root, 0}, {category_named_nil, 0}, 0u, {category_named_row, 0}, {-1, 939542304}, false, 0, false, 0, 146, 5, 50, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CategoryNamedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CategoryNamedChange category_named_changes[] = {
    {category_named_row, 20, 0x00},
    {category_named_row, 21, 0x00},
    {category_named_row, 23, 0x00},
    {category_named_row, 24, 0x00},
    {category_named_row, 28, 0x00},
    {category_named_mask, 0, 0x3e},
    {category_named_mask, 1, 0x3c},
    {category_named_mask, 2, 0xbf},
    {category_named_mask, 3, 0x86},
    {category_named_mask, 4, 0xcc},
    {category_named_mask, 5, 0x67},
    {category_named_mask, 6, 0xc5},
    {category_named_mask, 7, 0xbd},
    {category_named_mask, 8, 0x08},
    {category_named_mask, 9, 0x06},
    {category_named_mask, 10, 0x98},
    {category_named_mask, 11, 0xe3},
    {category_named_mask, 12, 0x1c},
    {category_named_mask, 13, 0x3d},
    {category_named_mask, 14, 0x50},
    {category_named_mask, 15, 0xee},
    {category_named_mask, 16, 0x1f},
    {category_named_mask, 17, 0xc8},
    {category_named_mask, 18, 0x84},
    {category_named_mask, 19, 0x4f},
    {category_named_mask, 20, 0xc7},
    {category_named_mask, 21, 0x6c},
    {category_named_mask, 22, 0x4e},
    {category_named_mask, 23, 0x30},
    {category_named_mask, 24, 0x56},
    {category_named_mask, 25, 0xf0},
    {category_named_mask, 26, 0x5e},
    {category_named_mask, 27, 0x8f},
    {category_named_mask, 28, 0xf4},
    {category_named_mask, 29, 0x53},
    {category_named_mask, 30, 0xfc},
    {category_named_mask, 31, 0x69},
    {category_named_mask, 32, 0xd3},
    {category_named_mask, 33, 0x2a},
    {category_named_mask, 34, 0xc1},
    {category_named_mask, 35, 0xa3},
    {category_named_mask, 36, 0x69},
    {category_named_mask, 37, 0x40},
    {category_named_mask, 38, 0x34},
    {category_named_mask, 39, 0x29},
    {category_named_mask, 40, 0x8b},
    {category_named_mask, 41, 0xa3},
    {category_named_mask, 42, 0x33},
    {category_named_mask, 43, 0x88},
    {category_named_mask, 44, 0xc3},
    {category_named_mask, 45, 0x0e},
    {category_named_mask, 46, 0x84},
    {category_named_mask, 47, 0x5a},
    {category_named_mask, 48, 0x79},
    {category_named_mask, 49, 0x6f},
    {category_named_mask, 50, 0x89},
    {category_named_mask, 51, 0x06},
    {category_named_mask, 52, 0xd8},
    {category_named_mask, 53, 0x7c},
    {category_named_mask, 54, 0x44},
    {category_named_mask, 55, 0x09},
    {category_named_mask, 56, 0x6a},
    {category_named_mask, 57, 0x10},
    {category_named_mask, 58, 0x58},
    {category_named_mask, 59, 0xcc},
    {category_named_mask, 60, 0xb2},
    {category_named_mask, 61, 0xb9},
    {category_named_mask, 62, 0x7f},
    {category_named_mask, 63, 0x0c},
    {category_named_entry, 29, 0x4a},
    {category_named_entry, 31, 0x38},
    {category_named_row, 20, 0x00},
    {category_named_row, 21, 0x00},
    {category_named_row, 23, 0x00},
    {category_named_row, 24, 0x00},
    {category_named_row, 28, 0x00},
    {category_named_row, 20, 0x00},
    {category_named_row, 21, 0x00},
    {category_named_row, 23, 0x00},
    {category_named_row, 24, 0x00},
    {category_named_row, 28, 0x00},
    {category_named_mask, 0, 0xcc},
    {category_named_mask, 1, 0x79},
    {category_named_mask, 2, 0x59},
    {category_named_mask, 3, 0x0a},
    {category_named_mask, 4, 0xaa},
    {category_named_mask, 5, 0x2d},
    {category_named_mask, 6, 0x67},
    {category_named_mask, 7, 0x20},
    {category_named_mask, 8, 0xaf},
    {category_named_mask, 9, 0x10},
    {category_named_mask, 10, 0x8f},
    {category_named_mask, 11, 0x01},
    {category_named_mask, 12, 0x68},
    {category_named_mask, 13, 0x05},
    {category_named_mask, 14, 0x15},
    {category_named_mask, 15, 0x81},
    {category_named_mask, 16, 0x08},
    {category_named_mask, 17, 0xb1},
    {category_named_mask, 18, 0xbc},
    {category_named_mask, 19, 0x72},
    {category_named_mask, 20, 0xa6},
    {category_named_mask, 21, 0x46},
    {category_named_mask, 22, 0xdd},
    {category_named_mask, 23, 0xfc},
    {category_named_mask, 24, 0x14},
    {category_named_mask, 25, 0x95},
    {category_named_mask, 26, 0x62},
    {category_named_mask, 27, 0x3e},
    {category_named_mask, 28, 0xd1},
    {category_named_mask, 29, 0x4a},
    {category_named_mask, 30, 0x82},
    {category_named_mask, 31, 0xe5},
    {category_named_mask, 32, 0x5b},
    {category_named_mask, 33, 0x72},
    {category_named_mask, 34, 0x99},
    {category_named_mask, 35, 0x76},
    {category_named_mask, 36, 0xb3},
    {category_named_mask, 37, 0xbc},
    {category_named_mask, 38, 0x49},
    {category_named_mask, 39, 0x8c},
    {category_named_mask, 41, 0x73},
    {category_named_mask, 42, 0xf8},
    {category_named_mask, 43, 0x47},
    {category_named_mask, 44, 0x56},
    {category_named_mask, 45, 0x19},
    {category_named_mask, 46, 0x6a},
    {category_named_mask, 47, 0xba},
    {category_named_mask, 48, 0xeb},
    {category_named_mask, 49, 0x6d},
    {category_named_mask, 50, 0xf8},
    {category_named_mask, 51, 0x26},
    {category_named_mask, 52, 0xa3},
    {category_named_mask, 53, 0xcd},
    {category_named_mask, 54, 0x2a},
    {category_named_mask, 55, 0xf0},
    {category_named_mask, 56, 0x49},
    {category_named_mask, 57, 0xd3},
    {category_named_mask, 58, 0x6e},
    {category_named_mask, 59, 0x0f},
    {category_named_mask, 60, 0x5a},
    {category_named_mask, 61, 0x01},
    {category_named_mask, 62, 0x44},
    {category_named_mask, 63, 0xa4},
    {category_named_entry, 29, 0x4a},
    {category_named_entry, 31, 0x38},
    {category_named_row, 20, 0x00},
    {category_named_row, 21, 0x00},
    {category_named_row, 23, 0x00},
    {category_named_row, 24, 0x00},
    {category_named_row, 28, 0x00},
};
enum CategoryNamedCalled : uint8_t { category_named_calls_allocate, category_named_calls_release, category_named_calls_unit, category_named_calls_known, category_named_calls_find_all, category_named_calls_all_entry, category_named_calls_reset };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CategoryNamedCall {
    CategoryNamedCalled called{};
    uint8_t argument_count{};
    CategoryNamedRef arguments[3]{};
    CategoryNamedRef result{};
};
inline constexpr CategoryNamedCall category_named_calls[] = {
    {category_named_calls_find_all, 3, {{-3, 0}, {-2, 0}, {category_named_row, 0}}, {category_named_found, 0}},
    {category_named_calls_allocate, 1, {{-1, 64}}, {category_named_mask, 0}},
    {category_named_calls_allocate, 1, {{-1, 88}}, {category_named_heap, 0}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 128}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 256}},
    {category_named_calls_allocate, 1, {{-1, 88}}, {category_named_heap, 384}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 512}},
    {category_named_calls_allocate, 1, {{-1, 88}}, {category_named_heap, 640}},
    {category_named_calls_release, 1, {{category_named_heap, 512}}, {-1, 0}},
    {category_named_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_named_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 768}},
    {category_named_calls_find_all, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_named_position, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 768}}, {-1, 0}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 896}},
    {category_named_calls_all_entry, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_named_position, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 896}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 256}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 384}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 128}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 640}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 0}}, {-1, 0}},
    {category_named_calls_all_entry, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_named_write_pos, 0}},
    {category_named_calls_release, 1, {{category_named_text, 0}}, {-1, 0}},
    {category_named_calls_find_all, 3, {{-3, 0}, {-2, 0}, {category_named_row, 0}}, {category_named_found, 0}},
    {category_named_calls_release, 1, {{category_named_text, 0}}, {-1, 0}},
    {category_named_calls_find_all, 3, {{-3, 0}, {-2, 0}, {category_named_row, 0}}, {category_named_found, 0}},
    {category_named_calls_allocate, 1, {{-1, 64}}, {category_named_mask, 0}},
    {category_named_calls_allocate, 1, {{-1, 88}}, {category_named_heap, 0}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 128}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 256}},
    {category_named_calls_allocate, 1, {{-1, 88}}, {category_named_heap, 384}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 512}},
    {category_named_calls_allocate, 1, {{-1, 88}}, {category_named_heap, 640}},
    {category_named_calls_release, 1, {{category_named_heap, 512}}, {-1, 0}},
    {category_named_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_named_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 768}},
    {category_named_calls_find_all, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_named_position, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 768}}, {-1, 0}},
    {category_named_calls_allocate, 1, {{-1, 33}}, {category_named_heap, 896}},
    {category_named_calls_all_entry, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_named_position, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 896}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 256}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 384}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 128}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 640}}, {-1, 0}},
    {category_named_calls_release, 1, {{category_named_heap, 0}}, {-1, 0}},
    {category_named_calls_all_entry, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_named_write_pos, 0}},
    {category_named_calls_release, 1, {{category_named_text, 0}}, {-1, 0}},
    {category_named_calls_find_all, 3, {{-3, 0}, {-2, 0}, {category_named_row, 0}}, {category_named_found, 0}},
    {category_named_calls_release, 1, {{category_named_text, 0}}, {-1, 0}},
};
// End of reference cases xhxjkpkzjh.
// Reference cases, generated: set hnzwypwkxg, 5 cases. Do not edit by hand.
enum CategoryResolveBuffer : int8_t { category_resolve_text, category_resolve_operators, category_resolve_position, category_resolve_all, category_resolve_heap, category_resolve_node, category_resolve_root, category_resolve_nil, category_resolve_mask };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CategoryResolveRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CategoryResolveCase {
    uint8_t text_chars[48]{};
    uint8_t operators_chars[8]{};
    CategoryResolveRef position_found{};
    CategoryResolveRef position_mask{};
    uint32_t all_mask[16]{};
    CategoryResolveRef node_left{};
    CategoryResolveRef node_parent{};
    CategoryResolveRef node_right{};
    CategoryResolveRef node_expression{};
    uint32_t node_length{};
    uint32_t node_room{};
    CategoryResolveRef node_target{};
    CategoryResolveRef root_first{};
    CategoryResolveRef root_base{};
    CategoryResolveRef root_last{};
    uint8_t nil_flag{};
    CategoryResolveRef ops{};
    uint32_t ops_size{};
    CategoryResolveRef end{};
    CategoryResolveRef tree{};
    CategoryResolveRef leaf{};
    uint32_t count{};
    CategoryResolveRef begin_rows{};
    CategoryResolveRef end_rows{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into category_resolve_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_resolve_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CategoryResolveCase category_resolve_cases[] = {
    {{33u, 88u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_resolve_position, 4}, {category_resolve_all, 0}, {406193857u, 69388579u, 2050816052u, 3708336579u, 3188371088u, 4008634211u, 4273896358u, 2532569953u, 2916086198u, 1414699506u, 1434264916u, 4040067862u, 4016066451u, 1677465627u, 1655463954u, 880557058u}, {category_resolve_nil, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, {category_resolve_text, 1}, 2u, 2u, {category_resolve_mask, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, 1u, {category_resolve_operators, 0}, 8u, {-1, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, 1u, {-1, 0}, {-1, 0}, false, 0, true, 0u, 0, 72, 0, 24},
    {{65u, 32u, 124u, 32u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_resolve_position, 4}, {category_resolve_all, 0}, {2936683144u, 3631322763u, 3192077976u, 1337154920u, 766388789u, 3171911352u, 3267456343u, 2846363743u, 3976399891u, 1807425895u, 134032689u, 171829448u, 2202987766u, 2525415391u, 3196036063u, 1847457177u}, {category_resolve_nil, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, {category_resolve_text, 1}, 5u, 5u, {category_resolve_mask, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, 1u, {category_resolve_operators, 0}, 8u, {-1, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, 1u, {-1, 0}, {-1, 0}, false, 0, true, 0u, 72, 72, 24, 24},
    {{88u, 32u, 89u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_resolve_position, 4}, {category_resolve_all, 0}, {840075469u, 1943949288u, 346855372u, 3472995076u, 2050145542u, 4164553698u, 465544090u, 366549911u, 3953103905u, 58176314u, 196481416u, 4138419431u, 52567741u, 4272880840u, 1557645667u, 2876577275u}, {category_resolve_nil, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, {category_resolve_text, 1}, 3u, 3u, {category_resolve_mask, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, 1u, {category_resolve_operators, 0}, 8u, {-1, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, 1u, {-1, 0}, {-1, 0}, false, 0, true, 0u, 144, 72, 48, 20},
    {{126u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_resolve_position, 4}, {category_resolve_all, 0}, {1178657041u, 3378285272u, 3041316064u, 1557118315u, 4160890101u, 126634338u, 1549974047u, 3501813291u, 660882088u, 3465105667u, 2820373693u, 2548466202u, 2745635705u, 2260499278u, 962070117u, 1444558791u}, {category_resolve_nil, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, {category_resolve_text, 1}, 2u, 2u, {category_resolve_mask, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, 1u, {category_resolve_operators, 0}, 8u, {-1, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, 1u, {-1, 0}, {-1, 0}, false, 0, true, 0u, 216, 72, 68, 24},
    {{65u, 45u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {40u, 41u, 45u, 33u, 126u, 38u, 94u, 124u}, {category_resolve_position, 4}, {category_resolve_all, 0}, {3691148701u, 490506472u, 930965744u, 3833262685u, 313959819u, 3279581674u, 1774672437u, 1511737957u, 1565056975u, 367343283u, 2096491411u, 2711916495u, 2290389020u, 3829573185u, 28013434u, 1778797869u}, {category_resolve_nil, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, {category_resolve_text, 1}, 3u, 3u, {category_resolve_mask, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, {category_resolve_node, 0}, 1u, {category_resolve_operators, 0}, 8u, {-1, 0}, {category_resolve_root, 0}, {category_resolve_nil, 0}, 1u, {-1, 0}, {-1, 0}, false, 0, true, 0u, 288, 72, 92, 34},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CategoryResolveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CategoryResolveChange category_resolve_changes[] = {
    {category_resolve_node, 16, 0x00},
    {category_resolve_node, 17, 0x00},
    {category_resolve_node, 19, 0x00},
    {category_resolve_node, 20, 0x00},
    {category_resolve_node, 24, 0x00},
    {category_resolve_root, 1, 0x48},
    {category_resolve_root, 5, 0x49},
    {category_resolve_root, 9, 0x48},
    {category_resolve_mask, 0, 0xc1},
    {category_resolve_mask, 1, 0x06},
    {category_resolve_mask, 2, 0x36},
    {category_resolve_mask, 3, 0x18},
    {category_resolve_mask, 4, 0x23},
    {category_resolve_mask, 5, 0xc9},
    {category_resolve_mask, 6, 0x22},
    {category_resolve_mask, 7, 0x04},
    {category_resolve_mask, 8, 0x34},
    {category_resolve_mask, 9, 0xf8},
    {category_resolve_mask, 10, 0x3c},
    {category_resolve_mask, 11, 0x7a},
    {category_resolve_mask, 12, 0xc3},
    {category_resolve_mask, 13, 0xb9},
    {category_resolve_mask, 14, 0x08},
    {category_resolve_mask, 15, 0xdd},
    {category_resolve_mask, 16, 0x90},
    {category_resolve_mask, 17, 0xae},
    {category_resolve_mask, 18, 0x0a},
    {category_resolve_mask, 19, 0xbe},
    {category_resolve_mask, 20, 0x63},
    {category_resolve_mask, 21, 0xe7},
    {category_resolve_mask, 22, 0xee},
    {category_resolve_mask, 23, 0xee},
    {category_resolve_mask, 24, 0xa6},
    {category_resolve_mask, 25, 0x7b},
    {category_resolve_mask, 26, 0xbe},
    {category_resolve_mask, 27, 0xfe},
    {category_resolve_mask, 28, 0x61},
    {category_resolve_mask, 29, 0xf3},
    {category_resolve_mask, 30, 0xf3},
    {category_resolve_mask, 31, 0x96},
    {category_resolve_mask, 32, 0xb6},
    {category_resolve_mask, 33, 0xf1},
    {category_resolve_mask, 34, 0xcf},
    {category_resolve_mask, 35, 0xad},
    {category_resolve_mask, 36, 0xf2},
    {category_resolve_mask, 37, 0x99},
    {category_resolve_mask, 38, 0x52},
    {category_resolve_mask, 39, 0x54},
    {category_resolve_mask, 40, 0x54},
    {category_resolve_mask, 41, 0x25},
    {category_resolve_mask, 42, 0x7d},
    {category_resolve_mask, 43, 0x55},
    {category_resolve_mask, 44, 0x16},
    {category_resolve_mask, 45, 0x8b},
    {category_resolve_mask, 46, 0xce},
    {category_resolve_mask, 47, 0xf0},
    {category_resolve_mask, 48, 0x93},
    {category_resolve_mask, 49, 0x4f},
    {category_resolve_mask, 50, 0x60},
    {category_resolve_mask, 51, 0xef},
    {category_resolve_mask, 52, 0x1b},
    {category_resolve_mask, 53, 0x18},
    {category_resolve_mask, 54, 0xfc},
    {category_resolve_mask, 55, 0x63},
    {category_resolve_mask, 56, 0x12},
    {category_resolve_mask, 57, 0x60},
    {category_resolve_mask, 58, 0xac},
    {category_resolve_mask, 59, 0x62},
    {category_resolve_mask, 60, 0x02},
    {category_resolve_mask, 61, 0x3c},
    {category_resolve_mask, 62, 0x7c},
    {category_resolve_mask, 63, 0x34},
    {category_resolve_node, 16, 0x00},
    {category_resolve_node, 17, 0x00},
    {category_resolve_node, 19, 0x00},
    {category_resolve_node, 20, 0x00},
    {category_resolve_node, 24, 0x00},
    {category_resolve_root, 1, 0x48},
    {category_resolve_root, 5, 0x49},
    {category_resolve_root, 9, 0x48},
    {category_resolve_mask, 0, 0x00},
    {category_resolve_mask, 1, 0x00},
    {category_resolve_mask, 2, 0x00},
    {category_resolve_mask, 3, 0x00},
    {category_resolve_mask, 4, 0x00},
    {category_resolve_mask, 5, 0x00},
    {category_resolve_mask, 6, 0x00},
    {category_resolve_mask, 7, 0x00},
    {category_resolve_mask, 8, 0x00},
    {category_resolve_mask, 9, 0x00},
    {category_resolve_mask, 10, 0x00},
    {category_resolve_mask, 11, 0x00},
    {category_resolve_mask, 12, 0x00},
    {category_resolve_mask, 13, 0x00},
    {category_resolve_mask, 14, 0x00},
    {category_resolve_mask, 15, 0x00},
    {category_resolve_mask, 16, 0x00},
    {category_resolve_mask, 17, 0x00},
    {category_resolve_mask, 18, 0x00},
    {category_resolve_mask, 19, 0x00},
    {category_resolve_mask, 20, 0x00},
    {category_resolve_mask, 21, 0x00},
    {category_resolve_mask, 22, 0x00},
    {category_resolve_mask, 23, 0x00},
    {category_resolve_mask, 24, 0x00},
    {category_resolve_mask, 25, 0x00},
    {category_resolve_mask, 26, 0x00},
    {category_resolve_mask, 27, 0x00},
    {category_resolve_mask, 28, 0x00},
    {category_resolve_mask, 29, 0x00},
    {category_resolve_mask, 30, 0x00},
    {category_resolve_mask, 31, 0x00},
    {category_resolve_mask, 32, 0x00},
    {category_resolve_mask, 33, 0x00},
    {category_resolve_mask, 34, 0x00},
    {category_resolve_mask, 35, 0x00},
    {category_resolve_mask, 36, 0x00},
    {category_resolve_mask, 37, 0x00},
    {category_resolve_mask, 38, 0x00},
    {category_resolve_mask, 39, 0x00},
    {category_resolve_mask, 40, 0x00},
    {category_resolve_mask, 41, 0x00},
    {category_resolve_mask, 42, 0x00},
    {category_resolve_mask, 43, 0x00},
    {category_resolve_mask, 44, 0x00},
    {category_resolve_mask, 45, 0x00},
    {category_resolve_mask, 46, 0x00},
    {category_resolve_mask, 47, 0x00},
    {category_resolve_mask, 48, 0x00},
    {category_resolve_mask, 49, 0x00},
    {category_resolve_mask, 50, 0x00},
    {category_resolve_mask, 51, 0x00},
    {category_resolve_mask, 52, 0x00},
    {category_resolve_mask, 53, 0x00},
    {category_resolve_mask, 54, 0x00},
    {category_resolve_mask, 55, 0x00},
    {category_resolve_mask, 56, 0x00},
    {category_resolve_mask, 57, 0x00},
    {category_resolve_mask, 58, 0x00},
    {category_resolve_mask, 59, 0x00},
    {category_resolve_mask, 60, 0x00},
    {category_resolve_mask, 61, 0x00},
    {category_resolve_mask, 62, 0x00},
    {category_resolve_mask, 63, 0x00},
    {category_resolve_node, 16, 0x00},
    {category_resolve_node, 17, 0x00},
    {category_resolve_node, 19, 0x00},
    {category_resolve_node, 20, 0x00},
    {category_resolve_node, 24, 0x00},
    {category_resolve_root, 1, 0x48},
    {category_resolve_root, 5, 0x49},
    {category_resolve_root, 9, 0x48},
    {category_resolve_mask, 0, 0x00},
    {category_resolve_mask, 1, 0x00},
    {category_resolve_mask, 2, 0x00},
    {category_resolve_mask, 3, 0x00},
    {category_resolve_mask, 4, 0x00},
    {category_resolve_mask, 5, 0x00},
    {category_resolve_mask, 6, 0x00},
    {category_resolve_mask, 7, 0x00},
    {category_resolve_mask, 8, 0x00},
    {category_resolve_mask, 9, 0x00},
    {category_resolve_mask, 10, 0x00},
    {category_resolve_mask, 11, 0x00},
    {category_resolve_mask, 12, 0x00},
    {category_resolve_mask, 13, 0x00},
    {category_resolve_mask, 14, 0x00},
    {category_resolve_mask, 15, 0x00},
    {category_resolve_mask, 16, 0x00},
    {category_resolve_mask, 17, 0x00},
    {category_resolve_mask, 18, 0x00},
    {category_resolve_mask, 19, 0x00},
    {category_resolve_mask, 20, 0x00},
    {category_resolve_mask, 21, 0x00},
    {category_resolve_mask, 22, 0x00},
    {category_resolve_mask, 23, 0x00},
    {category_resolve_mask, 24, 0x00},
    {category_resolve_mask, 25, 0x00},
    {category_resolve_mask, 26, 0x00},
    {category_resolve_mask, 27, 0x00},
    {category_resolve_mask, 28, 0x00},
    {category_resolve_mask, 29, 0x00},
    {category_resolve_mask, 30, 0x00},
    {category_resolve_mask, 31, 0x00},
    {category_resolve_mask, 32, 0x00},
    {category_resolve_mask, 33, 0x00},
    {category_resolve_mask, 34, 0x00},
    {category_resolve_mask, 35, 0x00},
    {category_resolve_mask, 36, 0x00},
    {category_resolve_mask, 37, 0x00},
    {category_resolve_mask, 38, 0x00},
    {category_resolve_mask, 39, 0x00},
    {category_resolve_mask, 40, 0x00},
    {category_resolve_mask, 41, 0x00},
    {category_resolve_mask, 42, 0x00},
    {category_resolve_mask, 43, 0x00},
    {category_resolve_mask, 44, 0x00},
    {category_resolve_mask, 45, 0x00},
    {category_resolve_mask, 46, 0x00},
    {category_resolve_mask, 47, 0x00},
    {category_resolve_mask, 48, 0x00},
    {category_resolve_mask, 49, 0x00},
    {category_resolve_mask, 50, 0x00},
    {category_resolve_mask, 51, 0x00},
    {category_resolve_mask, 52, 0x00},
    {category_resolve_mask, 53, 0x00},
    {category_resolve_mask, 54, 0x00},
    {category_resolve_mask, 55, 0x00},
    {category_resolve_mask, 56, 0x00},
    {category_resolve_mask, 57, 0x00},
    {category_resolve_mask, 58, 0x00},
    {category_resolve_mask, 59, 0x00},
    {category_resolve_mask, 60, 0x00},
    {category_resolve_mask, 61, 0x00},
    {category_resolve_mask, 62, 0x00},
    {category_resolve_mask, 63, 0x00},
    {category_resolve_node, 16, 0x00},
    {category_resolve_node, 17, 0x00},
    {category_resolve_node, 19, 0x00},
    {category_resolve_node, 20, 0x00},
    {category_resolve_node, 24, 0x00},
    {category_resolve_root, 1, 0x48},
    {category_resolve_root, 5, 0x49},
    {category_resolve_root, 9, 0x48},
    {category_resolve_mask, 0, 0x11},
    {category_resolve_mask, 1, 0xe1},
    {category_resolve_mask, 2, 0x40},
    {category_resolve_mask, 3, 0x46},
    {category_resolve_mask, 4, 0xd8},
    {category_resolve_mask, 5, 0x8a},
    {category_resolve_mask, 6, 0x5c},
    {category_resolve_mask, 7, 0xc9},
    {category_resolve_mask, 8, 0xe0},
    {category_resolve_mask, 9, 0xcc},
    {category_resolve_mask, 10, 0x46},
    {category_resolve_mask, 11, 0xb5},
    {category_resolve_mask, 12, 0x6b},
    {category_resolve_mask, 13, 0xbd},
    {category_resolve_mask, 14, 0xcf},
    {category_resolve_mask, 15, 0x5c},
    {category_resolve_mask, 16, 0xf5},
    {category_resolve_mask, 17, 0x24},
    {category_resolve_mask, 18, 0x02},
    {category_resolve_mask, 19, 0xf8},
    {category_resolve_mask, 20, 0x62},
    {category_resolve_mask, 21, 0x49},
    {category_resolve_mask, 22, 0x8c},
    {category_resolve_mask, 23, 0x07},
    {category_resolve_mask, 24, 0x1f},
    {category_resolve_mask, 25, 0xba},
    {category_resolve_mask, 26, 0x62},
    {category_resolve_mask, 27, 0x5c},
    {category_resolve_mask, 28, 0x2b},
    {category_resolve_mask, 29, 0x6e},
    {category_resolve_mask, 30, 0xb9},
    {category_resolve_mask, 31, 0xd0},
    {category_resolve_mask, 32, 0xa8},
    {category_resolve_mask, 33, 0x42},
    {category_resolve_mask, 34, 0x64},
    {category_resolve_mask, 35, 0x27},
    {category_resolve_mask, 36, 0x03},
    {category_resolve_mask, 37, 0x51},
    {category_resolve_mask, 38, 0x89},
    {category_resolve_mask, 39, 0xce},
    {category_resolve_mask, 40, 0xbd},
    {category_resolve_mask, 41, 0x7c},
    {category_resolve_mask, 42, 0x1b},
    {category_resolve_mask, 43, 0xa8},
    {category_resolve_mask, 44, 0x1a},
    {category_resolve_mask, 45, 0x82},
    {category_resolve_mask, 46, 0xe6},
    {category_resolve_mask, 47, 0x97},
    {category_resolve_mask, 48, 0x79},
    {category_resolve_mask, 49, 0x13},
    {category_resolve_mask, 50, 0xa7},
    {category_resolve_mask, 51, 0xa3},
    {category_resolve_mask, 52, 0x4e},
    {category_resolve_mask, 53, 0x7b},
    {category_resolve_mask, 54, 0xbc},
    {category_resolve_mask, 55, 0x86},
    {category_resolve_mask, 56, 0x65},
    {category_resolve_mask, 57, 0x06},
    {category_resolve_mask, 58, 0x58},
    {category_resolve_mask, 59, 0x39},
    {category_resolve_mask, 60, 0xc7},
    {category_resolve_mask, 61, 0x37},
    {category_resolve_mask, 62, 0x1a},
    {category_resolve_mask, 63, 0x56},
    {category_resolve_node, 16, 0x00},
    {category_resolve_node, 17, 0x00},
    {category_resolve_node, 19, 0x00},
    {category_resolve_node, 20, 0x00},
    {category_resolve_node, 24, 0x00},
    {category_resolve_root, 1, 0x48},
    {category_resolve_root, 5, 0x49},
    {category_resolve_root, 9, 0x48},
    {category_resolve_mask, 0, 0x00},
    {category_resolve_mask, 1, 0x00},
    {category_resolve_mask, 2, 0x00},
    {category_resolve_mask, 3, 0x00},
    {category_resolve_mask, 4, 0x00},
    {category_resolve_mask, 5, 0x00},
    {category_resolve_mask, 6, 0x00},
    {category_resolve_mask, 7, 0x00},
    {category_resolve_mask, 8, 0x00},
    {category_resolve_mask, 9, 0x00},
    {category_resolve_mask, 10, 0x00},
    {category_resolve_mask, 11, 0x00},
    {category_resolve_mask, 12, 0x00},
    {category_resolve_mask, 13, 0x00},
    {category_resolve_mask, 14, 0x00},
    {category_resolve_mask, 15, 0x00},
    {category_resolve_mask, 16, 0x00},
    {category_resolve_mask, 17, 0x00},
    {category_resolve_mask, 18, 0x00},
    {category_resolve_mask, 19, 0x00},
    {category_resolve_mask, 20, 0x00},
    {category_resolve_mask, 21, 0x00},
    {category_resolve_mask, 22, 0x00},
    {category_resolve_mask, 23, 0x00},
    {category_resolve_mask, 24, 0x00},
    {category_resolve_mask, 25, 0x00},
    {category_resolve_mask, 26, 0x00},
    {category_resolve_mask, 27, 0x00},
    {category_resolve_mask, 28, 0x00},
    {category_resolve_mask, 29, 0x00},
    {category_resolve_mask, 30, 0x00},
    {category_resolve_mask, 31, 0x00},
    {category_resolve_mask, 32, 0x00},
    {category_resolve_mask, 33, 0x00},
    {category_resolve_mask, 34, 0x00},
    {category_resolve_mask, 35, 0x00},
    {category_resolve_mask, 36, 0x00},
    {category_resolve_mask, 37, 0x00},
    {category_resolve_mask, 38, 0x00},
    {category_resolve_mask, 39, 0x00},
    {category_resolve_mask, 40, 0x00},
    {category_resolve_mask, 41, 0x00},
    {category_resolve_mask, 42, 0x00},
    {category_resolve_mask, 43, 0x00},
    {category_resolve_mask, 44, 0x00},
    {category_resolve_mask, 45, 0x00},
    {category_resolve_mask, 46, 0x00},
    {category_resolve_mask, 47, 0x00},
    {category_resolve_mask, 48, 0x00},
    {category_resolve_mask, 49, 0x00},
    {category_resolve_mask, 50, 0x00},
    {category_resolve_mask, 51, 0x00},
    {category_resolve_mask, 52, 0x00},
    {category_resolve_mask, 53, 0x00},
    {category_resolve_mask, 54, 0x00},
    {category_resolve_mask, 55, 0x00},
    {category_resolve_mask, 56, 0x00},
    {category_resolve_mask, 57, 0x00},
    {category_resolve_mask, 58, 0x00},
    {category_resolve_mask, 59, 0x00},
    {category_resolve_mask, 60, 0x00},
    {category_resolve_mask, 61, 0x00},
    {category_resolve_mask, 62, 0x00},
    {category_resolve_mask, 63, 0x00},
};
enum CategoryResolveCalled : uint8_t { category_resolve_calls_allocate, category_resolve_calls_release, category_resolve_calls_unit, category_resolve_calls_known, category_resolve_calls_find_all, category_resolve_calls_all_entry, category_resolve_calls_store, category_resolve_calls_reset };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CategoryResolveCall {
    CategoryResolveCalled called{};
    uint8_t argument_count{};
    CategoryResolveRef arguments[4]{};
    CategoryResolveRef result{};
};
inline constexpr CategoryResolveCall category_resolve_calls[] = {
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 128}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 256}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 384}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 512}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 640}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 512}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 768}},
    {category_resolve_calls_find_all, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_resolve_position, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 768}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 896}},
    {category_resolve_calls_all_entry, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_resolve_position, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 896}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 256}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 384}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 128}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 640}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 0}}, {-1, 0}},
    {category_resolve_calls_store, 4, {{-3, 0}, {-1, 0}, {-1, 1}, {category_resolve_node, 28}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_text, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_node, 0}}, {-1, 0}},
    {category_resolve_calls_reset, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 128}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 256}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 384}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 512}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 640}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 768}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 896}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 256}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 768}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 512}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 640}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 896}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 128}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 384}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 0}}, {-1, 0}},
    {category_resolve_calls_store, 4, {{-3, 0}, {-1, 0}, {-1, 1}, {category_resolve_node, 28}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_text, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_node, 0}}, {-1, 0}},
    {category_resolve_calls_reset, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 128}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 256}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 384}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 512}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 640}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 256}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 512}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 640}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 128}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 384}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 0}}, {-1, 0}},
    {category_resolve_calls_store, 4, {{-3, 0}, {-1, 0}, {-1, 1}, {category_resolve_node, 28}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_text, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_node, 0}}, {-1, 0}},
    {category_resolve_calls_reset, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 128}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 256}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 384}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 512}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 640}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 512}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 768}},
    {category_resolve_calls_find_all, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_resolve_position, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 768}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 896}},
    {category_resolve_calls_all_entry, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_resolve_position, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 896}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 256}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 384}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 128}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 640}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 0}}, {-1, 0}},
    {category_resolve_calls_store, 4, {{-3, 0}, {-1, 0}, {-1, 1}, {category_resolve_node, 28}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_text, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_node, 0}}, {-1, 0}},
    {category_resolve_calls_reset, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 128}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 256}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 384}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 512}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 640}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 768}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 896}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 256}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 768}}, {-1, 0}},
    {category_resolve_calls_unit, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_known, 1, {{-3, 0}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 1024}},
    {category_resolve_calls_allocate, 1, {{-1, 88}}, {category_resolve_heap, 1152}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 1280}},
    {category_resolve_calls_find_all, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_resolve_position, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 1280}}, {-1, 0}},
    {category_resolve_calls_allocate, 1, {{-1, 33}}, {category_resolve_heap, 1408}},
    {category_resolve_calls_all_entry, 3, {{-3, 0}, {-2, 0}, {-2, 0}}, {category_resolve_position, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 1408}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 1024}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 1152}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 512}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 640}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 896}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 128}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 384}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_heap, 0}}, {-1, 0}},
    {category_resolve_calls_store, 4, {{-3, 0}, {-1, 0}, {-1, 1}, {category_resolve_node, 28}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_text, 0}}, {-1, 0}},
    {category_resolve_calls_release, 1, {{category_resolve_node, 0}}, {-1, 0}},
    {category_resolve_calls_reset, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases hnzwypwkxg.
// clang-format on

void keys() {
    for (const auto& row : category_key_cases) {
        UnitCategories categories{};
        const auto calls = std::span(category_key_calls).subspan(row.first_call, row.call_count);
        const bool delayed =
            std::ranges::count(calls, category_key_calls_find, &CategoryKeyCall::called) == 2;
        std::array<char, 32> canonical{};
        for (const auto& change :
             std::span(category_key_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == category_key_canonical)
                canonical[change.offset] = static_cast<char>(change.value);
        }
        auto& index = delayed ? categories.expressions : categories.names;
        if (row.result.buffer == category_key_existing) {
            categories.masks.emplace_back();
            categories.masks.front().fill(1);
            index.emplace(canonical.data() + 4, 1);
        }
        const auto* text = reinterpret_cast<const char*>(row.text_chars);
        OA_CHECK(category_expression(text) == delayed);
        const auto link = defs_get_category_mask(categories, text);
        UnitTable units;
        CategoryLookup lookup{units, categories};
        const auto names = lookup.names();
        const auto* named = names.category(names.context, text);
        OA_CHECK(named == (delayed ? nullptr : categories.masks.data()));
        OA_CHECK(categories.masks.size() == 1);
        OA_CHECK(index.contains(canonical.data() + 4));
        OA_CHECK(index.size() == 1 && link == 1);
        OA_CHECK(
            categories.masks.front()[0] == (row.result.buffer == category_key_existing ? 1u : 0u)
        );
    }
}

void membership() {
    for (const auto& row : category_member_cases) {
        UnitCategories categories;
        const auto* label = reinterpret_cast<const char*>(row.label_text);
        const auto group = defs_get_category_mask(categories, label);
        const auto all = defs_get_category_mask(categories, "ALL");
        std::ranges::copy(row.group_words, categories.masks[group - 1].begin());
        std::ranges::copy(row.all_words, categories.masks[all - 1].begin());
        auto expected = categories.masks;
        for (const auto& change :
             std::span(category_member_changes).subspan(row.first_change, row.change_count)) {
            auto& mask = expected[(change.buffer == category_member_group ? group : all) - 1];
            std::as_writable_bytes(std::span(mask))[change.offset] = std::byte{change.value};
        }
        LoadedUnit unit{};
        unit.def.id = row.cache_id;
        unit.assets.categories = {label, "ALL"};
        defs_load_category(categories, unit);
        OA_CHECK(row.call_count == unit.assets.categories.size());
        OA_CHECK(category_member_calls[row.first_call].result.buffer == category_member_group);
        OA_CHECK(category_member_calls[row.first_call + 1].result.buffer == category_member_all);
        OA_CHECK(categories.masks == expected);
    }
}

template <class Row, class Change>
CategoryMask recorded_mask(const Row& row, const Change& changes, int buffer) {
    CategoryMask expected{};
    auto bytes = std::as_writable_bytes(std::span(expected));
    std::ranges::fill(bytes, std::byte{0xa5});
    for (const auto& change : std::span(changes).subspan(row.first_change, row.change_count)) {
        if (change.buffer == buffer)
            bytes[change.offset] = std::byte{change.value};
    }
    return expected;
}

void named() {
    for (const auto& row : category_named_cases) {
        UnitCategories categories;
        const auto all = defs_get_category_mask(categories, "ALL");
        std::ranges::copy(row.all_mask, categories.masks[all - 1].begin());
        const auto calls = std::span(category_named_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(calls.front().called == category_named_calls_find_all);
        const auto writes = std::ranges::count_if(calls, [](const auto& call) {
            return call.called == category_named_calls_all_entry &&
                   call.result.buffer == category_named_write_pos;
        });
        OA_CHECK(writes == (row.found_place.buffer == category_named_entry ? 0 : 1));
        if (row.found_place.buffer == category_named_entry) {
            const auto existing = defs_get_category_mask(categories, "GROUP");
            categories.masks[existing - 1].fill(0xa5a5a5a5u);
        }
        categories.pending.emplace_back("GROUP", reinterpret_cast<const char*>(row.text_chars));
        defs_resolve_category_masks(categories, {});
        OA_CHECK(categories.pending.empty());
        OA_CHECK(categories.names.contains("GROUP"));
        OA_CHECK(categories.masks.size() == 2);
        OA_CHECK(
            categories.masks.back() ==
            recorded_mask(row, category_named_changes, category_named_mask)
        );
    }
}

void delayed() {
    for (const auto& row : category_resolve_cases) {
        UnitCategories categories;
        const auto all = defs_get_category_mask(categories, "ALL");
        std::ranges::copy(row.all_mask, categories.masks[all - 1].begin());
        const auto link =
            defs_get_category_mask(categories, reinterpret_cast<const char*>(row.text_chars));
        categories.masks[link - 1].fill(0xa5a5a5a5u);
        const auto calls =
            std::span(category_resolve_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(
            std::ranges::count(calls, category_resolve_calls_store, &CategoryResolveCall::called) ==
            row.count
        );
        OA_CHECK(calls.back().called == category_resolve_calls_reset);
        OA_CHECK(categories.expressions.size() == row.count);
        defs_resolve_category_masks(categories, {});
        OA_CHECK(row.count_written && categories.expressions.size() == row.count_after);
        OA_CHECK(
            categories.masks[link - 1] ==
            recorded_mask(row, category_resolve_changes, category_resolve_mask)
        );
    }
}

/// Checks single-type priority over a category and merging into a nonempty mask.
void profile_masks() {
    for (const auto& row : profile_mask_cases) {
        const auto calls = std::span(profile_mask_calls).subspan(row.first_call, row.call_count);
        const auto* name = reinterpret_cast<const char*>(row.text_key);
        UnitCategories table;
        const auto link = defs_get_category_mask(table, name);
        table.masks[link - 1] = std::to_array(row.group_words);
        UnitTable units;
        OA_CHECK(calls.front().called == profile_mask_calls_unit);
        if (const auto id = calls.front().result.offset) {
            units.units.resize(2);
            units.units[1].def.id = static_cast<uint16_t>(id);
            std::memcpy(units.units[1].def.unitname, name, sizeof row.text_key);
        } else {
            OA_CHECK(calls.back().called == profile_mask_calls_category);
        }
        CategoryLookup lookup{units, table};
        const auto names = lookup.names();
        OA_CHECK(names.unit(names.context, name) == calls.front().result.offset);
        auto bits = std::to_array(row.mask_bits);
        auto expected = bits;
        auto single = row.single_flag;
        for (const auto& change :
             std::span(profile_mask_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == profile_mask_mask)
                std::as_writable_bytes(std::span(expected))[change.offset] =
                    std::byte{change.value};
            else {
                OA_CHECK(change.buffer == profile_mask_single);
                std::as_writable_bytes(std::span(&single, 1))[change.offset] =
                    std::byte{change.value};
            }
        }
        const bool single_unit = defs_or_name_into_bitset(bits, name, units, table);
        OA_CHECK(static_cast<uint32_t>(single_unit) == single);
        OA_CHECK(bits == expected);
    }
}

/// A selection holds 512 types. A type past them is left out, by name as by category.
void type_past_mask() {
    UnitTable units;
    units.units.resize(2);
    auto& unit = units.units[1];
    std::memcpy(unit.def.unitname, "A", 2);
    unit.assets.categories = {"ALL"};
    for (const uint16_t id : {uint16_t{512}, uint16_t{65535}}) {
        unit.def.id = id;
        UnitCategories table;
        defs_load_category(table, unit);
        CategoryMask bits{};
        bits.fill(4);
        const auto before = bits;
        OA_CHECK(defs_or_name_into_bitset(bits, "A", units, table));
        OA_CHECK(bits == before);
        OA_CHECK(!defs_or_name_into_bitset(bits, "ALL", units, table));
        OA_CHECK(bits == before);
    }
}

void targets() {
    UnitTable units;
    units.units.resize(2);
    auto& unit = units.units[1];
    const auto& member = category_member_cases[0];
    unit.def.id = member.cache_id;
    const auto* label = reinterpret_cast<const char*>(member.label_text);
    unit.assets.categories = {label, "ALL"};
    unit.assets.bad_primary = label;
    unit.assets.bad_secondary = "ALL";
    unit.assets.no_target = label;
    UnitCategories categories;
    bind_unit_categories(categories, units);
    OA_CHECK(!units.units[0].def.bad_target_primary);
    OA_CHECK(unit.def.bad_target_primary == unit.def.no_target);
    OA_CHECK(unit.def.bad_target_secondary == categories.names.at("ALL"));
    OA_CHECK(unit.def.bad_target_special == categories.names.at("NONE"));
    OA_CHECK(unit.def.bad_target_primary == categories.names.at("FLYING"));
}
} // namespace

int main() {
    keys();
    membership();
    named();
    delayed();
    targets();
    profile_masks();
    type_past_mask();
    return oa::test::check_exit_status();
}
