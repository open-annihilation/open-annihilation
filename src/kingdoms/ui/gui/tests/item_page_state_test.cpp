// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Button states, drag bounds, named grid items and tab notifications.
#include "oa/kingdoms/ui/gui/item_page_state.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <stdexcept>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set mmzytyysxy, 6 cases. Do not edit by hand.
enum DisabledBuffer : int8_t { disabled_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisabledRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DisabledCase {
    DisabledRef self{};
    int32_t window_state{};
    uint8_t result{};
};

inline constexpr DisabledCase disabled_cases[] = {
    {{disabled_window, 0}, 0, 1u},
    {{disabled_window, 0}, 1, 0u},
    {{disabled_window, 0}, 2, 0u},
    {{disabled_window, 0}, -1, 0u},
    {{disabled_window, 0}, 256, 0u},
    {{disabled_window, 0}, (-2147483647 - 1), 0u},
};
// End of reference cases mmzytyysxy.

// Reference cases, generated: set vkjmwmhkhv, 11 cases. Do not edit by hand.
enum MoveOutlineBuffer : int8_t { move_outline_bar };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveOutlineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveOutlineCase {
    MoveOutlineRef self{};
    int32_t dx{};
    int32_t dy{};
    int32_t bar_left{};
    int32_t bar_top{};
    int32_t bar_width{};
    int32_t bar_height{};
    /// Index into move_outline_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_outline_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveOutlineCase move_outline_cases[] = {
    {{move_outline_bar, 0}, 6, -8, 13, 17, 40, 21, 0, 2, 0, 2},
    {{move_outline_bar, 0}, -14, -18, 13, 17, 40, 21, 2, 2, 2, 0},
    {{move_outline_bar, 0}, -13, -17, 13, 17, 40, 21, 4, 2, 2, 2},
    {{move_outline_bar, 0}, 587, 442, 13, 17, 40, 21, 6, 4, 4, 2},
    {{move_outline_bar, 0}, 588, 443, 13, 17, 40, 21, 10, 4, 6, 4},
    {{move_outline_bar, 0}, 2, 3, 18, 25, 40, 18, 14, 8, 10, 4},
    {{move_outline_bar, 0}, -14, 800, 10, 11, 12, 13, 22, 3, 14, 2},
    {{move_outline_bar, 0}, 900, -19, 10, 11, 12, 13, 25, 3, 16, 2},
    {{move_outline_bar, 0}, 2147483647, 2147483647, 12, 14, 4, 8, 28, 2, 18, 0},
    {{move_outline_bar, 0}, 2147483634, 2147483631, 12, 14, 4, 8, 30, 8, 18, 2},
    {{move_outline_bar, 0}, 0, 0, 2, 3, 10, 20, 38, 0, 20, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveOutlineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveOutlineChange move_outline_changes[] = {
    {move_outline_bar, 134, 0x13}, {move_outline_bar, 138, 0x09}, {move_outline_bar, 134, 0x00},
    {move_outline_bar, 138, 0x00}, {move_outline_bar, 134, 0x00}, {move_outline_bar, 138, 0x00},
    {move_outline_bar, 134, 0x58}, {move_outline_bar, 135, 0x02}, {move_outline_bar, 138, 0xcb},
    {move_outline_bar, 139, 0x01}, {move_outline_bar, 134, 0x5a}, {move_outline_bar, 135, 0x02},
    {move_outline_bar, 138, 0xce}, {move_outline_bar, 139, 0x01}, {move_outline_bar, 134, 0xd8},
    {move_outline_bar, 135, 0xff}, {move_outline_bar, 136, 0xff}, {move_outline_bar, 137, 0xff},
    {move_outline_bar, 138, 0xee}, {move_outline_bar, 139, 0xff}, {move_outline_bar, 140, 0xff},
    {move_outline_bar, 141, 0xff}, {move_outline_bar, 134, 0x00}, {move_outline_bar, 138, 0xd3},
    {move_outline_bar, 139, 0x01}, {move_outline_bar, 134, 0x74}, {move_outline_bar, 135, 0x02},
    {move_outline_bar, 138, 0x00}, {move_outline_bar, 134, 0x00}, {move_outline_bar, 138, 0x00},
    {move_outline_bar, 134, 0xfe}, {move_outline_bar, 135, 0xff}, {move_outline_bar, 136, 0xff},
    {move_outline_bar, 137, 0x7f}, {move_outline_bar, 138, 0xfd}, {move_outline_bar, 139, 0xff},
    {move_outline_bar, 140, 0xff}, {move_outline_bar, 141, 0x7f},
};

enum MoveOutlineCalled : uint8_t { move_outline_calls_width, move_outline_calls_height };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveOutlineCall {
    MoveOutlineCalled called{};
    uint8_t argument_count{};
    MoveOutlineRef arguments[1]{};
    MoveOutlineRef result{};
};

inline constexpr MoveOutlineCall move_outline_calls[] = {
    {move_outline_calls_width, 0, {}, {-1, 640}},  {move_outline_calls_height, 0, {}, {-1, 480}},
    {move_outline_calls_width, 0, {}, {-1, 640}},  {move_outline_calls_height, 0, {}, {-1, 480}},
    {move_outline_calls_width, 0, {}, {-1, 640}},  {move_outline_calls_height, 0, {}, {-1, 480}},
    {move_outline_calls_width, 0, {}, {-1, 640}},  {move_outline_calls_width, 0, {}, {-1, 642}},
    {move_outline_calls_height, 0, {}, {-1, 480}}, {move_outline_calls_height, 0, {}, {-1, 483}},
    {move_outline_calls_width, 0, {}, {-1, 0}},    {move_outline_calls_width, 0, {}, {-1, 0}},
    {move_outline_calls_height, 0, {}, {-1, 0}},   {move_outline_calls_height, 0, {}, {-1, 0}},
    {move_outline_calls_height, 0, {}, {-1, 480}}, {move_outline_calls_height, 0, {}, {-1, 480}},
    {move_outline_calls_width, 0, {}, {-1, 640}},  {move_outline_calls_width, 0, {}, {-1, 640}},
    {move_outline_calls_width, 0, {}, {-1, 640}},  {move_outline_calls_height, 0, {}, {-1, 480}},
    {move_outline_calls_width, 0, {}, {-1, 13}},   {move_outline_calls_height, 0, {}, {-1, 24}},
};
// End of reference cases vkjmwmhkhv.

// Reference cases, generated: set vgwjsygpgs, 10 cases. Do not edit by hand.
enum EnableItemBuffer : int8_t {
    enable_item_grid,
    enable_item_slots,
    enable_item_items,
    enable_item_names,
    enable_item_query
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnableItemRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnableItemCase {
    EnableItemRef self{};
    EnableItemRef key{};
    EnableItemRef grid_begin{};
    EnableItemRef grid_end{};
    EnableItemRef slots_items[3]{};
    EnableItemRef items_first{};
    int32_t items_first_state{};
    EnableItemRef items_second{};
    int32_t items_second_state{};
    uint8_t names_text[12]{};
    uint8_t query_text[6]{};
    /// Index into enable_item_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enable_item_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EnableItemCase enable_item_cases[] = {
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     55,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 111u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     0,
     1,
     0,
     1},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 0},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     7,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     1,
     0,
     1,
     0},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     257,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     1,
     2,
     1,
     1},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     8,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 79u, 107u, 0u, 0u},
     3,
     4,
     2,
     1},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     8,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 0u, 0u, 0u},
     7,
     0,
     3,
     0},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     8,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 88u, 111u, 107u, 0u, 0u},
     7,
     0,
     3,
     0},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     8,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 97u, 0u},
     7,
     0,
     3,
     0},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 8},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     8,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 79u, 107u, 0u, 0u},
     7,
     0,
     3,
     0},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     2,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     7,
     0,
     3,
     1},
    {{enable_item_grid, 0},
     {enable_item_query, 0},
     {enable_item_slots, 0},
     {enable_item_slots, 12},
     {{enable_item_items, 0}, {-1, 0}, {enable_item_items, 20}},
     {enable_item_names, 0},
     0,
     {enable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     7,
     1,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnableItemChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EnableItemChange enable_item_changes[] = {
    {enable_item_items, 4, 0x02},
    {enable_item_items, 4, 0x02},
    {enable_item_items, 5, 0x00},
    {enable_item_items, 24, 0x02},
    {enable_item_items, 25, 0x00},
    {enable_item_items, 26, 0x00},
    {enable_item_items, 27, 0x00},
    {enable_item_items, 4, 0x02},
};

enum EnableItemCalled : uint8_t { enable_item_calls_fill };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnableItemCall {
    EnableItemCalled called{};
    uint8_t argument_count{};
    EnableItemRef arguments[1]{};
    EnableItemRef result{};
};

inline constexpr EnableItemCall enable_item_calls[] = {
    {enable_item_calls_fill, 1, {{enable_item_grid, 0}}, {-1, 0}},
    {enable_item_calls_fill, 1, {{enable_item_grid, 0}}, {-1, 0}},
    {enable_item_calls_fill, 1, {{enable_item_grid, 0}}, {-1, 0}},
    {enable_item_calls_fill, 1, {{enable_item_grid, 0}}, {-1, 0}},
    {enable_item_calls_fill, 1, {{enable_item_grid, 0}}, {-1, 0}},
};
// End of reference cases vgwjsygpgs.

// Reference cases, generated: set jtxxnrsxnr, 10 cases. Do not edit by hand.
enum DisableItemBuffer : int8_t {
    disable_item_grid,
    disable_item_slots,
    disable_item_items,
    disable_item_names,
    disable_item_query
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisableItemRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DisableItemCase {
    DisableItemRef self{};
    DisableItemRef key{};
    DisableItemRef grid_begin{};
    DisableItemRef grid_end{};
    DisableItemRef slots_items[3]{};
    DisableItemRef items_first{};
    int32_t items_first_state{};
    DisableItemRef items_second{};
    int32_t items_second_state{};
    uint8_t names_text[12]{};
    uint8_t query_text[6]{};
    /// Index into disable_item_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into disable_item_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DisableItemCase disable_item_cases[] = {
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     55,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 111u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     0,
     1,
     0,
     1},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 0},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     7,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     1,
     0,
     1,
     0},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     257,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     1,
     2,
     1,
     1},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     8,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 79u, 107u, 0u, 0u},
     3,
     4,
     2,
     1},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     8,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 0u, 0u, 0u},
     7,
     0,
     3,
     0},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     8,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 88u, 111u, 107u, 0u, 0u},
     7,
     0,
     3,
     0},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     8,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 97u, 0u},
     7,
     0,
     3,
     0},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 8},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     8,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 79u, 107u, 0u, 0u},
     7,
     0,
     3,
     0},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     2,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     7,
     1,
     3,
     1},
    {{disable_item_grid, 0},
     {disable_item_query, 0},
     {disable_item_slots, 0},
     {disable_item_slots, 12},
     {{disable_item_items, 0}, {-1, 0}, {disable_item_items, 20}},
     {disable_item_names, 0},
     0,
     {disable_item_names, 6},
     -1,
     {82u, 111u, 111u, 107u, 0u, 0u, 82u, 111u, 79u, 107u, 0u, 0u},
     {82u, 111u, 111u, 107u, 0u, 0u},
     8,
     0,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DisableItemChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DisableItemChange disable_item_changes[] = {
    {disable_item_items, 4, 0x00},
    {disable_item_items, 4, 0x00},
    {disable_item_items, 5, 0x00},
    {disable_item_items, 24, 0x00},
    {disable_item_items, 25, 0x00},
    {disable_item_items, 26, 0x00},
    {disable_item_items, 27, 0x00},
    {disable_item_items, 4, 0x00},
};

enum DisableItemCalled : uint8_t { disable_item_calls_fill };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DisableItemCall {
    DisableItemCalled called{};
    uint8_t argument_count{};
    DisableItemRef arguments[1]{};
    DisableItemRef result{};
};

inline constexpr DisableItemCall disable_item_calls[] = {
    {disable_item_calls_fill, 1, {{disable_item_grid, 0}}, {-1, 0}},
    {disable_item_calls_fill, 1, {{disable_item_grid, 0}}, {-1, 0}},
    {disable_item_calls_fill, 1, {{disable_item_grid, 0}}, {-1, 0}},
    {disable_item_calls_fill, 1, {{disable_item_grid, 0}}, {-1, 0}},
    {disable_item_calls_fill, 1, {{disable_item_grid, 0}}, {-1, 0}},
};
// End of reference cases jtxxnrsxnr.

// Reference cases, generated: set tnvwyppnnv, 10 cases. Do not edit by hand.
enum HasTabBuffer : int8_t { has_tab_pages, has_tab_slots, has_tab_pairs };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HasTabRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HasTabCase {
    HasTabRef self{};
    uint32_t tab{};
    HasTabRef pages_begin{};
    HasTabRef pages_end{};
    HasTabRef slots_pairs[3]{};
    uint32_t pairs_links[4]{};
    uint8_t result{};
};

inline constexpr HasTabCase has_tab_cases[] = {
    {{has_tab_pages, 0},
     0u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 0u, 0u, 123456u},
     0u},
    {{has_tab_pages, 0},
     17u,
     {has_tab_slots, 0},
     {has_tab_slots, 0},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     0u},
    {{has_tab_pages, 0},
     17u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     1u},
    {{has_tab_pages, 0},
     123456u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     1u},
    {{has_tab_pages, 0},
     91u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     0u},
    {{has_tab_pages, 0},
     123456u,
     {has_tab_slots, 0},
     {has_tab_slots, 8},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     0u},
    {{has_tab_pages, 0},
     16u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     0u},
    {{has_tab_pages, 0},
     18u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     0u},
    {{has_tab_pages, 0},
     4294967295u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 4294967295u, 0u, 123456u},
     1u},
    {{has_tab_pages, 0},
     76543u,
     {has_tab_slots, 0},
     {has_tab_slots, 12},
     {{has_tab_pairs, 0}, {-1, 0}, {has_tab_pairs, 8}},
     {91u, 17u, 0u, 123456u},
     0u},
};
// End of reference cases tnvwyppnnv.

/// Applies the recorded changes to a copy, including any bytes that became zero.
template <class Record, class Case, class Change>
Record changed(Record value, const Case& sample, const Change* changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span(&value, 1));
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        OA_CHECK(change.buffer == buffer && change.offset < bytes.size());
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return value;
}

struct DesktopRead {
    std::span<const MoveOutlineCall> calls{};

    int32_t next(MoveOutlineCalled dimension) {
        OA_CHECK(!calls.empty());
        if (calls.empty()) {
            return 0;
        }
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == dimension && call.argument_count == 0);
        return static_cast<int32_t>(call.result.offset);
    }
};

void check_outline() {
    for (const auto& sample : move_outline_cases) {
        KingdomsDockBar bar{};
        bar.rect_left = sample.bar_left;
        bar.rect_top = sample.bar_top;
        bar.rect_width = sample.bar_width;
        bar.rect_height = sample.bar_height;
        const auto expected = changed(bar, sample, move_outline_changes, move_outline_bar);
        DesktopRead screen{
            std::span(move_outline_calls).subspan(sample.first_call, sample.call_count)
        };
        ItemPageHooks hooks{};
        hooks.context = &screen;
        hooks.desktop_width = [](void* context) {
            return static_cast<DesktopRead*>(context)->next(move_outline_calls_width);
        };
        hooks.desktop_height = [](void* context) {
            return static_cast<DesktopRead*>(context)->next(move_outline_calls_height);
        };
        gui_move_dock_outline(bar, sample.dx, sample.dy, hooks);
        OA_CHECK(screen.calls.empty());
        OA_CHECK(std::memcmp(&bar, &expected, sizeof bar) == 0);
    }
}

/// Assigns a separate nonzero range of screen references to each case buffer.
oa_ref32 reference(auto ref) {
    return static_cast<oa_ref32>((ref.buffer + 1) * 256 + ref.offset);
}

struct Slots {
    oa_ref32 first{};
    std::array<oa_ref32, 3> entries{};
    unsigned reads{};

    oa_ref32 read(oa_ref32 cursor) {
        ++reads;
        const auto index = (cursor - first) / sizeof(oa_ref32);
        OA_CHECK(index < entries.size());
        return entries.at(index);
    }
};

struct GridScreen {
    Slots slots{};
    std::array<GridCell, 2> items{};
    oa_ref32 item_base{};
    oa_ref32 name_base{};
    const char* names{};
    const KingdomsGridBox* refreshed{};
    std::array<GridCell, 2> on_refresh{};
    unsigned refreshes{};
};

template <class Case, class Change, class Call>
void check_item(
    const Case& sample, const Change* changes, const Call* calls, int fill, auto update
) {
    KingdomsGridBox grid{};
    grid.cells_begin = reference(sample.grid_begin);
    grid.cells_end = reference(sample.grid_end);
    const auto before = grid;
    GridScreen screen{};
    screen.slots.first = grid.cells_begin;
    for (size_t i = 0; i < screen.slots.entries.size(); ++i) {
        screen.slots.entries[i] = reference(sample.slots_items[i]);
    }
    screen.item_base = reference(sample.slots_items[0]);
    screen.name_base = reference(sample.items_first);
    screen.names = reinterpret_cast<const char*>(sample.names_text);
    screen.items[0] = {reference(sample.items_first), sample.items_first_state, {}};
    screen.items[1] = {reference(sample.items_second), sample.items_second_state, {}};
    const auto expected = changed(screen.items, sample, changes, sample.slots_items[0].buffer);
    ItemPageHooks hooks{};
    hooks.context = &screen;
    hooks.read_slot = [](void* context, oa_ref32 cursor) {
        return static_cast<GridScreen*>(context)->slots.read(cursor);
    };
    hooks.cell = [](void* context, oa_ref32 item) -> GridCell& {
        auto& owner = *static_cast<GridScreen*>(context);
        return owner.items.at((item - owner.item_base) / sizeof(GridCell));
    };
    hooks.name = [](void* context, oa_ref32 text) {
        auto& owner = *static_cast<GridScreen*>(context);
        return owner.names + (text - owner.name_base);
    };
    hooks.fill_grid = [](void* context, KingdomsGridBox& target) {
        auto& owner = *static_cast<GridScreen*>(context);
        owner.refreshed = &target;
        owner.on_refresh = owner.items;
        ++owner.refreshes;
    };
    try {
        update(grid, reinterpret_cast<const char*>(sample.query_text), hooks);
    } catch (const std::out_of_range&) {
        OA_CHECK(false && "grid lookup outside the supplied records");
    }
    OA_CHECK(std::memcmp(&grid, &before, sizeof grid) == 0);
    OA_CHECK(std::memcmp(&screen.items, &expected, sizeof expected) == 0);
    OA_CHECK(screen.refreshes == sample.call_count);
    for (uint32_t i = 0; i < sample.call_count; ++i) {
        const auto& call = calls[sample.first_call + i];
        OA_CHECK(call.called == fill && call.argument_count == 1);
        OA_CHECK(reference(call.arguments[0]) == reference(sample.self));
        OA_CHECK(screen.refreshed == &grid);
        OA_CHECK(std::memcmp(&screen.on_refresh, &expected, sizeof expected) == 0);
    }
}

void check_tabs() {
    for (const auto& sample : has_tab_cases) {
        KingdomsPageControl pages{};
        pages.pages_begin = reference(sample.pages_begin);
        pages.pages_end = reference(sample.pages_end);
        const auto& links = sample.pairs_links;

        struct PageScreen {
            Slots slots{};
            oa_ref32 start{};
            std::array<PagePair, 2> pairs{};
        } screen;

        screen.slots.first = pages.pages_begin;
        for (size_t i = 0; i < screen.slots.entries.size(); ++i) {
            screen.slots.entries[i] = reference(sample.slots_pairs[i]);
        }
        screen.start = reference(sample.slots_pairs[0]);
        screen.pairs = {PagePair{links[0], links[1]}, PagePair{links[2], links[3]}};
        ItemPageHooks hooks{};
        hooks.context = &screen;
        hooks.read_slot = [](void* context, oa_ref32 cursor) {
            return static_cast<PageScreen*>(context)->slots.read(cursor);
        };
        hooks.pair = [](void* context, oa_ref32 entry) -> const PagePair& {
            auto& owner = *static_cast<PageScreen*>(context);
            return owner.pairs.at((entry - owner.start) / sizeof(PagePair));
        };
        try {
            OA_CHECK(
                static_cast<int>(gui_has_notify_id(pages, sample.tab, hooks)) == sample.result
            );
        } catch (const std::out_of_range&) {
            OA_CHECK(false && "page lookup outside the supplied records");
        }
        if (sample.tab == 0) {
            OA_CHECK(screen.slots.reads == 0);
        }
    }
}

void check_buttons() {
    for (const auto& sample : disabled_cases) {
        KingdomsWindow window{};
        window.state_index = sample.window_state;
        OA_CHECK(static_cast<int>(gui_is_disabled(window)) == sample.result);
    }
}

} // namespace

void check_item_page_state() {
    OA_CHECK(not_implemented_item_page_state().empty());
    check_buttons();
    check_outline();
    for (const auto& sample : enable_item_cases) {
        check_item(
            sample,
            enable_item_changes,
            enable_item_calls,
            enable_item_calls_fill,
            gui_enable_grid_item
        );
    }
    for (const auto& sample : disable_item_cases) {
        check_item(
            sample,
            disable_item_changes,
            disable_item_calls,
            disable_item_calls_fill,
            gui_disable_grid_item
        );
    }
    check_tabs();
}
