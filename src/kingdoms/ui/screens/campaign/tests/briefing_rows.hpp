// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The briefing list's append sequence and its behaviour at capacity.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace briefing_rows {

inline constexpr oa::test::ReferenceCases briefing_rows_file{
    "src/kingdoms/ui/screens/campaign/tests/cases/briefing_rows.txt"
};

enum OrdersBuffer : int8_t {
    orders_panel,
    orders_game,
    orders_scenario,
    orders_interface,
    orders_lock,
    orders_store,
    orders_label,
    orders_text,
    orders_title,
    orders_copy,
    orders_parent,
    orders_guide,
    orders_list,
    orders_pattern,
    orders_line_a,
    orders_line_b,
    orders_first,
    orders_second
};

struct OrdersCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref owner{};
    uint32_t panel_line{};
    oa::test::Ref game_mission{};
    int32_t label_width{};
    int32_t label_font{};
    uint8_t text_body[2021]{};
    int32_t guide_x{};
    int32_t guide_y{};
    uint8_t list_hide{};
    uint8_t pattern_close{};
    oa::test::Ref active{};
    /// Index into orders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into orders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrdersCalled : uint8_t {
    orders_calls_body,
    orders_calls_allocate,
    orders_calls_acquire,
    orders_calls_bind,
    orders_calls_wrap,
    orders_calls_local_storage,
    orders_calls_free,
    orders_calls_release,
    orders_calls_open,
    orders_calls_find,
    orders_calls_attach,
    orders_calls_place,
    orders_calls_format,
    orders_calls_stream,
    orders_calls_buffer,
    orders_calls_write,
    orders_calls_clear,
    orders_calls_make,
    orders_calls_construct,
    orders_calls_integer,
    orders_calls_read,
    orders_calls_set,
    orders_calls_append,
    orders_calls_select,
    orders_calls_dispose,
    orders_calls_finish
};

inline const auto& orders_cases = briefing_rows_file.cases<OrdersCase, 1>("orders");
inline const auto& orders_changes = briefing_rows_file.changes<2>("orders");
inline const auto& orders_calls = briefing_rows_file.calls<OrdersCalled, 4, 4064>("orders");

enum OrderInsertBuffer : int8_t {
    order_insert_box,
    order_insert_child,
    order_insert_items,
    order_insert_slider,
    order_insert_old
};

struct OrderInsertCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref item{};
    oa::test::Ref box_begin{};
    oa::test::Ref box_end{};
    int32_t box_limit{};
    int32_t box_count{};
    oa::test::Ref items_slider{};
    oa::test::Ref items_old{};
    /// Index into order_insert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_insert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderInsertCalled : uint8_t {
    order_insert_calls_layout,
    order_insert_calls_attach,
    order_insert_calls_move,
    order_insert_calls_find,
    order_insert_calls_detach,
    order_insert_calls_destroy
};

inline const auto& order_insert_cases =
    briefing_rows_file.cases<OrderInsertCase, 2>("order_insert");
inline const auto& order_insert_changes = briefing_rows_file.changes<1>("order_insert");
inline const auto& order_insert_calls =
    briefing_rows_file.calls<OrderInsertCalled, 3, 9>("order_insert");

} // namespace briefing_rows
