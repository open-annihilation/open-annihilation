// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Directory matches, counts and the order of files in a Kingdoms search.

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

// Keep the long wildcard patterns intact in the case table.
// clang-format off

// Reference cases, generated: set tsyrxggzpy, 18 cases. Do not edit by hand.
enum WildcardBuffer : int8_t { wildcard_candidate, wildcard_pattern };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WildcardRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WildcardCase {
    const char* name{};
    WildcardRef candidate_arg{};
    WildcardRef pattern_arg{};
    uint8_t candidate_chars[11]{};
    int32_t result{};
};
inline constexpr WildcardCase wildcard_cases[] = {
    {"pattern ", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern *", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern **", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
    {"pattern ?", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
    {"pattern a", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern A", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
    {"pattern ??", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern ?*", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern a*b", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {65u, 120u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern a?c", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {65u, 120u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
    {"pattern *.tap", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 108u, 112u, 104u, 97u, 46u, 84u, 65u, 80u, 0u, 0u}, 1},
    {"pattern *.*", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 108u, 112u, 104u, 97u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
    {"pattern *a*b", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 97u, 98u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern *ab", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 97u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern ab**", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
    {"pattern ***************************************************************************************************a", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1},
    {"pattern ****************************************************************************************************a", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
    {"pattern *****************************************************************************************************a", {wildcard_candidate, 0}, {wildcard_pattern, 0}, {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0},
};
// End of reference cases tsyrxggzpy.

// Reference cases, generated: set tkwrkkvmsj, 2 cases. Do not edit by hand.
enum CountNormalBuffer : int8_t { count_normal_pattern, count_normal_cursor, count_normal_cursor_rows };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountNormalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CountNormalCase {
    const char* name{};
    CountNormalRef pattern_arg{};
    int32_t directories{};
    int32_t result{};
    /// Index into count_normal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CountNormalCase count_normal_cases[] = {
    {"maps\\*", {count_normal_pattern, 0}, 0, 4, 0, 2},
    {"maps\\*", {count_normal_pattern, 0}, -1, 1, 2, 2},
};
enum CountNormalCalled : uint8_t { count_normal_calls_normal, count_normal_calls_loose, count_normal_calls_close };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CountNormalCall {
    CountNormalCalled called{};
    uint8_t argument_count{};
    CountNormalRef arguments[2]{};
    CountNormalRef result{};
};
inline constexpr CountNormalCall count_normal_calls[] = {
    {count_normal_calls_normal, 2, {{count_normal_pattern, 0}, {-2, 0}}, {count_normal_cursor, 0}},
    {count_normal_calls_close, 1, {{count_normal_cursor, 0}}, {-1, 0}},
    {count_normal_calls_normal, 2, {{count_normal_pattern, 0}, {-2, 0}}, {count_normal_cursor, 0}},
    {count_normal_calls_close, 1, {{count_normal_cursor, 0}}, {-1, 0}},
};
// End of reference cases tkwrkkvmsj.

// Reference cases, generated: set ymsnnvryxw, 2 cases. Do not edit by hand.
enum CountLooseBuffer : int8_t { count_loose_pattern, count_loose_cursor, count_loose_cursor_rows };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountLooseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CountLooseCase {
    const char* name{};
    CountLooseRef pattern_arg{};
    int32_t directories{};
    int32_t result{};
    /// Index into count_loose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CountLooseCase count_loose_cases[] = {
    {"maps\\*", {count_loose_pattern, 0}, 0, 4, 0, 2},
    {"maps\\*", {count_loose_pattern, 0}, -1, 1, 2, 2},
};
enum CountLooseCalled : uint8_t { count_loose_calls_normal, count_loose_calls_loose, count_loose_calls_close };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CountLooseCall {
    CountLooseCalled called{};
    uint8_t argument_count{};
    CountLooseRef arguments[2]{};
    CountLooseRef result{};
};
inline constexpr CountLooseCall count_loose_calls[] = {
    {count_loose_calls_loose, 2, {{count_loose_pattern, 0}, {-2, 0}}, {count_loose_cursor, 0}},
    {count_loose_calls_close, 1, {{count_loose_cursor, 0}}, {-1, 0}},
    {count_loose_calls_loose, 2, {{count_loose_pattern, 0}, {-2, 0}}, {count_loose_cursor, 0}},
    {count_loose_calls_close, 1, {{count_loose_cursor, 0}}, {-1, 0}},
};
// End of reference cases ymsnnvryxw.

// Reference cases, generated: set zrttvsmjwg, 4 cases. Do not edit by hand.
enum CountEntriesBuffer : int8_t { count_entries_pattern, count_entries_cursor, count_entries_cursor_rows };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountEntriesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CountEntriesCase {
    const char* name{};
    CountEntriesRef pattern_arg{};
    int32_t directories{};
    int32_t mode{};
    int32_t result{};
    /// Index into count_entries_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CountEntriesCase count_entries_cases[] = {
    {"maps\\*", {count_entries_pattern, 0}, 0, 1, 4, 0, 2},
    {"maps\\*", {count_entries_pattern, 0}, 1, 0, 1, 2, 2},
    {"maps\\*.no", {count_entries_pattern, 0}, 0, 1, 0, 4, 1},
    {"maps\\*.tap", {count_entries_pattern, 0}, 1, 1, 0, 5, 2},
};
enum CountEntriesCalled : uint8_t { count_entries_calls_normal, count_entries_calls_loose, count_entries_calls_close };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CountEntriesCall {
    CountEntriesCalled called{};
    uint8_t argument_count{};
    CountEntriesRef arguments[2]{};
    CountEntriesRef result{};
};
inline constexpr CountEntriesCall count_entries_calls[] = {
    {count_entries_calls_normal, 2, {{count_entries_pattern, 0}, {-2, 0}}, {count_entries_cursor, 0}},
    {count_entries_calls_close, 1, {{count_entries_cursor, 0}}, {-1, 0}},
    {count_entries_calls_loose, 2, {{count_entries_pattern, 0}, {-2, 0}}, {count_entries_cursor, 0}},
    {count_entries_calls_close, 1, {{count_entries_cursor, 0}}, {-1, 0}},
    {count_entries_calls_normal, 2, {{count_entries_pattern, 0}, {-2, 0}}, {-1, 4294967295}},
    {count_entries_calls_normal, 2, {{count_entries_pattern, 0}, {-2, 0}}, {count_entries_cursor, 0}},
    {count_entries_calls_close, 1, {{count_entries_cursor, 0}}, {-1, 0}},
};
// End of reference cases zrttvsmjwg.

// Reference cases, generated: set jvwhvxqjkn, 2 cases. Do not edit by hand.
enum ListNormalBuffer : int8_t { list_normal_pattern, list_normal_names, list_normal_names_slots, list_normal_cursor, list_normal_cursor_rows, list_normal_strings };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListNormalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ListNormalCase {
    const char* name{};
    ListNormalRef pattern_arg{};
    ListNormalRef names_arg{};
    /// Index into list_normal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_normal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ListNormalCase list_normal_cases[] = {
    {"maps\\*", {list_normal_pattern, 0}, {list_normal_names, 0}, 0, 24, 0, 5},
    {"maps\\*.no", {list_normal_pattern, 0}, {list_normal_names, 0}, 24, 0, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListNormalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ListNormalChange list_normal_changes[] = {
    {list_normal_strings, 0, 0x01},
    {list_normal_strings, 4, 0x2e},
    {list_normal_strings, 5, 0x68},
    {list_normal_strings, 6, 0x69},
    {list_normal_strings, 7, 0x64},
    {list_normal_strings, 8, 0x64},
    {list_normal_strings, 9, 0x65},
    {list_normal_strings, 10, 0x6e},
    {list_normal_strings, 32, 0x01},
    {list_normal_strings, 36, 0x41},
    {list_normal_strings, 37, 0x6c},
    {list_normal_strings, 38, 0x70},
    {list_normal_strings, 39, 0x68},
    {list_normal_strings, 40, 0x61},
    {list_normal_strings, 41, 0x2e},
    {list_normal_strings, 42, 0x74},
    {list_normal_strings, 43, 0x61},
    {list_normal_strings, 44, 0x70},
    {list_normal_strings, 64, 0x01},
    {list_normal_strings, 68, 0x7a},
    {list_normal_strings, 69, 0x2e},
    {list_normal_strings, 70, 0x74},
    {list_normal_strings, 71, 0x78},
    {list_normal_strings, 72, 0x74},
};
enum ListNormalCalled : uint8_t { list_normal_calls_normal, list_normal_calls_loose, list_normal_calls_close, list_normal_calls_string_space };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListNormalCall {
    ListNormalCalled called{};
    uint8_t argument_count{};
    ListNormalRef arguments[2]{};
    ListNormalRef result{};
};
inline constexpr ListNormalCall list_normal_calls[] = {
    {list_normal_calls_normal, 2, {{list_normal_pattern, 0}, {-2, 0}}, {list_normal_cursor, 0}},
    {list_normal_calls_string_space, 1, {{-1, 12}}, {list_normal_strings, 0}},
    {list_normal_calls_string_space, 1, {{-1, 14}}, {list_normal_strings, 32}},
    {list_normal_calls_string_space, 1, {{-1, 10}}, {list_normal_strings, 64}},
    {list_normal_calls_close, 1, {{list_normal_cursor, 0}}, {-1, 0}},
    {list_normal_calls_normal, 2, {{list_normal_pattern, 0}, {-2, 0}}, {-1, 4294967295}},
};
// End of reference cases jvwhvxqjkn.

// Reference cases, generated: set zgxknpnphx, 2 cases. Do not edit by hand.
enum ListLooseBuffer : int8_t { list_loose_pattern, list_loose_names, list_loose_names_slots, list_loose_cursor, list_loose_cursor_rows, list_loose_strings };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListLooseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ListLooseCase {
    const char* name{};
    ListLooseRef pattern_arg{};
    ListLooseRef names_arg{};
    /// Index into list_loose_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_loose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ListLooseCase list_loose_cases[] = {
    {"maps\\*", {list_loose_pattern, 0}, {list_loose_names, 0}, 0, 24, 0, 5},
    {"maps\\*.no", {list_loose_pattern, 0}, {list_loose_names, 0}, 24, 0, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListLooseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ListLooseChange list_loose_changes[] = {
    {list_loose_strings, 0, 0x01},
    {list_loose_strings, 4, 0x2e},
    {list_loose_strings, 5, 0x68},
    {list_loose_strings, 6, 0x69},
    {list_loose_strings, 7, 0x64},
    {list_loose_strings, 8, 0x64},
    {list_loose_strings, 9, 0x65},
    {list_loose_strings, 10, 0x6e},
    {list_loose_strings, 32, 0x01},
    {list_loose_strings, 36, 0x41},
    {list_loose_strings, 37, 0x6c},
    {list_loose_strings, 38, 0x70},
    {list_loose_strings, 39, 0x68},
    {list_loose_strings, 40, 0x61},
    {list_loose_strings, 41, 0x2e},
    {list_loose_strings, 42, 0x74},
    {list_loose_strings, 43, 0x61},
    {list_loose_strings, 44, 0x70},
    {list_loose_strings, 64, 0x01},
    {list_loose_strings, 68, 0x7a},
    {list_loose_strings, 69, 0x2e},
    {list_loose_strings, 70, 0x74},
    {list_loose_strings, 71, 0x78},
    {list_loose_strings, 72, 0x74},
};
enum ListLooseCalled : uint8_t { list_loose_calls_normal, list_loose_calls_loose, list_loose_calls_close, list_loose_calls_string_space };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListLooseCall {
    ListLooseCalled called{};
    uint8_t argument_count{};
    ListLooseRef arguments[2]{};
    ListLooseRef result{};
};
inline constexpr ListLooseCall list_loose_calls[] = {
    {list_loose_calls_loose, 2, {{list_loose_pattern, 0}, {-2, 0}}, {list_loose_cursor, 0}},
    {list_loose_calls_string_space, 1, {{-1, 12}}, {list_loose_strings, 0}},
    {list_loose_calls_string_space, 1, {{-1, 14}}, {list_loose_strings, 32}},
    {list_loose_calls_string_space, 1, {{-1, 10}}, {list_loose_strings, 64}},
    {list_loose_calls_close, 1, {{list_loose_cursor, 0}}, {-1, 0}},
    {list_loose_calls_loose, 2, {{list_loose_pattern, 0}, {-2, 0}}, {-1, 4294967295}},
};
// End of reference cases zgxknpnphx.

// Reference cases, generated: set tmkzyxvrzs, 3 cases. Do not edit by hand.
enum WalkTreeBuffer : int8_t { walk_tree_root, walk_tree_pattern, walk_tree_names, walk_tree_names_slots, walk_tree_cursor, walk_tree_cursor_rows, walk_tree_child, walk_tree_child_rows, walk_tree_strings };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WalkTreeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WalkTreeCase {
    const char* name{};
    WalkTreeRef root_arg{};
    WalkTreeRef pattern_arg{};
    WalkTreeRef names_arg{};
    /// Index into walk_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_tree_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WalkTreeCase walk_tree_cases[] = {
    {"*.tap", {walk_tree_root, 0}, {walk_tree_pattern, 0}, {walk_tree_names, 0}, 0, 35, 0, 10},
    {"*.no", {walk_tree_root, 0}, {walk_tree_pattern, 0}, {walk_tree_names, 0}, 35, 0, 10, 8},
    {"*", {walk_tree_root, 0}, {walk_tree_pattern, 0}, {walk_tree_names, 0}, 35, 59, 18, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WalkTreeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WalkTreeChange walk_tree_changes[] = {
    {walk_tree_strings, 0, 0x01},
    {walk_tree_strings, 4, 0x6d},
    {walk_tree_strings, 5, 0x61},
    {walk_tree_strings, 6, 0x70},
    {walk_tree_strings, 7, 0x73},
    {walk_tree_strings, 8, 0x5c},
    {walk_tree_strings, 9, 0x41},
    {walk_tree_strings, 10, 0x6c},
    {walk_tree_strings, 11, 0x70},
    {walk_tree_strings, 12, 0x68},
    {walk_tree_strings, 13, 0x61},
    {walk_tree_strings, 14, 0x2e},
    {walk_tree_strings, 15, 0x74},
    {walk_tree_strings, 16, 0x61},
    {walk_tree_strings, 17, 0x70},
    {walk_tree_strings, 32, 0x01},
    {walk_tree_strings, 36, 0x6d},
    {walk_tree_strings, 37, 0x61},
    {walk_tree_strings, 38, 0x70},
    {walk_tree_strings, 39, 0x73},
    {walk_tree_strings, 40, 0x5c},
    {walk_tree_strings, 41, 0x47},
    {walk_tree_strings, 42, 0x72},
    {walk_tree_strings, 43, 0x6f},
    {walk_tree_strings, 44, 0x75},
    {walk_tree_strings, 45, 0x70},
    {walk_tree_strings, 46, 0x5c},
    {walk_tree_strings, 47, 0x4c},
    {walk_tree_strings, 48, 0x65},
    {walk_tree_strings, 49, 0x61},
    {walk_tree_strings, 50, 0x66},
    {walk_tree_strings, 51, 0x2e},
    {walk_tree_strings, 52, 0x54},
    {walk_tree_strings, 53, 0x41},
    {walk_tree_strings, 54, 0x50},
    {walk_tree_strings, 0, 0x01},
    {walk_tree_strings, 4, 0x6d},
    {walk_tree_strings, 5, 0x61},
    {walk_tree_strings, 6, 0x70},
    {walk_tree_strings, 7, 0x73},
    {walk_tree_strings, 8, 0x5c},
    {walk_tree_strings, 9, 0x2e},
    {walk_tree_strings, 10, 0x68},
    {walk_tree_strings, 11, 0x69},
    {walk_tree_strings, 12, 0x64},
    {walk_tree_strings, 13, 0x64},
    {walk_tree_strings, 14, 0x65},
    {walk_tree_strings, 15, 0x6e},
    {walk_tree_strings, 32, 0x01},
    {walk_tree_strings, 36, 0x6d},
    {walk_tree_strings, 37, 0x61},
    {walk_tree_strings, 38, 0x70},
    {walk_tree_strings, 39, 0x73},
    {walk_tree_strings, 40, 0x5c},
    {walk_tree_strings, 41, 0x41},
    {walk_tree_strings, 42, 0x6c},
    {walk_tree_strings, 43, 0x70},
    {walk_tree_strings, 44, 0x68},
    {walk_tree_strings, 45, 0x61},
    {walk_tree_strings, 46, 0x2e},
    {walk_tree_strings, 47, 0x74},
    {walk_tree_strings, 48, 0x61},
    {walk_tree_strings, 49, 0x70},
    {walk_tree_strings, 64, 0x01},
    {walk_tree_strings, 68, 0x6d},
    {walk_tree_strings, 69, 0x61},
    {walk_tree_strings, 70, 0x70},
    {walk_tree_strings, 71, 0x73},
    {walk_tree_strings, 72, 0x5c},
    {walk_tree_strings, 73, 0x47},
    {walk_tree_strings, 74, 0x72},
    {walk_tree_strings, 75, 0x6f},
    {walk_tree_strings, 76, 0x75},
    {walk_tree_strings, 77, 0x70},
    {walk_tree_strings, 78, 0x5c},
    {walk_tree_strings, 79, 0x4c},
    {walk_tree_strings, 80, 0x65},
    {walk_tree_strings, 81, 0x61},
    {walk_tree_strings, 82, 0x66},
    {walk_tree_strings, 83, 0x2e},
    {walk_tree_strings, 84, 0x54},
    {walk_tree_strings, 85, 0x41},
    {walk_tree_strings, 86, 0x50},
    {walk_tree_strings, 96, 0x01},
    {walk_tree_strings, 100, 0x6d},
    {walk_tree_strings, 101, 0x61},
    {walk_tree_strings, 102, 0x70},
    {walk_tree_strings, 103, 0x73},
    {walk_tree_strings, 104, 0x5c},
    {walk_tree_strings, 105, 0x7a},
    {walk_tree_strings, 106, 0x2e},
    {walk_tree_strings, 107, 0x74},
    {walk_tree_strings, 108, 0x78},
    {walk_tree_strings, 109, 0x74},
};
enum WalkTreeCalled : uint8_t { walk_tree_calls_allocate, walk_tree_calls_key, walk_tree_calls_collect, walk_tree_calls_release, walk_tree_calls_close, walk_tree_calls_string_space };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WalkTreeCall {
    WalkTreeCalled called{};
    uint8_t argument_count{};
    WalkTreeRef arguments[3]{};
    WalkTreeRef result{};
};
inline constexpr WalkTreeCall walk_tree_calls[] = {
    {walk_tree_calls_allocate, 1, {{-1, 21}}, {walk_tree_cursor, 0}},
    {walk_tree_calls_key, 0, {}, {-1, 0}},
    {walk_tree_calls_collect, 3, {{walk_tree_cursor, 0}, {-2, 0}, {-1, 0}}, {walk_tree_cursor, 0}},
    {walk_tree_calls_string_space, 1, {{-1, 19}}, {walk_tree_strings, 0}},
    {walk_tree_calls_allocate, 1, {{-1, 21}}, {walk_tree_child, 0}},
    {walk_tree_calls_key, 0, {}, {-1, 0}},
    {walk_tree_calls_collect, 3, {{walk_tree_child, 0}, {-2, 0}, {-1, 0}}, {walk_tree_child, 0}},
    {walk_tree_calls_string_space, 1, {{-1, 24}}, {walk_tree_strings, 32}},
    {walk_tree_calls_close, 1, {{walk_tree_child, 0}}, {-1, 0}},
    {walk_tree_calls_close, 1, {{walk_tree_cursor, 0}}, {-1, 0}},
    {walk_tree_calls_allocate, 1, {{-1, 21}}, {walk_tree_cursor, 0}},
    {walk_tree_calls_key, 0, {}, {-1, 0}},
    {walk_tree_calls_collect, 3, {{walk_tree_cursor, 0}, {-2, 0}, {-1, 0}}, {walk_tree_cursor, 0}},
    {walk_tree_calls_allocate, 1, {{-1, 21}}, {walk_tree_child, 0}},
    {walk_tree_calls_key, 0, {}, {-1, 0}},
    {walk_tree_calls_collect, 3, {{walk_tree_child, 0}, {-2, 0}, {-1, 0}}, {walk_tree_child, 0}},
    {walk_tree_calls_close, 1, {{walk_tree_child, 0}}, {-1, 0}},
    {walk_tree_calls_close, 1, {{walk_tree_cursor, 0}}, {-1, 0}},
    {walk_tree_calls_allocate, 1, {{-1, 21}}, {walk_tree_cursor, 0}},
    {walk_tree_calls_key, 0, {}, {-1, 0}},
    {walk_tree_calls_collect, 3, {{walk_tree_cursor, 0}, {-2, 0}, {-1, 0}}, {walk_tree_cursor, 0}},
    {walk_tree_calls_string_space, 1, {{-1, 17}}, {walk_tree_strings, 0}},
    {walk_tree_calls_string_space, 1, {{-1, 19}}, {walk_tree_strings, 32}},
    {walk_tree_calls_allocate, 1, {{-1, 21}}, {walk_tree_child, 0}},
    {walk_tree_calls_key, 0, {}, {-1, 0}},
    {walk_tree_calls_collect, 3, {{walk_tree_child, 0}, {-2, 0}, {-1, 0}}, {walk_tree_child, 0}},
    {walk_tree_calls_string_space, 1, {{-1, 24}}, {walk_tree_strings, 64}},
    {walk_tree_calls_close, 1, {{walk_tree_child, 0}}, {-1, 0}},
    {walk_tree_calls_string_space, 1, {{-1, 15}}, {walk_tree_strings, 96}},
    {walk_tree_calls_close, 1, {{walk_tree_cursor, 0}}, {-1, 0}},
};
// End of reference cases tmkzyxvrzs.

// Reference cases, generated: set kmgqmjphnv, 3 cases. Do not edit by hand.
enum TreeMatchBuffer : int8_t { tree_match_pattern, tree_match_files, tree_match_files_slots, tree_match_folders, tree_match_folders_slots, tree_match_tree, tree_match_branch, tree_match_leaf, tree_match_dir_name, tree_match_file_name, tree_match_strings };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TreeMatchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TreeMatchCase {
    const char* name{};
    TreeMatchRef pattern_arg{};
    TreeMatchRef files_arg{};
    TreeMatchRef folders_arg{};
    TreeMatchRef tree_arg{};
    uint32_t tree_child_count{};
    uint32_t tree_file_count{};
    uint32_t branch_count{};
    /// Index into tree_match_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tree_match_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TreeMatchCase tree_match_cases[] = {
    {"*.*", {tree_match_pattern, 0}, {tree_match_files, 0}, {tree_match_folders, 0}, {tree_match_tree, 0}, 1u, 0u, 1u, 0, 6, 0, 1},
    {"gRoUp\\*.tap", {tree_match_pattern, 0}, {tree_match_files, 0}, {tree_match_folders, 0}, {tree_match_tree, 0}, 1u, 0u, 1u, 6, 9, 1, 1},
    {"group\\*.no", {tree_match_pattern, 0}, {tree_match_files, 0}, {tree_match_folders, 0}, {tree_match_tree, 0}, 1u, 0u, 1u, 15, 0, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TreeMatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TreeMatchChange tree_match_changes[] = {
    {tree_match_strings, 0, 0x01},
    {tree_match_strings, 4, 0x47},
    {tree_match_strings, 5, 0x72},
    {tree_match_strings, 6, 0x6f},
    {tree_match_strings, 7, 0x75},
    {tree_match_strings, 8, 0x70},
    {tree_match_strings, 0, 0x01},
    {tree_match_strings, 4, 0x4c},
    {tree_match_strings, 5, 0x65},
    {tree_match_strings, 6, 0x61},
    {tree_match_strings, 7, 0x66},
    {tree_match_strings, 8, 0x2e},
    {tree_match_strings, 9, 0x54},
    {tree_match_strings, 10, 0x41},
    {tree_match_strings, 11, 0x50},
};
enum TreeMatchCalled : uint8_t { tree_match_calls_string_space };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TreeMatchCall {
    TreeMatchCalled called{};
    uint8_t argument_count{};
    TreeMatchRef arguments[1]{};
    TreeMatchRef result{};
};
inline constexpr TreeMatchCall tree_match_calls[] = {
    {tree_match_calls_string_space, 1, {{-1, 10}}, {tree_match_strings, 0}},
    {tree_match_calls_string_space, 1, {{-1, 13}}, {tree_match_strings, 0}},
};
// End of reference cases kmgqmjphnv.

// Reference cases, generated: set gjtsypxsrq, 2 cases. Do not edit by hand.
enum FirstNormalBuffer : int8_t { first_normal_pattern, first_normal_cursor, first_normal_cursor_rows, first_normal_record };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FirstNormalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FirstNormalCase {
    const char* name{};
    FirstNormalRef pattern_arg{};
    FirstNormalRef record_arg{};
    FirstNormalRef result{};
    /// Index into first_normal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FirstNormalCase first_normal_cases[] = {
    {"maps\\*.tap", {first_normal_pattern, 0}, {first_normal_record, 0}, {-1, 4294967295}, 0, 5},
    {"maps\\*.no", {first_normal_pattern, 0}, {first_normal_record, 0}, {-1, 4294967295}, 5, 5},
};
enum FirstNormalCalled : uint8_t { first_normal_calls_allocate, first_normal_calls_key, first_normal_calls_collect, first_normal_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FirstNormalCall {
    FirstNormalCalled called{};
    uint8_t argument_count{};
    FirstNormalRef arguments[3]{};
    FirstNormalRef result{};
};
inline constexpr FirstNormalCall first_normal_calls[] = {
    {first_normal_calls_allocate, 1, {{-1, 21}}, {first_normal_cursor, 0}},
    {first_normal_calls_key, 0, {}, {-1, 1}},
    {first_normal_calls_collect, 3, {{first_normal_cursor, 0}, {first_normal_pattern, 0}, {-1, 1}}, {first_normal_cursor, 0}},
    {first_normal_calls_release, 1, {{first_normal_cursor_rows, 0}}, {-1, 0}},
    {first_normal_calls_release, 1, {{first_normal_cursor, 0}}, {-1, 0}},
    {first_normal_calls_allocate, 1, {{-1, 21}}, {first_normal_cursor, 0}},
    {first_normal_calls_key, 0, {}, {-1, 1}},
    {first_normal_calls_collect, 3, {{first_normal_cursor, 0}, {first_normal_pattern, 0}, {-1, 1}}, {first_normal_cursor, 0}},
    {first_normal_calls_release, 1, {{first_normal_cursor_rows, 0}}, {-1, 0}},
    {first_normal_calls_release, 1, {{first_normal_cursor, 0}}, {-1, 0}},
};
// End of reference cases gjtsypxsrq.

// Reference cases, generated: set hkvzjxhnrj, 2 cases. Do not edit by hand.
enum FirstLooseBuffer : int8_t { first_loose_pattern, first_loose_cursor, first_loose_cursor_rows, first_loose_record };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FirstLooseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FirstLooseCase {
    const char* name{};
    FirstLooseRef pattern_arg{};
    FirstLooseRef record_arg{};
    FirstLooseRef result{};
    /// Index into first_loose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FirstLooseCase first_loose_cases[] = {
    {"maps\\*.tap", {first_loose_pattern, 0}, {first_loose_record, 0}, {first_loose_cursor, 0}, 0, 2},
    {"maps\\*.no", {first_loose_pattern, 0}, {first_loose_record, 0}, {-1, 4294967295}, 2, 4},
};
enum FirstLooseCalled : uint8_t { first_loose_calls_allocate, first_loose_calls_key, first_loose_calls_collect, first_loose_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FirstLooseCall {
    FirstLooseCalled called{};
    uint8_t argument_count{};
    FirstLooseRef arguments[3]{};
    FirstLooseRef result{};
};
inline constexpr FirstLooseCall first_loose_calls[] = {
    {first_loose_calls_allocate, 1, {{-1, 21}}, {first_loose_cursor, 0}},
    {first_loose_calls_collect, 3, {{first_loose_cursor, 0}, {first_loose_pattern, 0}, {-1, 0}}, {first_loose_cursor, 0}},
    {first_loose_calls_allocate, 1, {{-1, 21}}, {first_loose_cursor, 0}},
    {first_loose_calls_collect, 3, {{first_loose_cursor, 0}, {first_loose_pattern, 0}, {-1, 0}}, {first_loose_cursor, 0}},
    {first_loose_calls_release, 1, {{first_loose_cursor_rows, 0}}, {-1, 0}},
    {first_loose_calls_release, 1, {{first_loose_cursor, 0}}, {-1, 0}},
};
// End of reference cases hkvzjxhnrj.

// Reference cases, generated: set xggmnqnzpq, 2 cases. Do not edit by hand.
enum EntryAvailableBuffer : int8_t { entry_available_cursor, entry_available_cursor_rows, entry_available_record };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EntryAvailableRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EntryAvailableCase {
    const char* name{};
    EntryAvailableRef cursor_arg{};
    EntryAvailableRef record_arg{};
    uint8_t result{};
};
inline constexpr EntryAvailableCase entry_available_cases[] = {
    {"maps\\*.tap", {entry_available_cursor, 0}, {entry_available_record, 0}, 1u},
    {"maps\\*.tap", {entry_available_cursor, 0}, {entry_available_record, 0}, 0u},
};
// End of reference cases xggmnqnzpq.

// Reference cases, generated: set svypwgrrwg, 2 cases. Do not edit by hand.
enum NextAvailableBuffer : int8_t { next_available_cursor, next_available_cursor_rows, next_available_record };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NextAvailableRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NextAvailableCase {
    const char* name{};
    NextAvailableRef cursor_arg{};
    NextAvailableRef record_arg{};
    int32_t result{};
};
inline constexpr NextAvailableCase next_available_cases[] = {
    {"maps\\*.tap", {next_available_cursor, 0}, {next_available_record, 0}, 0},
    {"maps\\*.tap", {next_available_cursor, 0}, {next_available_record, 0}, -1},
};
// End of reference cases svypwgrrwg.


// clang-format on

namespace fs = std::filesystem;

/// Checks the pattern in each case name against its candidate, including the state limit.
void check_patterns() {
    constexpr std::string_view prefix = "pattern ";
    for (const auto& sample : wildcard_cases) {
        const std::string_view pattern(sample.name);
        const auto* candidate = reinterpret_cast<const char*>(sample.candidate_chars);
        const auto matches = oa::match_wildcard(candidate, pattern.substr(prefix.size()));
        OA_CHECK(static_cast<int32_t>(matches) == sample.result);
    }
}

/// Collects the names in allocation order, including nested searches.
std::vector<std::string>
recorded_names(const auto& sample, const auto& changes, const auto& calls, auto string_space) {
    std::array<char, 256> bytes{};
    for (const auto& change : std::span(changes).subspan(sample.first_change, sample.change_count))
        bytes.at(change.offset) = static_cast<char>(change.value);

    std::vector<std::string> names;
    for (const auto& call : std::span(calls).subspan(sample.first_call, sample.call_count)) {
        if (call.called != string_space)
            continue;
        // Each string starts with its reference count and ends with a zero.
        const auto start = static_cast<std::size_t>(call.result.offset);
        const auto size = static_cast<std::size_t>(call.arguments[0].offset);
        constexpr auto count_bytes = sizeof(uint32_t);
        names.emplace_back(bytes.data() + start + count_bytes, size - count_bytes - 1);
    }
    return names;
}

/// Checks whether a search finds a first entry and which loose-file rule it uses.
void check_first(
    const oa::AssetStore& store,
    const auto& sample,
    const auto& calls,
    auto collect,
    oa::LoosePolicy policy
) {
    const auto entries = store.find(sample.name, oa::FindScope{.loose = policy});
    OA_CHECK(entries.empty() == (sample.result.offset == UINT32_MAX));
    for (const auto& call : std::span(calls).subspan(sample.first_call, sample.call_count)) {
        if (call.called == collect)
            OA_CHECK(
                (policy == oa::LoosePolicy::skip_when_keyed) == (call.arguments[2].offset != 0)
            );
    }
}

/// Checks the first slot and the end of a one-file listing.
void check_positions(const oa::AssetStore& store) {
    std::size_t index = 0;
    for (const auto& sample : entry_available_cases) {
        const auto entries = store.find(sample.name);
        OA_CHECK((index < entries.size()) == (sample.result != 0));
        ++index;
    }
    index = 0;
    for (const auto& sample : next_available_cases) {
        const auto entries = store.find(sample.name);
        OA_CHECK((index < entries.size()) == (sample.result == 0));
        ++index;
    }
}

/// Checks the count and whether the find returned a handle in the requested mode.
void check_count(
    const oa::AssetStore& store,
    const oa::AssetStore& keyed,
    const auto& sample,
    const auto& calls,
    auto loose_open
) {
    OA_CHECK(store.count_entries(sample.name, sample.directories != 0) == sample.result);
    const auto& first = calls[sample.first_call];
    const bool loose = first.called == loose_open;
    oa::FindScope scope{};
    scope.loose = loose ? oa::LoosePolicy::prefer_loose : oa::LoosePolicy::skip_when_keyed;
    const auto entries = (loose ? keyed : store).find(sample.name, scope);
    OA_CHECK(entries.empty() == (first.result.offset == UINT32_MAX));
}

/// Takes just the file names from a search in the requested scope.
std::vector<std::string>
file_names(const oa::AssetStore& store, const char* pattern, oa::LoosePolicy loose) {
    oa::FindScope scope{};
    scope.loose = loose;
    std::vector<std::string> names;
    for (const auto& entry : store.find(pattern, scope))
        if (!entry.directory)
            names.push_back(entry.name);
    return names;
}

/// Checks the two search modes, including a loose file whose name begins with a dot.
void check_lists(const oa::AssetStore& store, const oa::AssetStore& keyed) {
    for (const auto& sample : list_normal_cases) {
        const auto expected = recorded_names(
            sample, list_normal_changes, list_normal_calls, list_normal_calls_string_space
        );
        OA_CHECK(file_names(store, sample.name, oa::LoosePolicy::skip_when_keyed) == expected);
    }
    for (const auto& sample : list_loose_cases) {
        const auto expected = recorded_names(
            sample, list_loose_changes, list_loose_calls, list_loose_calls_string_space
        );
        OA_CHECK(file_names(keyed, sample.name, oa::LoosePolicy::prefer_loose) == expected);
    }
}

/// Checks search order and the spelling of the paths, including the recursive step.
void check_paths(oa::AssetStore& store) {
    std::vector<std::string> lookups;
    store.observe_lookups({&lookups, [](void* context, std::string_view name) {
                               static_cast<std::vector<std::string>*>(context)->emplace_back(name);
                           }});
    for (const auto& sample : walk_tree_cases) {
        lookups.clear();
        const auto expected = recorded_names(
            sample, walk_tree_changes, walk_tree_calls, walk_tree_calls_string_space
        );
        OA_CHECK(store.scan_recursive("maps", sample.name) == expected);
        OA_CHECK((lookups == std::vector<std::string>{"maps\\*", "maps\\Group\\*"}));
    }
    store.observe_lookups({});
}

/// Checks a single archive's directory, case-insensitive child lookup and whole-name wildcards.
void check_archive(const fs::path& root) {
    const oa::HpiWriteFile files[] = {{"Group/Leaf.TAP", {1}, 0}};
    const auto bytes = oa::write_hpi(files);
    const auto path = root / "tree.hpi";
    std::ofstream(path, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    oa::AssetStore store(root);
    (void)store.discover(oa::kingdoms_discovery_plan());
    store.mount(path);
    for (const auto& sample : tree_match_cases) {
        std::vector<std::string> names;
        for (const auto& entry : store.find(sample.name, oa::FindScope{0, false}))
            names.push_back(entry.name);
        OA_CHECK(
            names == recorded_names(
                         sample, tree_match_changes, tree_match_calls, tree_match_calls_string_space
                     )
        );
    }
}

/// Builds a loose tree, then activates the key for a second view of it.
void check_searches(const fs::path& root) {
    const auto maps = root / "maps";
    fs::create_directories(maps / "Group");
    std::ofstream(maps / ".hidden") << "ab";
    std::ofstream(maps / "Alpha.tap") << "abc";
    std::ofstream(maps / "z.txt") << "abcd";
    std::ofstream(maps / "Group" / "Leaf.TAP") << "a";
    oa::AssetStore store(root);
    (void)store.discover(oa::kingdoms_discovery_plan());
    check_paths(store);

    constexpr char key[] = "\x30\x0c\x02\x01\x17\x02\x01\x0b\x02\x01\x02\x02\x01\x08";
    std::ofstream(root / "Kingdoms.key", std::ios::binary).write(key, sizeof key - 1);
    oa::AssetStore keyed(root);
    (void)keyed.discover(oa::kingdoms_discovery_plan());
    check_positions(store);
    for (const auto& sample : first_normal_cases)
        check_first(
            keyed,
            sample,
            first_normal_calls,
            first_normal_calls_collect,
            oa::LoosePolicy::skip_when_keyed
        );
    for (const auto& sample : first_loose_cases)
        check_first(
            keyed,
            sample,
            first_loose_calls,
            first_loose_calls_collect,
            oa::LoosePolicy::prefer_loose
        );
    for (const auto& sample : count_normal_cases)
        check_count(store, keyed, sample, count_normal_calls, count_normal_calls_loose);
    for (const auto& sample : count_loose_cases)
        check_count(store, keyed, sample, count_loose_calls, count_loose_calls_loose);
    for (const auto& sample : count_entries_cases)
        check_count(store, keyed, sample, count_entries_calls, count_entries_calls_loose);
    check_lists(store, keyed);
}

} // namespace

int main() {
    check_patterns();
    const auto root = oa::test::make_scratch_directory("kingdoms-directory");
    check_searches(root);
    check_archive(root);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
