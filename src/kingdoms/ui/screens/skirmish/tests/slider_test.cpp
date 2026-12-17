// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Horizontal unit limit and vertical list scrolling.
#include "../src/slider.hpp"
#include "../src/window_store.hpp"

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

namespace {

using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using oa::kingdoms::KingdomsListBox;
using oa::kingdoms::KingdomsSlider;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::ui::screens_skirmish::Slider;

// Reference cases, generated: set xrzzkmxktv, 8 cases. Do not edit by hand.
enum BarPositionBuffer : int8_t {
    bar_position_box,
    bar_position_list,
    bar_position_thumb,
    bar_position_inc,
    bar_position_dec,
    bar_position_names,
    bar_position_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarPositionCase {
    const char* name{};
    BarPositionRef self{};
    int32_t value{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    /// Index into bar_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarPositionCase bar_position_cases[] = {
    {"-1",
     {bar_position_box, 0},
     -1,
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, -1, 218, 1},
     0,
     2},
    {"0",
     {bar_position_box, 0},
     0,
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 0, 218, 1},
     2,
     2},
    {"130",
     {bar_position_box, 0},
     130,
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 130, 218, 1},
     4,
     1},
    {"480",
     {bar_position_box, 0},
     480,
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 480, 218, 1},
     5,
     4},
    {"481",
     {bar_position_box, 0},
     481,
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 481, 218, 1},
     9,
     4},
    {"list strip",
     {bar_position_box, 0},
     0,
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {0, 0, 309, 0, 1},
     13,
     2},
    {"list middle",
     {bar_position_box, 0},
     5,
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {0, 0, 309, 5, 1},
     15,
     1},
    {"list top",
     {bar_position_box, 0},
     10,
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {0, 0, 309, 10, 1},
     16,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarPositionChange bar_position_changes[] = {
    {bar_position_box, 125, 0x00},
    {bar_position_thumb, 4, 0xab},
    {bar_position_box, 125, 0x00},
    {bar_position_thumb, 4, 0xab},
    {bar_position_thumb, 4, 0xcb},
    {bar_position_box, 125, 0xe0},
    {bar_position_box, 126, 0x01},
    {bar_position_thumb, 4, 0x24},
    {bar_position_thumb, 5, 0x02},
    {bar_position_box, 125, 0xe0},
    {bar_position_box, 126, 0x01},
    {bar_position_thumb, 4, 0x24},
    {bar_position_thumb, 5, 0x02},
    {bar_position_box, 125, 0x00},
    {bar_position_thumb, 8, 0xb6},
    {bar_position_thumb, 8, 0x94},
    {bar_position_box, 125, 0x0a},
};
// End of reference cases xrzzkmxktv.

// Reference cases, generated: set gswtxvyxrh, 18 cases. Do not edit by hand.
enum BarPageBuffer : int8_t {
    bar_page_box,
    bar_page_list,
    bar_page_thumb,
    bar_page_inc,
    bar_page_dec,
    bar_page_names,
    bar_page_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarPageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarPageCase {
    const char* name{};
    BarPageRef self{};
    BarPageRef message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    uint8_t result{};
    /// Index into bar_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarPageCase bar_page_cases[] = {
    {"page 1",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 500, 218, 1},
     1u,
     0,
     6},
    {"page 5",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 500, 218, 1},
     1u,
     6,
     6},
    {"page 10",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     10,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 500, 218, 1},
     1u,
     12,
     6},
    {"left",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 447, 218, 1},
     1u,
     18,
     6},
    {"centre",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 465, 218, 1},
     1u,
     24,
     4},
    {"right edge",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     10,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 471, 218, 1},
     1u,
     28,
     4},
    {"low",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     2,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 420, 218, 1},
     1u,
     32,
     6},
    {"high",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     479,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 561, 218, 1},
     1u,
     38,
     7},
    {"list lower",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     10,
     5,
     2,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {513, 0, 309, 196, 1},
     1u,
     45,
     6},
    {"list upper",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     10,
     5,
     2,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {513, 0, 309, 116, 1},
     1u,
     51,
     6},
    {"disabled",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {0, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 500, 218, 1},
     0u,
     57,
     0},
    {"adjacent before",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     4,
     1,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 450, 218, 1},
     1u,
     57,
     4},
    {"adjacent after",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     4,
     1,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 482, 218, 1},
     1u,
     61,
     4},
    {"adjacent equal",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     4,
     1,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 493, 218, 1},
     1u,
     65,
     4},
    {"left edge",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {513, 0, 459, 218, 1},
     1u,
     69,
     4},
    {"extra info",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     5,
     5,
     1,
     0,
     30,
     {491, 266, 24, 97},
     {2, 3},
     {493, 287, 22, 22},
     {2, 3},
     {491, 266, 24, 21},
     {2, 3},
     {491, 342, 24, 21},
     {2, 3},
     {513, 0, 503, 334, 1},
     1u,
     73,
     7},
    {"extra players",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     5,
     5,
     1,
     0,
     30,
     {491, 203, 25, 119},
     {2, 3},
     {493, 224, 22, 22},
     {2, 3},
     {491, 203, 25, 21},
     {2, 3},
     {491, 299, 25, 21},
     {2, 3},
     {513, 0, 503, 288, 1},
     1u,
     80,
     7},
    {"extra maps",
     {bar_page_box, 0},
     {bar_page_msg, 0},
     100,
     100,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {513, 0, 321, 187, 1},
     1u,
     87,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarPageChange bar_page_changes[] = {
    {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x83}, {bar_page_box, 133, 0xf4},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xda}, {bar_page_thumb, 4, 0xcc},
    {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x87}, {bar_page_box, 133, 0xf4},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xda}, {bar_page_thumb, 4, 0xcd},
    {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x8c}, {bar_page_box, 133, 0xf4},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xda}, {bar_page_thumb, 4, 0xce},
    {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x7d}, {bar_page_box, 133, 0xbf},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xda}, {bar_page_thumb, 4, 0xca},
    {bar_page_box, 60, 0x01},  {bar_page_box, 133, 0xd1}, {bar_page_box, 134, 0x01},
    {bar_page_box, 137, 0xda}, {bar_page_box, 60, 0x01},  {bar_page_box, 133, 0xd7},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xda}, {bar_page_box, 60, 0x01},
    {bar_page_box, 125, 0x00}, {bar_page_box, 133, 0xa4}, {bar_page_box, 134, 0x01},
    {bar_page_box, 137, 0xda}, {bar_page_thumb, 4, 0xab}, {bar_page_box, 60, 0x01},
    {bar_page_box, 125, 0xe0}, {bar_page_box, 133, 0x31}, {bar_page_box, 134, 0x02},
    {bar_page_box, 137, 0xda}, {bar_page_thumb, 4, 0x24}, {bar_page_thumb, 5, 0x02},
    {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x03}, {bar_page_box, 133, 0x35},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xc4}, {bar_page_thumb, 8, 0xa1},
    {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x07}, {bar_page_box, 133, 0x35},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0x74}, {bar_page_thumb, 8, 0x87},
    {bar_page_box, 60, 0x01},  {bar_page_box, 133, 0xc2}, {bar_page_box, 134, 0x01},
    {bar_page_box, 137, 0xda}, {bar_page_box, 60, 0x01},  {bar_page_box, 133, 0xe2},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xda}, {bar_page_box, 60, 0x01},
    {bar_page_box, 133, 0xed}, {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xda},
    {bar_page_box, 60, 0x01},  {bar_page_box, 133, 0xcb}, {bar_page_box, 134, 0x01},
    {bar_page_box, 137, 0xda}, {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x04},
    {bar_page_box, 133, 0xf7}, {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0x4e},
    {bar_page_box, 138, 0x01}, {bar_page_thumb, 8, 0x25}, {bar_page_box, 60, 0x01},
    {bar_page_box, 125, 0x04}, {bar_page_box, 133, 0xf7}, {bar_page_box, 134, 0x01},
    {bar_page_box, 137, 0x20}, {bar_page_box, 138, 0x01}, {bar_page_thumb, 8, 0xea},
    {bar_page_box, 60, 0x01},  {bar_page_box, 125, 0x63}, {bar_page_box, 133, 0x41},
    {bar_page_box, 134, 0x01}, {bar_page_box, 137, 0xbb},
};
// End of reference cases gswtxvyxrh.

// Reference cases, generated: set rhysjwxqvg, 10 cases. Do not edit by hand.
enum BarArrowBuffer : int8_t {
    bar_arrow_box,
    bar_arrow_list,
    bar_arrow_thumb,
    bar_arrow_inc,
    bar_arrow_dec,
    bar_arrow_names,
    bar_arrow_msg,
    bar_arrow_note
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarArrowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarArrowCase {
    const char* name{};
    BarArrowRef self{};
    BarArrowRef event{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    int32_t note_code{};
    BarArrowRef note_source{};
    /// Index into bar_arrow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarArrowCase bar_arrow_cases[] = {
    {"arrow -1 from 0",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     0,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, -1, 218, 1},
     1,
     {bar_arrow_dec, 0},
     0,
     2},
    {"arrow 1 from 0",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     0,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 1, 218, 1},
     1,
     {bar_arrow_inc, 0},
     2,
     3},
    {"arrow -1 from 130",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, -1, 218, 1},
     1,
     {bar_arrow_dec, 0},
     5,
     3},
    {"arrow 1 from 130",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 1, 218, 1},
     1,
     {bar_arrow_inc, 0},
     8,
     3},
    {"arrow -1 from 480",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     480,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, -1, 218, 1},
     1,
     {bar_arrow_dec, 0},
     11,
     4},
    {"arrow 1 from 480",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     480,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 1, 218, 1},
     1,
     {bar_arrow_inc, 0},
     15,
     3},
    {"repeat 1",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     130,
     1,
     1,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 1, 218, 1},
     1,
     {bar_arrow_inc, 0},
     18,
     1},
    {"repeat 29",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     130,
     1,
     29,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 1, 218, 1},
     1,
     {bar_arrow_inc, 0},
     19,
     1},
    {"repeat 30",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     130,
     1,
     30,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 1, 218, 1},
     1,
     {bar_arrow_inc, 0},
     20,
     1},
    {"repeat 31",
     {bar_arrow_box, 0},
     {bar_arrow_note, 0},
     480,
     130,
     1,
     31,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {0, 0, 1, 218, 1},
     1,
     {bar_arrow_inc, 0},
     21,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarArrowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarArrowChange bar_arrow_changes[] = {
    {bar_arrow_box, 141, 0x01}, {bar_arrow_thumb, 4, 0xab}, {bar_arrow_box, 125, 0x01},
    {bar_arrow_box, 141, 0x01}, {bar_arrow_thumb, 4, 0xab}, {bar_arrow_box, 125, 0x81},
    {bar_arrow_box, 141, 0x01}, {bar_arrow_thumb, 4, 0xcb}, {bar_arrow_box, 125, 0x83},
    {bar_arrow_box, 141, 0x01}, {bar_arrow_thumb, 4, 0xcc}, {bar_arrow_box, 125, 0xdf},
    {bar_arrow_box, 141, 0x01}, {bar_arrow_thumb, 4, 0x23}, {bar_arrow_thumb, 5, 0x02},
    {bar_arrow_box, 141, 0x01}, {bar_arrow_thumb, 4, 0x24}, {bar_arrow_thumb, 5, 0x02},
    {bar_arrow_box, 141, 0x02}, {bar_arrow_box, 141, 0x1e}, {bar_arrow_box, 141, 0x1f},
    {bar_arrow_box, 125, 0x83}, {bar_arrow_thumb, 4, 0xcc},
};
// End of reference cases rhysjwxqvg.

// Reference cases, generated: set xthzpnhxsy, 12 cases. Do not edit by hand.
enum BarDragBuffer : int8_t {
    bar_drag_box,
    bar_drag_list,
    bar_drag_thumb,
    bar_drag_inc,
    bar_drag_dec,
    bar_drag_names,
    bar_drag_msg,
    bar_drag_desk
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarDragRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarDragCase {
    const char* name{};
    BarDragRef self{};
    BarDragRef message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    BarDragRef desktop{};
    uint8_t result{};
    /// Index into bar_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarDragCase bar_drag_cases[] = {
    {"drag 100",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {459, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 100, 218, 1},
     {bar_drag_desk, 0},
     1u,
     0,
     3},
    {"drag 433",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {459, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 433, 218, 1},
     {bar_drag_desk, 0},
     1u,
     3,
     3},
    {"drag 450",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {459, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 450, 218, 1},
     {bar_drag_desk, 0},
     1u,
     6,
     3},
    {"drag 465",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {459, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 465, 218, 1},
     {bar_drag_desk, 0},
     1u,
     9,
     2},
    {"drag 493",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {459, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 493, 218, 1},
     {bar_drag_desk, 0},
     1u,
     11,
     3},
    {"drag 554",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {459, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 554, 218, 1},
     {bar_drag_desk, 0},
     1u,
     14,
     5},
    {"drag 630",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {459, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 630, 218, 1},
     {bar_drag_desk, 0},
     1u,
     19,
     5},
    {"list down",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 149, 22, 22},
     {1, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {512, 0, 309, 191, 1},
     {bar_drag_desk, 0},
     1u,
     24,
     3},
    {"list up",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 149, 22, 22},
     {1, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {512, 0, 309, 105, 1},
     {bar_drag_desk, 0},
     1u,
     27,
     3},
    {"extra info",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     5,
     4,
     1,
     0,
     30,
     {491, 266, 24, 97},
     {2, 3},
     {493, 293, 22, 22},
     {1, 3},
     {491, 266, 24, 21},
     {2, 3},
     {491, 342, 24, 21},
     {2, 3},
     {512, 0, 503, 344, 1},
     {bar_drag_desk, 0},
     1u,
     30,
     3},
    {"extra players",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     5,
     4,
     1,
     0,
     30,
     {491, 203, 25, 119},
     {2, 3},
     {493, 234, 22, 22},
     {1, 3},
     {491, 203, 25, 21},
     {2, 3},
     {491, 299, 25, 21},
     {2, 3},
     {512, 0, 503, 298, 1},
     {bar_drag_desk, 0},
     1u,
     33,
     4},
    {"extra maps",
     {bar_drag_thumb, 0},
     {bar_drag_msg, 0},
     100,
     99,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {1, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {512, 0, 321, 192, 1},
     {bar_drag_desk, 0},
     1u,
     37,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarDragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarDragChange bar_drag_changes[] = {
    {bar_drag_box, 125, 0x00},  {bar_drag_thumb, 4, 0xab},  {bar_drag_thumb, 60, 0x02},
    {bar_drag_box, 125, 0x00},  {bar_drag_thumb, 4, 0xab},  {bar_drag_thumb, 60, 0x02},
    {bar_drag_box, 125, 0x43},  {bar_drag_thumb, 4, 0xbb},  {bar_drag_thumb, 60, 0x02},
    {bar_drag_box, 125, 0x7e},  {bar_drag_thumb, 4, 0xca},  {bar_drag_box, 125, 0xee},
    {bar_drag_thumb, 4, 0xe6},  {bar_drag_thumb, 60, 0x02}, {bar_drag_box, 125, 0xe0},
    {bar_drag_box, 126, 0x01},  {bar_drag_thumb, 4, 0x24},  {bar_drag_thumb, 5, 0x02},
    {bar_drag_thumb, 60, 0x02}, {bar_drag_box, 125, 0xe0},  {bar_drag_box, 126, 0x01},
    {bar_drag_thumb, 4, 0x24},  {bar_drag_thumb, 5, 0x02},  {bar_drag_thumb, 60, 0x02},
    {bar_drag_box, 125, 0x01},  {bar_drag_thumb, 8, 0xaf},  {bar_drag_thumb, 60, 0x02},
    {bar_drag_box, 125, 0x0a},  {bar_drag_thumb, 8, 0x73},  {bar_drag_thumb, 60, 0x02},
    {bar_drag_box, 125, 0x00},  {bar_drag_thumb, 8, 0x40},  {bar_drag_thumb, 60, 0x02},
    {bar_drag_box, 125, 0x00},  {bar_drag_thumb, 8, 0x15},  {bar_drag_thumb, 9, 0x01},
    {bar_drag_thumb, 60, 0x02}, {bar_drag_box, 125, 0x02},  {bar_drag_thumb, 8, 0xb4},
    {bar_drag_thumb, 60, 0x02},
};
// End of reference cases xthzpnhxsy.

// Reference cases, generated: set tpzjhjmrpg, 6 cases. Do not edit by hand.
enum BarTrackBuffer : int8_t {
    bar_track_box,
    bar_track_list,
    bar_track_thumb,
    bar_track_inc,
    bar_track_dec,
    bar_track_names,
    bar_track_msg,
    bar_track_desk
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarTrackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarTrackCase {
    const char* name{};
    BarTrackRef self{};
    BarTrackRef message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t box_press[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    BarTrackRef desktop{};
    uint8_t result{};
    /// Index into bar_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarTrackCase bar_track_cases[] = {
    {"slide over track",
     {bar_track_box, 0},
     {bar_track_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {1, 3},
     {465, 218},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 507, 220, 1},
     {bar_track_desk, 0},
     1u,
     0,
     2},
    {"before track",
     {bar_track_box, 0},
     {bar_track_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {1, 3},
     {465, 218},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 413, 220, 1},
     {bar_track_desk, 0},
     1u,
     2,
     1},
    {"near edge",
     {bar_track_box, 0},
     {bar_track_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {1, 3},
     {465, 218},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 415, 218, 1},
     {bar_track_desk, 0},
     1u,
     3,
     1},
    {"far edge",
     {bar_track_box, 0},
     {bar_track_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {1, 3},
     {465, 218},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 572, 231, 1},
     {bar_track_desk, 0},
     1u,
     4,
     3},
    {"after track",
     {bar_track_box, 0},
     {bar_track_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {1, 3},
     {465, 218},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 573, 230, 1},
     {bar_track_desk, 0},
     1u,
     7,
     1},
    {"below track",
     {bar_track_box, 0},
     {bar_track_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {1, 3},
     {465, 218},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {512, 0, 535, 232, 1},
     {bar_track_desk, 0},
     1u,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarTrackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarTrackChange bar_track_changes[] = {
    {bar_track_box, 133, 0xfb},
    {bar_track_box, 137, 0xdc},
    {bar_track_box, 60, 0x02},
    {bar_track_box, 133, 0x9f},
    {bar_track_box, 133, 0x3c},
    {bar_track_box, 134, 0x02},
    {bar_track_box, 137, 0xe7},
    {bar_track_box, 60, 0x02},
    {bar_track_box, 60, 0x02},
};
// End of reference cases tpzjhjmrpg.

// Reference cases, generated: set zqkvpqhxjh, 1 case. Do not edit by hand.
enum BarUpBuffer : int8_t {
    bar_up_box,
    bar_up_list,
    bar_up_thumb,
    bar_up_inc,
    bar_up_dec,
    bar_up_names,
    bar_up_msg,
    bar_up_desk
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarUpCase {
    const char* name{};
    BarUpRef self{};
    BarUpRef message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    BarUpRef desktop{};
    uint8_t result{};
    /// Index into bar_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarUpCase bar_up_cases[] = {
    {"track release",
     {bar_up_box, 0},
     {bar_up_msg, 0},
     480,
     130,
     1,
     0,
     30,
     {415, 218, 157, 13},
     {1, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {514, 0, 465, 218, 1},
     {bar_up_desk, 0},
     1u,
     0,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarUpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarUpChange bar_up_changes[] = {
    {bar_up_box, 60, 0x02},
    {bar_up_desk, 21, 0x00},
    {bar_up_desk, 23, 0x00},
};
// End of reference cases zqkvpqhxjh.

// Reference cases, generated: set rqqprqypxq, 1 case. Do not edit by hand.
enum BarLiftBuffer : int8_t {
    bar_lift_box,
    bar_lift_list,
    bar_lift_thumb,
    bar_lift_inc,
    bar_lift_dec,
    bar_lift_names,
    bar_lift_msg,
    bar_lift_desk
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarLiftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarLiftCase {
    const char* name{};
    BarLiftRef self{};
    BarLiftRef message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    BarLiftRef desktop{};
    uint8_t result{};
    /// Index into bar_lift_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarLiftCase bar_lift_cases[] = {
    {"thumb release",
     {bar_lift_thumb, 0},
     {bar_lift_msg, 0},
     480,
     130,
     1,
     3,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {1, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {514, 0, 465, 218, 1},
     {bar_lift_desk, 0},
     1u,
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarLiftChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarLiftChange bar_lift_changes[] = {
    {bar_lift_box, 141, 0x00},
    {bar_lift_thumb, 60, 0x02},
    {bar_lift_desk, 21, 0x00},
    {bar_lift_desk, 23, 0x00},
};
// End of reference cases rqqprqypxq.

// Reference cases, generated: set gqvsnvgrtx, 6 cases. Do not edit by hand.
enum BarKeyBuffer : int8_t {
    bar_key_box,
    bar_key_list,
    bar_key_thumb,
    bar_key_inc,
    bar_key_dec,
    bar_key_names,
    bar_key_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarKeyCase {
    const char* name{};
    BarKeyRef self{};
    BarKeyRef message{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    uint8_t result{};
    /// Index into bar_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarKeyCase bar_key_cases[] = {
    {"key 401",
     {bar_key_box, 0},
     {bar_key_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {6, 401, 401, 218, 1},
     1u,
     0,
     2},
    {"key 402",
     {bar_key_box, 0},
     {bar_key_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {6, 402, 402, 218, 1},
     1u,
     2,
     2},
    {"key 403",
     {bar_key_box, 0},
     {bar_key_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {6, 403, 403, 218, 1},
     1u,
     4,
     2},
    {"key 404",
     {bar_key_box, 0},
     {bar_key_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {6, 404, 404, 218, 1},
     1u,
     6,
     2},
    {"key 405",
     {bar_key_box, 0},
     {bar_key_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {6, 405, 405, 218, 1},
     1u,
     8,
     2},
    {"key 406",
     {bar_key_box, 0},
     {bar_key_msg, 0},
     480,
     130,
     5,
     0,
     30,
     {415, 218, 157, 13},
     {2, 3},
     {431, 218, 13, 13},
     {2, 3},
     {560, 218, 12, 13},
     {2, 3},
     {415, 218, 12, 13},
     {2, 3},
     {6, 406, 406, 218, 1},
     1u,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarKeyChange bar_key_changes[] = {
    {bar_key_box, 125, 0x87},
    {bar_key_thumb, 4, 0xcd},
    {bar_key_box, 125, 0x7d},
    {bar_key_thumb, 4, 0xca},
    {bar_key_box, 125, 0x81},
    {bar_key_thumb, 4, 0xcb},
    {bar_key_box, 125, 0x83},
    {bar_key_thumb, 4, 0xcc},
    {bar_key_box, 125, 0x83},
    {bar_key_thumb, 4, 0xcc},
    {bar_key_box, 125, 0x81},
    {bar_key_thumb, 4, 0xcb},
};
// End of reference cases gqvsnvgrtx.

// Reference cases, generated: set ytyhwvzkxg, 18 cases. Do not edit by hand.
enum BarLayoutBuffer : int8_t {
    bar_layout_box,
    bar_layout_list,
    bar_layout_thumb,
    bar_layout_inc,
    bar_layout_dec,
    bar_layout_names,
    bar_layout_msg,
    bar_layout_owner,
    bar_layout_rows,
    bar_layout_first,
    bar_layout_second,
    bar_layout_third,
    bar_layout_fourth,
    bar_layout_fifth,
    bar_layout_sixth,
    bar_layout_seventh,
    bar_layout_eighth
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarLayoutRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarLayoutCase {
    const char* name{};
    BarLayoutRef self{};
    int32_t box_maximum{};
    int32_t box_index{};
    int32_t box_page{};
    int32_t box_repeats{};
    int32_t box_delay{};
    int32_t box_bounds[4]{};
    int32_t box_face[2]{};
    int32_t thumb_bounds[4]{};
    int32_t thumb_face[2]{};
    int32_t inc_bounds[4]{};
    int32_t inc_face[2]{};
    int32_t dec_bounds[4]{};
    int32_t dec_face[2]{};
    int32_t msg_data[5]{};
    int32_t owner_height{};
    int32_t owner_items{};
    int32_t owner_width{};
    int32_t owner_left{};
    int32_t owner_top{};
    int32_t owner_start{};
    int32_t owner_last{};
    uint8_t owner_bottom{};
    uint8_t owner_shown{};
    uint8_t owner_hide_bar{};
    uint8_t first_shown{};
    int32_t first_height{};
    int32_t first_top{};
    int32_t first_left{};
    uint8_t second_shown{};
    int32_t second_height{};
    int32_t second_top{};
    int32_t second_left{};
    uint8_t third_shown{};
    int32_t third_height{};
    int32_t third_top{};
    int32_t third_left{};
    uint8_t fourth_shown{};
    int32_t fourth_height{};
    int32_t fourth_top{};
    int32_t fourth_left{};
    uint8_t fifth_shown{};
    int32_t fifth_height{};
    int32_t fifth_top{};
    int32_t fifth_left{};
    uint8_t sixth_shown{};
    int32_t sixth_height{};
    int32_t sixth_top{};
    int32_t sixth_left{};
    uint8_t seventh_shown{};
    int32_t seventh_height{};
    int32_t seventh_top{};
    int32_t seventh_left{};
    uint8_t eighth_shown{};
    int32_t eighth_height{};
    int32_t eighth_top{};
    int32_t eighth_left{};
    /// Index into bar_layout_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BarLayoutCase bar_layout_cases[] = {
    {"0 rows", {bar_layout_owner, 0},
     10,       5,
     1,        0,
     30,       {309, 94, 24, 131},
     {0, 3},   {311, 148, 22, 22},
     {0, 3},   {309, 94, 24, 21},
     {0, 3},   {309, 204, 24, 21},
     {0, 3},   {513, 0, 321, 187, 1},
     35,       0,
     350,      0,
     0,        0,
     -1,       0u,
     1u,       0u,
     1u,       19,
     0,        0,
     0u,       19,
     16,       0,
     1u,       19,
     32,       0,
     0u,       19,
     48,       0,
     1u,       19,
     64,       0,
     0u,       19,
     80,       0,
     1u,       19,
     96,       0,
     0u,       19,
     112,      0,
     0,        2},
    {"1 rows", {bar_layout_owner, 0},
     10,       5,
     1,        0,
     30,       {309, 94, 24, 131},
     {0, 3},   {311, 148, 22, 22},
     {0, 3},   {309, 94, 24, 21},
     {0, 3},   {309, 204, 24, 21},
     {0, 3},   {513, 0, 321, 187, 1},
     35,       1,
     350,      0,
     0,        0,
     -1,       0u,
     1u,       0u,
     1u,       19,
     0,        0,
     0u,       19,
     16,       0,
     1u,       19,
     32,       0,
     0u,       19,
     48,       0,
     1u,       19,
     64,       0,
     0u,       19,
     80,       0,
     1u,       19,
     96,       0,
     0u,       19,
     112,      0,
     2,        6},
    {"2 rows", {bar_layout_owner, 0},
     10,       5,
     1,        0,
     30,       {309, 94, 24, 131},
     {0, 3},   {311, 148, 22, 22},
     {0, 3},   {309, 94, 24, 21},
     {0, 3},   {309, 204, 24, 21},
     {0, 3},   {513, 0, 321, 187, 1},
     35,       2,
     350,      0,
     0,        0,
     -1,       0u,
     1u,       0u,
     1u,       19,
     0,        0,
     0u,       19,
     16,       0,
     1u,       19,
     32,       0,
     0u,       19,
     48,       0,
     1u,       19,
     64,       0,
     0u,       19,
     80,       0,
     1u,       19,
     96,       0,
     0u,       19,
     112,      0,
     8,        11},
    {"1 rows in 19",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {0, 3},
     {311, 148, 22, 22},
     {0, 3},
     {309, 94, 24, 21},
     {0, 3},
     {309, 204, 24, 21},
     {0, 3},
     {513, 0, 321, 187, 1},
     19,
     1,
     350,
     0,
     0,
     0,
     -1,
     0u,
     1u,
     0u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     19,
     8},
    {"2 rows in 19",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {0, 3},
     {311, 148, 22, 22},
     {0, 3},
     {309, 94, 24, 21},
     {0, 3},
     {309, 204, 24, 21},
     {0, 3},
     {513, 0, 321, 187, 1},
     19,
     2,
     350,
     0,
     0,
     0,
     -1,
     0u,
     1u,
     0u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     27,
     9},
    {"2 rows in 20",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {0, 3},
     {311, 148, 22, 22},
     {0, 3},
     {309, 94, 24, 21},
     {0, 3},
     {309, 204, 24, 21},
     {0, 3},
     {513, 0, 321, 187, 1},
     20,
     2,
     350,
     0,
     0,
     0,
     -1,
     0u,
     1u,
     0u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     36,
     12},
    {"2 rows in 38",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {0, 3},
     {311, 148, 22, 22},
     {0, 3},
     {309, 94, 24, 21},
     {0, 3},
     {309, 204, 24, 21},
     {0, 3},
     {513, 0, 321, 187, 1},
     38,
     2,
     350,
     0,
     0,
     0,
     -1,
     0u,
     1u,
     0u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     48,
     12},
    {"2 rows in 39",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {0, 3},
     {311, 148, 22, 22},
     {0, 3},
     {309, 94, 24, 21},
     {0, 3},
     {309, 204, 24, 21},
     {0, 3},
     {513, 0, 321, 187, 1},
     39,
     2,
     350,
     0,
     0,
     0,
     -1,
     0u,
     1u,
     0u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     60,
     8},
    {"MapList", {bar_layout_owner, 0},
     10,        5,
     1,         0,
     30,        {309, 94, 24, 131},
     {2, 3},    {311, 115, 22, 22},
     {2, 3},    {309, 94, 24, 21},
     {2, 3},    {309, 204, 24, 21},
     {2, 3},    {513, 0, 321, 187, 1},
     134,       8,
     204,       130,
     94,        0,
     -1,        0u,
     1u,        0u,
     1u,        19,
     0,         0,
     0u,        19,
     16,        0,
     1u,        19,
     32,        0,
     0u,        19,
     48,        0,
     1u,        19,
     64,        0,
     0u,        19,
     80,        0,
     1u,        19,
     96,        0,
     0u,        19,
     112,       0,
     68,        25},
    {"MapInfo", {bar_layout_owner, 0},
     10,        5,
     1,         0,
     30,        {491, 266, 24, 97},
     {0, 3},    {493, 320, 22, 22},
     {0, 3},    {491, 266, 24, 21},
     {0, 3},    {491, 342, 24, 21},
     {0, 3},    {513, 0, 321, 187, 1},
     97,        8,
     387,       129,
     266,       3,
     -1,        0u,
     1u,        0u,
     1u,        19,
     0,         0,
     0u,        19,
     16,        0,
     1u,        19,
     32,        0,
     0u,        19,
     48,        0,
     1u,        19,
     64,        0,
     0u,        19,
     80,        0,
     1u,        19,
     96,        0,
     0u,        19,
     112,       0,
     93,        39},
    {"PlayerList",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {491, 203, 25, 119},
     {0, 3},
     {493, 277, 22, 22},
     {0, 3},
     {491, 203, 25, 21},
     {0, 3},
     {491, 299, 25, 21},
     {0, 3},
     {513, 0, 321, 187, 1},
     119,
     8,
     387,
     130,
     203,
     1,
     -1,
     0u,
     1u,
     0u,
     1u,
     22,
     0,
     0,
     0u,
     22,
     16,
     0,
     1u,
     22,
     32,
     0,
     0u,
     22,
     48,
     0,
     1u,
     22,
     64,
     0,
     0u,
     22,
     80,
     0,
     1u,
     22,
     96,
     0,
     0u,
     22,
     112,
     0,
     132,
     37},
    {"Battle map list",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {558, 275, 25, 112},
     {0, 3},
     {559, 342, 22, 22},
     {0, 3},
     {558, 275, 25, 21},
     {0, 3},
     {558, 364, 25, 23},
     {0, 3},
     {513, 0, 321, 187, 1},
     112,
     8,
     373,
     210,
     275,
     2,
     -1,
     0u,
     1u,
     0u,
     1u,
     22,
     0,
     0,
     0u,
     22,
     16,
     0,
     1u,
     22,
     32,
     0,
     0u,
     22,
     48,
     0,
     1u,
     22,
     64,
     0,
     0u,
     22,
     80,
     0,
     1u,
     22,
     96,
     0,
     0u,
     22,
     112,
     0,
     169,
     38},
    {"Hide slider",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {513, 0, 321, 187, 1},
     134,
     2,
     204,
     130,
     94,
     0,
     -1,
     0u,
     1u,
     1u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     207,
     12},
    {"Disable slider",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {2, 3},
     {311, 115, 22, 22},
     {2, 3},
     {309, 94, 24, 21},
     {2, 3},
     {309, 204, 24, 21},
     {2, 3},
     {513, 0, 321, 187, 1},
     134,
     2,
     204,
     130,
     94,
     0,
     -1,
     0u,
     1u,
     0u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     219,
     15},
    {"Backfill", {bar_layout_owner, 0},
     10,         5,
     1,          0,
     30,         {309, 94, 24, 131},
     {0, 3},     {311, 148, 22, 22},
     {0, 3},     {309, 94, 24, 21},
     {0, 3},     {309, 204, 24, 21},
     {0, 3},     {513, 0, 321, 187, 1},
     97,         8,
     350,        131,
     270,        7,
     -1,         0u,
     1u,         0u,
     1u,         19,
     0,          0,
     0u,         19,
     16,         0,
     1u,         19,
     32,         0,
     0u,         19,
     48,         0,
     1u,         19,
     64,         0,
     0u,         19,
     80,         0,
     1u,         19,
     96,         0,
     0u,         19,
     112,        0,
     234,        41},
    {"Short last page",
     {bar_layout_owner, 0},
     10,
     5,
     1,
     0,
     30,
     {309, 94, 24, 131},
     {0, 3},
     {311, 148, 22, 22},
     {0, 3},
     {309, 94, 24, 21},
     {0, 3},
     {309, 204, 24, 21},
     {0, 3},
     {513, 0, 321, 187, 1},
     97,
     3,
     350,
     131,
     270,
     2,
     -1,
     0u,
     1u,
     0u,
     1u,
     19,
     0,
     0,
     0u,
     19,
     16,
     0,
     1u,
     19,
     32,
     0,
     0u,
     19,
     48,
     0,
     1u,
     19,
     64,
     0,
     0u,
     19,
     80,
     0,
     1u,
     19,
     96,
     0,
     0u,
     19,
     112,
     0,
     275,
     22},
    {"Bottom", {bar_layout_owner, 0},
     10,       5,
     1,        0,
     30,       {309, 94, 24, 131},
     {0, 3},   {311, 148, 22, 22},
     {0, 3},   {309, 94, 24, 21},
     {0, 3},   {309, 204, 24, 21},
     {0, 3},   {513, 0, 321, 187, 1},
     79,       3,
     350,      20,
     22,       0,
     -1,       1u,
     1u,       0u,
     1u,       19,
     0,        0,
     0u,       19,
     16,       0,
     1u,       19,
     32,       0,
     0u,       19,
     48,       0,
     1u,       19,
     64,       0,
     0u,       19,
     80,       0,
     1u,       19,
     96,       0,
     0u,       19,
     112,      0,
     297,      13},
    {"Mixed", {bar_layout_owner, 0},
     10,      5,
     1,       0,
     30,      {309, 94, 24, 131},
     {0, 3},  {311, 148, 22, 22},
     {0, 3},  {309, 94, 24, 21},
     {0, 3},  {309, 204, 24, 21},
     {0, 3},  {513, 0, 321, 187, 1},
     79,      5,
     350,     20,
     22,      1,
     -1,      1u,
     1u,      0u,
     1u,      24,
     0,       0,
     0u,      54,
     16,      0,
     1u,      34,
     32,      0,
     0u,      19,
     48,      0,
     1u,      17,
     64,      0,
     0u,      19,
     80,      0,
     1u,      19,
     96,      0,
     0u,      19,
     112,     0,
     310,     26},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarLayoutChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BarLayoutChange bar_layout_changes[] = {
    {bar_layout_box, 125, 0x00},    {bar_layout_thumb, 8, 0xb6},   {bar_layout_box, 125, 0x00},
    {bar_layout_thumb, 8, 0xb6},    {bar_layout_owner, 137, 0x00}, {bar_layout_owner, 138, 0x00},
    {bar_layout_owner, 139, 0x00},  {bar_layout_owner, 140, 0x00}, {bar_layout_box, 60, 0x02},
    {bar_layout_box, 121, 0x01},    {bar_layout_box, 125, 0x01},   {bar_layout_thumb, 8, 0x73},
    {bar_layout_thumb, 60, 0x02},   {bar_layout_inc, 60, 0x02},    {bar_layout_dec, 60, 0x02},
    {bar_layout_owner, 137, 0x00},  {bar_layout_owner, 138, 0x00}, {bar_layout_owner, 139, 0x00},
    {bar_layout_owner, 140, 0x00},  {bar_layout_box, 60, 0x02},    {bar_layout_box, 121, 0x01},
    {bar_layout_box, 125, 0x01},    {bar_layout_thumb, 8, 0x73},   {bar_layout_thumb, 60, 0x02},
    {bar_layout_inc, 60, 0x02},     {bar_layout_dec, 60, 0x02},    {bar_layout_first, 20, 0x00},
    {bar_layout_box, 60, 0x02},     {bar_layout_box, 121, 0x02},   {bar_layout_box, 125, 0x02},
    {bar_layout_thumb, 8, 0x73},    {bar_layout_thumb, 60, 0x02},  {bar_layout_inc, 60, 0x02},
    {bar_layout_dec, 60, 0x02},     {bar_layout_first, 20, 0x00},  {bar_layout_second, 8, 0x00},
    {bar_layout_box, 60, 0x02},     {bar_layout_box, 121, 0x01},   {bar_layout_box, 125, 0x01},
    {bar_layout_thumb, 8, 0x73},    {bar_layout_thumb, 60, 0x02},  {bar_layout_inc, 60, 0x02},
    {bar_layout_dec, 60, 0x02},     {bar_layout_owner, 137, 0x00}, {bar_layout_owner, 138, 0x00},
    {bar_layout_owner, 139, 0x00},  {bar_layout_owner, 140, 0x00}, {bar_layout_second, 8, 0x01},
    {bar_layout_box, 60, 0x02},     {bar_layout_box, 121, 0x01},   {bar_layout_box, 125, 0x01},
    {bar_layout_thumb, 8, 0x73},    {bar_layout_thumb, 60, 0x02},  {bar_layout_inc, 60, 0x02},
    {bar_layout_dec, 60, 0x02},     {bar_layout_owner, 137, 0x00}, {bar_layout_owner, 138, 0x00},
    {bar_layout_owner, 139, 0x00},  {bar_layout_owner, 140, 0x00}, {bar_layout_second, 8, 0x13},
    {bar_layout_box, 125, 0x00},    {bar_layout_thumb, 8, 0xb6},   {bar_layout_owner, 137, 0x01},
    {bar_layout_owner, 138, 0x00},  {bar_layout_owner, 139, 0x00}, {bar_layout_owner, 140, 0x00},
    {bar_layout_second, 8, 0x13},   {bar_layout_second, 20, 0x01}, {bar_layout_box, 121, 0x01},
    {bar_layout_box, 125, 0x01},    {bar_layout_owner, 137, 0x06}, {bar_layout_owner, 138, 0x00},
    {bar_layout_owner, 139, 0x00},  {bar_layout_owner, 140, 0x00}, {bar_layout_first, 4, 0x82},
    {bar_layout_first, 8, 0x5e},    {bar_layout_second, 4, 0x82},  {bar_layout_second, 8, 0x71},
    {bar_layout_second, 20, 0x01},  {bar_layout_third, 4, 0x82},   {bar_layout_third, 8, 0x84},
    {bar_layout_fourth, 4, 0x82},   {bar_layout_fourth, 8, 0x97},  {bar_layout_fourth, 20, 0x01},
    {bar_layout_fifth, 4, 0x82},    {bar_layout_fifth, 8, 0xaa},   {bar_layout_sixth, 4, 0x82},
    {bar_layout_sixth, 8, 0xbd},    {bar_layout_sixth, 20, 0x01},  {bar_layout_seventh, 4, 0x82},
    {bar_layout_seventh, 8, 0xd0},  {bar_layout_eighth, 4, 0x82},  {bar_layout_eighth, 8, 0xd1},
    {bar_layout_box, 60, 0x02},     {bar_layout_box, 121, 0x03},   {bar_layout_box, 125, 0x00},
    {bar_layout_thumb, 60, 0x02},   {bar_layout_inc, 60, 0x02},    {bar_layout_dec, 60, 0x02},
    {bar_layout_owner, 137, 0x07},  {bar_layout_owner, 138, 0x00}, {bar_layout_owner, 139, 0x00},
    {bar_layout_owner, 140, 0x00},  {bar_layout_first, 4, 0x81},   {bar_layout_first, 8, 0x0a},
    {bar_layout_first, 9, 0x01},    {bar_layout_first, 20, 0x00},  {bar_layout_second, 4, 0x81},
    {bar_layout_second, 8, 0x0a},   {bar_layout_second, 9, 0x01},  {bar_layout_third, 4, 0x81},
    {bar_layout_third, 8, 0x0a},    {bar_layout_third, 9, 0x01},   {bar_layout_third, 20, 0x00},
    {bar_layout_fourth, 4, 0x81},   {bar_layout_fourth, 8, 0x0a},  {bar_layout_fourth, 9, 0x01},
    {bar_layout_fourth, 20, 0x01},  {bar_layout_fifth, 4, 0x81},   {bar_layout_fifth, 8, 0x1d},
    {bar_layout_fifth, 9, 0x01},    {bar_layout_sixth, 4, 0x81},   {bar_layout_sixth, 8, 0x30},
    {bar_layout_sixth, 9, 0x01},    {bar_layout_sixth, 20, 0x01},  {bar_layout_seventh, 4, 0x81},
    {bar_layout_seventh, 8, 0x43},  {bar_layout_seventh, 9, 0x01}, {bar_layout_eighth, 4, 0x81},
    {bar_layout_eighth, 8, 0x56},   {bar_layout_eighth, 9, 0x01},  {bar_layout_eighth, 20, 0x01},
    {bar_layout_box, 60, 0x02},     {bar_layout_box, 121, 0x03},   {bar_layout_box, 125, 0x02},
    {bar_layout_thumb, 8, 0xf1},    {bar_layout_thumb, 9, 0x00},   {bar_layout_thumb, 60, 0x02},
    {bar_layout_inc, 60, 0x02},     {bar_layout_dec, 60, 0x02},    {bar_layout_owner, 137, 0x05},
    {bar_layout_owner, 138, 0x00},  {bar_layout_owner, 139, 0x00}, {bar_layout_owner, 140, 0x00},
    {bar_layout_first, 4, 0x82},    {bar_layout_first, 8, 0xcb},   {bar_layout_first, 20, 0x00},
    {bar_layout_second, 4, 0x82},   {bar_layout_second, 8, 0xcb},  {bar_layout_second, 20, 0x01},
    {bar_layout_third, 4, 0x82},    {bar_layout_third, 8, 0xe1},   {bar_layout_fourth, 4, 0x82},
    {bar_layout_fourth, 8, 0xf7},   {bar_layout_fourth, 20, 0x01}, {bar_layout_fifth, 4, 0x82},
    {bar_layout_fifth, 8, 0x0d},    {bar_layout_fifth, 9, 0x01},   {bar_layout_sixth, 4, 0x82},
    {bar_layout_sixth, 8, 0x23},    {bar_layout_sixth, 9, 0x01},   {bar_layout_sixth, 20, 0x01},
    {bar_layout_seventh, 4, 0x82},  {bar_layout_seventh, 8, 0x2c}, {bar_layout_seventh, 9, 0x01},
    {bar_layout_seventh, 20, 0x00}, {bar_layout_eighth, 4, 0x82},  {bar_layout_eighth, 8, 0x2c},
    {bar_layout_eighth, 9, 0x01},   {bar_layout_box, 60, 0x02},    {bar_layout_box, 121, 0x03},
    {bar_layout_box, 125, 0x01},    {bar_layout_thumb, 8, 0x46},   {bar_layout_thumb, 60, 0x02},
    {bar_layout_inc, 60, 0x02},     {bar_layout_dec, 60, 0x02},    {bar_layout_owner, 137, 0x06},
    {bar_layout_owner, 138, 0x00},  {bar_layout_owner, 139, 0x00}, {bar_layout_owner, 140, 0x00},
    {bar_layout_first, 4, 0xd2},    {bar_layout_first, 8, 0x13},   {bar_layout_first, 9, 0x01},
    {bar_layout_first, 20, 0x00},   {bar_layout_second, 4, 0xd2},  {bar_layout_second, 8, 0x13},
    {bar_layout_second, 9, 0x01},   {bar_layout_third, 4, 0xd2},   {bar_layout_third, 8, 0x13},
    {bar_layout_third, 9, 0x01},    {bar_layout_fourth, 4, 0xd2},  {bar_layout_fourth, 8, 0x29},
    {bar_layout_fourth, 9, 0x01},   {bar_layout_fourth, 20, 0x01}, {bar_layout_fifth, 4, 0xd2},
    {bar_layout_fifth, 8, 0x3f},    {bar_layout_fifth, 9, 0x01},   {bar_layout_sixth, 4, 0xd2},
    {bar_layout_sixth, 8, 0x55},    {bar_layout_sixth, 9, 0x01},   {bar_layout_sixth, 20, 0x01},
    {bar_layout_seventh, 4, 0xd2},  {bar_layout_seventh, 8, 0x6b}, {bar_layout_seventh, 9, 0x01},
    {bar_layout_eighth, 4, 0xd2},   {bar_layout_eighth, 8, 0x6d},  {bar_layout_eighth, 9, 0x01},
    {bar_layout_box, 20, 0x00},     {bar_layout_box, 125, 0x00},   {bar_layout_thumb, 8, 0xb6},
    {bar_layout_owner, 137, 0x01},  {bar_layout_owner, 138, 0x00}, {bar_layout_owner, 139, 0x00},
    {bar_layout_owner, 140, 0x00},  {bar_layout_first, 4, 0x82},   {bar_layout_first, 8, 0x5e},
    {bar_layout_second, 4, 0x82},   {bar_layout_second, 8, 0x71},  {bar_layout_second, 20, 0x01},
    {bar_layout_box, 60, 0x00},     {bar_layout_box, 125, 0x00},   {bar_layout_thumb, 8, 0xb6},
    {bar_layout_thumb, 60, 0x00},   {bar_layout_inc, 60, 0x00},    {bar_layout_dec, 60, 0x00},
    {bar_layout_owner, 137, 0x01},  {bar_layout_owner, 138, 0x00}, {bar_layout_owner, 139, 0x00},
    {bar_layout_owner, 140, 0x00},  {bar_layout_first, 4, 0x82},   {bar_layout_first, 8, 0x5e},
    {bar_layout_second, 4, 0x82},   {bar_layout_second, 8, 0x71},  {bar_layout_second, 20, 0x01},
    {bar_layout_box, 60, 0x02},     {bar_layout_box, 121, 0x07},   {bar_layout_box, 125, 0x04},
    {bar_layout_thumb, 8, 0x8f},    {bar_layout_thumb, 60, 0x02},  {bar_layout_inc, 60, 0x02},
    {bar_layout_dec, 60, 0x02},     {bar_layout_owner, 129, 0x03}, {bar_layout_owner, 137, 0x07},
    {bar_layout_owner, 138, 0x00},  {bar_layout_owner, 139, 0x00}, {bar_layout_owner, 140, 0x00},
    {bar_layout_first, 4, 0x83},    {bar_layout_first, 8, 0x0e},   {bar_layout_first, 9, 0x01},
    {bar_layout_first, 20, 0x00},   {bar_layout_second, 4, 0x83},  {bar_layout_second, 8, 0x0e},
    {bar_layout_second, 9, 0x01},   {bar_layout_third, 4, 0x83},   {bar_layout_third, 8, 0x0e},
    {bar_layout_third, 9, 0x01},    {bar_layout_third, 20, 0x00},  {bar_layout_fourth, 4, 0x83},
    {bar_layout_fourth, 8, 0x0e},   {bar_layout_fourth, 9, 0x01},  {bar_layout_fourth, 20, 0x01},
    {bar_layout_fifth, 4, 0x83},    {bar_layout_fifth, 8, 0x21},   {bar_layout_fifth, 9, 0x01},
    {bar_layout_sixth, 4, 0x83},    {bar_layout_sixth, 8, 0x34},   {bar_layout_sixth, 9, 0x01},
    {bar_layout_sixth, 20, 0x01},   {bar_layout_seventh, 4, 0x83}, {bar_layout_seventh, 8, 0x47},
    {bar_layout_seventh, 9, 0x01},  {bar_layout_eighth, 4, 0x83},  {bar_layout_eighth, 8, 0x5a},
    {bar_layout_eighth, 9, 0x01},   {bar_layout_eighth, 20, 0x01}, {bar_layout_box, 60, 0x02},
    {bar_layout_box, 121, 0x02},    {bar_layout_box, 125, 0x02},   {bar_layout_thumb, 8, 0x73},
    {bar_layout_thumb, 60, 0x02},   {bar_layout_inc, 60, 0x02},    {bar_layout_dec, 60, 0x02},
    {bar_layout_owner, 129, 0x00},  {bar_layout_owner, 137, 0x02}, {bar_layout_owner, 138, 0x00},
    {bar_layout_owner, 139, 0x00},  {bar_layout_owner, 140, 0x00}, {bar_layout_first, 4, 0x83},
    {bar_layout_first, 8, 0x0e},    {bar_layout_first, 9, 0x01},   {bar_layout_second, 4, 0x83},
    {bar_layout_second, 8, 0x21},   {bar_layout_second, 9, 0x01},  {bar_layout_second, 20, 0x01},
    {bar_layout_third, 4, 0x83},    {bar_layout_third, 8, 0x34},   {bar_layout_third, 9, 0x01},
    {bar_layout_box, 125, 0x00},    {bar_layout_thumb, 8, 0xb6},   {bar_layout_owner, 137, 0x02},
    {bar_layout_owner, 138, 0x00},  {bar_layout_owner, 139, 0x00}, {bar_layout_owner, 140, 0x00},
    {bar_layout_first, 4, 0x14},    {bar_layout_first, 8, 0x2c},   {bar_layout_second, 4, 0x14},
    {bar_layout_second, 8, 0x3f},   {bar_layout_second, 20, 0x01}, {bar_layout_third, 4, 0x14},
    {bar_layout_third, 8, 0x52},    {bar_layout_box, 60, 0x02},    {bar_layout_box, 121, 0x03},
    {bar_layout_box, 125, 0x02},    {bar_layout_thumb, 8, 0x89},   {bar_layout_thumb, 60, 0x02},
    {bar_layout_inc, 60, 0x02},     {bar_layout_dec, 60, 0x02},    {bar_layout_owner, 137, 0x03},
    {bar_layout_owner, 138, 0x00},  {bar_layout_owner, 139, 0x00}, {bar_layout_owner, 140, 0x00},
    {bar_layout_first, 4, 0x14},    {bar_layout_first, 8, 0x16},   {bar_layout_first, 20, 0x00},
    {bar_layout_second, 4, 0x14},   {bar_layout_second, 8, 0x1c},  {bar_layout_second, 20, 0x01},
    {bar_layout_third, 4, 0x14},    {bar_layout_third, 8, 0x43},   {bar_layout_third, 20, 0x00},
    {bar_layout_fourth, 4, 0x14},   {bar_layout_fourth, 8, 0x52},  {bar_layout_fourth, 20, 0x01},
    {bar_layout_fifth, 4, 0x14},    {bar_layout_fifth, 8, 0x54},   {bar_layout_fifth, 20, 0x00},
};
// End of reference cases ytyhwvzkxg.

// Reference cases, generated: set jjqxxgmkvz, 2 cases. Do not edit by hand.
enum DialogShiftBuffer : int8_t {
    dialog_shift_box,
    dialog_shift_list,
    dialog_shift_thumb,
    dialog_shift_inc,
    dialog_shift_dec,
    dialog_shift_owner
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogShiftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogShiftCase {
    const char* name{};
    DialogShiftRef self{};
    int32_t dx{};
    int32_t dy{};
    int32_t box_bounds[4]{};
    int32_t thumb_bounds[4]{};
    int32_t inc_bounds[4]{};
    int32_t dec_bounds[4]{};
    int32_t owner_height{};
    int32_t owner_width{};
    int32_t owner_left{};
    int32_t owner_top{};
    /// Index into dialog_shift_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DialogShiftCase dialog_shift_cases[] = {
    {"View Map",
     {dialog_shift_box, 0},
     0,
     -1,
     {491, 266, 25, 98},
     {493, 320, 22, 22},
     {491, 266, 24, 21},
     {491, 342, 24, 21},
     97,
     389,
     128,
     265,
     0,
     4},
    {"Choose Map",
     {dialog_shift_box, 0},
     0,
     -1,
     {491, 266, 24, 97},
     {493, 320, 22, 22},
     {491, 266, 24, 21},
     {491, 342, 24, 21},
     97,
     387,
     129,
     265,
     4,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DialogShiftChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DialogShiftChange dialog_shift_changes[] = {
    {dialog_shift_box, 8, 0x08},
    {dialog_shift_thumb, 8, 0x3e},
    {dialog_shift_inc, 8, 0x08},
    {dialog_shift_dec, 8, 0x54},
    {dialog_shift_box, 8, 0x09},
    {dialog_shift_thumb, 8, 0x3f},
    {dialog_shift_inc, 8, 0x09},
    {dialog_shift_dec, 8, 0x55},
};
// End of reference cases jjqxxgmkvz.

Widget button(const char* name, const int32_t* bounds, const int32_t* face) {
    Widget child{};
    child.name.text = name;
    child.kind = Kind::scroll_button;
    child.x = bounds[0];
    child.y = bounds[1];
    child.width = bounds[2];
    child.height = bounds[3];
    child.enabled = 1;
    child.state = face[0];
    child.state_count = face[1];
    return child;
}

/// A list and its slider can have different installed heights. Moving the
/// parent moves every button by the displacement the track actually took.
void replay_shift(const DialogShiftCase& c) {
    Widget list{};
    list.x = c.owner_left;
    list.y = c.owner_top;
    list.width = c.owner_width;
    list.height = c.owner_height;
    std::array<KingdomsWindow, 4> expected{};
    const auto make = [&](int8_t id, const int32_t* bounds) {
        auto& window = expected[id == dialog_shift_box ? 0 : id - dialog_shift_thumb + 1];
        Widget item{};
        item.x = window.left = bounds[0];
        item.y = window.top = bounds[1];
        item.width = window.width = bounds[2];
        item.height = window.height = bounds[3];
        return item;
    };
    auto& slider = list.children.emplace_back(make(dialog_shift_box, c.box_bounds));
    slider.children.push_back(make(dialog_shift_thumb, c.thumb_bounds));
    slider.children.push_back(make(dialog_shift_inc, c.inc_bounds));
    slider.children.push_back(make(dialog_shift_dec, c.dec_bounds));
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = dialog_shift_changes[i];
        const auto id = change.buffer;
        auto& window = expected[id == dialog_shift_box ? 0 : id - dialog_shift_thumb + 1];
        reinterpret_cast<uint8_t*>(&window)[change.offset] = change.value;
    }
    oa::kingdoms::ui::screens_skirmish::move_children(list, c.dx, c.dy);
    for (size_t i = 0; i < expected.size(); ++i) {
        const auto& item = i == 0 ? slider : slider.children[i - 1];
        OA_CHECK(item.x == expected[i].left);
        OA_CHECK(item.y == expected[i].top);
        OA_CHECK(item.width == expected[i].width);
        OA_CHECK(item.height == expected[i].height);
    }
}

/// The list includes slots outside the active range. Neither their geometry
/// nor their shown flags should change when the active rows are laid out.
void replay_layout(Slider& slider, const BarLayoutCase& c) {
    KingdomsListBox list{};
    list.window.left = c.owner_left;
    list.window.top = c.owner_top;
    list.window.width = c.owner_width;
    list.window.height = c.owner_height;
    list.window.enabled = c.owner_shown;
    list.item_count = c.owner_items;
    list.first_visible = c.owner_start;
    list.last_visible = c.owner_last;
    list.rows_at_bottom = c.owner_bottom;
    list.hide_slider_only = c.owner_hide_bar;
    const auto row = [&](int32_t x, int32_t y, int32_t height, uint8_t shown) {
        KingdomsWindow item{};
        item.parent = oa::kingdoms::ui::screens_skirmish::window_reference(list, &list.window);
        item.left = x;
        item.top = y;
        item.height = height;
        item.enabled = shown;
        return item;
    };
    std::array rows{
        row(c.first_left, c.first_top, c.first_height, c.first_shown),
        row(c.second_left, c.second_top, c.second_height, c.second_shown),
        row(c.third_left, c.third_top, c.third_height, c.third_shown),
        row(c.fourth_left, c.fourth_top, c.fourth_height, c.fourth_shown),
        row(c.fifth_left, c.fifth_top, c.fifth_height, c.fifth_shown),
        row(c.sixth_left, c.sixth_top, c.sixth_height, c.sixth_shown),
        row(c.seventh_left, c.seventh_top, c.seventh_height, c.seventh_shown),
        row(c.eighth_left, c.eighth_top, c.eighth_height, c.eighth_shown),
    };
    auto expected_list = list;
    auto expected_rows = rows;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = bar_layout_changes[i];
        if (change.buffer == bar_layout_owner) {
            reinterpret_cast<uint8_t*>(&expected_list)[change.offset] = change.value;
        } else if (change.buffer >= bar_layout_first && change.buffer <= bar_layout_eighth) {
            auto& item = expected_rows[change.buffer - bar_layout_first];
            reinterpret_cast<uint8_t*>(&item)[change.offset] = change.value;
        }
    }
    slider.layout(list, std::span(rows).first(static_cast<size_t>(list.item_count)));
    OA_CHECK(std::memcmp(&list, &expected_list, sizeof list) == 0);
    for (size_t i = 0; i < rows.size(); ++i)
        OA_CHECK(std::memcmp(&rows[i], &expected_rows[i], sizeof(KingdomsWindow)) == 0);
}

template <class Case, class Change>
void replay(const Case& c, const Change* changes) {
    auto face = button("slider", c.box_bounds, c.box_face);
    face.kind = Kind::slider;
    face.maximum = c.box_maximum;
    face.step = c.box_page;
    face.value = c.box_index;
    face.children.push_back(button("sbutton", c.thumb_bounds, c.thumb_face));
    face.children.push_back(button("incbutton", c.inc_bounds, c.inc_face));
    face.children.push_back(button("decbutton", c.dec_bounds, c.dec_face));
    auto& thumb = face.children.front();
    Slider slider{};
    if (!slider.bind(face)) {
        OA_CHECK(false);
        return;
    }
    slider.units.repeat_count = c.box_repeats;
    OA_CHECK(slider.units.repeat_delay == c.box_delay);
    OA_CHECK(slider.units.window.left == c.box_bounds[0]);
    OA_CHECK(slider.units.window.top == c.box_bounds[1]);
    OA_CHECK(slider.units.window.width == c.box_bounds[2]);
    OA_CHECK(slider.units.window.height == c.box_bounds[3]);
    OA_CHECK(slider.units.window.state_index == c.box_face[0]);
    OA_CHECK(slider.units.window.state_count == c.box_face[1]);
    OA_CHECK(slider.units.value == c.box_index);
    OA_CHECK(slider.units.maximum == c.box_maximum);
    OA_CHECK(slider.units.step == c.box_page);
    auto expected = slider.units;
    if constexpr (std::is_same_v<Case, BarTrackCase>) {
        expected.track_start = c.box_press[0];
        expected.track_end = c.box_press[1];
    }
    KingdomsWindow expected_inc{};
    KingdomsWindow expected_dec{};
    expected_inc.state_index = c.inc_face[0];
    expected_dec.state_index = c.dec_face[0];
    KingdomsWindow expected_thumb{};
    expected_thumb.left = c.thumb_bounds[0];
    expected_thumb.top = c.thumb_bounds[1];
    expected_thumb.state_index = c.thumb_face[0];
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer == bar_page_box) {
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        } else if (change.buffer == bar_page_thumb) {
            reinterpret_cast<uint8_t*>(&expected_thumb)[change.offset] = change.value;
        } else if (change.buffer == bar_layout_inc) {
            reinterpret_cast<uint8_t*>(&expected_inc)[change.offset] = change.value;
        } else if (change.buffer == bar_layout_dec) {
            reinterpret_cast<uint8_t*>(&expected_dec)[change.offset] = change.value;
        } else if constexpr (std::is_same_v<Case, BarLayoutCase>) {
            OA_CHECK(
                change.buffer == bar_layout_owner ||
                (change.buffer >= bar_layout_first && change.buffer <= bar_layout_eighth)
            );
        } else {
            // The desktop drops its capture. Its old reference belongs to a
            // different store, so verify the release by attempting a move.
            OA_CHECK(change.buffer == bar_up_desk && change.value == 0);
        }
    }
    const bool horizontal = face.width > face.height;
    const auto along = horizontal ? c.msg_data[2] : c.msg_data[3];
    const auto across = horizontal ? c.msg_data[3] : c.msg_data[2];
    if constexpr (std::is_same_v<Case, BarTrackCase>) {
        OA_CHECK(slider.press(face, c.box_press[0], c.box_press[1]));
        OA_CHECK(slider.move(along, across) == (c.result != 0));
    } else if constexpr (std::is_same_v<Case, BarLayoutCase>) {
        replay_layout(slider, c);
        OA_CHECK(face.enabled == expected.window.enabled);
        OA_CHECK(face.children[1].state == expected_inc.state_index);
        OA_CHECK(face.children[2].state == expected_dec.state_index);
        if (!expected.window.enabled || !expected.window.state_index) {
            OA_CHECK(!slider.press(thumb, thumb.y));
            for (const auto& key : bar_key_cases)
                OA_CHECK(!slider.key(key.msg_data[1]));
        }
    } else if constexpr (std::is_same_v<Case, BarPositionCase>) {
        slider.position(c.value);
    } else if constexpr (std::is_same_v<Case, BarPageCase>) {
        OA_CHECK(slider.press(face, along, across) == (c.result != 0));
    } else if constexpr (std::is_same_v<Case, BarArrowCase>) {
        auto& arrow = face.children[c.note_source.buffer == bar_arrow_inc ? 1 : 2];
        OA_CHECK(slider.press(arrow, arrow.x, arrow.y));
    } else if constexpr (std::is_same_v<Case, BarDragCase>) {
        OA_CHECK(slider.press(thumb, horizontal ? thumb.x : thumb.y));
        OA_CHECK(slider.move(along, across) == (c.result != 0));
    } else if constexpr (std::is_same_v<Case, BarKeyCase>) {
        // SDL sends Page Up, Page Down, Left, Up, Right and Down in this order.
        constexpr uint32_t device[] = {
            0x4000004b, 0x4000004e, 0x40000050, 0x40000052, 0x4000004f, 0x40000051
        };
        const auto index = c.msg_data[1] - 401;
        OA_CHECK(index >= 0 && index < 6);
        if (index < 0 || index >= 6)
            return;
        namespace app = oa::kingdoms::app;
        const auto code = app::setup_key(app::menu_key(device[index]));
        OA_CHECK(code == c.msg_data[1]);
        OA_CHECK(slider.key(code) == (c.result != 0));
    } else {
        if constexpr (std::is_same_v<Case, BarUpCase>) {
            OA_CHECK(slider.press(face, along, across));
            expected.track_start = c.msg_data[2];
            expected.track_end = c.msg_data[3];
        } else {
            OA_CHECK(slider.press(thumb, along, across));
        }
        OA_CHECK(slider.release() == (c.result != 0));
        OA_CHECK(!slider.move(along, across));
        OA_CHECK(!slider.release());
    }
    OA_CHECK(std::memcmp(&slider.units, &expected, sizeof(KingdomsSlider)) == 0);
    OA_CHECK(face.state == expected.window.state_index);
    OA_CHECK(face.value == expected.value);
    OA_CHECK(face.maximum == expected.maximum);
    OA_CHECK(thumb.x == expected_thumb.left);
    OA_CHECK(thumb.y == expected_thumb.top);
    OA_CHECK(thumb.state == expected_thumb.state_index);
}

// A malformed or incomplete panel must fail before it can take capture.
void invalid_tracks() {
    const auto& c = bar_page_cases[0];
    auto face = button("slider", c.box_bounds, c.box_face);
    face.kind = Kind::slider;
    face.maximum = c.box_maximum;
    face.step = c.box_page;
    face.value = c.box_index;
    face.children.push_back(button("sbutton", c.thumb_bounds, c.thumb_face));
    face.children.push_back(button("incbutton", c.inc_bounds, c.inc_face));
    face.children.push_back(button("decbutton", c.dec_bounds, c.dec_face));
    Slider slider{};
    OA_CHECK(!slider.press(face, face.x));
    OA_CHECK(!slider.move(face.x));
    OA_CHECK(!slider.release());
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    for (const auto& part : face.children) {
        auto missing = face;
        std::erase_if(missing.children, [&](const Widget& w) {
            return w.name.text == part.name.text;
        });
        OA_CHECK(!slider.bind(missing));
    }
    auto disabled = face;
    disabled.state = 0;
    OA_CHECK(slider.bind(disabled));
    OA_CHECK(!slider.press(disabled.children[0], disabled.children[0].x));
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    disabled = face;
    disabled.enabled = 0;
    OA_CHECK(slider.bind(disabled));
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    OA_CHECK(!slider.press(disabled.children[0], disabled.children[0].x));
    auto no_range = face;
    no_range.maximum = 0;
    OA_CHECK(!slider.bind(no_range));
    for (const auto& key : bar_key_cases)
        OA_CHECK(!slider.key(key.msg_data[1]));
    auto bad = face;
    bad.children.front().x = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().width = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().height = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().y = -1;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().y = INT32_MAX;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children.front().x = INT32_MAX;
    OA_CHECK(!slider.bind(bad));
    bad = face;
    bad.children[1].x = bad.children[2].x;
    OA_CHECK(!slider.bind(bad));
    bad.children[1].x = bad.children[2].x + bad.children[2].width + bad.children[0].width;
    OA_CHECK(!slider.bind(bad));
    ++bad.children[1].x;
    OA_CHECK(slider.bind(bad));
    OA_CHECK(!slider.press(face.children[0], face.children[0].x));
    OA_CHECK(!slider.key(400));
    OA_CHECK(!slider.key(407));
    bad.children[0].enabled = 0;
    OA_CHECK(!slider.press(bad.children[0], bad.children[0].x));
    // A zero limit disables the bar. A negative limit is the only other empty range.
    auto ranged = face;
    ranged.state = 2;
    OA_CHECK(slider.bind(ranged));
    OA_CHECK(slider.units.window.state_index == 2);
    slider.range(0);
    OA_CHECK(slider.units.window.state_index == 0);
}

} // namespace

int main() {
    for (const auto& c : bar_position_cases)
        replay(c, bar_position_changes);
    for (const auto& c : bar_page_cases)
        replay(c, bar_page_changes);
    for (const auto& c : bar_arrow_cases)
        replay(c, bar_arrow_changes);
    for (const auto& c : bar_drag_cases)
        replay(c, bar_drag_changes);
    for (const auto& c : bar_key_cases)
        replay(c, bar_key_changes);
    for (const auto& c : bar_up_cases)
        replay(c, bar_up_changes);
    for (const auto& c : bar_lift_cases)
        replay(c, bar_lift_changes);
    for (const auto& c : bar_track_cases)
        replay(c, bar_track_changes);
    for (const auto& c : bar_layout_cases)
        replay(c, bar_layout_changes);
    for (const auto& c : dialog_shift_cases)
        replay_shift(c);
    invalid_tracks();
    return oa::test::check_exit_status();
}
