// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message box lifetime, the house screen overlay and both page sliders, against cases recorded
// from the original program.
#include "oa/kingdoms/ui/gui/widget_draw.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set hsgjkhmgnr, 5 cases. Do not edit by hand.
enum MessageBoxCloseBuffer : int8_t { message_box_close_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MessageBoxCloseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MessageBoxCloseCase {
    const char* name{};
    MessageBoxCloseRef object{};
    uint8_t box_draw_flag_on_close{};
    /// Index into message_box_close_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into message_box_close_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MessageBoxCloseCase message_box_close_cases[] = {
    {"flag 0", {message_box_close_box, 0}, 0u, 0, 4, 0, 6},
    {"flag 1", {message_box_close_box, 0}, 1u, 4, 4, 6, 6},
    {"flag 2", {message_box_close_box, 0}, 2u, 8, 4, 12, 6},
    {"flag 128", {message_box_close_box, 0}, 128u, 12, 4, 18, 6},
    {"flag 255", {message_box_close_box, 0}, 255u, 16, 4, 24, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MessageBoxCloseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MessageBoxCloseChange message_box_close_changes[] = {
    {message_box_close_box, 0, 0x84}, {message_box_close_box, 1, 0xce},
    {message_box_close_box, 2, 0x5e}, {message_box_close_box, 3, 0x00},
    {message_box_close_box, 0, 0x84}, {message_box_close_box, 1, 0xce},
    {message_box_close_box, 2, 0x5e}, {message_box_close_box, 3, 0x00},
    {message_box_close_box, 0, 0x84}, {message_box_close_box, 1, 0xce},
    {message_box_close_box, 2, 0x5e}, {message_box_close_box, 3, 0x00},
    {message_box_close_box, 0, 0x84}, {message_box_close_box, 1, 0xce},
    {message_box_close_box, 2, 0x5e}, {message_box_close_box, 3, 0x00},
    {message_box_close_box, 0, 0x84}, {message_box_close_box, 1, 0xce},
    {message_box_close_box, 2, 0x5e}, {message_box_close_box, 3, 0x00},
};

enum MessageBoxCloseCalled : uint8_t {
    message_box_close_calls_get_lock,
    message_box_close_calls_lock,
    message_box_close_calls_clear,
    message_box_close_calls_set,
    message_box_close_calls_unlock,
    message_box_close_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MessageBoxCloseCall {
    MessageBoxCloseCalled called{};
    uint8_t argument_count{};
    MessageBoxCloseRef arguments[1]{};
    MessageBoxCloseRef result{};
};

inline constexpr MessageBoxCloseCall message_box_close_calls[] = {
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_lock, 1, {{-1, 289406976}}, {-1, 305397760}},
    {message_box_close_calls_clear, 1, {{-1, 305397760}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_unlock, 1, {{-1, 289406976}}, {-1, 0}},
    {message_box_close_calls_release, 1, {{message_box_close_box, 0}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_lock, 1, {{-1, 289406976}}, {-1, 305397760}},
    {message_box_close_calls_set, 1, {{-1, 305397760}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_unlock, 1, {{-1, 289406976}}, {-1, 0}},
    {message_box_close_calls_release, 1, {{message_box_close_box, 0}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_lock, 1, {{-1, 289406976}}, {-1, 305397760}},
    {message_box_close_calls_set, 1, {{-1, 305397760}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_unlock, 1, {{-1, 289406976}}, {-1, 0}},
    {message_box_close_calls_release, 1, {{message_box_close_box, 0}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_lock, 1, {{-1, 289406976}}, {-1, 305397760}},
    {message_box_close_calls_set, 1, {{-1, 305397760}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_unlock, 1, {{-1, 289406976}}, {-1, 0}},
    {message_box_close_calls_release, 1, {{message_box_close_box, 0}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_lock, 1, {{-1, 289406976}}, {-1, 305397760}},
    {message_box_close_calls_set, 1, {{-1, 305397760}}, {-1, 0}},
    {message_box_close_calls_get_lock, 0, {}, {-1, 289406976}},
    {message_box_close_calls_unlock, 1, {{-1, 289406976}}, {-1, 0}},
    {message_box_close_calls_release, 1, {{message_box_close_box, 0}}, {-1, 0}},
};
// End of reference cases hsgjkhmgnr.

// Reference cases, generated: set svwysnvrhw, 32 cases. Do not edit by hand.
enum HouseDrawBuffer : int8_t { house_draw_console };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HouseDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HouseDrawCase {
    const char* name{};
    HouseDrawRef object{};
    uint8_t console_overlay{};
    int32_t console_brush{};
    uint8_t result{};
    /// Index into house_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HouseDrawCase house_draw_cases[] = {
    {"overlay 0 shown 1 brush 17", {house_draw_console, 0}, 0u, 17, 165u, 0, 1},
    {"overlay 0 shown 1 brush -1", {house_draw_console, 0}, 0u, -1, 165u, 1, 1},
    {"overlay 0 shown 0 brush 17", {house_draw_console, 0}, 0u, 17, 165u, 2, 1},
    {"overlay 0 shown 0 brush -1", {house_draw_console, 0}, 0u, -1, 165u, 3, 1},
    {"overlay 0 shown ff00 brush 17", {house_draw_console, 0}, 0u, 17, 165u, 4, 1},
    {"overlay 0 shown ff00 brush -1", {house_draw_console, 0}, 0u, -1, 165u, 5, 1},
    {"overlay 0 shown 100 brush 17", {house_draw_console, 0}, 0u, 17, 165u, 6, 1},
    {"overlay 0 shown 100 brush -1", {house_draw_console, 0}, 0u, -1, 165u, 7, 1},
    {"overlay 1 shown 1 brush 17", {house_draw_console, 0}, 1u, 17, 165u, 8, 5},
    {"overlay 1 shown 1 brush -1", {house_draw_console, 0}, 1u, -1, 165u, 13, 5},
    {"overlay 1 shown 0 brush 17", {house_draw_console, 0}, 1u, 17, 165u, 18, 2},
    {"overlay 1 shown 0 brush -1", {house_draw_console, 0}, 1u, -1, 165u, 20, 2},
    {"overlay 1 shown ff00 brush 17", {house_draw_console, 0}, 1u, 17, 165u, 22, 2},
    {"overlay 1 shown ff00 brush -1", {house_draw_console, 0}, 1u, -1, 165u, 24, 2},
    {"overlay 1 shown 100 brush 17", {house_draw_console, 0}, 1u, 17, 165u, 26, 2},
    {"overlay 1 shown 100 brush -1", {house_draw_console, 0}, 1u, -1, 165u, 28, 2},
    {"overlay 2 shown 1 brush 17", {house_draw_console, 0}, 2u, 17, 165u, 30, 5},
    {"overlay 2 shown 1 brush -1", {house_draw_console, 0}, 2u, -1, 165u, 35, 5},
    {"overlay 2 shown 0 brush 17", {house_draw_console, 0}, 2u, 17, 165u, 40, 2},
    {"overlay 2 shown 0 brush -1", {house_draw_console, 0}, 2u, -1, 165u, 42, 2},
    {"overlay 2 shown ff00 brush 17", {house_draw_console, 0}, 2u, 17, 165u, 44, 2},
    {"overlay 2 shown ff00 brush -1", {house_draw_console, 0}, 2u, -1, 165u, 46, 2},
    {"overlay 2 shown 100 brush 17", {house_draw_console, 0}, 2u, 17, 165u, 48, 2},
    {"overlay 2 shown 100 brush -1", {house_draw_console, 0}, 2u, -1, 165u, 50, 2},
    {"overlay 255 shown 1 brush 17", {house_draw_console, 0}, 255u, 17, 165u, 52, 5},
    {"overlay 255 shown 1 brush -1", {house_draw_console, 0}, 255u, -1, 165u, 57, 5},
    {"overlay 255 shown 0 brush 17", {house_draw_console, 0}, 255u, 17, 165u, 62, 2},
    {"overlay 255 shown 0 brush -1", {house_draw_console, 0}, 255u, -1, 165u, 64, 2},
    {"overlay 255 shown ff00 brush 17", {house_draw_console, 0}, 255u, 17, 165u, 66, 2},
    {"overlay 255 shown ff00 brush -1", {house_draw_console, 0}, 255u, -1, 165u, 68, 2},
    {"overlay 255 shown 100 brush 17", {house_draw_console, 0}, 255u, 17, 165u, 70, 2},
    {"overlay 255 shown 100 brush -1", {house_draw_console, 0}, 255u, -1, 165u, 72, 2},
};

enum HouseDrawCalled : uint8_t {
    house_draw_calls_dialog,
    house_draw_calls_shown,
    house_draw_calls_height,
    house_draw_calls_width,
    house_draw_calls_fill
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HouseDrawCall {
    HouseDrawCalled called{};
    uint8_t argument_count{};
    HouseDrawRef arguments[5]{};
    HouseDrawRef result{};
};

inline constexpr HouseDrawCall house_draw_calls[] = {
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 1}},
    {house_draw_calls_height, 0, {}, {-1, 601}},
    {house_draw_calls_width, 0, {}, {-1, 803}},
    {house_draw_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 803}, {-1, 601}, {-1, 17}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 1}},
    {house_draw_calls_height, 0, {}, {-1, 601}},
    {house_draw_calls_width, 0, {}, {-1, 803}},
    {house_draw_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 803}, {-1, 601}, {-1, 4294967295}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 65280}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 65280}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 256}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 256}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 1}},
    {house_draw_calls_height, 0, {}, {-1, 601}},
    {house_draw_calls_width, 0, {}, {-1, 803}},
    {house_draw_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 803}, {-1, 601}, {-1, 17}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 1}},
    {house_draw_calls_height, 0, {}, {-1, 601}},
    {house_draw_calls_width, 0, {}, {-1, 803}},
    {house_draw_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 803}, {-1, 601}, {-1, 4294967295}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 65280}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 65280}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 256}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 256}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 1}},
    {house_draw_calls_height, 0, {}, {-1, 601}},
    {house_draw_calls_width, 0, {}, {-1, 803}},
    {house_draw_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 803}, {-1, 601}, {-1, 17}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 1}},
    {house_draw_calls_height, 0, {}, {-1, 601}},
    {house_draw_calls_width, 0, {}, {-1, 803}},
    {house_draw_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 803}, {-1, 601}, {-1, 4294967295}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 0}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 65280}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 65280}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 256}},
    {house_draw_calls_dialog, 1, {{house_draw_console, 0}}, {-1, 1193381}},
    {house_draw_calls_shown, 1, {{house_draw_console, 0}}, {-1, 256}},
};
// End of reference cases svwysnvrhw.

// Reference cases, generated: set vpmkxtwmkh, 28 cases. Do not edit by hand.
enum PageScrollBuffer : int8_t { page_scroll_view, page_scroll_slider };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageScrollRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PageScrollCase {
    const char* name{};
    PageScrollRef object{};
    int32_t content{};
    PageScrollRef view_slider_link{};
    int32_t view_visible_height{};
    /// Index into page_scroll_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_scroll_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PageScrollCase page_scroll_cases[] = {
    {"height 239 content 237",
     {page_scroll_view, 0},
     237,
     {page_scroll_slider, 0},
     239,
     0,
     9,
     0,
     3},
    {"height 239 content 238",
     {page_scroll_view, 0},
     238,
     {page_scroll_slider, 0},
     239,
     9,
     9,
     3,
     3},
    {"height 239 content 239",
     {page_scroll_view, 0},
     239,
     {page_scroll_slider, 0},
     239,
     18,
     9,
     6,
     3},
    {"height 239 content 240",
     {page_scroll_view, 0},
     240,
     {page_scroll_slider, 0},
     239,
     27,
     9,
     9,
     3},
    {"height 239 content 241",
     {page_scroll_view, 0},
     241,
     {page_scroll_slider, 0},
     239,
     36,
     9,
     12,
     3},
    {"height 239 content 242",
     {page_scroll_view, 0},
     242,
     {page_scroll_slider, 0},
     239,
     45,
     9,
     15,
     3},
    {"height 239 content 243",
     {page_scroll_view, 0},
     243,
     {page_scroll_slider, 0},
     239,
     54,
     9,
     18,
     3},
    {"height 239 content 244",
     {page_scroll_view, 0},
     244,
     {page_scroll_slider, 0},
     239,
     63,
     9,
     21,
     3},
    {"height 239 content 245",
     {page_scroll_view, 0},
     245,
     {page_scroll_slider, 0},
     239,
     72,
     9,
     24,
     3},
    {"height 239 content 246",
     {page_scroll_view, 0},
     246,
     {page_scroll_slider, 0},
     239,
     81,
     9,
     27,
     3},
    {"height 0 content 0", {page_scroll_view, 0}, 0, {page_scroll_slider, 0}, 0, 90, 9, 30, 3},
    {"height 0 content 1", {page_scroll_view, 0}, 1, {page_scroll_slider, 0}, 0, 99, 9, 33, 3},
    {"height 0 content 2", {page_scroll_view, 0}, 2, {page_scroll_slider, 0}, 0, 108, 9, 36, 3},
    {"height 0 content 3", {page_scroll_view, 0}, 3, {page_scroll_slider, 0}, 0, 117, 9, 39, 3},
    {"height 0 content 4", {page_scroll_view, 0}, 4, {page_scroll_slider, 0}, 0, 126, 9, 42, 3},
    {"height 5 content 300", {page_scroll_view, 0}, 300, {page_scroll_slider, 0}, 5, 135, 9, 45, 3},
    {"height -4 content -3", {page_scroll_view, 0}, -3, {page_scroll_slider, 0}, -4, 144, 9, 48, 3},
    {"height -4 content 0", {page_scroll_view, 0}, 0, {page_scroll_slider, 0}, -4, 153, 9, 51, 3},
    {"height 7 content -100",
     {page_scroll_view, 0},
     -100,
     {page_scroll_slider, 0},
     7,
     162,
     9,
     54,
     3},
    {"height 1000 content 1001",
     {page_scroll_view, 0},
     1001,
     {page_scroll_slider, 0},
     1000,
     171,
     9,
     57,
     3},
    {"height 1000 content 1002",
     {page_scroll_view, 0},
     1002,
     {page_scroll_slider, 0},
     1000,
     180,
     9,
     60,
     3},
    {"height 1000 content 1003",
     {page_scroll_view, 0},
     1003,
     {page_scroll_slider, 0},
     1000,
     189,
     9,
     63,
     3},
    {"height 2147483647 content 2147483647",
     {page_scroll_view, 0},
     2147483647,
     {page_scroll_slider, 0},
     2147483647,
     198,
     9,
     66,
     3},
    {"height -2 content 2147483647",
     {page_scroll_view, 0},
     2147483647,
     {page_scroll_slider, 0},
     -2,
     207,
     9,
     69,
     3},
    {"height -2 content 2147483646",
     {page_scroll_view, 0},
     2147483646,
     {page_scroll_slider, 0},
     -2,
     216,
     9,
     72,
     3},
    {"height -2147483648 content 2147483647",
     {page_scroll_view, 0},
     2147483647,
     {page_scroll_slider, 0},
     (-2147483647 - 1),
     225,
     9,
     75,
     3},
    {"height 2147483647 content -2147483648",
     {page_scroll_view, 0},
     (-2147483647 - 1),
     {page_scroll_slider, 0},
     2147483647,
     234,
     9,
     78,
     3},
    {"height 100 content 2147483647",
     {page_scroll_view, 0},
     2147483647,
     {page_scroll_slider, 0},
     100,
     243,
     9,
     81,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageScrollChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PageScrollChange page_scroll_changes[] = {
    {page_scroll_view, 330806, 0x00}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x00}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x00},   {page_scroll_view, 330806, 0x00},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x00},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x00},
    {page_scroll_view, 330806, 0x00}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x00}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x00},   {page_scroll_view, 330806, 0x01},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x01},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x02}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x02}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0x03},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x03},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x04}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x04}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0x05},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x05},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x06}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x06}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0x07},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x07},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x00}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x00}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x00},   {page_scroll_view, 330806, 0x01},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x01},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x02}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x02}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0x03},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x03},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x04}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x04}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0x27},
    {page_scroll_view, 330807, 0x01}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x27},
    {page_scroll_view, 330811, 0x01}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x01}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x01}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0x04},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x04},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x00}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x00}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x00},   {page_scroll_view, 330806, 0x01},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x01},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x02}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x02}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0x03},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x00}, {page_scroll_view, 330810, 0x03},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x00}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x00}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x00}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x00},   {page_scroll_view, 330806, 0x01},
    {page_scroll_view, 330807, 0x00}, {page_scroll_view, 330808, 0x00},
    {page_scroll_view, 330809, 0x80}, {page_scroll_view, 330810, 0x01},
    {page_scroll_view, 330811, 0x00}, {page_scroll_view, 330812, 0x00},
    {page_scroll_view, 330813, 0x80}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x00}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x80},
    {page_scroll_view, 330810, 0x00}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x80},
    {page_scroll_slider, 20, 0x01},   {page_scroll_view, 330806, 0xff},
    {page_scroll_view, 330807, 0xff}, {page_scroll_view, 330808, 0xff},
    {page_scroll_view, 330809, 0xff}, {page_scroll_view, 330810, 0xff},
    {page_scroll_view, 330811, 0xff}, {page_scroll_view, 330812, 0xff},
    {page_scroll_view, 330813, 0xff}, {page_scroll_slider, 20, 0x01},
    {page_scroll_view, 330806, 0x00}, {page_scroll_view, 330807, 0x00},
    {page_scroll_view, 330808, 0x00}, {page_scroll_view, 330809, 0x00},
    {page_scroll_view, 330810, 0x00}, {page_scroll_view, 330811, 0x00},
    {page_scroll_view, 330812, 0x00}, {page_scroll_view, 330813, 0x00},
    {page_scroll_slider, 20, 0x00},   {page_scroll_view, 330806, 0x9b},
    {page_scroll_view, 330807, 0xff}, {page_scroll_view, 330808, 0xff},
    {page_scroll_view, 330809, 0x7f}, {page_scroll_view, 330810, 0x9b},
    {page_scroll_view, 330811, 0xff}, {page_scroll_view, 330812, 0xff},
    {page_scroll_view, 330813, 0x7f}, {page_scroll_slider, 20, 0x01},
};

enum PageScrollCalled : uint8_t {
    page_scroll_calls_range,
    page_scroll_calls_index,
    page_scroll_calls_enable,
    page_scroll_calls_disable
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageScrollCall {
    PageScrollCalled called{};
    uint8_t argument_count{};
    PageScrollRef arguments[2]{};
    PageScrollRef result{};
};

inline constexpr PageScrollCall page_scroll_calls[] = {
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_disable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_disable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_disable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_disable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 98}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 98}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_disable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_disable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {page_scroll_calls_disable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
    {page_scroll_calls_range, 2, {{page_scroll_slider, 0}, {-1, 715827849}}, {-1, 0}},
    {page_scroll_calls_index, 2, {{page_scroll_slider, 0}, {-1, 715827849}}, {-1, 0}},
    {page_scroll_calls_enable, 1, {{page_scroll_slider, 0}}, {-1, 0}},
};
// End of reference cases vpmkxtwmkh.

// Reference cases, generated: set mtzwjzhmjm, 28 cases. Do not edit by hand.
enum PanelScrollBuffer : int8_t { panel_scroll_view, panel_scroll_slider };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelScrollRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanelScrollCase {
    const char* name{};
    PanelScrollRef object{};
    int32_t content{};
    PanelScrollRef view_slider_link{};
    int32_t view_visible_height{};
    /// Index into panel_scroll_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into panel_scroll_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanelScrollCase panel_scroll_cases[] = {
    {"height 239 content 237",
     {panel_scroll_view, 0},
     237,
     {panel_scroll_slider, 0},
     239,
     0,
     9,
     0,
     3},
    {"height 239 content 238",
     {panel_scroll_view, 0},
     238,
     {panel_scroll_slider, 0},
     239,
     9,
     9,
     3,
     3},
    {"height 239 content 239",
     {panel_scroll_view, 0},
     239,
     {panel_scroll_slider, 0},
     239,
     18,
     9,
     6,
     3},
    {"height 239 content 240",
     {panel_scroll_view, 0},
     240,
     {panel_scroll_slider, 0},
     239,
     27,
     9,
     9,
     3},
    {"height 239 content 241",
     {panel_scroll_view, 0},
     241,
     {panel_scroll_slider, 0},
     239,
     36,
     9,
     12,
     3},
    {"height 239 content 242",
     {panel_scroll_view, 0},
     242,
     {panel_scroll_slider, 0},
     239,
     45,
     9,
     15,
     3},
    {"height 239 content 243",
     {panel_scroll_view, 0},
     243,
     {panel_scroll_slider, 0},
     239,
     54,
     9,
     18,
     3},
    {"height 239 content 244",
     {panel_scroll_view, 0},
     244,
     {panel_scroll_slider, 0},
     239,
     63,
     9,
     21,
     3},
    {"height 239 content 245",
     {panel_scroll_view, 0},
     245,
     {panel_scroll_slider, 0},
     239,
     72,
     9,
     24,
     3},
    {"height 239 content 246",
     {panel_scroll_view, 0},
     246,
     {panel_scroll_slider, 0},
     239,
     81,
     9,
     27,
     3},
    {"height 0 content 0", {panel_scroll_view, 0}, 0, {panel_scroll_slider, 0}, 0, 90, 9, 30, 3},
    {"height 0 content 1", {panel_scroll_view, 0}, 1, {panel_scroll_slider, 0}, 0, 99, 9, 33, 3},
    {"height 0 content 2", {panel_scroll_view, 0}, 2, {panel_scroll_slider, 0}, 0, 108, 9, 36, 3},
    {"height 0 content 3", {panel_scroll_view, 0}, 3, {panel_scroll_slider, 0}, 0, 117, 9, 39, 3},
    {"height 0 content 4", {panel_scroll_view, 0}, 4, {panel_scroll_slider, 0}, 0, 126, 9, 42, 3},
    {"height 5 content 300",
     {panel_scroll_view, 0},
     300,
     {panel_scroll_slider, 0},
     5,
     135,
     9,
     45,
     3},
    {"height -4 content -3",
     {panel_scroll_view, 0},
     -3,
     {panel_scroll_slider, 0},
     -4,
     144,
     9,
     48,
     3},
    {"height -4 content 0", {panel_scroll_view, 0}, 0, {panel_scroll_slider, 0}, -4, 153, 9, 51, 3},
    {"height 7 content -100",
     {panel_scroll_view, 0},
     -100,
     {panel_scroll_slider, 0},
     7,
     162,
     9,
     54,
     3},
    {"height 1000 content 1001",
     {panel_scroll_view, 0},
     1001,
     {panel_scroll_slider, 0},
     1000,
     171,
     9,
     57,
     3},
    {"height 1000 content 1002",
     {panel_scroll_view, 0},
     1002,
     {panel_scroll_slider, 0},
     1000,
     180,
     9,
     60,
     3},
    {"height 1000 content 1003",
     {panel_scroll_view, 0},
     1003,
     {panel_scroll_slider, 0},
     1000,
     189,
     9,
     63,
     3},
    {"height 2147483647 content 2147483647",
     {panel_scroll_view, 0},
     2147483647,
     {panel_scroll_slider, 0},
     2147483647,
     198,
     9,
     66,
     3},
    {"height -2 content 2147483647",
     {panel_scroll_view, 0},
     2147483647,
     {panel_scroll_slider, 0},
     -2,
     207,
     9,
     69,
     3},
    {"height -2 content 2147483646",
     {panel_scroll_view, 0},
     2147483646,
     {panel_scroll_slider, 0},
     -2,
     216,
     9,
     72,
     3},
    {"height -2147483648 content 2147483647",
     {panel_scroll_view, 0},
     2147483647,
     {panel_scroll_slider, 0},
     (-2147483647 - 1),
     225,
     9,
     75,
     3},
    {"height 2147483647 content -2147483648",
     {panel_scroll_view, 0},
     (-2147483647 - 1),
     {panel_scroll_slider, 0},
     2147483647,
     234,
     9,
     78,
     3},
    {"height 100 content 2147483647",
     {panel_scroll_view, 0},
     2147483647,
     {panel_scroll_slider, 0},
     100,
     243,
     9,
     81,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PanelScrollChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PanelScrollChange panel_scroll_changes[] = {
    {panel_scroll_view, 328749, 0x00}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x00}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x00},   {panel_scroll_view, 328749, 0x00},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x00},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x00},
    {panel_scroll_view, 328749, 0x00}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x00}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x00},   {panel_scroll_view, 328749, 0x01},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x01},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x02}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x02}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0x03},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x03},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x04}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x04}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0x05},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x05},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x06}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x06}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0x07},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x07},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x00}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x00}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x00},   {panel_scroll_view, 328749, 0x01},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x01},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x02}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x02}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0x03},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x03},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x04}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x04}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0x27},
    {panel_scroll_view, 328750, 0x01}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x27},
    {panel_scroll_view, 328754, 0x01}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x01}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x01}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0x04},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x04},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x00}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x00}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x00},   {panel_scroll_view, 328749, 0x01},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x01},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x02}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x02}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0x03},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x00}, {panel_scroll_view, 328753, 0x03},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x00}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x00}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x00}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x00},   {panel_scroll_view, 328749, 0x01},
    {panel_scroll_view, 328750, 0x00}, {panel_scroll_view, 328751, 0x00},
    {panel_scroll_view, 328752, 0x80}, {panel_scroll_view, 328753, 0x01},
    {panel_scroll_view, 328754, 0x00}, {panel_scroll_view, 328755, 0x00},
    {panel_scroll_view, 328756, 0x80}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x00}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x80},
    {panel_scroll_view, 328753, 0x00}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x80},
    {panel_scroll_slider, 20, 0x01},   {panel_scroll_view, 328749, 0xff},
    {panel_scroll_view, 328750, 0xff}, {panel_scroll_view, 328751, 0xff},
    {panel_scroll_view, 328752, 0xff}, {panel_scroll_view, 328753, 0xff},
    {panel_scroll_view, 328754, 0xff}, {panel_scroll_view, 328755, 0xff},
    {panel_scroll_view, 328756, 0xff}, {panel_scroll_slider, 20, 0x01},
    {panel_scroll_view, 328749, 0x00}, {panel_scroll_view, 328750, 0x00},
    {panel_scroll_view, 328751, 0x00}, {panel_scroll_view, 328752, 0x00},
    {panel_scroll_view, 328753, 0x00}, {panel_scroll_view, 328754, 0x00},
    {panel_scroll_view, 328755, 0x00}, {panel_scroll_view, 328756, 0x00},
    {panel_scroll_slider, 20, 0x00},   {panel_scroll_view, 328749, 0x9b},
    {panel_scroll_view, 328750, 0xff}, {panel_scroll_view, 328751, 0xff},
    {panel_scroll_view, 328752, 0x7f}, {panel_scroll_view, 328753, 0x9b},
    {panel_scroll_view, 328754, 0xff}, {panel_scroll_view, 328755, 0xff},
    {panel_scroll_view, 328756, 0x7f}, {panel_scroll_slider, 20, 0x01},
};

enum PanelScrollCalled : uint8_t {
    panel_scroll_calls_range,
    panel_scroll_calls_index,
    panel_scroll_calls_enable,
    panel_scroll_calls_disable
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelScrollCall {
    PanelScrollCalled called{};
    uint8_t argument_count{};
    PanelScrollRef arguments[2]{};
    PanelScrollRef result{};
};

inline constexpr PanelScrollCall panel_scroll_calls[] = {
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_disable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_disable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_disable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 2}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_disable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 98}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 98}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_disable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 1}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_disable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 3579139414}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 0}}, {-1, 0}},
    {panel_scroll_calls_disable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
    {panel_scroll_calls_range, 2, {{panel_scroll_slider, 0}, {-1, 715827849}}, {-1, 0}},
    {panel_scroll_calls_index, 2, {{panel_scroll_slider, 0}, {-1, 715827849}}, {-1, 0}},
    {panel_scroll_calls_enable, 1, {{panel_scroll_slider, 0}}, {-1, 0}},
};
// End of reference cases mtzwjzhmjm.

/// The byte every buffer holds before a case sets its fields.
constexpr unsigned char k_fill = 0xa5;

/// A number as a reference holds it: the plain-number buffer and the unsigned value.
template <class Ref>
Ref number(int32_t value) {
    return {-1, static_cast<uint32_t>(value)};
}

/// Hands out the recorded calls one by one and checks each against what the engine made.
template <class Call, class Ref>
struct Replay {
    const Call* next{};
    uint32_t remaining{};

    Ref take(int which, std::initializer_list<Ref> words) {
        OA_CHECK(remaining != 0);
        if (remaining == 0) {
            return {-1, 0};
        }
        const Call& call = *next++;
        --remaining;
        OA_CHECK(static_cast<int>(call.called) == which);
        OA_CHECK(words.size() == call.argument_count);
        std::size_t index = 0;
        for (const auto word : words) {
            if (index >= call.argument_count) {
                break;
            }
            OA_CHECK(call.arguments[index].buffer == word.buffer);
            OA_CHECK(call.arguments[index].offset == word.offset);
            ++index;
        }
        return call.result;
    }
};

/// Applies the recorded changes of one buffer to the bytes the case started with.
template <class Case, class Change, std::size_t Count>
void apply_changes(
    unsigned char* bytes,
    std::size_t size,
    int8_t buffer,
    const Case& row,
    const Change (&changes)[Count]
) {
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < size);
            if (change.offset < size) {
                bytes[change.offset] = change.value;
            }
        }
    }
}

struct Lifetime {
    MessageBox* box{};
    oa_ref32 box_table{};
    oa_ref32 dialog_table{};
    Replay<MessageBoxCloseCall, MessageBoxCloseRef> calls{};
};

oa_ref32 reference_of(const MessageBoxCloseRef& ref) {
    OA_CHECK(ref.buffer == -1);
    return static_cast<oa_ref32>(ref.offset);
}

void close_boxes() {
    for (const auto& row : message_box_close_cases) {
        std::array<unsigned char, sizeof(MessageBox)> before{};
        before.fill(k_fill);
        MessageBox box{};
        std::memcpy(static_cast<void*>(&box), before.data(), sizeof box);
        box.draw_flag_on_close = row.box_draw_flag_on_close;
        std::memcpy(before.data(), &box, sizeof box);
        auto expected = before;
        apply_changes(
            expected.data(), expected.size(), message_box_close_box, row, message_box_close_changes
        );
        // The program's first store is the box's own table; the engine's hook supplies its value.
        oa_ref32 table{};
        std::memcpy(&table, expected.data(), sizeof table);

        Lifetime state{
            &box, table, 0x11223344, {message_box_close_calls + row.first_call, row.call_count}
        };
        MessageBoxHooks hooks{};
        hooks.context = &state;
        hooks.box_calls = state.box_table;
        hooks.dialog_calls = state.dialog_table;
        hooks.get_lock = [](void* context) -> oa_ref32 {
            auto& item = *static_cast<Lifetime*>(context);
            OA_CHECK(item.box->dialog.calls == item.box_table);
            return reference_of(item.calls.take(message_box_close_calls_get_lock, {}));
        };
        hooks.lock = [](void* context, oa_ref32 guard) -> oa_ref32 {
            auto& item = *static_cast<Lifetime*>(context);
            return reference_of(
                item.calls.take(message_box_close_calls_lock, {number<MessageBoxCloseRef>(guard)})
            );
        };
        hooks.clear_flag = [](void* context, oa_ref32 services) {
            auto& item = *static_cast<Lifetime*>(context);
            item.calls.take(message_box_close_calls_clear, {number<MessageBoxCloseRef>(services)});
        };
        hooks.set_flag = [](void* context, oa_ref32 services) {
            auto& item = *static_cast<Lifetime*>(context);
            item.calls.take(message_box_close_calls_set, {number<MessageBoxCloseRef>(services)});
        };
        hooks.unlock = [](void* context, oa_ref32 guard) {
            auto& item = *static_cast<Lifetime*>(context);
            item.calls.take(message_box_close_calls_unlock, {number<MessageBoxCloseRef>(guard)});
        };
        hooks.release_window = [](void* context, KingdomsWindow& window) {
            auto& item = *static_cast<Lifetime*>(context);
            OA_CHECK(&window == &item.box->dialog && window.calls == item.dialog_table);
            item.calls.take(message_box_close_calls_release, {{message_box_close_box, 0}});
            // The release stands in for the window's own routine, which in the program stores
            // the base table itself, so the recorded bytes are those of the box's own table.
            window.calls = item.box_table;
        };
        destroy_message_box(box, hooks);
        OA_CHECK(state.calls.remaining == 0);
        OA_CHECK(std::memcmp(&box, expected.data(), sizeof box) == 0);
    }
}

struct Paint {
    HouseConsole* console{};
    Replay<HouseDrawCall, HouseDrawRef> calls{};
};

void house_screens() {
    for (const auto& row : house_draw_cases) {
        HouseConsole console{};
        std::memset(static_cast<void*>(&console), k_fill, sizeof console);
        console.overlay = row.console_overlay;
        console.brush = row.console_brush;
        // The shown test is the toolkit's shared body over the dialog: a
        // dialog with no parent is shown as its own byte is, so the byte holds
        // what the recorded test answered, and the other calls are replayed.
        std::array<HouseDrawCall, 8> others{};
        uint32_t other_count = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const HouseDrawCall& call = house_draw_calls[row.first_call + i];
            if (call.called == house_draw_calls_shown) {
                console.dialog.enabled = static_cast<uint8_t>(call.result.offset);
                console.dialog.parent = 0;
            } else {
                others[other_count++] = call;
            }
        }
        std::array<unsigned char, sizeof(HouseConsole)> before{};
        std::memcpy(before.data(), &console, sizeof console);

        Paint state{&console, {others.data(), other_count}};
        WidgetDrawHooks hooks{};
        hooks.context = &state;
        hooks.draw_dialog = [](void* context, KingdomsDialog& dialog) -> uint8_t {
            auto& item = *static_cast<Paint*>(context);
            OA_CHECK(&dialog == &item.console->dialog);
            return static_cast<uint8_t>(
                item.calls.take(house_draw_calls_dialog, {{house_draw_console, 0}}).offset
            );
        };
        hooks.desktop_height = [](void* context) -> int32_t {
            auto& item = *static_cast<Paint*>(context);
            return static_cast<int32_t>(item.calls.take(house_draw_calls_height, {}).offset);
        };
        hooks.desktop_width = [](void* context) -> int32_t {
            auto& item = *static_cast<Paint*>(context);
            return static_cast<int32_t>(item.calls.take(house_draw_calls_width, {}).offset);
        };
        hooks.fill = [](void* context, int32_t x, int32_t y, int32_t w, int32_t h, int32_t brush) {
            auto& item = *static_cast<Paint*>(context);
            item.calls.take(
                house_draw_calls_fill,
                {number<HouseDrawRef>(x),
                 number<HouseDrawRef>(y),
                 number<HouseDrawRef>(w),
                 number<HouseDrawRef>(h),
                 number<HouseDrawRef>(brush)}
            );
        };
        OA_CHECK(draw_house_console(console, hooks) == row.result);
        OA_CHECK(state.calls.remaining == 0);
        OA_CHECK(std::memcmp(&console, before.data(), sizeof console) == 0);
    }
}

#ifndef _WIN32
/// A service that was never supplied ends the program instead of being skipped.
void missing_service() {
    const pid_t child = fork();
    if (child == 0) {
        HouseConsole console{};
        WidgetDrawHooks hooks{};
        (void)draw_house_console(console, hooks);
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
}
#endif

/// The four slider operations in the order the recorded stubs were declared.
enum SliderStep : int { slider_range, slider_index, slider_enable, slider_disable };

/// The slider the views refer to, and what the hooks compare against.
template <class View, class Ref, class Call>
struct Scrolling {
    View* view{};
    KingdomsSlider slider{};
    std::array<unsigned char, sizeof(View)> expected_view{};
    std::array<unsigned char, 64> expected_slider{};
    oa_ref32 link{};
    Ref slider_ref{};
    Replay<Call, Ref> calls{};

    int32_t final_value(std::size_t offset) const {
        int32_t value{};
        std::memcpy(&value, expected_view.data() + offset, sizeof value);
        return value;
    }
};

template <
    class View,
    class Case,
    std::size_t Cases,
    class Change,
    std::size_t Changes,
    class Call,
    std::size_t Calls>
void scroll(
    void (*update)(View&, int32_t, const ViewScrollHooks&),
    const Case (&cases)[Cases],
    const Change (&changes)[Changes],
    const Call (&calls)[Calls],
    int8_t view_buffer,
    int8_t slider_buffer
) {
    using Ref = decltype(Case::object);
    using State = Scrolling<View, Ref, Call>;
    auto view = std::make_unique<View>();
    for (const auto& row : cases) {
        std::memset(static_cast<void*>(view.get()), k_fill, sizeof(View));
        const oa_ref32 link = 0x10000000u + static_cast<oa_ref32>(row.view_slider_link.buffer);
        view->slider = link;
        view->visible_height = row.view_visible_height;
        State state{view.get()};
        state.link = link;
        state.slider_ref = row.view_slider_link;
        OA_CHECK(row.object.buffer == view_buffer && row.view_slider_link.buffer == slider_buffer);
        std::memcpy(state.expected_view.data(), view.get(), sizeof(View));
        state.expected_slider.fill(k_fill);
        apply_changes(state.expected_view.data(), sizeof(View), view_buffer, row, changes);
        apply_changes(
            state.expected_slider.data(), state.expected_slider.size(), slider_buffer, row, changes
        );
        std::memset(&state.slider, k_fill, sizeof state.slider);
        state.calls = {calls + row.first_call, row.call_count};

        ViewScrollHooks hooks{};
        hooks.context = &state;
        hooks.slider = [](void* context, oa_ref32 ref) -> KingdomsSlider& {
            auto& s = *static_cast<State*>(context);
            OA_CHECK(ref == s.link);
            return s.slider;
        };
        hooks.set_range = [](void* context, KingdomsSlider& slider, int32_t maximum) {
            auto& s = *static_cast<State*>(context);
            OA_CHECK(&slider == &s.slider);
            // The distance is stored first; the position is still untouched.
            OA_CHECK(s.view->excess == s.final_value(offsetof(View, excess)));
            OA_CHECK(s.view->position == static_cast<int32_t>(0xa5a5a5a5u));
            s.calls.take(slider_range, {s.slider_ref, number<Ref>(maximum)});
        };
        hooks.set_index = [](void* context, KingdomsSlider& slider, int32_t index) {
            auto& s = *static_cast<State*>(context);
            OA_CHECK(&slider == &s.slider);
            OA_CHECK(s.view->position == s.final_value(offsetof(View, position)));
            s.calls.take(slider_index, {s.slider_ref, number<Ref>(index)});
        };
        hooks.enable = [](void* context, KingdomsSlider& slider) {
            auto& s = *static_cast<State*>(context);
            OA_CHECK(&slider == &s.slider);
            // The enabled byte is already set when the slider is told to show itself.
            OA_CHECK(slider.window.enabled == s.expected_slider[offsetof(KingdomsWindow, enabled)]);
            s.calls.take(slider_enable, {s.slider_ref});
        };
        hooks.disable = [](void* context, KingdomsSlider& slider) {
            auto& s = *static_cast<State*>(context);
            OA_CHECK(&slider == &s.slider);
            // The enabled byte is cleared only after the slider is told to hide itself.
            OA_CHECK(slider.window.enabled == k_fill);
            s.calls.take(slider_disable, {s.slider_ref});
        };
        update(*view, row.content, hooks);
        OA_CHECK(state.calls.remaining == 0);
        OA_CHECK(std::memcmp(view.get(), state.expected_view.data(), sizeof(View)) == 0);
        OA_CHECK(
            std::memcmp(
                &state.slider, state.expected_slider.data(), state.expected_slider.size()
            ) == 0
        );
    }
}

} // namespace

int main() {
    close_boxes();
    house_screens();
#ifndef _WIN32
    missing_service();
#endif
    scroll<PageView>(
        update_page_scroll,
        page_scroll_cases,
        page_scroll_changes,
        page_scroll_calls,
        page_scroll_view,
        page_scroll_slider
    );
    scroll<PanelView>(
        update_panel_scroll,
        panel_scroll_cases,
        panel_scroll_changes,
        panel_scroll_calls,
        panel_scroll_view,
        panel_scroll_slider
    );
    return oa::test::check_exit_status();
}
