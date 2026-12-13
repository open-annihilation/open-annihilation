// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Run dimensions and every glyph drawn by styled captions.
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

namespace fonts = oa::kingdoms::ui::text::fonts;

// clang-format off
// Reference cases, generated: set zmrwgypghm, 16 cases. Do not edit by hand.
enum MeasureBuffer : int8_t { measure_font, measure_line, measure_table, measure_wide, measure_high };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeasureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MeasureCase {
    const char* name{};
    MeasureRef object{};
    MeasureRef width{};
    MeasureRef height{};
    int32_t index{};
    MeasureRef text{};
    int32_t font_users{};
    int32_t font_base{};
    int32_t font_current{};
    int32_t font_last{};
    MeasureRef font_pairs{};
    int32_t font_advance{};
    uint8_t line_codes[9]{};
    /// Index into measure_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into measure_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MeasureCase measure_cases[] = {
    {"centre", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 8, 0, 0},
    {"active", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, -1, {measure_line, 0}, 1, 0, 0, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 8, 8, 0, 0},
    {"no selection", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, -1, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16, 0, 0, 0},
    {"unloaded", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 0, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16, 0, 0, 0},
    {"below", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, -2, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16, 0, 0, 0},
    {"past", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 12, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16, 0, 0, 0},
    {"last", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 11, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16, 8, 0, 0},
    {"offset", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 1, -1, 1, {measure_table, 0}, 4, {66u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 24, 8, 0, 1},
    {"byte rollover", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 255, -1, 1, {-1, 0}, 4, {64u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 32, 8, 1, 0},
    {"pair", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {measure_table, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 40, 8, 1, 1},
    {"end pair", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {measure_table, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 48, 8, 2, 0},
    {"empty", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 56, 8, 2, 0},
    {"embedded zero", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 64, 8, 2, 0},
    {"digit and missing", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 57u, 67u, 66u, 0u, 0u, 0u, 0u, 0u}, 72, 8, 2, 0},
    {"sum rollover", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 2147483647, {65u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 80, 8, 2, 0},
    {"breaks", {measure_font, 0}, {measure_wide, 0}, {measure_high, 0}, 0, {measure_line, 0}, 1, 0, -1, 1, {-1, 0}, 4, {65u, 10u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 88, 8, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MeasureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MeasureChange measure_changes[] = {
    {measure_wide, 0, 0x07},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x07},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x07},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x09},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x07},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x09},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x05},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x00},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x05},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x0d},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x00},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
    {measure_wide, 0, 0x07},
    {measure_wide, 1, 0x00},
    {measure_wide, 2, 0x00},
    {measure_wide, 3, 0x00},
    {measure_high, 0, 0x07},
    {measure_high, 1, 0x00},
    {measure_high, 2, 0x00},
    {measure_high, 3, 0x00},
};
enum MeasureCalled : uint8_t { measure_calls_pair };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MeasureCall {
    MeasureCalled called{};
    uint8_t argument_count{};
    MeasureRef arguments[3]{};
    MeasureRef result{};
};
inline constexpr MeasureCall measure_calls[] = {
    {measure_calls_pair, 3, {{measure_table, 0}, {-1, 939591489}, {measure_line, 66}}, {-1, 2}},
    {measure_calls_pair, 3, {{measure_table, 0}, {-1, 939591489}, {measure_line, 66}}, {-1, 2}},
};
// End of reference cases zmrwgypghm.
// Reference cases, generated: set kmqmrkswzz, 55 cases. Do not edit by hand.
enum CaptionBuffer : int8_t { caption_font, caption_line, caption_table, caption_image, caption_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CaptionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CaptionCase {
    const char* name{};
    CaptionRef object{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    CaptionRef text{};
    int32_t style{};
    int32_t index{};
    int32_t font_users{};
    int32_t font_base{};
    int32_t font_current{};
    int32_t font_last{};
    CaptionRef font_pairs{};
    int32_t font_advance{};
    uint8_t line_codes[9]{};
    /// Index into caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CaptionCase caption_cases[] = {
    {"centre", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 2},
    {"active", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, -1, 1, 0, 0, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 2, 2},
    {"no selection", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, -1, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4, 0},
    {"unloaded", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 0, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4, 0},
    {"below", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, -2, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4, 0},
    {"past", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 12, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4, 0},
    {"last", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 11, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4, 2},
    {"offset", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 1, -1, 1, {caption_table, 0}, 4, {66u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 6, 7},
    {"byte rollover", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 255, -1, 1, {-1, 0}, 4, {64u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 2},
    {"pair", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {caption_table, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 15, 7},
    {"end pair", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {caption_table, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 22, 3},
    {"empty", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 25, 0},
    {"embedded zero", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 25, 1},
    {"digit and missing", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 57u, 67u, 66u, 0u, 0u, 0u, 0u, 0u}, 26, 4},
    {"left", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 1, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 30, 2},
    {"right", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 2, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 32, 2},
    {"both sides", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 3, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 34, 2},
    {"top", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 4, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 36, 2},
    {"top left", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 5, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 38, 2},
    {"top right", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 6, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 40, 2},
    {"top both", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 7, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 42, 2},
    {"bottom", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 8, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 44, 2},
    {"bottom left", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 9, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 46, 2},
    {"bottom right", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 10, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 48, 2},
    {"bottom both", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 11, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 50, 2},
    {"both edges", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 12, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 52, 2},
    {"both left", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 13, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 54, 2},
    {"both right", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 14, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 56, 2},
    {"all edges", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 15, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 58, 2},
    {"high flags", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 224, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 60, 2},
    {"wrap", {caption_font, 0}, 13, 21, 11, 31, {caption_line, 0}, 16, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 32u, 65u, 66u, 0u, 0u, 0u, 0u, 0u}, 62, 3},
    {"left no wrap", {caption_font, 0}, 13, 21, 11, 31, {caption_line, 0}, 1, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 32u, 65u, 66u, 0u, 0u, 0u, 0u, 0u}, 65, 1},
    {"space width", {caption_font, 0}, 13, 21, 8, 30, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 32u, 65u, 66u, 0u, 0u, 0u, 0u, 0u}, 66, 1},
    {"one after edge", {caption_font, 0}, 13, 21, 8, 30, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 65u, 0u, 0u, 0u, 0u, 0u, 0u}, 67, 2},
    {"one under edge", {caption_font, 0}, 13, 21, 6, 30, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 65u, 0u, 0u, 0u, 0u, 0u, 0u}, 69, 1},
    {"wrap one", {caption_font, 0}, 13, 21, 24, 18, {caption_line, 0}, 16, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 70, 2},
    {"no break", {caption_font, 0}, 13, 21, 10, 18, {caption_line, 0}, 16, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 65u, 65u, 0u, 0u, 0u, 0u, 0u, 0u}, 72, 0},
    {"no width", {caption_font, 0}, 13, 21, 0, 18, {caption_line, 0}, 16, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 72, 0},
    {"three lines", {caption_font, 0}, 13, 21, 11, 39, {caption_line, 0}, 26, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 32u, 65u, 66u, 32u, 65u, 0u, 0u, 0u}, 72, 4},
    {"wrapped top", {caption_font, 0}, 13, 21, 19, 20, {caption_line, 0}, 21, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 10u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 76, 2},
    {"early start", {caption_font, 0}, 13, 21, 20, 10, {caption_line, 0}, 24, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 10u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 78, 1},
    {"negative after full", {caption_font, 0}, 13, 21, 4, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, -3, {66u, 66u, 65u, 0u, 0u, 0u, 0u, 0u, 0u}, 79, 1},
    {"exact width", {caption_font, 0}, 13, 21, 7, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 80, 1},
    {"over width", {caption_font, 0}, 13, 21, 6, 18, {caption_line, 0}, 2, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 66u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 81, 1},
    {"first too big", {caption_font, 0}, 13, 21, 4, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 82, 0},
    {"exact bottom", {caption_font, 0}, 13, 21, 20, 14, {caption_line, 0}, 4, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 10u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 82, 2},
    {"past bottom", {caption_font, 0}, 13, 21, 20, 13, {caption_line, 0}, 4, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 10u, 66u, 0u, 0u, 0u, 0u, 0u, 0u}, 84, 1},
    {"short", {caption_font, 0}, 13, 21, 20, 6, {caption_line, 0}, 8, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 85, 0},
    {"negative odd", {caption_font, 0}, 13, 21, 20, 6, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 85, 1},
    {"leading break", {caption_font, 0}, 13, 21, 20, 14, {caption_line, 0}, 4, 0, 1, 0, -1, 1, {-1, 0}, 4, {10u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 86, 1},
    {"consecutive", {caption_font, 0}, 13, 21, 20, 21, {caption_line, 0}, 4, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 10u, 10u, 66u, 0u, 0u, 0u, 0u, 0u}, 87, 2},
    {"trailing", {caption_font, 0}, 13, 21, 20, 14, {caption_line, 0}, 4, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 10u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 89, 1},
    {"wide copy", {caption_font, 0}, 13, 21, 2000, 18, {caption_line, 0}, 0, 0, 1, 0, -1, 1, {-1, 0}, 4, {32u, 32u, 32u, 32u, 32u, 32u, 32u, 32u, 32u}, 90, 2},
    {"y rollover", {caption_font, 0}, 13, 2147483646, 24, 18, {caption_line, 0}, 4, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 92, 1},
    {"x rollover", {caption_font, 0}, 2147483646, 21, 24, 18, {caption_line, 0}, 2, 0, 1, 0, -1, 1, {-1, 0}, 4, {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 93, 1},
};
enum CaptionCalled : uint8_t { caption_calls_pair, caption_calls_blit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CaptionCall {
    CaptionCalled called{};
    uint8_t argument_count{};
    CaptionRef arguments[7]{};
    CaptionRef result{};
};
inline constexpr CaptionCall caption_calls[] = {
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_pair, 3, {{caption_table, 0}, {-2, 0}, {caption_line, 66}}, {-1, 2}},
    {caption_calls_pair, 3, {{caption_table, 0}, {-1, 65}, {caption_line, 66}}, {-1, 2}},
    {caption_calls_pair, 3, {{caption_table, 0}, {-1, 66}, {caption_line, 255}}, {-1, 2}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 19}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_pair, 3, {{caption_table, 0}, {caption_line, 65}, {-1, 66}}, {-1, 2}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_pair, 3, {{caption_table, 0}, {caption_line, 66}, {-1, 255}}, {-1, 2}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_pair, 3, {{caption_table, 0}, {-2, 0}, {caption_line, 66}}, {-1, 2}},
    {caption_calls_pair, 3, {{caption_table, 0}, {-1, 65}, {caption_line, 66}}, {-1, 2}},
    {caption_calls_pair, 3, {{caption_table, 0}, {-1, 66}, {caption_line, 0}}, {-1, 2}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 19}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_pair, 3, {{caption_table, 0}, {caption_line, 65}, {-1, 66}}, {-1, 2}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_pair, 3, {{caption_table, 0}, {caption_line, 66}, {-1, 0}}, {-1, 2}},
    {caption_calls_pair, 3, {{caption_table, 0}, {-1, 65}, {caption_line, 0}}, {-1, 2}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_pair, 3, {{caption_table, 0}, {caption_line, 65}, {-1, 0}}, {-1, 2}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 22}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 18}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 20}, {-1, 23}, {-1, 33}, {-1, 3}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 0}, {-1, 29}, {-1, 33}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 29}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 30}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 35}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 30}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 35}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 39}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 39}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 39}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 39}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 30}, {-1, 39}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 35}, {-1, 39}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 39}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 39}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 30}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 35}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 16}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 15}, {-1, 43}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 20}, {-1, 43}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 40}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 39}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 39}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 18}, {-1, 39}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 39}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 21}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 26}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 19}, {-1, 37}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 17}, {-1, 47}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 22}, {-1, 47}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 19}, {-1, 57}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 13}, {-1, 38}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 22}, {-1, 28}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 13}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 13}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 20}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 22}, {-1, 35}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 20}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 20}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 20}, {-1, 35}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 20}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 22}, {-1, 42}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 20}, {-1, 28}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 1774}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 18}, {-1, 1779}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 22}, {-1, 2147483653}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {caption_calls_blit, 7, {{caption_image, 0}, {-1, 17}, {-1, 2147483665}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
};
// End of reference cases kmqmrkswzz.
// Reference cases, generated: set ymkzwyhpxz, 12 cases. Do not edit by hand.
enum LineBreakBuffer : int8_t { line_break_handler, line_break_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LineBreakRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LineBreakCase {
    const char* name{};
    LineBreakRef font_handler{};
    int32_t width{};
    LineBreakRef caption{};
    int32_t slot{};
    uint32_t handler_loaded{};
    uint32_t handler_first{};
    uint32_t handler_kerning{};
    int32_t handler_width_a{};
    int32_t handler_extra_a{};
    int32_t handler_width_space{};
    int32_t handler_extra_space{};
    int32_t handler_width_b{};
    int32_t handler_extra_b{};
    int32_t handler_width_feed{};
    int32_t handler_extra_feed{};
    uint8_t text_codes[6]{};
    int32_t result{};
    /// Index into line_break_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr LineBreakCase line_break_cases[] = {
    {"fits on one line", {line_break_handler, 0}, 16, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 97u, 0u, 0u, 0u, 0u}, 1, 0, 0},
    {"breaks at the last space that fits", {line_break_handler, 0}, 7, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 97u, 32u, 97u, 97u, 0u}, 2, 0, 1},
    {"exactly the width does not fit", {line_break_handler, 0}, 6, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 32u, 97u, 97u, 0u, 0u}, 2, 1, 1},
    {"no space to break at", {line_break_handler, 0}, 5, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 97u, 97u, 97u, 0u, 0u}, 0, 2, 0},
    {"a line feed ends a line", {line_break_handler, 0}, 16, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 10u, 97u, 0u, 0u, 0u}, 2, 2, 0},
    {"width below 1", {line_break_handler, 0}, 0, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 0u, 0u, 0u, 0u, 0u}, 0, 2, 0},
    {"empty text", {line_break_handler, 0}, 16, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u}, 1, 2, 0},
    {"three lines", {line_break_handler, 0}, 5, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 32u, 97u, 32u, 97u, 0u}, 3, 2, 2},
    {"space at the start", {line_break_handler, 0}, 3, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {32u, 32u, 97u, 97u, 97u, 0u}, 0, 4, 0},
    {"extra counts", {line_break_handler, 0}, 8, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {98u, 98u, 32u, 98u, 98u, 0u}, 0, 4, 0},
    {"empty text at width 1", {line_break_handler, 0}, 1, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u}, 1, 4, 0},
    {"one narrow line at width 3", {line_break_handler, 0}, 3, {line_break_text, 0}, 0, 1u, 0u, 0u, 2, 0, 2, 0, 2, 1, 0, 0, {97u, 0u, 0u, 0u, 0u, 0u}, 1, 4, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LineBreakChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LineBreakChange line_break_changes[] = {
    {line_break_text, 2, 0x0a},
    {line_break_text, 1, 0x0a},
    {line_break_text, 1, 0x0a},
    {line_break_text, 3, 0x0a},
};
// End of reference cases ymkzwyhpxz.
// Reference cases, generated: set knphppqjps, 3 cases. Do not edit by hand.
enum PairPlacementBuffer : int8_t { pair_placement_font, pair_placement_line, pair_placement_table, pair_placement_image, pair_placement_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PairPlacementRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PairPlacementCase {
    const char* name{};
    PairPlacementRef object{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    PairPlacementRef text{};
    int32_t style{};
    int32_t index{};
    int32_t font_users{};
    int32_t font_base{};
    int32_t font_current{};
    int32_t font_last{};
    PairPlacementRef font_pairs{};
    int32_t font_advance{};
    uint8_t line_codes[9]{};
    /// Index into pair_placement_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PairPlacementCase pair_placement_cases[] = {
    {"raw pair reaches the edge", {pair_placement_font, 0}, 13, 21, 15, 18, {pair_placement_line, 0}, 16, 0, 1, 1, -1, 1, {pair_placement_table, 0}, 4, {66u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 3},
    {"raw pair fits", {pair_placement_font, 0}, 13, 21, 16, 18, {pair_placement_line, 0}, 16, 0, 1, 1, -1, 1, {pair_placement_table, 0}, 4, {66u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 9},
    {"relative pair at the edge", {pair_placement_font, 0}, 13, 21, 11, 18, {pair_placement_line, 0}, 0, 0, 1, 1, -1, 1, {pair_placement_table, 0}, 4, {66u, 67u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 12, 5},
};
enum PairPlacementCalled : uint8_t { pair_placement_calls_pair, pair_placement_calls_blit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PairPlacementCall {
    PairPlacementCalled called{};
    uint8_t argument_count{};
    PairPlacementRef arguments[7]{};
    PairPlacementRef result{};
};
inline constexpr PairPlacementCall pair_placement_calls[] = {
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {-2, 0}, {pair_placement_line, 66}}, {-1, 2}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {pair_placement_line, 66}, {-1, 67}}, {-1, 4}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {pair_placement_line, 67}, {-1, 0}}, {-1, 4}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {-2, 0}, {pair_placement_line, 66}}, {-1, 2}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {pair_placement_line, 66}, {-1, 67}}, {-1, 4}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {pair_placement_line, 67}, {-1, 0}}, {-1, 4}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {-1, 65}, {pair_placement_line, 66}}, {-1, 2}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {-1, 66}, {pair_placement_line, 255}}, {-1, 2}},
    {pair_placement_calls_blit, 7, {{pair_placement_image, 0}, {-1, 17}, {-1, 15}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {pair_placement_line, 65}, {-1, 66}}, {-1, 2}},
    {pair_placement_calls_blit, 7, {{pair_placement_image, 0}, {-1, 18}, {-1, 22}, {-1, 33}, {-1, 3}, {-1, 6}, {-1, 0}}, {-1, 0}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {pair_placement_line, 66}, {-1, 255}}, {-1, 2}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {-2, 0}, {pair_placement_line, 66}}, {-1, 2}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {-1, 65}, {pair_placement_line, 66}}, {-1, 2}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {-1, 66}, {pair_placement_line, 255}}, {-1, 2}},
    {pair_placement_calls_blit, 7, {{pair_placement_image, 0}, {-1, 17}, {-1, 13}, {-1, 33}, {-1, 4}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {pair_placement_calls_pair, 3, {{pair_placement_table, 0}, {pair_placement_line, 65}, {-1, 66}}, {-1, 2}},
};
// End of reference cases knphppqjps.
// clang-format on

using Blit = std::array<int32_t, 6>;

/// Keeps every picture argument in order, including empty glyphs.
void blit(void* context, int32_t id, int32_t x, int32_t y, int32_t w, int32_t h, int32_t mode) {
    static_cast<std::vector<Blit>*>(context)->push_back({id, x, y, w, h, mode});
}

struct Fixture {
    alignas(fonts::FontHandlerWords) oa::kingdoms::KingdomsFontHandler handler{};
    fonts::FontHostStore store{};
    std::vector<Blit> drawn{};
    fonts::FontPictureHooks pictures{};

    /// Sets up the two endpoint slots, with distinct advances for the digit and the space.
    explicit Fixture(const auto& c) {
        fonts::construct_font(handler, store);
        pictures.context = &drawn;
        pictures.blit = blit;
        store.pictures = &pictures;
        auto& words = fonts::font_words(handler);
        words.current = c.font_current;
        auto& slot = words.slots[0];
        slot.references = c.font_users;
        slot.first_code = c.font_base;
        slot.line_height = 7;
        slot.extra_spacing = 10;
        slot.glyphs['A'] = {c.font_advance, 5, 1, 0, 17};
        slot.glyphs['B'] = {3, 6, -1, 0, 18};
        slot.glyphs[' '] = {2, 1, 0, 0, 19};
        slot.glyphs['9'] = {3, 4, 3, 0, 20};
        slot.glyphs['C'].surface = 0;
        words.slots[11] = slot;
        words.slots[11].references = c.font_last;
        if (c.font_pairs.buffer >= 0) {
            auto& hold = store.hold_for(slot);
            hold.open = true;
            hold.table.present = true;
            // Include a final pair even for measurement, which must ignore it.
            hold.table.pairs[0x4142] = 2;
            hold.table.pairs[0x4100] = 2;
            hold.table.pairs[0x4200] = 2;
            hold.table.pairs[0x42ff] = 2;
        }
    }
};

/// Checks the two output words, including any bytes left untouched.
void check_measurement(const MeasureCase& c) {
    Fixture fixture(c);
    int32_t width = -1;
    int32_t height = -1;
    fonts::gui_measure_font_text(
        fixture.handler,
        fixture.store,
        width,
        height,
        c.index,
        reinterpret_cast<const char*>(c.line_codes)
    );
    uint32_t wide = UINT32_MAX;
    uint32_t high = UINT32_MAX;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& byte = measure_changes[c.first_change + i];
        auto& word = byte.buffer == measure_wide ? wide : high;
        const auto shift = byte.offset * 8;
        word = (word & ~(0xffu << shift)) | (static_cast<uint32_t>(byte.value) << shift);
    }
    OA_CHECK(width == static_cast<int32_t>(wide));
    OA_CHECK(height == static_cast<int32_t>(high));
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = measure_calls[c.first_call + i];
        OA_CHECK(static_cast<uint8_t>(call.arguments[1].offset) == 'A');
        OA_CHECK(static_cast<uint8_t>(call.arguments[2].offset) == 'B');
        OA_CHECK(call.result.offset == 2);
    }
    OA_CHECK(fixture.drawn.empty());
}

/// Checks the line count and the entire buffer, including any spaces left intact.
void check_line_break(const LineBreakCase& c) {
    alignas(fonts::FontHandlerWords) oa::kingdoms::KingdomsFontHandler handler{};
    fonts::FontHostStore store{};
    fonts::construct_font(handler, store);
    auto& slot = fonts::font_words(handler).slots[0];
    slot.references = static_cast<int32_t>(c.handler_loaded);
    slot.first_code = static_cast<int32_t>(c.handler_first);
    slot.kerning = c.handler_kerning;
    slot.glyphs['a'] = {c.handler_width_a, 0, c.handler_extra_a};
    slot.glyphs['b'] = {c.handler_width_b, 0, c.handler_extra_b};
    slot.glyphs[' '] = {c.handler_width_space, 0, c.handler_extra_space};
    slot.glyphs['\n'] = {c.handler_width_feed, 0, c.handler_extra_feed};
    std::string text(reinterpret_cast<const char*>(c.text_codes), sizeof(c.text_codes));
    auto expected = text;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& byte = line_break_changes[c.first_change + i];
        OA_CHECK(byte.buffer == line_break_text);
        expected.at(byte.offset) = static_cast<char>(byte.value);
    }
    OA_CHECK(fonts::text_wrap_font_line(handler, store, c.width, text.data(), c.slot) == c.result);
    OA_CHECK(text == expected);
}

/// Checks picture order, positions, dimensions and drawing mode.
void check_caption(const auto& c, const auto& calls, auto pair, auto table, auto image) {
    Fixture fixture(c);
    // With first code 1, wrapping sees BC and C-NUL, but placement and
    // drawing see AB and B-255. Only the raw pairs add four pixels.
    if (c.font_base == 1 && c.font_pairs.buffer >= 0) {
        const auto& slot = fonts::font_words(fixture.handler).slots[0];
        auto& pairs = fixture.store.kerning.at(slot.kerning).table.pairs;
        pairs[0x4243] = 4;
        pairs[0x4300] = 4;
    }
    std::string text(reinterpret_cast<const char*>(c.line_codes), sizeof(c.line_codes));
    if (std::strcmp(c.name, "wide copy") == 0)
        text = std::string(765, ' ') + "ABA";
    const auto before = text;
    fonts::gui_draw_wrapped_text(
        fixture.handler, fixture.store, c.x, c.y, c.width, c.height, text.c_str(), c.style, c.index
    );
    OA_CHECK(text == before);
    std::vector<Blit> expected;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        if (call.called == pair) {
            OA_CHECK(call.arguments[0].buffer == table);
            const bool raw = c.font_base == 1 && (c.style & 0x10) && (i == 1 || i == 2);
            if (raw) {
                OA_CHECK(static_cast<uint8_t>(call.arguments[1].offset) == c.line_codes[i - 1]);
                OA_CHECK(static_cast<uint8_t>(call.arguments[2].offset) == c.line_codes[i]);
            }
            OA_CHECK(call.result.offset == (raw ? 4 : 2));
            continue;
        }
        OA_CHECK(call.arguments[0].buffer == image);
        Blit args{};
        for (size_t j = 0; j < args.size(); ++j)
            args[j] = static_cast<int32_t>(call.arguments[j + 1].offset);
        expected.push_back(args);
    }
    OA_CHECK(fixture.drawn == expected);
}

} // namespace

int main() {
    for (const auto& c : measure_cases)
        check_measurement(c);
    for (const auto& c : caption_cases)
        check_caption(c, caption_calls, caption_calls_pair, caption_table, caption_image);
    for (const auto& c : line_break_cases)
        check_line_break(c);
    for (const auto& c : pair_placement_cases)
        check_caption(
            c,
            pair_placement_calls,
            pair_placement_calls_pair,
            pair_placement_table,
            pair_placement_image
        );
    return oa::test::check_exit_status();
}
