// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks battle actions on a desktop with an owner-managed window tree.
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace menus = oa::kingdoms::ui::ingame_menus;
namespace gui = oa::kingdoms::ui::gui;
namespace front = oa::kingdoms::ui::frontend;
namespace screens = front::screens;
using namespace std::string_view_literals;

// Reference cases, generated: set xytkjhmtvq, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TruthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TruthCase {
    TruthRef result{};
};

inline constexpr TruthCase truth_cases[] = {
    {{-3, 0}},
};

// End of reference cases xytkjhmtvq.
// Reference cases, generated: set qmvtwnqxzk, 2 cases. Do not edit by hand.
enum LocaleBuffer : int8_t { locale_fmt, locale_source, locale_copies };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LocaleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LocaleCase {
    LocaleRef target{};
    LocaleRef facet{};
    LocaleRef source_parts[3]{};
    uint8_t source_marks[4]{};
    /// Index into locale_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into locale_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LocaleCase locale_cases[] = {
    {{locale_fmt, 0},
     {locale_source, 0},
     {{locale_source, 12}, {locale_source, 13}, {locale_source, 14}},
     {44u, 46u, 3u, 2u},
     0,
     25,
     0,
     4},
    {{locale_fmt, 0},
     {locale_source, 0},
     {{locale_source, 12}, {locale_source, 13}, {locale_source, 14}},
     {46u, 0u, 0u, 0u},
     25,
     23,
     4,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LocaleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LocaleChange locale_changes[] = {
    {locale_fmt, 8, 0x00},     {locale_fmt, 9, 0x12},     {locale_fmt, 10, 0x00},
    {locale_fmt, 11, 0x38},    {locale_fmt, 12, 0x2c},    {locale_fmt, 13, 0x2e},
    {locale_fmt, 16, 0x08},    {locale_fmt, 17, 0x12},    {locale_fmt, 18, 0x00},
    {locale_fmt, 19, 0x38},    {locale_fmt, 20, 0x10},    {locale_fmt, 21, 0x12},
    {locale_fmt, 22, 0x00},    {locale_fmt, 23, 0x38},    {locale_copies, 0, 0x03},
    {locale_copies, 1, 0x02},  {locale_copies, 8, 0x66},  {locale_copies, 9, 0x61},
    {locale_copies, 10, 0x6c}, {locale_copies, 11, 0x73}, {locale_copies, 12, 0x65},
    {locale_copies, 16, 0x74}, {locale_copies, 17, 0x72}, {locale_copies, 18, 0x75},
    {locale_copies, 19, 0x65}, {locale_fmt, 8, 0x00},     {locale_fmt, 9, 0x12},
    {locale_fmt, 10, 0x00},    {locale_fmt, 11, 0x38},    {locale_fmt, 12, 0x2e},
    {locale_fmt, 13, 0x00},    {locale_fmt, 16, 0x08},    {locale_fmt, 17, 0x12},
    {locale_fmt, 18, 0x00},    {locale_fmt, 19, 0x38},    {locale_fmt, 20, 0x10},
    {locale_fmt, 21, 0x12},    {locale_fmt, 22, 0x00},    {locale_fmt, 23, 0x38},
    {locale_copies, 8, 0x66},  {locale_copies, 9, 0x61},  {locale_copies, 10, 0x6c},
    {locale_copies, 11, 0x73}, {locale_copies, 12, 0x65}, {locale_copies, 16, 0x74},
    {locale_copies, 17, 0x72}, {locale_copies, 18, 0x75}, {locale_copies, 19, 0x65},
};

enum LocaleCalled : uint8_t { locale_calls_numeric, locale_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LocaleCall {
    LocaleCalled called{};
    uint8_t argument_count{};
    LocaleRef arguments[1]{};
    LocaleRef result{};
};

inline constexpr LocaleCall locale_calls[] = {
    {locale_calls_numeric, 1, {{locale_source, 0}}, {locale_source, 0}},
    {locale_calls_allocate, 1, {{-1, 3}}, {locale_copies, 0}},
    {locale_calls_allocate, 1, {{-1, 6}}, {locale_copies, 8}},
    {locale_calls_allocate, 1, {{-1, 5}}, {locale_copies, 16}},
    {locale_calls_numeric, 1, {{locale_source, 0}}, {locale_source, 0}},
    {locale_calls_allocate, 1, {{-1, 1}}, {locale_copies, 0}},
    {locale_calls_allocate, 1, {{-1, 6}}, {locale_copies, 8}},
    {locale_calls_allocate, 1, {{-1, 5}}, {locale_copies, 16}},
};

// End of reference cases qmvtwnqxzk.
// Reference cases, generated: set tsgzqwtjjj, 10 cases. Do not edit by hand.
enum TailBuffer : int8_t { tail_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TailRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TailCase {
    TailRef path{};
    uint8_t text_path[20]{};
    TailRef result{};
};

inline constexpr TailCase tail_cases[] = {
    {{tail_text, 2},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 2}},
    {{tail_text, 2},
     {97u, 98u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 2}},
    {{tail_text, 2},
     {97u, 92u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 4}},
    {{tail_text, 2},
     {111u, 110u, 101u, 92u, 116u, 119u, 111u, 92u, 116u, 104u,
      114u, 101u, 101u, 0u,  0u,   0u,   0u,   0u,  0u,   0u},
     {tail_text, 10}},
    {{tail_text, 2},
     {120u, 120u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 2}},
    {{tail_text, 2},
     {92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 2}},
    {{tail_text, 2},
     {92u, 122u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 3}},
    {{tail_text, 2},
     {97u, 47u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 2}},
    {{tail_text, 2},
     {120u, 92u, 92u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 4}},
    {{tail_text, 2},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {tail_text, 1}},
};

// End of reference cases tsgzqwtjjj.
// Reference cases, generated: set yzkpssxphn, 117 cases. Do not edit by hand.
enum FilenameBuffer : int8_t { filename_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FilenameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FilenameCase {
    const char* name{};
    FilenameRef path{};
    FilenameRef copy_text{};
    uint32_t result{};
    /// Index into filename_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FilenameCase filename_cases[] = {
    {"empty", {filename_text, 2}, {-1, 197120}, 0u, 0, 1},
    {"a", {filename_text, 2}, {-1, 197120}, 1u, 1, 1},
    {"B7", {filename_text, 2}, {-1, 197120}, 1u, 2, 1},
    {"a\\?", {filename_text, 2}, {-1, 197120}, 0u, 3, 1},
    {"a b", {filename_text, 2}, {-1, 197120}, 1u, 4, 1},
    {" a", {filename_text, 2}, {-1, 197120}, 0u, 5, 1},
    {"a ", {filename_text, 2}, {-1, 197120}, 0u, 6, 1},
    {"a\t", {filename_text, 2}, {-1, 197120}, 0u, 7, 1},
    {"\na", {filename_text, 2}, {-1, 197120}, 0u, 8, 1},
    {"a\r", {filename_text, 2}, {-1, 197120}, 0u, 9, 1},
    {"bad:ok", {filename_text, 2}, {-1, 197120}, 0u, 10, 1},
    {"Z\\a", {filename_text, 2}, {-1, 197120}, 1u, 11, 1},
    {"abc\\", {filename_text, 2}, {-1, 197120}, 0u, 12, 1},
    {"a/b", {filename_text, 2}, {-1, 197120}, 0u, 13, 1},
    {"A0z", {filename_text, 2}, {-1, 197120}, 1u, 14, 1},
    {"after limit", {filename_text, 2}, {-1, 197120}, 1u, 15, 1},
    {"at limit", {filename_text, 2}, {-1, 197120}, 0u, 16, 1},
    {"space at limit", {filename_text, 2}, {-1, 197120}, 0u, 17, 1},
    {"!", {filename_text, 2}, {-1, 197120}, 1u, 18, 1},
    {"\"", {filename_text, 2}, {-1, 197120}, 0u, 19, 1},
    {"#", {filename_text, 2}, {-1, 197120}, 1u, 20, 1},
    {"$", {filename_text, 2}, {-1, 197120}, 1u, 21, 1},
    {"%", {filename_text, 2}, {-1, 197120}, 1u, 22, 1},
    {"&", {filename_text, 2}, {-1, 197120}, 1u, 23, 1},
    {"'", {filename_text, 2}, {-1, 197120}, 1u, 24, 1},
    {"(", {filename_text, 2}, {-1, 197120}, 1u, 25, 1},
    {")", {filename_text, 2}, {-1, 197120}, 1u, 26, 1},
    {"*", {filename_text, 2}, {-1, 197120}, 0u, 27, 1},
    {"+", {filename_text, 2}, {-1, 197120}, 1u, 28, 1},
    {",", {filename_text, 2}, {-1, 197120}, 1u, 29, 1},
    {"-", {filename_text, 2}, {-1, 197120}, 1u, 30, 1},
    {".", {filename_text, 2}, {-1, 197120}, 1u, 31, 1},
    {"/", {filename_text, 2}, {-1, 197120}, 0u, 32, 1},
    {"0", {filename_text, 2}, {-1, 197120}, 1u, 33, 1},
    {"1", {filename_text, 2}, {-1, 197120}, 1u, 34, 1},
    {"2", {filename_text, 2}, {-1, 197120}, 1u, 35, 1},
    {"3", {filename_text, 2}, {-1, 197120}, 1u, 36, 1},
    {"4", {filename_text, 2}, {-1, 197120}, 1u, 37, 1},
    {"5", {filename_text, 2}, {-1, 197120}, 1u, 38, 1},
    {"6", {filename_text, 2}, {-1, 197120}, 1u, 39, 1},
    {"7", {filename_text, 2}, {-1, 197120}, 1u, 40, 1},
    {"8", {filename_text, 2}, {-1, 197120}, 1u, 41, 1},
    {"9", {filename_text, 2}, {-1, 197120}, 1u, 42, 1},
    {":", {filename_text, 2}, {-1, 197120}, 0u, 43, 1},
    {";", {filename_text, 2}, {-1, 197120}, 1u, 44, 1},
    {"<", {filename_text, 2}, {-1, 197120}, 0u, 45, 1},
    {"=", {filename_text, 2}, {-1, 197120}, 1u, 46, 1},
    {">", {filename_text, 2}, {-1, 197120}, 0u, 47, 1},
    {"?", {filename_text, 2}, {-1, 197120}, 0u, 48, 1},
    {"@", {filename_text, 2}, {-1, 197120}, 1u, 49, 1},
    {"A", {filename_text, 2}, {-1, 197120}, 1u, 50, 1},
    {"B", {filename_text, 2}, {-1, 197120}, 1u, 51, 1},
    {"C", {filename_text, 2}, {-1, 197120}, 1u, 52, 1},
    {"D", {filename_text, 2}, {-1, 197120}, 1u, 53, 1},
    {"E", {filename_text, 2}, {-1, 197120}, 1u, 54, 1},
    {"F", {filename_text, 2}, {-1, 197120}, 1u, 55, 1},
    {"G", {filename_text, 2}, {-1, 197120}, 1u, 56, 1},
    {"H", {filename_text, 2}, {-1, 197120}, 1u, 57, 1},
    {"I", {filename_text, 2}, {-1, 197120}, 1u, 58, 1},
    {"J", {filename_text, 2}, {-1, 197120}, 1u, 59, 1},
    {"K", {filename_text, 2}, {-1, 197120}, 1u, 60, 1},
    {"L", {filename_text, 2}, {-1, 197120}, 1u, 61, 1},
    {"M", {filename_text, 2}, {-1, 197120}, 1u, 62, 1},
    {"N", {filename_text, 2}, {-1, 197120}, 1u, 63, 1},
    {"O", {filename_text, 2}, {-1, 197120}, 1u, 64, 1},
    {"P", {filename_text, 2}, {-1, 197120}, 1u, 65, 1},
    {"Q", {filename_text, 2}, {-1, 197120}, 1u, 66, 1},
    {"R", {filename_text, 2}, {-1, 197120}, 1u, 67, 1},
    {"S", {filename_text, 2}, {-1, 197120}, 1u, 68, 1},
    {"T", {filename_text, 2}, {-1, 197120}, 1u, 69, 1},
    {"U", {filename_text, 2}, {-1, 197120}, 1u, 70, 1},
    {"V", {filename_text, 2}, {-1, 197120}, 1u, 71, 1},
    {"W", {filename_text, 2}, {-1, 197120}, 1u, 72, 1},
    {"X", {filename_text, 2}, {-1, 197120}, 1u, 73, 1},
    {"Y", {filename_text, 2}, {-1, 197120}, 1u, 74, 1},
    {"Z", {filename_text, 2}, {-1, 197120}, 1u, 75, 1},
    {"[", {filename_text, 2}, {-1, 197120}, 1u, 76, 1},
    {"\\", {filename_text, 2}, {-1, 197120}, 0u, 77, 1},
    {"]", {filename_text, 2}, {-1, 197120}, 1u, 78, 1},
    {"^", {filename_text, 2}, {-1, 197120}, 1u, 79, 1},
    {"_", {filename_text, 2}, {-1, 197120}, 1u, 80, 1},
    {"`", {filename_text, 2}, {-1, 197120}, 1u, 81, 1},
    {"a", {filename_text, 2}, {-1, 197120}, 1u, 82, 1},
    {"b", {filename_text, 2}, {-1, 197120}, 1u, 83, 1},
    {"c", {filename_text, 2}, {-1, 197120}, 1u, 84, 1},
    {"d", {filename_text, 2}, {-1, 197120}, 1u, 85, 1},
    {"e", {filename_text, 2}, {-1, 197120}, 1u, 86, 1},
    {"f", {filename_text, 2}, {-1, 197120}, 1u, 87, 1},
    {"g", {filename_text, 2}, {-1, 197120}, 1u, 88, 1},
    {"h", {filename_text, 2}, {-1, 197120}, 1u, 89, 1},
    {"i", {filename_text, 2}, {-1, 197120}, 1u, 90, 1},
    {"j", {filename_text, 2}, {-1, 197120}, 1u, 91, 1},
    {"k", {filename_text, 2}, {-1, 197120}, 1u, 92, 1},
    {"l", {filename_text, 2}, {-1, 197120}, 1u, 93, 1},
    {"m", {filename_text, 2}, {-1, 197120}, 1u, 94, 1},
    {"n", {filename_text, 2}, {-1, 197120}, 1u, 95, 1},
    {"o", {filename_text, 2}, {-1, 197120}, 1u, 96, 1},
    {"p", {filename_text, 2}, {-1, 197120}, 1u, 97, 1},
    {"q", {filename_text, 2}, {-1, 197120}, 1u, 98, 1},
    {"r", {filename_text, 2}, {-1, 197120}, 1u, 99, 1},
    {"s", {filename_text, 2}, {-1, 197120}, 1u, 100, 1},
    {"t", {filename_text, 2}, {-1, 197120}, 1u, 101, 1},
    {"u", {filename_text, 2}, {-1, 197120}, 1u, 102, 1},
    {"v", {filename_text, 2}, {-1, 197120}, 1u, 103, 1},
    {"w", {filename_text, 2}, {-1, 197120}, 1u, 104, 1},
    {"x", {filename_text, 2}, {-1, 197120}, 1u, 105, 1},
    {"y", {filename_text, 2}, {-1, 197120}, 1u, 106, 1},
    {"z", {filename_text, 2}, {-1, 197120}, 1u, 107, 1},
    {"{", {filename_text, 2}, {-1, 197120}, 1u, 108, 1},
    {"|", {filename_text, 2}, {-1, 197120}, 0u, 109, 1},
    {"}", {filename_text, 2}, {-1, 197120}, 1u, 110, 1},
    {"~", {filename_text, 2}, {-1, 197120}, 1u, 111, 1},
    {"\u007f", {filename_text, 2}, {-1, 197120}, 0u, 112, 1},
    {"high", {filename_text, 2}, {-1, 197120}, 0u, 113, 1},
    {"A?B", {filename_text, 2}, {-1, 197120}, 0u, 114, 1},
    {"Fleet", {filename_text, 2}, {-1, 197120}, 1u, 115, 1},
    {"long edit", {filename_text, 2}, {-1, 197120}, 1u, 116, 1},
};

enum FilenameCalled : uint8_t { filename_calls_copy };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FilenameCall {
    FilenameCalled called{};
    uint8_t argument_count{};
    FilenameRef arguments[3]{};
    FilenameRef result{};
};

inline constexpr FilenameCall filename_calls[] = {
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 1}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 4}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 4}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
    {filename_calls_copy, 3, {{-2, 0}, {filename_text, 2}, {-1, 516}}, {-1, 0}},
};

// End of reference cases yzkpssxphn.
// Reference cases, generated: set pmmrxrtqgz, 2 cases. Do not edit by hand.
enum DiplomacyBuffer : int8_t { diplomacy_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DiplomacyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DiplomacyCase {
    DiplomacyRef self{};
    uint32_t menu_hold{};
    /// Index into diplomacy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into diplomacy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DiplomacyCase diplomacy_cases[] = {
    {{diplomacy_menu, 0}, 0u, 0, 3, 0, 1},
    {{diplomacy_menu, 0}, 27u, 3, 3, 1, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DiplomacyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DiplomacyChange diplomacy_changes[] = {
    {diplomacy_menu, 0, 0x10},
    {diplomacy_menu, 1, 0x72},
    {diplomacy_menu, 2, 0xa3},
    {diplomacy_menu, 0, 0x10},
    {diplomacy_menu, 1, 0x72},
    {diplomacy_menu, 2, 0xa3},
};

enum DiplomacyCalled : uint8_t {
    diplomacy_calls_restore,
    diplomacy_calls_free,
    diplomacy_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DiplomacyCall {
    DiplomacyCalled called{};
    uint8_t argument_count{};
    DiplomacyRef arguments[1]{};
    DiplomacyRef result{};
};

inline constexpr DiplomacyCall diplomacy_calls[] = {
    {diplomacy_calls_close, 1, {{diplomacy_menu, 0}}, {-1, 0}},
    {diplomacy_calls_restore, 1, {{-1, 27}}, {-1, 0}},
    {diplomacy_calls_free, 1, {{-1, 27}}, {-1, 0}},
    {diplomacy_calls_close, 1, {{diplomacy_menu, 0}}, {-1, 0}},
};

// End of reference cases pmmrxrtqgz.
// Reference cases, generated: set pxsgtygxmp, 2 cases. Do not edit by hand.
enum ExitMenuBuffer : int8_t { exit_menu_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExitMenuRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExitMenuCase {
    ExitMenuRef self{};
    uint32_t menu_hold{};
    /// Index into exit_menu_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into exit_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExitMenuCase exit_menu_cases[] = {
    {{exit_menu_menu, 0}, 0u, 0, 3, 0, 1},
    {{exit_menu_menu, 0}, 27u, 3, 3, 1, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExitMenuChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExitMenuChange exit_menu_changes[] = {
    {exit_menu_menu, 0, 0x10},
    {exit_menu_menu, 1, 0xed},
    {exit_menu_menu, 2, 0xdc},
    {exit_menu_menu, 0, 0x10},
    {exit_menu_menu, 1, 0xed},
    {exit_menu_menu, 2, 0xdc},
};

enum ExitMenuCalled : uint8_t {
    exit_menu_calls_restore,
    exit_menu_calls_free,
    exit_menu_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExitMenuCall {
    ExitMenuCalled called{};
    uint8_t argument_count{};
    ExitMenuRef arguments[1]{};
    ExitMenuRef result{};
};

inline constexpr ExitMenuCall exit_menu_calls[] = {
    {exit_menu_calls_close, 1, {{exit_menu_menu, 0}}, {-1, 0}},
    {exit_menu_calls_restore, 1, {{-1, 27}}, {-1, 0}},
    {exit_menu_calls_free, 1, {{-1, 27}}, {-1, 0}},
    {exit_menu_calls_close, 1, {{exit_menu_menu, 0}}, {-1, 0}},
};

// End of reference cases pxsgtygxmp.
// Reference cases, generated: set gxyknppwgg, 5 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogsCase {
    uint32_t unused{};
    /// Index into dialogs_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DialogsCase dialogs_cases[] = {
    {0u, 0, 12},
    {0u, 12, 12},
    {0u, 24, 12},
    {0u, 36, 12},
    {0u, 48, 13},
};

enum DialogsCalled : uint8_t {
    dialogs_calls_lock,
    dialogs_calls_acquire,
    dialogs_calls_release,
    dialogs_calls_lookup,
    dialogs_calls_cast_window,
    dialogs_calls_open_menu
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogsCall {
    DialogsCalled called{};
    uint8_t argument_count{};
    DialogsRef arguments[5]{};
    DialogsRef result{};
};

inline constexpr DialogsCall dialogs_calls[] = {
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 301}},
    {dialogs_calls_cast_window, 5, {{-1, 301}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 301}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 301}},
    {dialogs_calls_cast_window, 5, {{-1, 301}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 301}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 301}},
    {dialogs_calls_cast_window, 5, {{-1, 301}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 301}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 301}},
    {dialogs_calls_cast_window, 5, {{-1, 301}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 301}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {dialogs_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {dialogs_calls_open_menu, 0, {}, {-1, 0}},
    {dialogs_calls_lock, 0, {}, {-1, 32}},
    {dialogs_calls_release, 1, {{-1, 32}}, {-1, 0}},
};

// End of reference cases gxyknppwgg.
// Reference cases, generated: set rwxrtphrxs, 2 cases. Do not edit by hand.
enum CycleBuffer : int8_t { cycle_path, cycle_panel, cycle_methods };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CycleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CycleCase {
    const char* name{};
    CycleRef text{};
    CycleRef panel_calls{};
    /// Index into cycle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CycleCase cycle_cases[] = {
    {"a.gui", {cycle_path, 0}, {cycle_methods, 0}, 0, 4},
    {"b.gui", {cycle_path, 0}, {cycle_methods, 0}, 4, 2},
};

enum CycleCalled : uint8_t {
    cycle_calls_allocate,
    cycle_calls_build,
    cycle_calls_close,
    cycle_calls_remove
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CycleCall {
    CycleCalled called{};
    uint8_t argument_count{};
    CycleRef arguments[5]{};
    CycleRef result{};
};

inline constexpr CycleCall cycle_calls[] = {
    {cycle_calls_allocate, 1, {{-1, 161}}, {cycle_panel, 0}},
    {cycle_calls_build,
     5,
     {{cycle_panel, 0}, {cycle_path, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {cycle_panel, 0}},
    {cycle_calls_close, 1, {{cycle_panel, 0}}, {-1, 0}},
    {cycle_calls_remove, 2, {{cycle_panel, 0}, {-1, 1}}, {-1, 0}},
    {cycle_calls_allocate, 1, {{-1, 161}}, {-1, 0}},
    {cycle_calls_close, 1, {{-1, 0}}, {-1, 0}},
};

// End of reference cases rwxrtphrxs.
// Reference cases, generated: set gsztrsknpv, 5 cases. Do not edit by hand.
enum BootsBuffer : int8_t {
    boots_panel,
    boots_game,
    boots_info,
    boots_groups,
    boots_box,
    boots_off
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BootsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BootsCase {
    const char* name{};
    BootsRef self{};
    BootsRef game_info0{};
    BootsRef game_info1{};
    BootsRef game_info2{};
    BootsRef game_info3{};
    BootsRef game_info4{};
    BootsRef game_info5{};
    BootsRef game_info6{};
    BootsRef game_info7{};
    BootsRef game_info8{};
    BootsRef game_info9{};
    BootsRef game_info10{};
    BootsRef game_console{};
    uint32_t box_state{};
    uint32_t box_total{};
    uint32_t off_state{};
    BootsRef match_ref{};
    uint32_t queue0{};
    uint32_t queue1{};
    uint32_t queue2{};
    bool queue0_written{};
    uint32_t queue0_after{};
    bool queue1_written{};
    uint32_t queue1_after{};
    bool queue2_written{};
    uint32_t queue2_after{};
    /// Index into boots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BootsCase boots_cases[] = {
    {"all",
     {boots_panel, 0},
     {boots_info, 0},
     {boots_info, 160},
     {boots_info, 320},
     {boots_info, 480},
     {boots_info, 640},
     {boots_info, 800},
     {boots_info, 960},
     {boots_info, 1120},
     {boots_info, 1280},
     {boots_info, 1440},
     {boots_info, 1600},
     {-1, 0},
     4u,
     0u,
     3u,
     {boots_game, 0},
     0u,
     0u,
     0u,
     true,
     858927408u,
     true,
     926299444u,
     false,
     0,
     0,
     16},
    {"mixed",
     {boots_panel, 0},
     {boots_info, 0},
     {boots_info, 160},
     {boots_info, 320},
     {boots_info, 480},
     {boots_info, 640},
     {boots_info, 800},
     {boots_info, 960},
     {boots_info, 1120},
     {boots_info, 1280},
     {boots_info, 1440},
     {boots_info, 1600},
     {-1, 0},
     4u,
     0u,
     3u,
     {boots_game, 0},
     0u,
     0u,
     0u,
     true,
     3749937u,
     false,
     0,
     false,
     0,
     16,
     14},
    {"missing",
     {boots_panel, 0},
     {boots_info, 0},
     {boots_info, 160},
     {boots_info, 320},
     {boots_info, 480},
     {boots_info, 640},
     {boots_info, 800},
     {boots_info, 960},
     {boots_info, 1120},
     {boots_info, 1280},
     {boots_info, 1440},
     {boots_info, 1600},
     {-1, 0},
     4u,
     0u,
     3u,
     {boots_game, 0},
     0u,
     0u,
     0u,
     true,
     48u,
     false,
     0,
     false,
     0,
     30,
     3},
    {"resume",
     {boots_panel, 0},
     {boots_info, 0},
     {boots_info, 160},
     {boots_info, 320},
     {boots_info, 480},
     {boots_info, 640},
     {boots_info, 800},
     {boots_info, 960},
     {boots_info, 1120},
     {boots_info, 1280},
     {boots_info, 1440},
     {boots_info, 1600},
     {-1, 0},
     4u,
     0u,
     3u,
     {boots_game, 0},
     3670071u,
     0u,
     0u,
     true,
     3682359u,
     false,
     0,
     false,
     0,
     33,
     3},
    {"off",
     {boots_panel, 0},
     {boots_info, 0},
     {boots_info, 160},
     {boots_info, 320},
     {boots_info, 480},
     {boots_info, 640},
     {boots_info, 800},
     {boots_info, 960},
     {boots_info, 1120},
     {boots_info, 1280},
     {boots_info, 1440},
     {boots_info, 1600},
     {-1, 0},
     4u,
     0u,
     3u,
     {boots_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     false,
     0,
     false,
     0,
     36,
     16},
};

enum BootsCalled : uint8_t { boots_calls_find };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BootsCall {
    BootsCalled called{};
    uint8_t argument_count{};
    BootsRef arguments[3]{};
    BootsRef result{};
};

inline constexpr BootsCall boots_calls[] = {
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 0}},
    {boots_calls_find, 3, {{boots_groups, 0}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_groups, 128}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 256}},
    {boots_calls_find, 3, {{boots_groups, 256}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 384}},
    {boots_calls_find, 3, {{boots_groups, 384}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 512}},
    {boots_calls_find, 3, {{boots_groups, 512}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 640}},
    {boots_calls_find, 3, {{boots_groups, 640}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 768}},
    {boots_calls_find, 3, {{boots_groups, 768}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 896}},
    {boots_calls_find, 3, {{boots_groups, 896}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 0}},
    {boots_calls_find, 3, {{boots_groups, 0}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_groups, 128}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 256}},
    {boots_calls_find, 3, {{boots_groups, 256}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 384}},
    {boots_calls_find, 3, {{boots_groups, 384}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 0}},
    {boots_calls_find, 3, {{boots_groups, 0}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 0}},
    {boots_calls_find, 3, {{boots_groups, 0}, {-3, 0}, {-3, 0}}, {boots_box, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 0}},
    {boots_calls_find, 3, {{boots_groups, 0}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 128}},
    {boots_calls_find, 3, {{boots_groups, 128}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 256}},
    {boots_calls_find, 3, {{boots_groups, 256}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 384}},
    {boots_calls_find, 3, {{boots_groups, 384}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 512}},
    {boots_calls_find, 3, {{boots_groups, 512}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 640}},
    {boots_calls_find, 3, {{boots_groups, 640}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 768}},
    {boots_calls_find, 3, {{boots_groups, 768}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
    {boots_calls_find, 3, {{boots_panel, 0}, {-2, 0}, {-3, 0}}, {boots_groups, 896}},
    {boots_calls_find, 3, {{boots_groups, 896}, {-3, 0}, {-3, 0}}, {boots_off, 0}},
};

// End of reference cases gsztrsknpv.
// Reference cases, generated: set hyvkmrmgvj, 9 cases. Do not edit by hand.
enum ButtonsBuffer : int8_t {
    buttons_panel,
    buttons_click,
    buttons_source,
    buttons_text,
    buttons_game,
    buttons_info,
    buttons_groups,
    buttons_box,
    buttons_off,
    buttons_console,
    buttons_boxes
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonsCase {
    const char* name{};
    ButtonsRef self{};
    ButtonsRef note{};
    uint8_t panel_team{};
    ButtonsRef click_source{};
    ButtonsRef source_text{};
    ButtonsRef source_parent{};
    ButtonsRef game_info0{};
    ButtonsRef game_info1{};
    ButtonsRef game_info2{};
    ButtonsRef game_info3{};
    ButtonsRef game_info4{};
    ButtonsRef game_info5{};
    ButtonsRef game_info6{};
    ButtonsRef game_info7{};
    ButtonsRef game_info8{};
    ButtonsRef game_info9{};
    ButtonsRef game_info10{};
    ButtonsRef game_console{};
    uint32_t box_state{};
    uint32_t box_total{};
    uint32_t off_state{};
    ButtonsRef match_ref{};
    /// Index into buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonsCase buttons_cases[] = {
    {"Cancel",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     0,
     1,
     0,
     0},
    {"TeamVictory",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     1,
     1,
     0,
     0},
    {"Ally",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     2,
     0,
     0,
     0},
    {"Other",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     2,
     0,
     0,
     0},
    {"ShareUnits",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     2,
     8,
     0,
     14},
    {"Short",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     10,
     3,
     14,
     5},
    {"Ok",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     13,
     9,
     19,
     19},
    {"Full",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     22,
     19,
     38,
     50},
    {"Missing",
     {buttons_panel, 0},
     {buttons_click, 0},
     6u,
     {buttons_source, 0},
     {buttons_text, 0},
     {buttons_groups, 128},
     {buttons_info, 0},
     {buttons_info, 160},
     {buttons_info, 320},
     {buttons_info, 480},
     {buttons_info, 640},
     {buttons_info, 800},
     {buttons_info, 960},
     {buttons_info, 1120},
     {buttons_info, 1280},
     {buttons_info, 1440},
     {buttons_info, 1600},
     {buttons_console, 0},
     4u,
     0u,
     3u,
     {buttons_game, 0},
     41,
     5,
     88,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonsChange buttons_changes[] = {
    {buttons_panel, 23, 0x01},    {buttons_panel, 171, 0x07},   {buttons_panel, 161, 0x36},
    {buttons_panel, 162, 0x00},   {buttons_boxes, 60, 0x03},    {buttons_boxes, 316, 0x03},
    {buttons_boxes, 444, 0x03},   {buttons_boxes, 572, 0x03},   {buttons_boxes, 700, 0x03},
    {buttons_boxes, 828, 0x03},   {buttons_panel, 161, 0x32},   {buttons_panel, 162, 0x00},
    {buttons_boxes, 60, 0x03},    {buttons_panel, 23, 0x01},    {buttons_panel, 161, 0x32},
    {buttons_panel, 162, 0x00},   {buttons_game, 10280, 0x00},  {buttons_game, 10281, 0x01},
    {buttons_game, 10282, 0x00},  {buttons_console, 178, 0x01}, {buttons_console, 179, 0x00},
    {buttons_console, 180, 0x00}, {buttons_panel, 23, 0x01},    {buttons_panel, 161, 0x37},
    {buttons_panel, 162, 0x00},   {buttons_game, 10273, 0x00},  {buttons_game, 10274, 0x01},
    {buttons_game, 10275, 0x00},  {buttons_game, 10276, 0x00},  {buttons_game, 10277, 0x01},
    {buttons_game, 10278, 0x00},  {buttons_game, 10279, 0x00},  {buttons_game, 10280, 0x01},
    {buttons_console, 171, 0x01}, {buttons_console, 172, 0x00}, {buttons_console, 173, 0x00},
    {buttons_console, 174, 0x01}, {buttons_console, 175, 0x00}, {buttons_console, 176, 0x00},
    {buttons_console, 177, 0x01}, {buttons_console, 178, 0x00}, {buttons_panel, 23, 0x01},
    {buttons_panel, 161, 0x31},   {buttons_panel, 162, 0x00},   {buttons_game, 10273, 0x00},
    {buttons_console, 171, 0x01},
};

enum ButtonsCalled : uint8_t {
    buttons_calls_find,
    buttons_calls_cast_window,
    buttons_calls_units,
    buttons_calls_map
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonsCall {
    ButtonsCalled called{};
    uint8_t argument_count{};
    ButtonsRef arguments[5]{};
    ButtonsRef result{};
};

inline constexpr ButtonsCall buttons_calls[] = {
    {buttons_calls_cast_window,
     5,
     {{buttons_groups, 128}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {buttons_groups, 128}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_boxes, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 128}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 256}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_boxes, 256}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 384}},
    {buttons_calls_find, 3, {{buttons_groups, 384}, {-3, 0}, {-3, 0}}, {buttons_boxes, 384}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 512}},
    {buttons_calls_find, 3, {{buttons_groups, 512}, {-3, 0}, {-3, 0}}, {buttons_boxes, 512}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 640}},
    {buttons_calls_find, 3, {{buttons_groups, 640}, {-3, 0}, {-3, 0}}, {buttons_boxes, 640}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 768}},
    {buttons_calls_find, 3, {{buttons_groups, 768}, {-3, 0}, {-3, 0}}, {buttons_boxes, 768}},
    {buttons_calls_cast_window,
     5,
     {{buttons_groups, 128}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {buttons_groups, 128}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_boxes, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 128}},
    {buttons_calls_find, 3, {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_map, 2, {{-1, 7}, {-1, 1}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 128}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_map, 2, {{-1, 8}, {-1, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 256}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_units, 1, {{-1, 9}}, {-1, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_map, 2, {{-1, 9}, {-1, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_map, 2, {{-1, 0}, {-1, 1}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 128}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 128}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_map, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 256}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_units, 1, {{-1, 2}}, {-1, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 256}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_map, 2, {{-1, 2}, {-1, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 384}},
    {buttons_calls_find, 3, {{buttons_groups, 384}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 384}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 384}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 384}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_map, 2, {{-1, 3}, {-1, 1}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 512}},
    {buttons_calls_find, 3, {{buttons_groups, 512}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 512}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 512}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 512}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_map, 2, {{-1, 4}, {-1, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 640}},
    {buttons_calls_find, 3, {{buttons_groups, 640}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 640}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_units, 1, {{-1, 5}}, {-1, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 640}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 640}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_map, 2, {{-1, 5}, {-1, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 768}},
    {buttons_calls_find, 3, {{buttons_groups, 768}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 768}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 768}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 768}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_map, 2, {{-1, 6}, {-1, 1}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 896}},
    {buttons_calls_find, 3, {{buttons_groups, 896}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 896}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 896}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 896}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_map, 2, {{-1, 7}, {-1, 0}}, {-1, 0}},
    {buttons_calls_find,
     3,
     {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}},
     {buttons_groups, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_off, 0}},
    {buttons_calls_find, 3, {{buttons_groups, 0}, {-3, 0}, {-3, 0}}, {buttons_box, 0}},
    {buttons_calls_map, 2, {{-1, 0}, {-1, 1}}, {-1, 0}},
    {buttons_calls_find, 3, {{buttons_panel, 0}, {buttons_panel, 161}, {-3, 0}}, {-1, 0}},
};

// End of reference cases hyvkmrmgvj.
// Reference cases, generated: set mjrzwmphzr, 9 cases. Do not edit by hand.
enum WatchBuffer : int8_t { watch_game, watch_owner, watch_settings, watch_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WatchCase {
    uint32_t choice{};
    uint8_t game_seat{};
    WatchRef game_info3{};
    WatchRef owner_settings{};
    uint8_t settings_modes[2]{};
    uint8_t info_flags{};
    WatchRef match_ref{};
    WatchRef owner_ref{};
    /// Index into watch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into watch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WatchCase watch_cases[] = {
    {1u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     0,
     2,
     0,
     2},
    {4u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     2,
     2,
     2,
     2},
    {8u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     4,
     1,
     4,
     1},
    {0u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     5,
     0,
     5,
     0},
    {2u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     5,
     0,
     5,
     0},
    {3u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     5,
     0,
     5,
     0},
    {5u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     5,
     0,
     5,
     0},
    {7u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     5,
     0,
     5,
     0},
    {9u,
     3u,
     {watch_info, 0},
     {watch_settings, 0},
     {5u, 9u},
     255u,
     {watch_game, 0},
     {watch_owner, 0},
     5,
     0,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WatchChange watch_changes[] = {
    {watch_settings, 21, 0x00},
    {watch_settings, 22, 0x00},
    {watch_settings, 21, 0x00},
    {watch_settings, 22, 0x00},
    {watch_info, 155, 0xfe},
};

enum WatchCalled : uint8_t { watch_calls_refill, watch_calls_defeat, watch_calls_send };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WatchCall {
    WatchCalled called{};
    uint8_t argument_count{};
    WatchRef arguments[1]{};
    WatchRef result{};
};

inline constexpr WatchCall watch_calls[] = {
    {watch_calls_refill, 0, {}, {-1, 0}},
    {watch_calls_defeat, 0, {}, {-1, 0}},
    {watch_calls_refill, 0, {}, {-1, 0}},
    {watch_calls_defeat, 0, {}, {-1, 0}},
    {watch_calls_send, 0, {}, {-1, 0}},
};

// End of reference cases mjrzwmphzr.
// Reference cases, generated: set wrzjthvpys, 7 cases. Do not edit by hand.
enum ControlBuffer : int8_t {
    control_panel,
    control_table,
    control_game,
    control_line,
    control_box
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ControlRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ControlCase {
    const char* name{};
    ControlRef panel_table{};
    ControlRef match_ref{};
    uint32_t queue0{};
    uint32_t queue1{};
    uint32_t queue2{};
    uint32_t selected{};
    bool queue0_written{};
    uint32_t queue0_after{};
    bool queue1_written{};
    uint32_t queue1_after{};
    bool queue2_written{};
    uint32_t queue2_after{};
    bool selected_written{};
    uint32_t selected_after{};
    /// Index into control_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ControlCase control_cases[] = {
    {"empty",
     {control_table, 0},
     {control_game, 0},
     0u,
     0u,
     0u,
     21u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     5},
    {"done",
     {control_table, 0},
     {control_game, 0},
     21074u,
     0u,
     0u,
     21u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     5,
     6},
    {"prompt",
     {control_table, 0},
     {control_game, 0},
     3748690u,
     0u,
     0u,
     21u,
     true,
     3756626u,
     false,
     0,
     false,
     0,
     true,
     3u,
     11,
     3},
    {"last",
     {control_table, 0},
     {control_game, 0},
     3756626u,
     0u,
     0u,
     21u,
     true,
     5395026u,
     false,
     0,
     false,
     0,
     true,
     9u,
     14,
     2},
    {"first",
     {control_table, 0},
     {control_game, 0},
     48u,
     0u,
     0u,
     21u,
     true,
     82u,
     false,
     0,
     false,
     0,
     true,
     0u,
     16,
     3},
    {"long",
     {control_table, 0},
     {control_game, 0},
     51u,
     0u,
     0u,
     21u,
     true,
     82u,
     false,
     0,
     false,
     0,
     true,
     3u,
     19,
     3},
    {"invalid",
     {control_table, 0},
     {control_game, 0},
     63u,
     0u,
     0u,
     21u,
     true,
     82u,
     false,
     0,
     false,
     0,
     true,
     0u,
     22,
     3},
};

enum ControlCalled : uint8_t {
    control_calls_lock,
    control_calls_acquire,
    control_calls_release,
    control_calls_lookup,
    control_calls_notify,
    control_calls_label,
    control_calls_allocate,
    control_calls_prompt
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ControlCall {
    ControlCalled called{};
    uint8_t argument_count{};
    ControlRef arguments[4]{};
    ControlRef result{};
};

inline constexpr ControlCall control_calls[] = {
    {control_calls_lock, 0, {}, {-1, 32}},
    {control_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {control_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {control_calls_lock, 0, {}, {-1, 32}},
    {control_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {control_calls_lock, 0, {}, {-1, 32}},
    {control_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {control_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {control_panel, 0}},
    {control_calls_notify, 2, {{control_panel, 0}, {-2, 0}}, {-1, 0}},
    {control_calls_lock, 0, {}, {-1, 32}},
    {control_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {control_calls_label, 1, {{-3, 0}}, {control_line, 0}},
    {control_calls_allocate, 1, {{-1, 171}}, {control_box, 0}},
    {control_calls_prompt, 4, {{control_box, 0}, {-2, 0}, {-1, 4}, {-3, 0}}, {-1, 0}},
    {control_calls_label, 1, {{-3, 0}}, {control_line, 0}},
    {control_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {control_calls_label, 1, {{-3, 0}}, {control_line, 0}},
    {control_calls_allocate, 1, {{-1, 171}}, {control_box, 0}},
    {control_calls_prompt, 4, {{control_box, 0}, {-2, 0}, {-1, 4}, {-3, 0}}, {-1, 0}},
    {control_calls_label, 1, {{-3, 0}}, {control_line, 0}},
    {control_calls_allocate, 1, {{-1, 171}}, {control_box, 0}},
    {control_calls_prompt, 4, {{control_box, 0}, {-2, 0}, {-1, 4}, {-3, 0}}, {-1, 0}},
    {control_calls_label, 1, {{-3, 0}}, {control_line, 0}},
    {control_calls_allocate, 1, {{-1, 171}}, {control_box, 0}},
    {control_calls_prompt, 4, {{control_box, 0}, {-2, 0}, {-1, 4}, {-3, 0}}, {-1, 0}},
};

// End of reference cases wrzjthvpys.
// Reference cases, generated: set xjwntvtzqj, 5 cases. Do not edit by hand.
enum DesktopBuffer : int8_t {
    desktop_desk,
    desktop_path,
    desktop_game,
    desktop_console,
    desktop_methods,
    desktop_defs,
    desktop_chat,
    desktop_bar,
    desktop_panel,
    desktop_radio,
    desktop_new_bar,
    desktop_brief,
    desktop_frames,
    desktop_children
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopCase {
    const char* name{};
    DesktopRef self{};
    DesktopRef file{};
    DesktopRef desk_begin{};
    DesktopRef desk_end{};
    DesktopRef game_console{};
    int32_t game_count{};
    DesktopRef game_units{};
    uint32_t game_mission{};
    DesktopRef console_table{};
    int32_t chat_font{};
    DesktopRef panel_begin{};
    DesktopRef panel_end{};
    uint32_t radio_count0{};
    DesktopRef radio_start0{};
    uint32_t radio_count1{};
    DesktopRef radio_start1{};
    uint32_t radio_count2{};
    DesktopRef radio_start2{};
    uint32_t radio_count3{};
    DesktopRef radio_start3{};
    uint32_t radio_count4{};
    DesktopRef radio_start4{};
    uint32_t radio_count5{};
    DesktopRef radio_start5{};
    uint32_t radio_count6{};
    DesktopRef radio_start6{};
    uint32_t radio_count7{};
    DesktopRef radio_start7{};
    int32_t frames_ids[32]{};
    DesktopRef children_windows[11]{};
    DesktopRef match_ref{};
    uint8_t warm{};
    uint32_t counter{};
    uint16_t state{};
    uint32_t font{};
    DesktopRef result{};
    bool warm_written{};
    uint8_t warm_after{};
    bool counter_written{};
    uint32_t counter_after{};
    bool state_written{};
    uint16_t state_after{};
    bool font_written{};
    uint32_t font_after{};
    /// Index into desktop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopCase desktop_cases[] = {
    {"cold",
     {desktop_desk, 0},
     {desktop_path, 0},
     {-1, 0},
     {-1, 0},
     {desktop_console, 0},
     1,
     {desktop_defs, 0},
     77u,
     {desktop_methods, 0},
     56,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {0,  1,  2,  3,  10, 11, 12, 13, 20, 21, 22, 23, 30, 31, 32, 33,
      40, 41, 42, 43, 50, 51, 52, 53, 60, 61, 62, 63, 70, 71, 72, 73},
     {{-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {desktop_game, 0},
     0u,
     100u,
     200u,
     200u,
     {desktop_desk, 0},
     false,
     0,
     true,
     0u,
     true,
     0u,
     false,
     0,
     0,
     43,
     0,
     18},
    {"story",
     {desktop_desk, 0},
     {desktop_path, 0},
     {desktop_children, 0},
     {desktop_children, 12},
     {desktop_console, 0},
     4,
     {desktop_defs, 0},
     77u,
     {desktop_methods, 0},
     56,
     {desktop_children, 12},
     {desktop_children, 44},
     4u,
     {desktop_frames, 0},
     4u,
     {desktop_frames, 16},
     4u,
     {desktop_frames, 32},
     4u,
     {desktop_frames, 48},
     4u,
     {desktop_frames, 64},
     4u,
     {desktop_frames, 80},
     4u,
     {desktop_frames, 96},
     4u,
     {desktop_frames, 112},
     {0,  1,  2,  3,  10, 11, 12, 13, 20, 21, 22, 23, 30, 31, 32, 33,
      40, 41, 42, 43, 50, 51, 52, 53, 60, 61, 62, 63, 70, 71, 72, 73},
     {{desktop_bar, 0},
      {desktop_chat, 0},
      {desktop_panel, 0},
      {desktop_radio, 0},
      {desktop_radio, 128},
      {desktop_radio, 256},
      {desktop_radio, 384},
      {desktop_radio, 512},
      {desktop_radio, 640},
      {desktop_radio, 768},
      {desktop_radio, 896}},
     {desktop_game, 0},
     1u,
     100u,
     200u,
     200u,
     {desktop_desk, 0},
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     56u,
     43,
     80,
     18,
     86},
    {"skirmish",
     {desktop_desk, 0},
     {desktop_path, 0},
     {desktop_children, 0},
     {desktop_children, 12},
     {desktop_console, 0},
     4,
     {desktop_defs, 0},
     77u,
     {desktop_methods, 0},
     56,
     {desktop_children, 12},
     {desktop_children, 44},
     4u,
     {desktop_frames, 0},
     4u,
     {desktop_frames, 16},
     4u,
     {desktop_frames, 32},
     4u,
     {desktop_frames, 48},
     4u,
     {desktop_frames, 64},
     4u,
     {desktop_frames, 80},
     4u,
     {desktop_frames, 96},
     4u,
     {desktop_frames, 112},
     {0,  1,  2,  3,  10, 11, 12, 13, 20, 21, 22, 23, 30, 31, 32, 33,
      40, 41, 42, 43, 50, 51, 52, 53, 60, 61, 62, 63, 70, 71, 72, 73},
     {{desktop_bar, 0},
      {desktop_chat, 0},
      {desktop_panel, 0},
      {desktop_radio, 0},
      {desktop_radio, 128},
      {desktop_radio, 256},
      {desktop_radio, 384},
      {desktop_radio, 512},
      {desktop_radio, 640},
      {desktop_radio, 768},
      {desktop_radio, 896}},
     {desktop_game, 0},
     1u,
     100u,
     200u,
     200u,
     {desktop_desk, 0},
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     56u,
     123,
     68,
     104,
     77},
    {"network",
     {desktop_desk, 0},
     {desktop_path, 0},
     {-1, 0},
     {-1, 0},
     {desktop_console, 0},
     1,
     {desktop_defs, 0},
     77u,
     {desktop_methods, 0},
     56,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {0,  1,  2,  3,  10, 11, 12, 13, 20, 21, 22, 23, 30, 31, 32, 33,
      40, 41, 42, 43, 50, 51, 52, 53, 60, 61, 62, 63, 70, 71, 72, 73},
     {{-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {desktop_game, 0},
     1u,
     100u,
     200u,
     200u,
     {desktop_desk, 0},
     false,
     0,
     true,
     0u,
     true,
     0u,
     false,
     0,
     191,
     43,
     181,
     24},
    {"other",
     {desktop_desk, 0},
     {desktop_path, 0},
     {-1, 0},
     {-1, 0},
     {desktop_console, 0},
     1,
     {desktop_defs, 0},
     77u,
     {desktop_methods, 0},
     56,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {0,  1,  2,  3,  10, 11, 12, 13, 20, 21, 22, 23, 30, 31, 32, 33,
      40, 41, 42, 43, 50, 51, 52, 53, 60, 61, 62, 63, 70, 71, 72, 73},
     {{-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {desktop_game, 0},
     1u,
     100u,
     200u,
     200u,
     {desktop_desk, 0},
     false,
     0,
     true,
     0u,
     true,
     0u,
     false,
     0,
     234,
     43,
     205,
     22},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DesktopChange desktop_changes[] = {
    {desktop_desk, 0, 0x10},     {desktop_desk, 1, 0xed},     {desktop_desk, 2, 0xea},
    {desktop_desk, 3, 0x00},     {desktop_desk, 296, 0x38},   {desktop_desk, 300, 0x00},
    {desktop_desk, 301, 0x00},   {desktop_desk, 302, 0x00},   {desktop_desk, 303, 0x00},
    {desktop_desk, 304, 0x00},   {desktop_desk, 305, 0x00},   {desktop_desk, 306, 0x00},
    {desktop_desk, 307, 0x00},   {desktop_desk, 308, 0x00},   {desktop_desk, 309, 0x00},
    {desktop_desk, 310, 0x00},   {desktop_desk, 311, 0x00},   {desktop_desk, 312, 0x38},
    {desktop_desk, 316, 0x00},   {desktop_desk, 317, 0x00},   {desktop_desk, 318, 0x00},
    {desktop_desk, 319, 0x00},   {desktop_desk, 320, 0x00},   {desktop_desk, 321, 0x00},
    {desktop_desk, 322, 0x00},   {desktop_desk, 323, 0x00},   {desktop_desk, 324, 0x00},
    {desktop_desk, 325, 0x00},   {desktop_desk, 326, 0x00},   {desktop_desk, 327, 0x00},
    {desktop_desk, 328, 0x38},   {desktop_desk, 332, 0x00},   {desktop_desk, 333, 0x00},
    {desktop_desk, 334, 0x00},   {desktop_desk, 335, 0x00},   {desktop_desk, 336, 0x00},
    {desktop_desk, 337, 0x00},   {desktop_desk, 338, 0x00},   {desktop_desk, 339, 0x00},
    {desktop_desk, 340, 0x00},   {desktop_desk, 341, 0x00},   {desktop_desk, 342, 0x00},
    {desktop_desk, 343, 0x00},   {desktop_desk, 0, 0x10},     {desktop_desk, 1, 0xed},
    {desktop_desk, 2, 0xea},     {desktop_desk, 3, 0x00},     {desktop_desk, 296, 0x38},
    {desktop_desk, 300, 0x00},   {desktop_desk, 301, 0x00},   {desktop_desk, 302, 0x00},
    {desktop_desk, 303, 0x00},   {desktop_desk, 304, 0x00},   {desktop_desk, 305, 0x00},
    {desktop_desk, 306, 0x00},   {desktop_desk, 307, 0x00},   {desktop_desk, 308, 0x00},
    {desktop_desk, 309, 0x00},   {desktop_desk, 310, 0x00},   {desktop_desk, 311, 0x00},
    {desktop_desk, 312, 0x38},   {desktop_desk, 316, 0x00},   {desktop_desk, 317, 0x00},
    {desktop_desk, 318, 0x00},   {desktop_desk, 319, 0x00},   {desktop_desk, 320, 0x00},
    {desktop_desk, 321, 0x00},   {desktop_desk, 322, 0x00},   {desktop_desk, 323, 0x00},
    {desktop_desk, 324, 0x00},   {desktop_desk, 325, 0x00},   {desktop_desk, 326, 0x00},
    {desktop_desk, 327, 0x00},   {desktop_desk, 328, 0x38},   {desktop_desk, 332, 0x00},
    {desktop_desk, 333, 0x00},   {desktop_desk, 334, 0x00},   {desktop_desk, 335, 0x00},
    {desktop_desk, 336, 0x00},   {desktop_desk, 337, 0x00},   {desktop_desk, 338, 0x00},
    {desktop_desk, 339, 0x00},   {desktop_desk, 340, 0x00},   {desktop_desk, 341, 0x00},
    {desktop_desk, 342, 0x00},   {desktop_desk, 343, 0x00},   {desktop_chat, 23, 0x01},
    {desktop_frames, 80, 0xff},  {desktop_frames, 81, 0xff},  {desktop_frames, 82, 0xff},
    {desktop_frames, 83, 0xff},  {desktop_frames, 84, 0xff},  {desktop_frames, 85, 0xff},
    {desktop_frames, 86, 0xff},  {desktop_frames, 87, 0xff},  {desktop_frames, 88, 0xff},
    {desktop_frames, 89, 0xff},  {desktop_frames, 90, 0xff},  {desktop_frames, 91, 0xff},
    {desktop_frames, 96, 0xff},  {desktop_frames, 97, 0xff},  {desktop_frames, 98, 0xff},
    {desktop_frames, 99, 0xff},  {desktop_frames, 100, 0xff}, {desktop_frames, 101, 0xff},
    {desktop_frames, 102, 0xff}, {desktop_frames, 103, 0xff}, {desktop_frames, 104, 0xff},
    {desktop_frames, 105, 0xff}, {desktop_frames, 106, 0xff}, {desktop_frames, 107, 0xff},
    {desktop_frames, 112, 0xff}, {desktop_frames, 113, 0xff}, {desktop_frames, 114, 0xff},
    {desktop_frames, 115, 0xff}, {desktop_frames, 116, 0xff}, {desktop_frames, 117, 0xff},
    {desktop_frames, 118, 0xff}, {desktop_frames, 119, 0xff}, {desktop_frames, 120, 0xff},
    {desktop_frames, 121, 0xff}, {desktop_frames, 122, 0xff}, {desktop_frames, 123, 0xff},
    {desktop_desk, 0, 0x10},     {desktop_desk, 1, 0xed},     {desktop_desk, 2, 0xea},
    {desktop_desk, 3, 0x00},     {desktop_desk, 296, 0x38},   {desktop_desk, 300, 0x00},
    {desktop_desk, 301, 0x00},   {desktop_desk, 302, 0x00},   {desktop_desk, 303, 0x00},
    {desktop_desk, 304, 0x00},   {desktop_desk, 305, 0x00},   {desktop_desk, 306, 0x00},
    {desktop_desk, 307, 0x00},   {desktop_desk, 308, 0x00},   {desktop_desk, 309, 0x00},
    {desktop_desk, 310, 0x00},   {desktop_desk, 311, 0x00},   {desktop_desk, 312, 0x38},
    {desktop_desk, 316, 0x00},   {desktop_desk, 317, 0x00},   {desktop_desk, 318, 0x00},
    {desktop_desk, 319, 0x00},   {desktop_desk, 320, 0x00},   {desktop_desk, 321, 0x00},
    {desktop_desk, 322, 0x00},   {desktop_desk, 323, 0x00},   {desktop_desk, 324, 0x00},
    {desktop_desk, 325, 0x00},   {desktop_desk, 326, 0x00},   {desktop_desk, 327, 0x00},
    {desktop_desk, 328, 0x38},   {desktop_desk, 332, 0x00},   {desktop_desk, 333, 0x00},
    {desktop_desk, 334, 0x00},   {desktop_desk, 335, 0x00},   {desktop_desk, 336, 0x00},
    {desktop_desk, 337, 0x00},   {desktop_desk, 338, 0x00},   {desktop_desk, 339, 0x00},
    {desktop_desk, 340, 0x00},   {desktop_desk, 341, 0x00},   {desktop_desk, 342, 0x00},
    {desktop_desk, 343, 0x00},   {desktop_chat, 23, 0x01},    {desktop_frames, 80, 0xff},
    {desktop_frames, 81, 0xff},  {desktop_frames, 82, 0xff},  {desktop_frames, 83, 0xff},
    {desktop_frames, 84, 0xff},  {desktop_frames, 85, 0xff},  {desktop_frames, 86, 0xff},
    {desktop_frames, 87, 0xff},  {desktop_frames, 88, 0xff},  {desktop_frames, 89, 0xff},
    {desktop_frames, 90, 0xff},  {desktop_frames, 91, 0xff},  {desktop_frames, 96, 0xff},
    {desktop_frames, 97, 0xff},  {desktop_frames, 98, 0xff},  {desktop_frames, 99, 0xff},
    {desktop_frames, 100, 0xff}, {desktop_frames, 101, 0xff}, {desktop_frames, 102, 0xff},
    {desktop_frames, 103, 0xff}, {desktop_frames, 104, 0xff}, {desktop_frames, 105, 0xff},
    {desktop_frames, 106, 0xff}, {desktop_frames, 107, 0xff}, {desktop_desk, 0, 0x10},
    {desktop_desk, 1, 0xed},     {desktop_desk, 2, 0xea},     {desktop_desk, 3, 0x00},
    {desktop_desk, 296, 0x38},   {desktop_desk, 300, 0x00},   {desktop_desk, 301, 0x00},
    {desktop_desk, 302, 0x00},   {desktop_desk, 303, 0x00},   {desktop_desk, 304, 0x00},
    {desktop_desk, 305, 0x00},   {desktop_desk, 306, 0x00},   {desktop_desk, 307, 0x00},
    {desktop_desk, 308, 0x00},   {desktop_desk, 309, 0x00},   {desktop_desk, 310, 0x00},
    {desktop_desk, 311, 0x00},   {desktop_desk, 312, 0x38},   {desktop_desk, 316, 0x00},
    {desktop_desk, 317, 0x00},   {desktop_desk, 318, 0x00},   {desktop_desk, 319, 0x00},
    {desktop_desk, 320, 0x00},   {desktop_desk, 321, 0x00},   {desktop_desk, 322, 0x00},
    {desktop_desk, 323, 0x00},   {desktop_desk, 324, 0x00},   {desktop_desk, 325, 0x00},
    {desktop_desk, 326, 0x00},   {desktop_desk, 327, 0x00},   {desktop_desk, 328, 0x38},
    {desktop_desk, 332, 0x00},   {desktop_desk, 333, 0x00},   {desktop_desk, 334, 0x00},
    {desktop_desk, 335, 0x00},   {desktop_desk, 336, 0x00},   {desktop_desk, 337, 0x00},
    {desktop_desk, 338, 0x00},   {desktop_desk, 339, 0x00},   {desktop_desk, 340, 0x00},
    {desktop_desk, 341, 0x00},   {desktop_desk, 342, 0x00},   {desktop_desk, 343, 0x00},
    {desktop_desk, 0, 0x10},     {desktop_desk, 1, 0xed},     {desktop_desk, 2, 0xea},
    {desktop_desk, 3, 0x00},     {desktop_desk, 296, 0x38},   {desktop_desk, 300, 0x00},
    {desktop_desk, 301, 0x00},   {desktop_desk, 302, 0x00},   {desktop_desk, 303, 0x00},
    {desktop_desk, 304, 0x00},   {desktop_desk, 305, 0x00},   {desktop_desk, 306, 0x00},
    {desktop_desk, 307, 0x00},   {desktop_desk, 308, 0x00},   {desktop_desk, 309, 0x00},
    {desktop_desk, 310, 0x00},   {desktop_desk, 311, 0x00},   {desktop_desk, 312, 0x38},
    {desktop_desk, 316, 0x00},   {desktop_desk, 317, 0x00},   {desktop_desk, 318, 0x00},
    {desktop_desk, 319, 0x00},   {desktop_desk, 320, 0x00},   {desktop_desk, 321, 0x00},
    {desktop_desk, 322, 0x00},   {desktop_desk, 323, 0x00},   {desktop_desk, 324, 0x00},
    {desktop_desk, 325, 0x00},   {desktop_desk, 326, 0x00},   {desktop_desk, 327, 0x00},
    {desktop_desk, 328, 0x38},   {desktop_desk, 332, 0x00},   {desktop_desk, 333, 0x00},
    {desktop_desk, 334, 0x00},   {desktop_desk, 335, 0x00},   {desktop_desk, 336, 0x00},
    {desktop_desk, 337, 0x00},   {desktop_desk, 338, 0x00},   {desktop_desk, 339, 0x00},
    {desktop_desk, 340, 0x00},   {desktop_desk, 341, 0x00},   {desktop_desk, 342, 0x00},
    {desktop_desk, 343, 0x00},
};

enum DesktopCalled : uint8_t {
    desktop_calls_panel,
    desktop_calls_buttons,
    desktop_calls_pause,
    desktop_calls_leader,
    desktop_calls_find,
    desktop_calls_cast_window,
    desktop_calls_allocate,
    desktop_calls_bottom,
    desktop_calls_bind,
    desktop_calls_clear,
    desktop_calls_reset,
    desktop_calls_retain,
    desktop_calls_briefing,
    desktop_calls_kind,
    desktop_calls_show,
    desktop_calls_radio,
    desktop_calls_lock,
    desktop_calls_acquire,
    desktop_calls_release,
    desktop_calls_size,
    desktop_calls_load,
    desktop_calls_drop,
    desktop_calls_cycle,
    desktop_calls_font,
    desktop_calls_refresh,
    desktop_calls_add
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopCall {
    DesktopCalled called{};
    uint8_t argument_count{};
    DesktopRef arguments[5]{};
    DesktopRef result{};
};

inline constexpr DesktopCall desktop_calls[] = {
    {desktop_calls_panel, 3, {{desktop_desk, 0}, {desktop_path, 0}, {-1, 1}}, {-1, 0}},
    {desktop_calls_buttons, 1, {{desktop_desk, 153}}, {-1, 0}},
    {desktop_calls_pause, 1, {{desktop_desk, 346}}, {-1, 0}},
    {desktop_calls_leader, 1, {{desktop_desk, 351}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_bind, 1, {{desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_clear, 2, {{desktop_desk, 0}, {desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_briefing, 1, {{-1, 77}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {desktop_calls_refresh, 1, {{desktop_console, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {desktop_calls_panel, 3, {{desktop_desk, 0}, {desktop_path, 0}, {-1, 1}}, {-1, 0}},
    {desktop_calls_buttons, 1, {{desktop_desk, 153}}, {-1, 0}},
    {desktop_calls_pause, 1, {{desktop_desk, 346}}, {-1, 0}},
    {desktop_calls_leader, 1, {{desktop_desk, 351}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {desktop_bar, 0}},
    {desktop_calls_cast_window,
     5,
     {{desktop_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_bar, 0}},
    {desktop_calls_allocate, 1, {{-1, 123}}, {desktop_new_bar, 0}},
    {desktop_calls_bottom, 2, {{desktop_new_bar, 0}, {desktop_bar, 0}}, {-1, 0}},
    {desktop_calls_bind, 1, {{desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_clear, 2, {{desktop_desk, 0}, {desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_chat, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 128}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 256}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 384}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 512}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 640}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 768}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 896}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {desktop_chat, 0}},
    {desktop_calls_retain, 1, {{-1, 56}}, {-1, 0}},
    {desktop_calls_briefing, 1, {{-1, 77}}, {-1, 1}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 1}},
    {desktop_calls_allocate, 1, {{-1, 165}}, {desktop_brief, 0}},
    {desktop_calls_show, 1, {{desktop_brief, 0}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {desktop_panel, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 0}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 0}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 128}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 128}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 128}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 256}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 256}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 256}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 384}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 384}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 384}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 512}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 512}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 512}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-1, 0}}, {desktop_radio, 640}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 640}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 640}},
    {desktop_calls_drop, 1, {{-1, 50}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 51}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 52}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-1, 0}}, {desktop_radio, 768}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 768}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 768}},
    {desktop_calls_drop, 1, {{-1, 60}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 61}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 62}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-1, 0}}, {desktop_radio, 896}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 896}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 896}},
    {desktop_calls_drop, 1, {{-1, 70}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 71}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 72}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {desktop_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {desktop_calls_size, 1, {{-2, 0}}, {-1, 1}},
    {desktop_calls_load, 2, {{-2, 0}, {-1, 18}}, {-1, 26}},
    {desktop_calls_drop, 1, {{-1, 26}}, {-1, 0}},
    {desktop_calls_size, 1, {{-2, 0}}, {-1, 4294967295}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 1}},
    {desktop_calls_cycle, 1, {{-3, 0}}, {-1, 0}},
    {desktop_calls_cycle, 1, {{-3, 0}}, {-1, 0}},
    {desktop_calls_font, 2, {{-3, 0}, {-1, 4278190080}}, {-1, 0}},
    {desktop_calls_refresh, 1, {{desktop_console, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {desktop_calls_panel, 3, {{desktop_desk, 0}, {desktop_path, 0}, {-1, 1}}, {-1, 0}},
    {desktop_calls_buttons, 1, {{desktop_desk, 153}}, {-1, 0}},
    {desktop_calls_pause, 1, {{desktop_desk, 346}}, {-1, 0}},
    {desktop_calls_leader, 1, {{desktop_desk, 351}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {desktop_bar, 0}},
    {desktop_calls_cast_window,
     5,
     {{desktop_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_bar, 0}},
    {desktop_calls_allocate, 1, {{-1, 123}}, {-1, 0}},
    {desktop_calls_bind, 1, {{desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_clear, 2, {{desktop_desk, 0}, {desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_chat, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 128}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 256}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 384}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 512}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 640}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 768}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_radio, 896}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {desktop_chat, 0}},
    {desktop_calls_retain, 1, {{-1, 56}}, {-1, 0}},
    {desktop_calls_briefing, 1, {{-1, 77}}, {-1, 1}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 2}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {desktop_panel, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 0}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 0}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 128}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 128}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 128}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 256}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 256}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 256}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 384}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 384}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 384}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-3, 0}}, {desktop_radio, 512}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 512}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 512}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-1, 0}}, {desktop_radio, 640}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 640}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 640}},
    {desktop_calls_drop, 1, {{-1, 50}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 51}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 52}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-1, 0}}, {desktop_radio, 768}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 768}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {desktop_radio, 768}},
    {desktop_calls_drop, 1, {{-1, 60}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 61}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_drop, 1, {{-1, 62}}, {-1, 0}},
    {desktop_calls_add, 1, {{-1, 4294967295}}, {-1, 0}},
    {desktop_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_panel, 0}, {-3, 0}, {-1, 0}}, {desktop_radio, 896}},
    {desktop_calls_cast_window,
     5,
     {{desktop_radio, 896}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {desktop_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {desktop_calls_size, 1, {{-2, 0}}, {-1, 1}},
    {desktop_calls_load, 2, {{-2, 0}, {-1, 18}}, {-1, 26}},
    {desktop_calls_drop, 1, {{-1, 26}}, {-1, 0}},
    {desktop_calls_size, 1, {{-2, 0}}, {-1, 4294967295}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 2}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 2}},
    {desktop_calls_cycle, 1, {{-3, 0}}, {-1, 0}},
    {desktop_calls_cycle, 1, {{-3, 0}}, {-1, 0}},
    {desktop_calls_font, 2, {{-3, 0}, {-1, 4278190080}}, {-1, 0}},
    {desktop_calls_refresh, 1, {{desktop_console, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {desktop_calls_panel, 3, {{desktop_desk, 0}, {desktop_path, 0}, {-1, 1}}, {-1, 0}},
    {desktop_calls_buttons, 1, {{desktop_desk, 153}}, {-1, 0}},
    {desktop_calls_pause, 1, {{desktop_desk, 346}}, {-1, 0}},
    {desktop_calls_leader, 1, {{desktop_desk, 351}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_bind, 1, {{desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_clear, 2, {{desktop_desk, 0}, {desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_briefing, 1, {{-1, 77}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 3}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 3}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 3}},
    {desktop_calls_cycle, 1, {{-3, 0}}, {-1, 0}},
    {desktop_calls_cycle, 1, {{-3, 0}}, {-1, 0}},
    {desktop_calls_font, 2, {{-3, 0}, {-1, 4278190080}}, {-1, 0}},
    {desktop_calls_refresh, 1, {{desktop_console, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {desktop_calls_panel, 3, {{desktop_desk, 0}, {desktop_path, 0}, {-1, 1}}, {-1, 0}},
    {desktop_calls_buttons, 1, {{desktop_desk, 153}}, {-1, 0}},
    {desktop_calls_pause, 1, {{desktop_desk, 346}}, {-1, 0}},
    {desktop_calls_leader, 1, {{desktop_desk, 351}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_bind, 1, {{desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_clear, 2, {{desktop_desk, 0}, {desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_reset, 3, {{desktop_desk, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_briefing, 1, {{-1, 77}}, {-1, 0}},
    {desktop_calls_find, 3, {{desktop_desk, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_acquire, 1, {{-1, 32}}, {-1, 99}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 4}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 4}},
    {desktop_calls_kind, 1, {{-1, 77}}, {-1, 4}},
    {desktop_calls_font, 2, {{-3, 0}, {-1, 4278190080}}, {-1, 0}},
    {desktop_calls_refresh, 1, {{desktop_console, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 32}},
    {desktop_calls_release, 1, {{-1, 32}}, {-1, 0}},
};

// End of reference cases xjwntvtzqj.
// Reference cases, generated: set ysxsvshpry, 1 case. Do not edit by hand.
enum CursorBuffer : int8_t { cursor_desk };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CursorCase {
    const char* name{};
    CursorRef self{};
    CursorRef group{};
    CursorRef name_ref{};
    int32_t desk_cursor{};
    /// Index into cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CursorCase cursor_cases[] = {
    {"clear", {cursor_desk, 0}, {-1, 0}, {-1, 0}, 42, 0, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CursorChange cursor_changes[] = {
    {cursor_desk, 28, 0xff},
    {cursor_desk, 29, 0xff},
    {cursor_desk, 30, 0xff},
    {cursor_desk, 31, 0xff},
};

// End of reference cases ysxsvshpry.
// Reference cases, generated: set rvvpyhywkr, 5 cases. Do not edit by hand.
enum SaveEditBuffer : int8_t {
    save_edit_dialog,
    save_edit_event,
    save_edit_button,
    save_edit_caption,
    save_edit_edit,
    save_edit_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveEditRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveEditCase {
    const char* name{};
    SaveEditRef self{};
    SaveEditRef click{};
    SaveEditRef dialog_edit{};
    uint32_t event_kind{};
    SaveEditRef event_source{};
    SaveEditRef button_caption{};
    SaveEditRef edit_text{};
    uint32_t edit_length{};
    uint32_t edit_capacity{};
    SaveEditRef copy_text{};
    /// Index into save_edit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_edit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveEditCase save_edit_cases[] = {
    {"A?B",
     {save_edit_dialog, 0},
     {save_edit_event, 0},
     {save_edit_edit, 0},
     1u,
     {save_edit_button, 0},
     {save_edit_caption, 0},
     {save_edit_text, 1},
     3u,
     3u,
     {-1, 197120},
     0,
     0,
     0,
     4},
    {"Fleet",
     {save_edit_dialog, 0},
     {save_edit_event, 0},
     {save_edit_edit, 0},
     1u,
     {save_edit_button, 0},
     {save_edit_caption, 0},
     {save_edit_text, 1},
     5u,
     5u,
     {-1, 197120},
     0,
     1,
     4,
     6},
    {"long edit",
     {save_edit_dialog, 0},
     {save_edit_event, 0},
     {save_edit_edit, 0},
     1u,
     {save_edit_button, 0},
     {save_edit_caption, 0},
     {save_edit_text, 1},
     520u,
     520u,
     {-1, 197120},
     1,
     1,
     10,
     6},
    {"after limit",
     {save_edit_dialog, 0},
     {save_edit_event, 0},
     {save_edit_edit, 0},
     1u,
     {save_edit_button, 0},
     {save_edit_caption, 0},
     {save_edit_text, 1},
     516u,
     516u,
     {-1, 197120},
     2,
     1,
     16,
     6},
    {"at limit",
     {save_edit_dialog, 0},
     {save_edit_event, 0},
     {save_edit_edit, 0},
     1u,
     {save_edit_button, 0},
     {save_edit_caption, 0},
     {save_edit_text, 1},
     515u,
     515u,
     {-1, 197120},
     3,
     0,
     22,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveEditChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveEditChange save_edit_changes[] = {
    {save_edit_dialog, 23, 0x01},
    {save_edit_dialog, 23, 0x01},
    {save_edit_dialog, 23, 0x01},
};

enum SaveEditCalled : uint8_t {
    save_edit_calls_folder,
    save_edit_calls_copy,
    save_edit_calls_allocate,
    save_edit_calls_profile,
    save_edit_calls_path,
    save_edit_calls_write
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveEditCall {
    SaveEditCalled called{};
    uint8_t argument_count{};
    SaveEditRef arguments[5]{};
    SaveEditRef result{};
};

inline constexpr SaveEditCall save_edit_calls[] = {
    {save_edit_calls_folder, 1, {{save_edit_dialog, 338}}, {-1, 1}},
    {save_edit_calls_copy, 3, {{-2, 0}, {save_edit_text, 1}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_copy, 3, {{-2, 0}, {-2, 0}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {save_edit_calls_folder, 1, {{save_edit_dialog, 338}}, {-1, 1}},
    {save_edit_calls_copy, 3, {{-2, 0}, {save_edit_text, 1}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_copy, 3, {{-2, 0}, {-2, 0}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_profile, 0, {}, {-1, 0}},
    {save_edit_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {save_edit_dialog, 338}, {save_edit_text, 1}, {-3, 0}},
     {-1, 0}},
    {save_edit_calls_write, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {save_edit_calls_folder, 1, {{save_edit_dialog, 338}}, {-1, 1}},
    {save_edit_calls_copy, 3, {{-2, 0}, {save_edit_text, 1}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_copy, 3, {{-2, 0}, {-2, 0}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_profile, 0, {}, {-1, 0}},
    {save_edit_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {save_edit_dialog, 338}, {save_edit_text, 1}, {-3, 0}},
     {-1, 0}},
    {save_edit_calls_write, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {save_edit_calls_folder, 1, {{save_edit_dialog, 338}}, {-1, 1}},
    {save_edit_calls_copy, 3, {{-2, 0}, {save_edit_text, 1}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_copy, 3, {{-2, 0}, {-2, 0}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_profile, 0, {}, {-1, 0}},
    {save_edit_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {save_edit_dialog, 338}, {save_edit_text, 1}, {-3, 0}},
     {-1, 0}},
    {save_edit_calls_write, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {save_edit_calls_folder, 1, {{save_edit_dialog, 338}}, {-1, 1}},
    {save_edit_calls_copy, 3, {{-2, 0}, {save_edit_text, 1}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_copy, 3, {{-2, 0}, {-2, 0}, {-1, 516}}, {-1, 0}},
    {save_edit_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
};

// End of reference cases rvvpyhywkr.
// Reference cases, generated: set rqqxhmzkqj, 5 cases. Do not edit by hand.
enum WatchersBuffer : int8_t {
    watchers_panel,
    watchers_game,
    watchers_info,
    watchers_groups,
    watchers_icons,
    watchers_names,
    watchers_methods,
    watchers_watching
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WatchersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WatchersCase {
    const char* name{};
    WatchersRef self{};
    WatchersRef game_info0{};
    WatchersRef game_info1{};
    WatchersRef game_info2{};
    WatchersRef game_info3{};
    WatchersRef game_info4{};
    WatchersRef game_info5{};
    WatchersRef game_info6{};
    WatchersRef game_info7{};
    WatchersRef game_info8{};
    WatchersRef game_info9{};
    WatchersRef names_calls0{};
    WatchersRef names_calls1{};
    WatchersRef names_calls2{};
    WatchersRef names_calls3{};
    WatchersRef names_calls4{};
    WatchersRef names_calls5{};
    WatchersRef names_calls6{};
    WatchersRef names_calls7{};
    uint32_t methods_caption{};
    WatchersRef match_ref{};
    uint32_t queue0{};
    uint32_t queue1{};
    uint32_t queue2{};
    bool queue0_written{};
    uint32_t queue0_after{};
    bool queue1_written{};
    uint32_t queue1_after{};
    bool queue2_written{};
    uint32_t queue2_after{};
    /// Index into watchers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into watchers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WatchersCase watchers_cases[] = {
    {"host",
     {watchers_panel, 0},
     {watchers_info, 0},
     {watchers_info, 160},
     {watchers_info, 320},
     {watchers_info, 480},
     {watchers_info, 640},
     {watchers_info, 800},
     {watchers_info, 960},
     {watchers_info, 1120},
     {watchers_info, 1280},
     {watchers_info, 1440},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     15642640u,
     {watchers_game, 0},
     858927408u,
     858927408u,
     858927408u,
     true,
     0u,
     true,
     0u,
     true,
     858927360u,
     0,
     9,
     0,
     35},
    {"mixed",
     {watchers_panel, 0},
     {watchers_info, 0},
     {watchers_info, 160},
     {watchers_info, 320},
     {watchers_info, 480},
     {watchers_info, 640},
     {watchers_info, 800},
     {watchers_info, 960},
     {watchers_info, 1120},
     {watchers_info, 1280},
     {watchers_info, 1440},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     15642640u,
     {watchers_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     false,
     0,
     false,
     0,
     9,
     8,
     35,
     39},
    {"full",
     {watchers_panel, 0},
     {watchers_info, 0},
     {watchers_info, 160},
     {watchers_info, 320},
     {watchers_info, 480},
     {watchers_info, 640},
     {watchers_info, 800},
     {watchers_info, 960},
     {watchers_info, 1120},
     {watchers_info, 1280},
     {watchers_info, 1440},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     15642640u,
     {watchers_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     false,
     0,
     false,
     0,
     17,
     9,
     74,
     53},
    {"missing",
     {watchers_panel, 0},
     {watchers_info, 0},
     {watchers_info, 160},
     {watchers_info, 320},
     {watchers_info, 480},
     {watchers_info, 640},
     {watchers_info, 800},
     {watchers_info, 960},
     {watchers_info, 1120},
     {watchers_info, 1280},
     {watchers_info, 1440},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     15642640u,
     {watchers_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     false,
     0,
     false,
     0,
     26,
     3,
     127,
     24},
    {"alone",
     {watchers_panel, 0},
     {watchers_info, 0},
     {watchers_info, 160},
     {watchers_info, 320},
     {watchers_info, 480},
     {watchers_info, 640},
     {watchers_info, 800},
     {watchers_info, 960},
     {watchers_info, 1120},
     {watchers_info, 1280},
     {watchers_info, 1440},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     {watchers_methods, 0},
     15642640u,
     {watchers_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     false,
     0,
     false,
     0,
     29,
     8,
     151,
     23},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WatchersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WatchersChange watchers_changes[] = {
    {watchers_panel, 161, 0x01},  {watchers_panel, 162, 0x03},  {watchers_groups, 20, 0x01},
    {watchers_groups, 148, 0x01}, {watchers_groups, 276, 0x01}, {watchers_groups, 404, 0x00},
    {watchers_groups, 532, 0x00}, {watchers_groups, 660, 0x00}, {watchers_groups, 788, 0x00},
    {watchers_panel, 162, 0x05},  {watchers_groups, 20, 0x01},  {watchers_groups, 148, 0x01},
    {watchers_groups, 276, 0x01}, {watchers_groups, 404, 0x01}, {watchers_groups, 532, 0x00},
    {watchers_groups, 660, 0x00}, {watchers_groups, 788, 0x00}, {watchers_panel, 162, 0x0a},
    {watchers_groups, 20, 0x01},  {watchers_groups, 148, 0x01}, {watchers_groups, 276, 0x01},
    {watchers_groups, 404, 0x01}, {watchers_groups, 532, 0x01}, {watchers_groups, 660, 0x01},
    {watchers_groups, 788, 0x01}, {watchers_groups, 916, 0x01}, {watchers_panel, 162, 0x05},
    {watchers_groups, 20, 0x01},  {watchers_groups, 148, 0x01}, {watchers_panel, 162, 0x01},
    {watchers_groups, 20, 0x00},  {watchers_groups, 148, 0x00}, {watchers_groups, 276, 0x00},
    {watchers_groups, 404, 0x00}, {watchers_groups, 532, 0x00}, {watchers_groups, 660, 0x00},
    {watchers_groups, 788, 0x00},
};

enum WatchersCalled : uint8_t {
    watchers_calls_find,
    watchers_calls_state,
    watchers_calls_lock,
    watchers_calls_acquire,
    watchers_calls_release,
    watchers_calls_frame,
    watchers_calls_image,
    watchers_calls_caption
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WatchersCall {
    WatchersCalled called{};
    uint8_t argument_count{};
    WatchersRef arguments[4]{};
    WatchersRef result{};
};

inline constexpr WatchersCall watchers_calls[] = {
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-3, 0}, {-3, 0}}, {watchers_watching, 0}},
    {watchers_calls_state, 2, {{watchers_watching, 0}, {-1, 4}}, {-1, 0}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_acquire, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_icons, 0}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 6}, {-1, 18}}, {-1, 700}},
    {watchers_calls_image, 3, {{watchers_icons, 0}, {-1, 1}, {-1, 700}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_names, 0}},
    {watchers_calls_caption, 3, {{watchers_names, 0}, {watchers_game, 9576}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 128}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_icons, 128}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 9}, {-1, 18}}, {-1, 701}},
    {watchers_calls_image, 3, {{watchers_icons, 128}, {-1, 1}, {-1, 701}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_names, 128}},
    {watchers_calls_caption, 3, {{watchers_names, 128}, {watchers_game, 9848}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_groups, 256}, {-3, 0}, {-3, 0}}, {watchers_icons, 256}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 11}, {-1, 18}}, {-1, 702}},
    {watchers_calls_image, 3, {{watchers_icons, 256}, {-1, 1}, {-1, 702}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 256}, {-3, 0}, {-3, 0}}, {watchers_names, 256}},
    {watchers_calls_caption, 3, {{watchers_names, 256}, {watchers_game, 10120}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 512}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 640}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 768}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-3, 0}, {-3, 0}}, {watchers_watching, 0}},
    {watchers_calls_state, 2, {{watchers_watching, 0}, {-1, 3}}, {-1, 0}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_acquire, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_icons, 0}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 4}, {-1, 18}}, {-1, 700}},
    {watchers_calls_image, 3, {{watchers_icons, 0}, {-1, 1}, {-1, 700}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_names, 0}},
    {watchers_calls_caption, 3, {{watchers_names, 0}, {watchers_game, 9304}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 128}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 128}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_icons, 128}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 3}, {-1, 18}}, {-1, 701}},
    {watchers_calls_image, 3, {{watchers_icons, 128}, {-1, 1}, {-1, 701}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_names, 128}},
    {watchers_calls_caption, 3, {{watchers_names, 128}, {watchers_game, 9848}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_groups, 256}, {-3, 0}, {-3, 0}}, {watchers_icons, 256}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 702}},
    {watchers_calls_image, 3, {{watchers_icons, 256}, {-1, 1}, {-1, 702}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 256}, {-3, 0}, {-3, 0}}, {watchers_names, 256}},
    {watchers_calls_caption, 3, {{watchers_names, 256}, {watchers_game, 11208}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_groups, 384}, {-3, 0}, {-3, 0}}, {watchers_icons, 384}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 10}, {-1, 18}}, {-1, 703}},
    {watchers_calls_image, 3, {{watchers_icons, 384}, {-1, 1}, {-1, 703}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 384}, {-3, 0}, {-3, 0}}, {watchers_names, 384}},
    {watchers_calls_caption, 3, {{watchers_names, 384}, {watchers_game, 11752}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 512}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 640}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 768}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_acquire, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_icons, 0}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 2}, {-1, 18}}, {-1, 700}},
    {watchers_calls_image, 3, {{watchers_icons, 0}, {-1, 1}, {-1, 700}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_names, 0}},
    {watchers_calls_caption, 3, {{watchers_names, 0}, {watchers_game, 9304}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 128}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_icons, 128}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 3}, {-1, 18}}, {-1, 701}},
    {watchers_calls_image, 3, {{watchers_icons, 128}, {-1, 1}, {-1, 701}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_names, 128}},
    {watchers_calls_caption, 3, {{watchers_names, 128}, {watchers_game, 9576}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_groups, 256}, {-3, 0}, {-3, 0}}, {watchers_icons, 256}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 4}, {-1, 18}}, {-1, 702}},
    {watchers_calls_image, 3, {{watchers_icons, 256}, {-1, 1}, {-1, 702}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 256}, {-3, 0}, {-3, 0}}, {watchers_names, 256}},
    {watchers_calls_caption, 3, {{watchers_names, 256}, {watchers_game, 9848}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_groups, 384}, {-3, 0}, {-3, 0}}, {watchers_icons, 384}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 5}, {-1, 18}}, {-1, 703}},
    {watchers_calls_image, 3, {{watchers_icons, 384}, {-1, 1}, {-1, 703}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 384}, {-3, 0}, {-3, 0}}, {watchers_names, 384}},
    {watchers_calls_caption, 3, {{watchers_names, 384}, {watchers_game, 10120}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 512}},
    {watchers_calls_find, 3, {{watchers_groups, 512}, {-3, 0}, {-3, 0}}, {watchers_icons, 512}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 6}, {-1, 18}}, {-1, 704}},
    {watchers_calls_image, 3, {{watchers_icons, 512}, {-1, 1}, {-1, 704}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 512}, {-3, 0}, {-3, 0}}, {watchers_names, 512}},
    {watchers_calls_caption, 3, {{watchers_names, 512}, {watchers_game, 10392}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 640}},
    {watchers_calls_find, 3, {{watchers_groups, 640}, {-3, 0}, {-3, 0}}, {watchers_icons, 640}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 705}},
    {watchers_calls_image, 3, {{watchers_icons, 640}, {-1, 1}, {-1, 705}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 640}, {-3, 0}, {-3, 0}}, {watchers_names, 640}},
    {watchers_calls_caption, 3, {{watchers_names, 640}, {watchers_game, 10664}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 768}},
    {watchers_calls_find, 3, {{watchers_groups, 768}, {-3, 0}, {-3, 0}}, {watchers_icons, 768}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 8}, {-1, 18}}, {-1, 706}},
    {watchers_calls_image, 3, {{watchers_icons, 768}, {-1, 1}, {-1, 706}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 768}, {-3, 0}, {-3, 0}}, {watchers_names, 768}},
    {watchers_calls_caption, 3, {{watchers_names, 768}, {watchers_game, 10936}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 896}},
    {watchers_calls_find, 3, {{watchers_groups, 896}, {-3, 0}, {-3, 0}}, {watchers_icons, 896}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 9}, {-1, 18}}, {-1, 707}},
    {watchers_calls_image, 3, {{watchers_icons, 896}, {-1, 1}, {-1, 707}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 896}, {-3, 0}, {-3, 0}}, {watchers_names, 896}},
    {watchers_calls_caption, 3, {{watchers_names, 896}, {watchers_game, 11208}, {-1, 1}}, {-1, 0}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-3, 0}, {-3, 0}}, {watchers_watching, 0}},
    {watchers_calls_state, 2, {{watchers_watching, 0}, {-1, 3}}, {-1, 0}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_acquire, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_icons, 0}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 2}, {-1, 18}}, {-1, 700}},
    {watchers_calls_image, 3, {{watchers_icons, 0}, {-1, 1}, {-1, 700}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 0}, {-3, 0}, {-3, 0}}, {watchers_names, 0}},
    {watchers_calls_caption, 3, {{watchers_names, 0}, {watchers_game, 9304}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 128}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_icons, 128}},
    {watchers_calls_frame, 4, {{-3, 0}, {-2, 0}, {-1, 3}, {-1, 18}}, {-1, 701}},
    {watchers_calls_image, 3, {{watchers_icons, 128}, {-1, 1}, {-1, 701}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_groups, 128}, {-3, 0}, {-3, 0}}, {watchers_names, 128}},
    {watchers_calls_caption, 3, {{watchers_names, 128}, {watchers_game, 9576}, {-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-3, 0}, {-3, 0}}, {watchers_watching, 0}},
    {watchers_calls_state, 2, {{watchers_watching, 0}, {-1, 3}}, {-1, 0}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_acquire, 1, {{-1, 1}}, {-1, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 0}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 128}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 256}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 384}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 512}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 640}},
    {watchers_calls_find, 3, {{watchers_panel, 0}, {-2, 0}, {-3, 0}}, {watchers_groups, 768}},
    {watchers_calls_lock, 0, {}, {-1, 1}},
    {watchers_calls_release, 1, {{-1, 1}}, {-1, 0}},
};

// End of reference cases rqqxhmzkqj.

// Reference cases, generated: set ktxshtvvjj, 6 cases. Do not edit by hand.
enum ControlResetBuffer : int8_t {
    control_reset_panel,
    control_reset_game,
    control_reset_info,
    control_reset_notice
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ControlResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ControlResetCase {
    const char* name{};
    ControlResetRef self{};
    int32_t panel_listed{};
    ControlResetRef game_info0{};
    ControlResetRef game_info1{};
    ControlResetRef game_info2{};
    ControlResetRef game_info3{};
    ControlResetRef game_info4{};
    ControlResetRef game_info5{};
    ControlResetRef game_info6{};
    ControlResetRef game_info7{};
    ControlResetRef game_info8{};
    ControlResetRef game_info9{};
    ControlResetRef match_ref{};
    /// Index into control_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ControlResetCase control_reset_cases[] = {
    {"nobody left",
     {control_reset_panel, 0},
     4,
     {control_reset_info, 0},
     {control_reset_info, 160},
     {control_reset_info, 320},
     {control_reset_info, 480},
     {control_reset_info, 640},
     {control_reset_info, 800},
     {control_reset_info, 960},
     {control_reset_info, 1120},
     {control_reset_info, 1280},
     {control_reset_info, 1440},
     {control_reset_game, 0},
     0,
     0},
    {"one left",
     {control_reset_panel, 0},
     4,
     {control_reset_info, 0},
     {control_reset_info, 160},
     {control_reset_info, 320},
     {control_reset_info, 480},
     {control_reset_info, 640},
     {control_reset_info, 800},
     {control_reset_info, 960},
     {control_reset_info, 1120},
     {control_reset_info, 1280},
     {control_reset_info, 1440},
     {control_reset_game, 0},
     0,
     3},
    {"one watches",
     {control_reset_panel, 0},
     4,
     {control_reset_info, 0},
     {control_reset_info, 160},
     {control_reset_info, 320},
     {control_reset_info, 480},
     {control_reset_info, 640},
     {control_reset_info, 800},
     {control_reset_info, 960},
     {control_reset_info, 1120},
     {control_reset_info, 1280},
     {control_reset_info, 1440},
     {control_reset_game, 0},
     3,
     3},
    {"one beaten",
     {control_reset_panel, 0},
     4,
     {control_reset_info, 0},
     {control_reset_info, 160},
     {control_reset_info, 320},
     {control_reset_info, 480},
     {control_reset_info, 640},
     {control_reset_info, 800},
     {control_reset_info, 960},
     {control_reset_info, 1120},
     {control_reset_info, 1280},
     {control_reset_info, 1440},
     {control_reset_game, 0},
     6,
     3},
    {"more than before",
     {control_reset_panel, 0},
     2,
     {control_reset_info, 0},
     {control_reset_info, 160},
     {control_reset_info, 320},
     {control_reset_info, 480},
     {control_reset_info, 640},
     {control_reset_info, 800},
     {control_reset_info, 960},
     {control_reset_info, 1120},
     {control_reset_info, 1280},
     {control_reset_info, 1440},
     {control_reset_game, 0},
     9,
     3},
    {"no room for the notice",
     {control_reset_panel, 0},
     4,
     {control_reset_info, 0},
     {control_reset_info, 160},
     {control_reset_info, 320},
     {control_reset_info, 480},
     {control_reset_info, 640},
     {control_reset_info, 800},
     {control_reset_info, 960},
     {control_reset_info, 1120},
     {control_reset_info, 1280},
     {control_reset_info, 1440},
     {control_reset_game, 0},
     12,
     2},
};

enum ControlResetCalled : uint8_t {
    control_reset_calls_rows,
    control_reset_calls_allocate,
    control_reset_calls_message
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ControlResetCall {
    ControlResetCalled called{};
    uint8_t argument_count{};
    ControlResetRef arguments[4]{};
    ControlResetRef result{};
};

inline constexpr ControlResetCall control_reset_calls[] = {
    {control_reset_calls_rows, 1, {{control_reset_panel, 0}}, {-1, 0}},
    {control_reset_calls_allocate, 1, {{-1, 171}}, {control_reset_notice, 0}},
    {control_reset_calls_message,
     4,
     {{control_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {control_reset_calls_rows, 1, {{control_reset_panel, 0}}, {-1, 0}},
    {control_reset_calls_allocate, 1, {{-1, 171}}, {control_reset_notice, 0}},
    {control_reset_calls_message,
     4,
     {{control_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {control_reset_calls_rows, 1, {{control_reset_panel, 0}}, {-1, 0}},
    {control_reset_calls_allocate, 1, {{-1, 171}}, {control_reset_notice, 0}},
    {control_reset_calls_message,
     4,
     {{control_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {control_reset_calls_rows, 1, {{control_reset_panel, 0}}, {-1, 0}},
    {control_reset_calls_allocate, 1, {{-1, 171}}, {control_reset_notice, 0}},
    {control_reset_calls_message,
     4,
     {{control_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {control_reset_calls_rows, 1, {{control_reset_panel, 0}}, {-1, 0}},
    {control_reset_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
};
// End of reference cases ktxshtvvjj.

// Reference cases, generated: set pwnkhwkjpq, 6 cases. Do not edit by hand.
enum DiplomacyResetBuffer : int8_t {
    diplomacy_reset_panel,
    diplomacy_reset_game,
    diplomacy_reset_info,
    diplomacy_reset_notice
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DiplomacyResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DiplomacyResetCase {
    const char* name{};
    DiplomacyResetRef self{};
    int32_t panel_listed{};
    DiplomacyResetRef game_info0{};
    DiplomacyResetRef game_info1{};
    DiplomacyResetRef game_info2{};
    DiplomacyResetRef game_info3{};
    DiplomacyResetRef game_info4{};
    DiplomacyResetRef game_info5{};
    DiplomacyResetRef game_info6{};
    DiplomacyResetRef game_info7{};
    DiplomacyResetRef game_info8{};
    DiplomacyResetRef game_info9{};
    DiplomacyResetRef match_ref{};
    /// Index into diplomacy_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DiplomacyResetCase diplomacy_reset_cases[] = {
    {"nobody left",
     {diplomacy_reset_panel, 0},
     4,
     {diplomacy_reset_info, 0},
     {diplomacy_reset_info, 160},
     {diplomacy_reset_info, 320},
     {diplomacy_reset_info, 480},
     {diplomacy_reset_info, 640},
     {diplomacy_reset_info, 800},
     {diplomacy_reset_info, 960},
     {diplomacy_reset_info, 1120},
     {diplomacy_reset_info, 1280},
     {diplomacy_reset_info, 1440},
     {diplomacy_reset_game, 0},
     0,
     0},
    {"one left",
     {diplomacy_reset_panel, 0},
     4,
     {diplomacy_reset_info, 0},
     {diplomacy_reset_info, 160},
     {diplomacy_reset_info, 320},
     {diplomacy_reset_info, 480},
     {diplomacy_reset_info, 640},
     {diplomacy_reset_info, 800},
     {diplomacy_reset_info, 960},
     {diplomacy_reset_info, 1120},
     {diplomacy_reset_info, 1280},
     {diplomacy_reset_info, 1440},
     {diplomacy_reset_game, 0},
     0,
     3},
    {"one watches",
     {diplomacy_reset_panel, 0},
     4,
     {diplomacy_reset_info, 0},
     {diplomacy_reset_info, 160},
     {diplomacy_reset_info, 320},
     {diplomacy_reset_info, 480},
     {diplomacy_reset_info, 640},
     {diplomacy_reset_info, 800},
     {diplomacy_reset_info, 960},
     {diplomacy_reset_info, 1120},
     {diplomacy_reset_info, 1280},
     {diplomacy_reset_info, 1440},
     {diplomacy_reset_game, 0},
     3,
     3},
    {"one beaten",
     {diplomacy_reset_panel, 0},
     4,
     {diplomacy_reset_info, 0},
     {diplomacy_reset_info, 160},
     {diplomacy_reset_info, 320},
     {diplomacy_reset_info, 480},
     {diplomacy_reset_info, 640},
     {diplomacy_reset_info, 800},
     {diplomacy_reset_info, 960},
     {diplomacy_reset_info, 1120},
     {diplomacy_reset_info, 1280},
     {diplomacy_reset_info, 1440},
     {diplomacy_reset_game, 0},
     6,
     3},
    {"more than before",
     {diplomacy_reset_panel, 0},
     2,
     {diplomacy_reset_info, 0},
     {diplomacy_reset_info, 160},
     {diplomacy_reset_info, 320},
     {diplomacy_reset_info, 480},
     {diplomacy_reset_info, 640},
     {diplomacy_reset_info, 800},
     {diplomacy_reset_info, 960},
     {diplomacy_reset_info, 1120},
     {diplomacy_reset_info, 1280},
     {diplomacy_reset_info, 1440},
     {diplomacy_reset_game, 0},
     9,
     3},
    {"no room for the notice",
     {diplomacy_reset_panel, 0},
     4,
     {diplomacy_reset_info, 0},
     {diplomacy_reset_info, 160},
     {diplomacy_reset_info, 320},
     {diplomacy_reset_info, 480},
     {diplomacy_reset_info, 640},
     {diplomacy_reset_info, 800},
     {diplomacy_reset_info, 960},
     {diplomacy_reset_info, 1120},
     {diplomacy_reset_info, 1280},
     {diplomacy_reset_info, 1440},
     {diplomacy_reset_game, 0},
     12,
     2},
};

enum DiplomacyResetCalled : uint8_t {
    diplomacy_reset_calls_rows,
    diplomacy_reset_calls_allocate,
    diplomacy_reset_calls_message
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DiplomacyResetCall {
    DiplomacyResetCalled called{};
    uint8_t argument_count{};
    DiplomacyResetRef arguments[4]{};
    DiplomacyResetRef result{};
};

inline constexpr DiplomacyResetCall diplomacy_reset_calls[] = {
    {diplomacy_reset_calls_rows, 1, {{diplomacy_reset_panel, 0}}, {-1, 0}},
    {diplomacy_reset_calls_allocate, 1, {{-1, 171}}, {diplomacy_reset_notice, 0}},
    {diplomacy_reset_calls_message,
     4,
     {{diplomacy_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {diplomacy_reset_calls_rows, 1, {{diplomacy_reset_panel, 0}}, {-1, 0}},
    {diplomacy_reset_calls_allocate, 1, {{-1, 171}}, {diplomacy_reset_notice, 0}},
    {diplomacy_reset_calls_message,
     4,
     {{diplomacy_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {diplomacy_reset_calls_rows, 1, {{diplomacy_reset_panel, 0}}, {-1, 0}},
    {diplomacy_reset_calls_allocate, 1, {{-1, 171}}, {diplomacy_reset_notice, 0}},
    {diplomacy_reset_calls_message,
     4,
     {{diplomacy_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {diplomacy_reset_calls_rows, 1, {{diplomacy_reset_panel, 0}}, {-1, 0}},
    {diplomacy_reset_calls_allocate, 1, {{-1, 171}}, {diplomacy_reset_notice, 0}},
    {diplomacy_reset_calls_message,
     4,
     {{diplomacy_reset_notice, 0}, {-3, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {diplomacy_reset_calls_rows, 1, {{diplomacy_reset_panel, 0}}, {-1, 0}},
    {diplomacy_reset_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
};

// End of reference cases pwnkhwkjpq.
template <class Case, class Changes, class T>
T changed(const Case& c, const Changes& changes, int buffer, T before) {
    auto* data = reinterpret_cast<uint8_t*>(&before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& diff = changes[c.first_change + i];
        if (diff.buffer == buffer) {
            OA_CHECK(diff.offset < sizeof(T));
            if (diff.offset < sizeof(T))
                data[diff.offset] = diff.value;
        }
    }
    return before;
}

template <class Case, class Calls>
auto calls_for(const Case& c, const Calls& calls) {
    return std::span(calls).subspan(c.first_call, c.call_count);
}

struct Event {
    int kind{};
    int64_t value{};
    int64_t extra{};
    bool operator==(const Event&) const = default;
};

using Events = std::vector<Event>;

std::string filename_input(std::string_view label) {
    std::string input(label);
    if (label == "empty")
        input.clear();
    if (label == "high")
        input = "\x80";
    if (label == "after limit")
        input = std::string(515, 'x') + "?";
    if (label == "at limit")
        input = std::string(514, 'x') + "?";
    if (label == "space at limit")
        input = std::string(514, 'x') + " x";
    if (label == "long edit")
        input = std::string(520, 'A');
    return input;
}

void check_paths() {
    for (const auto& c : tail_cases) {
        char path[20]{};
        std::memcpy(path, c.text_path, 20);
        OA_CHECK(menus::ui_find_last_backslash(path) == c.result.offset - c.path.offset);
    }
    const menus::MenuHooks hooks{};
    for (const auto& c : filename_cases) {
        const std::string_view label = c.name;
        const auto input = filename_input(label);
        const auto storage = std::string(20, '?') + input;
        const auto* path = storage.c_str() + 20;
        const auto& copy = filename_calls[c.first_call];
        OA_CHECK(menus::ui_find_last_backslash(path) == copy.arguments[1].offset - c.path.offset);
        OA_CHECK(menus::ui_accept_filename_chars(path) == (c.result != 0));
        OA_CHECK(hooks.valid_name(hooks.context, path) == c.result);
    }
}

void check_locale() {
    struct Strings {
        std::array<uint8_t, 24> bytes{};
        std::vector<uint32_t> sizes;
        oa_ref32 base{};
    };

    for (const auto& c : locale_cases) {
        menus::MenuLocale fmt{};
        std::fill_n(reinterpret_cast<uint8_t*>(&fmt), sizeof fmt, uint8_t{0x77});
        const auto expected = changed(c, locale_changes, locale_fmt, fmt);
        Strings strings{};
        strings.base = expected.grouping;
        const auto copied = changed(c, locale_changes, locale_copies, strings.bytes);
        gui::ToolkitStore store{};
        store.context = &strings;
        store.allocate = [](void* p, uint32_t n) -> oa_ref32 {
            auto& s = *static_cast<Strings*>(p);
            auto slot = s.base + static_cast<uint32_t>(8 * s.sizes.size());
            s.sizes.push_back(n);
            return slot;
        };
        store.bytes = [](void* p, oa_ref32 ref) {
            auto& s = *static_cast<Strings*>(p);
            return s.bytes.data() + (ref - s.base);
        };
        char marks[5]{};
        std::memcpy(marks, c.source_marks, 4);
        std::lconv source{};
        source.decimal_point = marks;
        source.thousands_sep = marks + 1;
        source.grouping = marks + 2;
        menus::ui_apply_locale(fmt, source, store);
        OA_CHECK(std::memcmp(&fmt, &expected, sizeof fmt) == 0);
        OA_CHECK(strings.bytes == copied);
        std::vector<uint32_t> sizes;
        for (auto& call : calls_for(c, locale_calls))
            if (call.called == locale_calls_allocate)
                sizes.push_back(static_cast<uint32_t>(call.arguments[0].offset));
        OA_CHECK(strings.sizes == sizes);
        for (auto& label : truth_cases) {
            OA_CHECK(label.result.buffer == -3);
            OA_CHECK(
                std::strcmp(
                    menus::ui_locale_true_text(), reinterpret_cast<const char*>(copied.data() + 16)
                ) == 0
            );
        }
    }
}

struct Fixture {
    gui::ToolkitHooks toolkit{};
    gui::WidgetHooks widgets{};
    screens::ScreenHooks screens{};
    screens::ScreenMenuState state{};
    front::DialogHooks dialogs{};
    menus::ActionHooks hooks{this, widgets, screens, state, dialogs};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsPlayerInfo, 11> info{};
    ui::console::ConsoleDialog console{};
    std::map<oa_ref32, uint8_t*> addresses;
    std::map<const void*, oa_ref32> refs;
    std::map<oa_ref32, std::string> names;
    std::map<oa_ref32, std::string> kinds;
    std::map<KingdomsWindow*, std::array<oa_ref32, 12>> lists;
    int cursors_requested{};
    Events cycle_events;
    std::vector<std::string> matched;
    std::vector<std::string> files;
    std::vector<std::string> opened;
    std::vector<std::string> types;
    std::vector<std::string> pictures;
    const DesktopCase* desktop_case{};
    KingdomsWindow* desktop_root{};
    std::map<const KingdomsWindow*, DesktopRef> cursor_windows;
    int32_t cursor_at_briefing{};
    std::vector<uint32_t> allocations;
    std::array<KingdomsWindow, 9> groups{};
    std::array<std::array<KingdomsWindow, 4>, 9> boxes{};
    KingdomsWindow control{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    KingdomsFontHandler fonts{};
    screens::HelpDialog temp{};
    front::KingdomsMesgBox prompt{};
    std::array<oa_ref32, 21> cursor_table{};
    Events events;
    int mode{};
    bool create{};
    bool dialog_found{};
    int dialog_index{-1};
    int depth{};
    std::array<int32_t, 32> frames{};
    oa_ref32 next = 100;
    oa_ref32 restored{};
    KingdomsWindow* closing{};
    std::string rejection;
    std::string question;

    static Fixture& get(void* p) { return *static_cast<Fixture*>(p); }

    oa_ref32 bind(void* p) {
        const auto ref = next;
        next += 128;
        addresses[ref] = static_cast<uint8_t*>(p);
        refs[p] = ref;
        return ref;
    }

    void child(KingdomsWindow& root, KingdomsWindow& w, std::string name, std::string kind) {
        const auto ref = bind(&w);
        names[ref] = name;
        kinds[ref] = kind;
        w.name = ref;
        w.parent = refs.at(&root);
        auto& list = lists[&root];
        if (!root.children_begin) {
            root.children_begin = bind(list.data());
            for (uint32_t i = 1; i < 12; ++i)
                addresses[root.children_begin + 4 * i] = reinterpret_cast<uint8_t*>(&list[i]);
            root.children_end = root.children_begin;
        }
        list.at((root.children_end - root.children_begin) / 4) = ref;
        root.children_end += 4;
    }

    void seats(bool mixed) {
        game->local_seat = 3;
        for (int i = 0; i < 11; ++i) {
            auto& p = game->players[i];
            p.player_info = bind(&info[i]);
            p.occupied = 1;
            p.status = static_cast<uint8_t>(2 + i % 2);
            p.index = static_cast<uint8_t>(i % 10);
            std::fill_n(p.share_with, 10, uint8_t{7});
        }
        std::fill_n(console.chat_recipients, 10, uint8_t{7});
        if (mixed) {
            auto* p = game->players;
            p[0].occupied = 0;
            p[1].status = 1;
            p[2].status = 0;
            p[3].status = 4;
            p[4].index = 10;
            p[5].units_built = 1;
            info[6].flags_hi = 1;
            info[6].host = 1;
            p[7].units_built = 1;
            p[7].unit_limit = 1;
            info[8].flags_hi = 2;
        }
    }

    Fixture() {
        widgets.toolkit = &toolkit;
        widgets.context = this;
        toolkit.context = this;
        widgets.store.context = this;
        widgets.store.bytes = [](void* p, oa_ref32 ref) { return get(p).addresses.at(ref); };
        widgets.store.reference_of = [](void* p, const void* w) { return get(p).refs.at(w); };
        widgets.store.name_text = [](void* p, oa_ref32 ref) { return get(p).names.at(ref).data(); };
        widgets.store.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& f = get(p);
            f.allocations.push_back(size);
            if (!f.create)
                return 0;
            if (size == 161)
                return f.bind(&f.temp);
            if (size == 171)
                return f.bind(&f.prompt);
            if (size == 123 || size == 165)
                return size;
            return 0;
        };
        widgets.store.release = [](void* p, oa_ref32 ref) { get(p).events.push_back({1, ref}); };
        toolkit.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            auto& f = get(p);
            f.types.emplace_back(kind);
            if (f.names.contains(ref))
                f.matched.push_back(f.names.at(ref));
            return f.kinds.at(ref) == kind;
        };
        dialogs.context = this;
        dialogs.find_window = [](void* p, const char* name, const char* kind) -> KingdomsWindow* {
            auto& f = get(p);
            OA_CHECK(kind == "Dialog"sv);
            OA_CHECK(f.depth == 1);
            f.opened.emplace_back(name);
            if (name == "MultiPlayerControl"sv)
                f.events.push_back({control_calls_lookup});
            if (!f.dialog_found && static_cast<int>(f.opened.size()) != f.dialog_index)
                return nullptr;
            return &f.control;
        };
        hooks.open_menu = [](void* p) {
            OA_CHECK(get(p).depth == 1);
            get(p).events.push_back({dialogs_calls_open_menu});
        };
        hooks.restore = [](void* p, oa_ref32 ref) {
            auto& f = get(p);
            f.restored = f.closing->calls;
            f.events.push_back({0, ref});
        };
        hooks.share_units = [](void* p, uint8_t seat) {
            get(p).events.push_back({buttons_calls_units, seat});
        };
        hooks.share_map = [](void* p, uint8_t seat, bool v) {
            get(p).events.push_back({buttons_calls_map, seat, v});
        };
        screens.context = this;
        screens.text_lock = [](void*) -> oa_ref32 { return 32; };
        screens.text_acquire = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 32);
            ++get(p).depth;
        };
        screens.text_release = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 32);
            --get(p).depth;
        };
        screens.parent_enabled = [](void*, const KingdomsWindow& w) -> uint8_t {
            return w.enabled;
        };
        screens.release_brush = [](void*, oa_ref32 brush) { OA_CHECK(brush == 0); };
        screens.release_text = [](void*, KingdomsStringObject&) {};
        screens.release_dialog = [](void* p, KingdomsWindow& w) {
            OA_CHECK(get(p).closing == &w);
            get(p).events.push_back({2});
        };
        bind(&control);
    }

    void screen_files();
};

void Fixture::screen_files() {
    screens.construct_panel = [](void*, KingdomsWindow& w) {
        w = {};
        w.hittable = 1;
    };
    screens.construct_dialog = [](void*, KingdomsWindow& w) { w = {}; };
    screens.take_bytes = [](void* p, uint32_t size) -> oa_ref32 {
        if (size != 4)
            return 1;
        ++get(p).cursors_requested;
        return 0;
    };
    screens.file_size = [](void* p, const char* path) -> uint32_t {
        auto& f = get(p);
        if (std::string_view(path).starts_with("guis\\")) {
            f.files.emplace_back(path);
            return 20;
        }
        OA_CHECK(f.depth == 1);
        f.pictures.emplace_back(path);
        constexpr uint32_t sizes[] = {0, 1, 0xffffffffu};
        return std::span(sizes)[(f.pictures.size() - 1) % 3];
    };
    screens.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
    screens.make_stream = [](void*, uint32_t) -> oa_ref32 { return 3; };
    screens.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
    screens.prepare_load = [](void*, oa_ref32, int32_t*) {};
    screens.load_panel = [](void*, KingdomsWindow&, oa_ref32) {};
    screens.load_dialog = screens.load_panel;
    screens.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
        return nullptr;
    };
    screens.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
    screens.finish_stream = [](void*, oa_ref32) {};
    screens.destroy_stream = [](void*, oa_ref32, int32_t) {};
    screens.release_bytes = [](void*, oa_ref32) {};
    screens.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) {
        return "#enter#Ok#esc#Cancel";
    };
    screens.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
    screens.release_caption = [](void*, const char*) {};
    screens.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
    screens.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursor_table; };
    auto& cursor = screens.cursor;
    cursor.context = this;
    cursor.interface.context = this;
    cursor.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).ui; };
    cursor.interface.release = [](void*) {};
    cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
    cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
    cursor.cursor = [](void*, KingdomsUi&) { return 0; };
    cursor.select = [](void*, oa_ref32) {};
    cursor.release = [](void*) {};
    screens.view_size = [](void*) { return front::profiles::ViewSize{640, 480}; };
    screens.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
        w.left = x;
        w.top = y;
    };
    screens.apply_cursor = [](void*, oa_ref32) {};
    screens.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) -> oa_ref32 { return 9; };
    dialogs.destroy_node = [](void* p, void* panel) {
        auto& f = get(p);
        OA_CHECK(panel == (f.create ? &f.temp : nullptr));
        f.cycle_events.push_back({cycle_calls_close, panel ? cycle_panel : -1});
    };
    dialogs.discard_window = [](void* p, KingdomsWindow* w, int32_t flag) {
        auto& f = get(p);
        OA_CHECK(w == &f.temp.help.window);
        f.cycle_events.push_back({cycle_calls_remove, flag});
    };
}

void check_cycle() {
    for (const auto& c : cycle_cases) {
        Fixture f;
        f.screen_files();
        Events expected;
        for (const auto& call : calls_for(c, cycle_calls)) {
            if (call.called == cycle_calls_allocate)
                f.create = call.result.buffer == cycle_panel;
            if (call.called == cycle_calls_close)
                expected.push_back({call.called, call.arguments[0].buffer});
            if (call.called == cycle_calls_remove)
                expected.push_back({call.called, call.arguments[1].offset});
        }
        menus::ui_cycle_panel(c.name, *f.game, f.hooks);
        OA_CHECK(
            f.allocations == std::vector<uint32_t>{static_cast<uint32_t>(
                                 cycle_calls[c.first_call].arguments[0].offset
                             )}
        );
        OA_CHECK(f.cycle_events == expected);
        OA_CHECK(f.depth == 0);
        if (f.create) {
            const auto& call = cycle_calls[c.first_call + 1];
            OA_CHECK(f.files == std::vector<std::string>{std::string("guis\\") + c.name});
            OA_CHECK(f.temp.count_when_open == call.arguments[2].offset);
            OA_CHECK(f.temp.place_when_open == call.arguments[3].offset);
            OA_CHECK(f.temp.dismiss_on_close == call.arguments[4].offset);
        } else
            OA_CHECK(f.files.empty());
    }
}

template <class Menu, class Cases, class Changes, class Calls>
void check_close(const Cases& cases, const Changes& changes, const Calls& calls) {
    for (const auto& c : cases) {
        Fixture f;
        Menu m{};
        m.held = c.menu_hold;
        f.closing = &m.dialog.help.window;
        const auto expected = changed(c, changes, 0, m);
        f.hooks.diplomacy_calls = 91;
        f.hooks.exit_calls = 92;
        const bool diplomacy = std::is_same_v<Menu, menus::Diplomacy>;
        const auto table = diplomacy ? 91u : 92u;
        OA_CHECK(expected.dialog.help.window.calls != 0);
        f.screens.dialog_calls = 88;
        m.destroy(f.hooks);
        Events log;
        for (const auto& call : calls_for(c, calls))
            log.push_back({call.called, call.arguments[0].offset});
        OA_CHECK(f.events == log);
        if (c.menu_hold)
            OA_CHECK(f.restored == table);
        OA_CHECK(m.dialog.help.window.calls == 88);
        OA_CHECK(
            std::memcmp(
                reinterpret_cast<const uint8_t*>(&m) + sizeof(oa_ref32),
                reinterpret_cast<const uint8_t*>(&expected) + sizeof(oa_ref32),
                sizeof m - sizeof(oa_ref32)
            ) == 0
        );
    }
}

void check_dialogs() {
    for (const auto& c : dialogs_cases) {
        Fixture f;
        Events expected;
        int index = 0;
        for (const auto& call : calls_for(c, dialogs_calls)) {
            if (call.called == dialogs_calls_lookup) {
                ++index;
                if (call.result.offset)
                    f.dialog_index = index;
            }
            if (call.called == dialogs_calls_open_menu)
                expected.push_back({call.called});
        }
        const char* type = f.dialog_index == 1   ? "GameInformation"
                           : f.dialog_index == 2 ? "Diplomacy"
                                                 : "SaveLoadGame";
        f.kinds[f.refs.at(&f.control)] = type;
        menus::ui_lookup_ingame_dialogs(f.hooks);
        OA_CHECK(
            (f.opened ==
             std::vector<std::string>{"GameInformation", "Diplomacy", "SaveGame", "LoadGame"})
        );
        OA_CHECK(f.depth == 0);
        OA_CHECK(f.events == expected);
        if (f.dialog_index > 0)
            OA_CHECK(f.types == std::vector<std::string>{type});
    }
}

template <class Case>
void check_queue(const Case& c, const menus::BootQueue& queue) {
    uint32_t words[3]{};
    std::memcpy(words, queue.seats, 12);
    OA_CHECK(words[0] == (c.queue0_written ? c.queue0_after : c.queue0));
    OA_CHECK(words[1] == (c.queue1_written ? c.queue1_after : c.queue1));
    OA_CHECK(words[2] == (c.queue2_written ? c.queue2_after : c.queue2));
}

void check_boots() {
    for (const auto& c : boots_cases) {
        Fixture f;
        f.seats(c.name == "mixed"sv);
        menus::BootQueue queue{};
        KingdomsWindow root{};
        f.bind(&root);
        std::memcpy(queue.seats, &c.queue0, 4);
        const int count = c.name == "missing"sv || c.name == "resume"sv ? 1 : 9;
        for (int i = 0; i < count; ++i) {
            auto& row = f.groups[i];
            f.child(root, row, std::to_string(i), "GroupBox");
            auto& check = f.boxes[i][0];
            f.child(row, check, "BootPlayer", "CheckBox");
            check.state_index = static_cast<int32_t>(
                (c.name == "off"sv || (c.name == "mixed"sv && i == 1)) ? c.off_state : c.box_state
            );
        }
        std::vector<std::string> matches;
        for (const auto& call : calls_for(c, boots_calls)) {
            if (call.result.buffer == boots_groups)
                matches.push_back(std::to_string(call.result.offset / 128));
            if (call.result.buffer == boots_box || call.result.buffer == boots_off)
                matches.emplace_back("BootPlayer");
        }
        menus::ui_checked_boot_seats(root, *f.game, queue, f.hooks);
        OA_CHECK(f.matched == matches);
        check_queue(c, queue);
    }
}

/// One seat of a Control case. The rest of its record is the same in every case.
struct ControlSeat {
    uint8_t occupied{};
    uint8_t status{};
    uint8_t index{};
    uint32_t units_built{};
    uint16_t unit_limit{};
    uint8_t side{};
    uint8_t colour{};
    uint8_t host{};
    uint8_t flags{};
    uint8_t flags_hi{};
};

/// The seats and the number of rows each recorded case was given.
struct ControlInput {
    uint8_t local{};
    int rows{7};
    bool watching{true};
    std::vector<ControlSeat> seats;
};

ControlInput control_input(std::string_view name) {
    constexpr uint8_t here = 1, away = 2, guest = 3;
    if (name == "host")
        return {
            .seats = {
                {1, here, 0, 0, 40, 0, 0, 1, 1, 0},
                {1, guest, 1, 0, 40, 1, 4},
                {1, away, 2, 9, 40, 2, 7},
                {1, guest, 3, 0, 40, 4, 9, 0, 0, 1}
            }
        };
    if (name == "mixed")
        return {
            .local = 2,
            .seats = {
                {1, here, 0, 0, 40, 3, 2},
                {0, guest, 1, 0, 40},
                {1, guest, 2, 0, 40, 1, 1},
                {1, 4, 3, 0, 40},
                {1, guest, 10, 0, 40},
                {1, guest, 5, 5, 0},
                {1, guest, 6, 0, 40, 2, 6, 1},
                {1, guest, 7, 0, 0, 4, 5},
                {1, 0, 8, 0, 40},
                {1, away, 9, 0, 40, 3, 8}
            }
        };
    if (name == "alone")
        return {.seats = {{1, here, 0, 0, 40, 0, 0, 1}}};
    ControlInput all;
    const bool full = name == "full";
    all.local = full ? 4 : 1;
    all.rows = full ? 9 : 2;
    all.watching = !full;
    for (uint8_t i = 0; i < (full ? 10 : 5); ++i)
        all.seats.push_back({1, guest, i, 0, 40, static_cast<uint8_t>(full ? i % 5 : 1), i});
    return all;
}

void check_control_rows() {
    constexpr const char* sides[] = {"ara", "tar", "ver", "zon", "cre"};
    for (const auto& c : watchers_cases) {
        Fixture f;
        const auto input = control_input(c.name);
        f.game->local_seat = input.local;
        for (size_t i = 0; i < std::size(sides); ++i)
            std::strcpy(f.game->sides[i].nameprefix, sides[i]);
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            auto& p = f.game->players[i];
            p.player_info = f.bind(&f.info[i]);
            p.index = static_cast<uint8_t>(i);
            if (i >= input.seats.size())
                continue;
            const auto& given = input.seats[i];
            p.occupied = given.occupied;
            p.status = given.status;
            p.index = given.index;
            p.units_built = given.units_built;
            p.unit_limit = given.unit_limit;
            std::snprintf(p.name, sizeof p.name, "Player%zu", i);
            auto& info = f.info[i];
            info.side = given.side;
            info.colour = given.colour;
            info.host = given.host;
            info.flags = given.flags;
            info.flags_hi = given.flags_hi;
        }

        menus::ControlDialog dialog{};
        auto& root = dialog.dialog.help.window;
        f.bind(&root);
        KingdomsWindow watching{};
        if (input.watching) {
            f.child(root, watching, "Watching", "CheckBox");
            watching.state_count = 5;
        }
        std::array<std::array<int32_t, 2>, 9> faces{};
        for (int i = 0; i < input.rows; ++i) {
            auto& row = f.groups[static_cast<size_t>(i)];
            row.enabled = 5;
            f.child(root, row, std::to_string(i), "GroupBox");
            auto& icon = f.boxes[static_cast<size_t>(i)][0];
            f.child(row, icon, "PlayerIcon", "Static");
            auto& face = faces[static_cast<size_t>(i)];
            face = {-1, -1};
            icon.state_count = 2;
            icon.frame_begin = f.bind(face.data());
            f.addresses[icon.frame_begin + 4] = reinterpret_cast<uint8_t*>(&face[1]);
            f.child(row, f.boxes[static_cast<size_t>(i)][1], "PlayerName", "Static");
        }

        struct Shown {
            Fixture& f;
            std::vector<std::string> pictures{};
            std::vector<int64_t> captions{};
        } shown{f};

        menus::AllianceHooks hooks{};
        hooks.context = &shown;
        hooks.info = [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *reinterpret_cast<KingdomsPlayerInfo*>(
                static_cast<Shown*>(p)->f.addresses.at(ref)
            );
        };
        hooks.frame_id =
            [](void* p, const char* file, const char* sequence, int32_t frame, int32_t flags) {
                OA_CHECK(file == "teamlogos.gaf"sv);
                auto& found = static_cast<Shown*>(p)->pictures;
                found.push_back(
                    std::string(sequence) + ' ' + std::to_string(frame) + ' ' +
                    std::to_string(flags)
                );
                return static_cast<int32_t>(699 + found.size());
            };
        f.toolkit.add_image = [](void*, int32_t) {};
        f.screens.context = &shown;
        f.screens.text_lock = [](void*) -> oa_ref32 { return 1; };
        f.screens.text_acquire = [](void* p, oa_ref32) { ++static_cast<Shown*>(p)->f.depth; };
        f.screens.text_release = [](void* p, oa_ref32) { --static_cast<Shown*>(p)->f.depth; };
        f.screens.set_caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            auto& at = *static_cast<Shown*>(p);
            at.captions.push_back(at.f.refs.at(&w));
            at.captions.push_back(text - reinterpret_cast<const char*>(at.f.game.get()));
            at.captions.push_back(style);
        };

        std::vector<std::string> pictures;
        std::vector<int64_t> captions;
        std::map<int64_t, int32_t> images;
        int32_t state = 0;
        for (const auto& call : calls_for(c, watchers_calls)) {
            const auto& args = call.arguments;
            if (call.called == watchers_calls_state)
                state = static_cast<int32_t>(args[1].offset);
            if (call.called == watchers_calls_frame)
                pictures.push_back(
                    ' ' + std::to_string(args[2].offset) + ' ' + std::to_string(args[3].offset)
                );
            if (call.called == watchers_calls_image) {
                OA_CHECK(args[1].offset == 1);
                images[args[0].offset / 128] = static_cast<int32_t>(args[2].offset);
            }
            if (call.called == watchers_calls_caption) {
                const auto row = static_cast<size_t>(args[0].offset / 128);
                captions.push_back(f.refs.at(&f.boxes[row][1]));
                captions.push_back(args[1].offset);
                captions.push_back(args[2].offset);
            }
        }

        menus::BootQueue queue{};
        const uint32_t before[] = {c.queue0, c.queue1, c.queue2};
        std::memcpy(queue.seats, before, sizeof before);
        const gui::DesktopRecords records{f.widgets.store, f.toolkit, 0};
        menus::ui_bind_watcher_row(dialog, *f.game, queue, records, f.screens, hooks);

        OA_CHECK(f.depth == 0);
        OA_CHECK(watching.state_index == state);
        OA_CHECK(shown.captions == captions);
        OA_CHECK(shown.pictures.size() == pictures.size());
        for (size_t i = 0; i < std::min(shown.pictures.size(), pictures.size()); ++i) {
            // The picture's sequence is named after the side of the seat whose name the row shows.
            const auto seat =
                (static_cast<size_t>(captions[3 * i + 1]) - offsetof(KingdomsGame, players)) /
                sizeof(KingdomsPlayer);
            OA_CHECK(
                shown.pictures[i] ==
                sides[input.seats[seat].side] + std::string("team") + pictures[i]
            );
        }
        for (int64_t i = 0; i < input.rows; ++i)
            OA_CHECK(faces[static_cast<size_t>(i)][1] == (images.contains(i) ? images[i] : -1));
        std::array<uint8_t, 9> enabled{};
        enabled.fill(5);
        std::array<uint8_t, sizeof dialog.watcher> watcher{};
        for (const auto& change :
             std::span(watchers_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == watchers_groups)
                enabled.at(change.offset / 128) = change.value;
            else
                watcher.at(change.offset - offsetof(menus::ControlDialog, watcher)) = change.value;
        }
        for (int i = 0; i < input.rows; ++i)
            OA_CHECK(f.groups[static_cast<size_t>(i)].enabled == enabled[static_cast<size_t>(i)]);
        OA_CHECK(std::ranges::equal(dialog.watcher, watcher));
        check_queue(c, queue);
    }
}

void check_buttons() {
    for (const auto& c : buttons_cases) {
        Fixture f;
        const std::string_view name = c.name;
        f.seats(name == "Ok");
        menus::Diplomacy m{};
        m.team_victory = c.panel_team;
        m.group[1] = 'X';
        auto& root = m.dialog.help.window;
        f.bind(&root);
        const int count = name == "Short" ? 2 : name == "Missing" ? 1 : 8;
        const bool share = name == "Short" || name == "ShareUnits";
        constexpr const char* labels[] = {"Chat", "ShareUnits", "AutoShareMana", "ShareMapAndLOS"};
        for (int i = 0; i < count; ++i) {
            auto& row = f.groups[i];
            f.child(root, row, std::to_string(i), "GroupBox");
            for (int j = 0; j < 4; ++j) {
                auto& box = f.boxes[i][j];
                f.child(row, box, labels[j], "CheckBox");
                box.state_count = 5;
                box.state_index =
                    static_cast<int32_t>(share || (i + j) % 3 == 0 ? c.box_state : c.off_state);
            }
        }
        auto& source = f.control;
        const auto button_name = f.refs.at(&source);
        source.name = button_name;
        f.names[button_name] = share                                 ? "ShareUnits"
                               : name == "Full" || name == "Missing" ? "Ok"
                                                                     : c.name;
        source.parent = count > 1 ? f.refs.at(&f.groups[1]) : 0;
        const auto panel = changed(c, buttons_changes, buttons_panel, m);
        const auto game = changed(c, buttons_changes, buttons_game, *f.game);
        const auto console = changed(c, buttons_changes, buttons_console, f.console);
        std::array<uint8_t, 1024> checks{};
        for (int i = 0; i < 8; ++i) {
            checks[i * 128 + 60] = 4;
            checks[i * 128 + 64] = 5;
        }
        const auto boxes = changed(c, buttons_changes, buttons_boxes, checks);
        Events expected;
        for (const auto& call : calls_for(c, buttons_calls)) {
            if (call.called == buttons_calls_map || call.called == buttons_calls_units)
                expected.push_back(
                    {call.called, call.arguments[0].offset, call.arguments[1].offset}
                );
        }
        menus::ui_handle_diplomacy_buttons(m, {1, source.name}, *f.game, f.console, f.hooks);
        OA_CHECK(std::memcmp(&m, &panel, sizeof m) == 0);
        OA_CHECK(std::memcmp(&game, f.game.get(), sizeof game) == 0);
        OA_CHECK(std::memcmp(&console, &f.console, sizeof console) == 0);
        OA_CHECK(f.events == expected);
        if (share) {
            for (int i = 0; i < count; ++i)
                OA_CHECK(f.boxes[i][1].state_index == boxes[i * 128 + 60]);
        }
    }
}

/// The four seats of a case about a changed number of players: the local player and three guests.
std::array<ControlSeat, 4> reset_seats(std::string_view name) {
    constexpr uint8_t here = 1, guest = 3;
    std::array<ControlSeat, 4> seats{{
        {1, here, 0, 0, 40},
        {1, guest, 1, 0, 40},
        {1, guest, 2, 0, 40},
        {1, guest, 3, 0, 40},
    }};
    if (name == "one left" || name == "no room for the notice")
        seats[1] = {0, 0, 1, 0, 40};
    if (name == "one watches")
        seats[3].flags_hi = OA_KINGDOMS_INFO_HI_OPEN;
    if (name == "one beaten")
        seats[1] = {1, guest, 1, 5, 0};
    return seats;
}

/// Runs a box's check of the players over recorded cases: whether it fills the
/// rows, and the notice it opens after that.
template <class Case, class Calls, class Run>
void check_reset(std::span<const Case> cases, const Calls& calls, std::string_view word, Run run) {
    // The calls' numbers, the same in both sets of cases.
    static constexpr int64_t rows = 0, allocate = 1, message = 2;
    for (const auto& c : cases) {
        Fixture f;
        const auto seats = reset_seats(c.name);
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            auto& p = f.game->players[i];
            p.player_info = f.bind(&f.info[i]);
            if (i >= seats.size())
                continue;
            p.occupied = seats[i].occupied;
            p.status = seats[i].status;
            p.index = seats[i].index;
            p.units_built = seats[i].units_built;
            p.unit_limit = seats[i].unit_limit;
            f.info[i].flags_hi = seats[i].flags_hi;
        }
        Events expected;
        for (const auto& call : calls_for(c, calls)) {
            const auto& args = call.arguments;
            if (call.called == rows)
                expected.push_back({rows});
            else if (call.called == allocate) {
                f.create = call.result.offset == 0 && call.result.buffer >= 0;
                expected.push_back({allocate, args[0].offset});
            } else
                expected.push_back({message, args[2].offset, args[3].offset});
        }
        // Filling the rows takes the text lock once.
        f.screens.text_acquire = [](void* p, oa_ref32) {
            ++Fixture::get(p).depth;
            Fixture::get(p).events.push_back({rows});
        };
        f.widgets.store.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& at = Fixture::get(p);
            OA_CHECK(at.depth == 0);
            at.events.push_back({allocate, size});
            return at.create ? at.bind(&at.prompt) : 0;
        };
        f.dialogs.prepare_box = [](void*, front::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        f.dialogs.fill_box = [](void* p,
                                front::KingdomsMesgBox* box,
                                const char* text,
                                int32_t kind,
                                void (*answer)(int32_t)) {
            auto& at = Fixture::get(p);
            OA_CHECK(box == &at.prompt);
            at.question = text;
            at.events.push_back({message, kind, answer != nullptr});
        };
        menus::AllianceHooks hooks{};
        hooks.context = &f;
        hooks.info = [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *reinterpret_cast<KingdomsPlayerInfo*>(Fixture::get(p).addresses.at(ref));
        };
        run(f, c.panel_listed, hooks, !expected.empty());
        OA_CHECK(f.depth == 0);
        OA_CHECK(f.events == expected);
        OA_CHECK(f.question == (f.create ? word : std::string_view{}));
    }
}

void check_resets() {
    check_reset(
        std::span<const ControlResetCase>(control_reset_cases),
        control_reset_calls,
        "CONTROL_RESET_AFTER_PLAYER_NUM_CHANGE",
        [](Fixture& f, int32_t listed, const menus::AllianceHooks& hooks, bool filled) {
            menus::ControlDialog dialog{};
            f.bind(&dialog.dialog.help.window);
            std::memcpy(dialog.watcher + 1, &listed, sizeof listed);
            menus::BootQueue queue{"R2"};
            const gui::DesktopRecords records{f.widgets.store, f.toolkit, 0};
            menus::ui_reset_control_for_players(
                dialog, *f.game, queue, records, f.screens, hooks, f.dialogs
            );
            OA_CHECK(queue.seats == (filled ? ""sv : "R2"sv));
        }
    );
    check_reset(
        std::span<const DiplomacyResetCase>(diplomacy_reset_cases),
        diplomacy_reset_calls,
        "DIPLOMACY_RESET_AFTER_PLAYER_NUM_CHANGE",
        [](Fixture& f, int32_t listed, const menus::AllianceHooks& hooks, bool) {
            menus::Diplomacy dialog{};
            f.bind(&dialog.dialog.help.window);
            dialog.listed = listed;
            const gui::DesktopRecords records{f.widgets.store, f.toolkit, 0};
            menus::ui_reset_diplomacy_for_players(
                dialog, *f.game, f.console, records, f.screens, hooks, f.dialogs
            );
        }
    );
}

void check_control() {
    for (const auto& c : control_cases) {
        Fixture f;
        menus::BootQueue queue{};
        std::memcpy(queue.seats, &c.queue0, 4);
        queue.selected = static_cast<int32_t>(c.selected);
        for (int i = 0; i < 10; ++i)
            std::snprintf(f.game->players[i].name, sizeof f.game->players[i].name, "seat%d", i);
        Events expected;
        std::vector<uint32_t> allocations;
        for (auto& call : calls_for(c, control_calls)) {
            switch (call.called) {
            case control_calls_lookup:
                f.dialog_found = call.result.buffer == control_panel;
                expected.push_back({control_calls_lookup});
                break;
            case control_calls_allocate:
                f.create = call.result.buffer == control_box;
                allocations.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                break;
            case control_calls_prompt:
                expected.push_back({call.called, call.arguments[2].offset});
                break;
            case control_calls_label:
            case control_calls_notify:
                expected.push_back({call.called});
                break;
            default:
                break;
            }
        }
        f.toolkit.notify = [](void* p, oa_ref32 slot, const gui::WindowNotify* note) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(slot == ctx.refs.at(&ctx.control));
            OA_CHECK(ctx.depth == 1);
            OA_CHECK(note->code == 201 && note->source == 0 && note->value == 0);
            ctx.events.push_back({control_calls_notify});
        };
        f.rejection = c.name == "long"sv ? std::string(506, 'x') + "%s" : "Reject %s?";
        f.dialogs.lookup = [](void* p, const char* key) {
            OA_CHECK(key == "REJECT_PLAYER"sv);
            Fixture::get(p).events.push_back({control_calls_label});
            return Fixture::get(p).rejection.c_str();
        };
        f.hooks.reject_answer = [](int32_t) {};
        f.dialogs.prepare_box = [](void*, front::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        f.dialogs.fill_box = [](void* p,
                                front::KingdomsMesgBox* box,
                                const char* text,
                                int32_t kind,
                                void (*answer)(int32_t)) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(box == &ctx.prompt && answer == ctx.hooks.reject_answer);
            ctx.events.push_back({control_calls_prompt, kind});
            ctx.question = text;
        };
        menus::ui_open_control_or_reject(queue, *f.game, f.hooks);
        check_queue(c, queue);
        OA_CHECK(
            queue.selected ==
            static_cast<int32_t>(c.selected_written ? c.selected_after : c.selected)
        );
        if (!f.opened.empty()) {
            OA_CHECK(f.opened == std::vector<std::string>{"MultiPlayerControl"});
        }
        OA_CHECK(f.depth == 0);
        OA_CHECK(f.allocations == allocations);
        OA_CHECK(f.events == expected);
        if (c.name == "long"sv)
            OA_CHECK(f.question == std::string(506, 'x') + "seat3");
        else if (f.create)
            OA_CHECK(f.question == (c.name == "prompt"sv ? "Reject seat3?" : "Reject seat0?"));
    }
}

void check_watch() {
    static Events* log{};
    for (const auto& c : watch_cases) {
        Fixture f;
        log = &f.events;
        f.seats(false);
        f.game->local_seat = c.game_seat;
        KingdomsMatchSettings settings{};
        settings.los_on = c.settings_modes[0];
        settings.mapping_on = c.settings_modes[1];
        auto& info = f.info[c.game_seat];
        info.flags_hi = c.info_flags;
        const auto player = changed(c, watch_changes, watch_info, info);
        const auto options = changed(c, watch_changes, watch_settings, settings);
        f.hooks.refill_sight = [](void* p) {
            Fixture::get(p).events.push_back({watch_calls_refill});
        };
        f.hooks.close_defeat = [](void* p) {
            Fixture::get(p).events.push_back({watch_calls_defeat});
        };
        f.hooks.send_setup = []() { log->push_back({watch_calls_send}); };
        menus::ui_apply_watch_game_result(
            static_cast<int32_t>(c.choice), *f.game, settings, f.hooks
        );
        OA_CHECK(std::memcmp(&settings, &options, sizeof options) == 0);
        OA_CHECK(std::memcmp(&player, &info, sizeof player) == 0);
        Events expected;
        for (auto& call : calls_for(c, watch_calls))
            expected.push_back({call.called});
        OA_CHECK(f.events == expected);
        log = nullptr;
    }
}

// Exercise the save click with the menu owner's default name check.
void check_save_edit() {
    for (const auto& c : save_edit_cases) {
        Fixture f;
        menus::MenuHooks hooks{};
        hooks.context = &f;
        hooks.make_folder = [](void* p, const char*) {
            Fixture::get(p).events.push_back({save_edit_calls_folder});
        };
        hooks.save_path = [](void* p, char (&)[256], const char*, const char* name, const char*) {
            auto& ctx = Fixture::get(p);
            ctx.files.emplace_back(name);
            ctx.events.push_back({save_edit_calls_path});
        };
        hooks.write_summary = [](void* p, const char*, const char*, int32_t flag) {
            Fixture::get(p).events.push_back({save_edit_calls_write, flag});
        };
        gui::DesktopRecords records{f.widgets.store, f.toolkit, f.widgets.desktop};
        KingdomsMatchSettings settings{};
        menus::Menus owner{*f.game, settings, f.state, f.screens, f.dialogs, records, hooks};
        menus::SaveLoadGame dialog{};
        KingdomsSingleEdit edit{};
        auto input = filename_input(c.name);
        OA_CHECK(input.size() == c.edit_length);
        edit.text.characters = f.bind(input.data());
        edit.text.length = c.edit_length;
        edit.text.capacity = c.edit_capacity;
        dialog.edit = f.bind(&edit);
        const auto source = f.refs.at(&f.control);
        f.control.name = source;
        f.names[source] = "SaveGame";
        const auto expected = changed(c, save_edit_changes, save_edit_dialog, dialog);
        Events calls;
        std::vector<uint32_t> allocations;
        std::vector<std::string> files;
        for (const auto& call : calls_for(c, save_edit_calls)) {
            switch (call.called) {
            case save_edit_calls_folder:
                calls.push_back({call.called});
                break;
            case save_edit_calls_path:
                OA_CHECK(
                    call.arguments[3].buffer == c.edit_text.buffer &&
                    call.arguments[3].offset == c.edit_text.offset
                );
                files.push_back(input);
                calls.push_back({call.called});
                break;
            case save_edit_calls_write:
                calls.push_back({call.called, call.arguments[2].offset});
                break;
            case save_edit_calls_allocate:
                allocations.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                break;
            default:
                break;
            }
        }
        menus::ui_commit_save_name(dialog, {c.event_kind, source}, owner);
        OA_CHECK(f.events == calls);
        OA_CHECK(f.files == files);
        OA_CHECK(f.allocations == allocations);
        OA_CHECK(std::memcmp(&dialog, &expected, sizeof dialog) == 0);
    }
}

void check_desktop() {
    for (const auto& c : desktop_cases) {
        Fixture f;
        f.screen_files();
        f.mode = c.name == "story"sv      ? 1
                 : c.name == "skirmish"sv ? 2
                 : c.name == "network"sv  ? 3
                                          : 4;
        f.create = f.mode == 1;
        f.hooks.desktop_calls = 89;
        f.hooks.fonts = &f.fonts;
        f.hooks.font_file = 51;
        menus::BattleDesktop desktop{};
        std::fill_n(reinterpret_cast<uint8_t*>(&desktop), sizeof desktop, uint8_t{0x77});
        const auto expected = changed(c, desktop_changes, desktop_desk, desktop);
        auto& root = desktop.panel.window;
        f.bind(&root);
        f.desktop_case = &c;
        f.desktop_root = &root;
        f.cursor_windows.emplace(&root, c.self);
        f.frames = std::to_array(c.frames_ids);
        const auto frames = changed(c, desktop_changes, desktop_frames, f.frames);
        std::array<KingdomsUnitDef, 4> units{};
        std::memcpy(units[0].unitname, "skip", sizeof "skip");
        std::memcpy(units[1].unitname, "one", sizeof "one");
        std::memcpy(units[2].unitname, "two", sizeof "two");
        std::memcpy(units[3].unitname, "three", sizeof "three");
        f.game->unit_defs = f.bind(units.data());
        f.game->unit_def_count = c.game_count;
        f.game->mission = c.game_mission;
        char file[] = "Desk.gui";
        const oa_ref32 file_ref = 0x38001100u;
        f.addresses[file_ref] = reinterpret_cast<uint8_t*>(file);
        menus::DesktopState state{c.counter, c.state, static_cast<int32_t>(c.font), c.warm};
        f.screens.construct_panel = [](void* p, KingdomsWindow& w) {
            auto& ctx = Fixture::get(p);
            ctx.events.push_back({desktop_calls_panel});
            w = {};
            w.hittable = 1;
            const auto& data = *ctx.desktop_case;
            if (data.desk_begin.buffer < 0) {
                OA_CHECK(data.desk_begin.offset == 0 && data.desk_end.offset == 0);
                return;
            }
            auto& bar = ctx.groups[0];
            auto& panel = ctx.groups[1];
            ctx.child(w, bar, "BottomBar", "Panel");
            ctx.child(w, ctx.control, "ChatText", "Static");
            ctx.control.font_id = data.chat_font;
            ctx.child(w, panel, "UnitMenu", "Panel");
            ctx.cursor_windows.emplace(&bar, data.children_windows[0]);
            ctx.cursor_windows.emplace(&ctx.control, data.children_windows[1]);
            ctx.cursor_windows.emplace(&panel, data.children_windows[2]);
            const std::array counts{
                data.radio_count0,
                data.radio_count1,
                data.radio_count2,
                data.radio_count3,
                data.radio_count4,
                data.radio_count5,
                data.radio_count6,
                data.radio_count7
            };
            const std::array starts{
                data.radio_start0,
                data.radio_start1,
                data.radio_start2,
                data.radio_start3,
                data.radio_start4,
                data.radio_start5,
                data.radio_start6,
                data.radio_start7
            };
            const auto first = ctx.bind(ctx.frames.data());
            for (uint32_t j = 0; j < ctx.frames.size(); ++j)
                ctx.addresses[first + 4 * j] = reinterpret_cast<uint8_t*>(&ctx.frames[j]);
            size_t i = 0;
            for (const char* name :
                 {"Offensive",
                  "Defensive",
                  "Passive",
                  "Cloaked",
                  "UnCloaked",
                  "PrimaryWeapon",
                  "SecondaryWeapon",
                  "SpecialWeapon"}) {
                auto& radio = ctx.boxes[i][0];
                const auto child = data.children_windows[i + 3];
                const bool is_radio = std::ranges::any_of(
                    calls_for(data, desktop_calls), [child](const DesktopCall& call) {
                        return call.called == desktop_calls_cast_window &&
                               call.result.buffer == child.buffer &&
                               call.result.offset == child.offset;
                    }
                );
                ctx.child(panel, radio, name, is_radio ? "RadioButton" : "Static");
                radio.hittable = 1;
                ctx.cursor_windows.emplace(&radio, child);
                radio.state_count = static_cast<int32_t>(counts[i]);
                OA_CHECK(starts[i].buffer == desktop_frames);
                radio.frame_begin = first + static_cast<oa_ref32>(starts[i].offset);
                ++i;
            }
            OA_CHECK(
                w.children_end - w.children_begin == data.desk_end.offset - data.desk_begin.offset
            );
            OA_CHECK(
                panel.children_end - panel.children_begin ==
                data.panel_end.offset - data.panel_begin.offset
            );
        };
        f.hooks.build_buttons = [](void* p, menus::BattleDesktop& d) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(ctx.refs.contains(&d.panel.window));
            OA_CHECK(ctx.cursors_requested == 1);
            ctx.events.push_back({desktop_calls_buttons});
        };
        f.hooks.pause_banner = [](void* p, menus::BattleDesktop&) {
            Fixture::get(p).events.push_back({desktop_calls_pause});
        };
        f.hooks.leaderboard = [](void* p, menus::BattleDesktop&) {
            Fixture::get(p).events.push_back({desktop_calls_leader});
        };
        f.hooks.bottom_bar = [](void* p, oa_ref32 slot, KingdomsWindow& source) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(slot == 123 && &source == &ctx.groups[0]);
            ctx.events.push_back({desktop_calls_bottom});
        };
        f.hooks.bind_hud = [](void* p, menus::BattleDesktop& d) {
            OA_CHECK(d.panel.window.calls == 89);
            Fixture::get(p).events.push_back({desktop_calls_bind});
        };
        f.widgets.object_address = [](void* p, const KingdomsWindow& w) {
            return static_cast<int32_t>(Fixture::get(p).refs.at(&w));
        };
        f.widgets.load_dword = [](void* p, oa_ref32 word) {
            uint32_t slot{};
            std::memcpy(&slot, Fixture::get(p).addresses.at(word), 4);
            return slot;
        };
        f.widgets.window_at = [](void* p, oa_ref32 slot) {
            return reinterpret_cast<KingdomsWindow*>(Fixture::get(p).addresses.at(slot));
        };
        f.widgets.set_cursor = [](void* p, KingdomsWindow& w, const char* group, const char* name) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(w.hittable == 0);
            OA_CHECK(group && name && group == "cursors.gaf"sv && name == "cursornormal"sv);
            const auto window = ctx.cursor_windows.at(&w);
            ctx.events.push_back({desktop_calls_reset, window.buffer, window.offset});
            if (&w != ctx.desktop_root)
                OA_CHECK(ctx.desktop_root->cursor_id == cursor_cases[0].desk_cursor);
            w.cursor_id = cursor_cases[0].desk_cursor;
        };
        f.toolkit.add_font = [](void* p, int32_t font) {
            Fixture::get(p).events.push_back({desktop_calls_retain, font});
        };
        f.hooks.briefing = [](void* p, oa_ref32 mission) -> oa_ref32 {
            auto& ctx = Fixture::get(p);
            ctx.cursor_at_briefing = ctx.desktop_root->cursor_id;
            ctx.events.push_back({desktop_calls_briefing, mission});
            return ctx.mode <= 2;
        };
        f.hooks.mode = [](void* p, oa_ref32 mission) {
            auto& ctx = Fixture::get(p);
            ctx.events.push_back({desktop_calls_kind, mission});
            return ctx.mode;
        };
        f.hooks.show_briefing = [](void* p, oa_ref32 slot) {
            OA_CHECK(slot == 165);
            Fixture::get(p).events.push_back({desktop_calls_show});
        };
        f.toolkit.release_image = [](void* p, int32_t value) {
            auto& ctx = Fixture::get(p);
            ctx.events.push_back({desktop_calls_drop, static_cast<uint32_t>(value), ctx.depth});
        };
        f.toolkit.add_image = [](void* p, int32_t value) {
            auto& ctx = Fixture::get(p);
            ctx.events.push_back({desktop_calls_add, static_cast<uint32_t>(value), ctx.depth});
        };
        f.hooks.load_picture = [](void* p, const char* path, int32_t option) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(ctx.depth == 1);
            ctx.events.push_back({desktop_calls_load, option});
            ctx.opened.emplace_back(path);
            return 26;
        };
        f.widgets.services.context = &f;
        f.widgets.services.load_font =
            [](void* p, KingdomsFontHandler& font, oa_ref32 slot, uint32_t colors) {
                auto& ctx = Fixture::get(p);
                OA_CHECK(ctx.depth == 1 && &font == &ctx.fonts && slot == 51);
                ctx.events.push_back({desktop_calls_font, colors});
                return 5;
            };
        f.hooks.refresh = [](void* p, ui::console::ConsoleDialog& console) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(ctx.depth == 1 && &console == &ctx.console);
            ctx.events.push_back({desktop_calls_refresh});
        };
        const auto& result =
            menus::ui_build_ingame_menu(desktop, file_ref, state, *f.game, f.console, f.hooks);
        OA_CHECK(&result == &desktop && f.depth == 0);
        OA_CHECK(state.counter == c.counter_after && state.state == c.state_after);
        OA_CHECK(state.chat_font == static_cast<int32_t>(c.font_written ? c.font_after : c.font));
        OA_CHECK(root.calls == 89 && root.hittable == 0);
        OA_CHECK(
            std::memcmp(&desktop.first_line, &expected.first_line, sizeof(KingdomsStringObject)) ==
            0
        );
        OA_CHECK(
            std::memcmp(
                &desktop.second_line, &expected.second_line, sizeof(KingdomsStringObject)
            ) == 0
        );
        OA_CHECK(
            std::memcmp(&desktop.third_line, &expected.third_line, sizeof(KingdomsStringObject)) ==
            0
        );
        const auto chat = changed(c, desktop_changes, desktop_chat, KingdomsWindow{});
        OA_CHECK(f.control.close == chat.close);
        Events events;
        std::vector<uint32_t> allocations;
        int depth = 0;
        bool cleared = false;
        for (const auto& call : calls_for(c, desktop_calls)) {
            const auto* a = call.arguments;
            switch (call.called) {
            case desktop_calls_panel:
            case desktop_calls_buttons:
            case desktop_calls_pause:
            case desktop_calls_leader:
            case desktop_calls_bottom:
            case desktop_calls_bind:
            case desktop_calls_show:
            case desktop_calls_refresh:
                events.push_back({call.called});
                break;
            case desktop_calls_retain:
            case desktop_calls_briefing:
            case desktop_calls_kind:
                events.push_back({call.called, a[0].offset});
                break;
            case desktop_calls_load:
            case desktop_calls_font:
                events.push_back({call.called, a[1].offset});
                break;
            case desktop_calls_allocate:
                allocations.push_back(static_cast<uint32_t>(a[0].offset));
                break;
            case desktop_calls_cycle:
                allocations.push_back(161);
                break;
            case desktop_calls_acquire:
                ++depth;
                break;
            case desktop_calls_release:
                --depth;
                break;
            case desktop_calls_add:
            case desktop_calls_drop:
                events.push_back({call.called, a[0].offset, depth});
                break;
            case desktop_calls_reset:
                if (a[1].buffer == -3 && a[2].buffer == -3) {
                    OA_CHECK(!cleared);
                    events.push_back({call.called, a[0].buffer, a[0].offset});
                } else {
                    // The last call clears the root directly, after the recursive walk.
                    OA_CHECK(
                        !cleared && a[0].buffer == c.self.buffer && a[0].offset == c.self.offset
                    );
                    for (const auto& clear : cursor_cases) {
                        OA_CHECK(
                            a[1].buffer == clear.group.buffer && a[1].offset == clear.group.offset
                        );
                        OA_CHECK(
                            a[2].buffer == clear.name_ref.buffer &&
                            a[2].offset == clear.name_ref.offset
                        );
                        KingdomsWindow before{};
                        before.cursor_id = clear.desk_cursor;
                        const auto after = changed(clear, cursor_changes, cursor_desk, before);
                        OA_CHECK(
                            f.cursor_at_briefing == after.cursor_id &&
                            root.cursor_id == after.cursor_id
                        );
                    }
                    cleared = true;
                }
                break;
            default:
                break;
            }
        }
        OA_CHECK(f.events == events);
        OA_CHECK(f.allocations == allocations);
        OA_CHECK(cleared);
        OA_CHECK(f.frames == frames);
        if (c.game_count == 4) {
            OA_CHECK(
                (f.pictures == std::vector<std::string>{
                                   "anims\\buildpic\\one.jpg",
                                   "anims\\buildpic\\two.jpg",
                                   "anims\\buildpic\\three.jpg"
                               })
            );
            OA_CHECK(f.opened == std::vector<std::string>{"buildpic\\two.jpg"});
        } else
            OA_CHECK(f.pictures.empty() && f.opened.empty());
        if (f.mode == 1)
            OA_CHECK(
                (f.files == std::vector<std::string>{
                                "guis\\Desk.gui",
                                "guis\\F2MenuSinglePlayer.gui",
                                "guis\\SinglePlayerExitMenu.gui"
                            })
            );
        else
            OA_CHECK(f.files == std::vector<std::string>{"guis\\Desk.gui"});
    }
}
} // namespace

int main() {
    check_paths();
    check_save_edit();
    check_locale();
    check_cycle();
    check_close<menus::Diplomacy>(diplomacy_cases, diplomacy_changes, diplomacy_calls);
    check_close<menus::ChooseExitMenu>(exit_menu_cases, exit_menu_changes, exit_menu_calls);
    check_dialogs();
    check_boots();
    check_control_rows();
    check_resets();
    check_buttons();
    check_control();
    check_watch();
    check_desktop();
    return oa::test::check_exit_status();
}
