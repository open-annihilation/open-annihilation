// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>

#include "copypages_cases.hpp"

namespace html_recorded_cases {

// Reference cases, generated: set xxsgnnyyqs, 8 cases. Do not edit by hand.
enum HtmlEvenPixelPitchBuffer : int8_t { html_even_pixel_pitch_record };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlEvenPixelPitchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlEvenPixelPitchCase {
    const char* name{};
    HtmlEvenPixelPitchRef obj{};
    int32_t record_width{};
    int32_t result{};
};

inline constexpr HtmlEvenPixelPitchCase html_even_pixel_pitch_cases[] = {
    {"odd 5", {html_even_pixel_pitch_record, 0}, 5, 6},
    {"even 6", {html_even_pixel_pitch_record, 0}, 6, 6},
    {"zero", {html_even_pixel_pitch_record, 0}, 0, 0},
    {"odd 1", {html_even_pixel_pitch_record, 0}, 1, 2},
    {"even 256", {html_even_pixel_pitch_record, 0}, 256, 256},
    {"odd 639", {html_even_pixel_pitch_record, 0}, 639, 640},
    {"negative odd", {html_even_pixel_pitch_record, 0}, -3, -2},
    {"negative even", {html_even_pixel_pitch_record, 0}, -4, -4},
};
// End of reference cases xxsgnnyyqs.

// Reference cases, generated: set wzngjxhgsn, 3 cases. Do not edit by hand.
enum HtmlDibPixelAddressBuffer : int8_t {
    html_dib_pixel_address_canvas,
    html_dib_pixel_address_pixels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlDibPixelAddressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlDibPixelAddressCase {
    const char* name{};
    HtmlDibPixelAddressRef obj{};
    int32_t x{};
    int32_t y{};
    HtmlDibPixelAddressRef canvas_pixels{};
    int32_t canvas_width{};
    uint32_t iat_gdi_flush{};
    HtmlDibPixelAddressRef result{};
    bool iat_gdi_flush_written{};
    uint32_t iat_gdi_flush_after{};
    /// Index into html_dib_pixel_address_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlDibPixelAddressCase html_dib_pixel_address_cases[] = {
    {"odd width pads pitch",
     {html_dib_pixel_address_canvas, 0},
     2,
     3,
     {html_dib_pixel_address_pixels, 0},
     5,
     8900624u,
     {html_dib_pixel_address_pixels, 40},
     false,
     0,
     0,
     1},
    {"even width keeps pitch",
     {html_dib_pixel_address_canvas, 0},
     1,
     4,
     {html_dib_pixel_address_pixels, 0},
     6,
     8900624u,
     {html_dib_pixel_address_pixels, 50},
     false,
     0,
     1,
     1},
    {"origin",
     {html_dib_pixel_address_canvas, 0},
     0,
     0,
     {html_dib_pixel_address_pixels, 0},
     11,
     8900624u,
     {html_dib_pixel_address_pixels, 0},
     false,
     0,
     2,
     1},
};

enum HtmlDibPixelAddressCalled : uint8_t { html_dib_pixel_address_calls_gdi_flush };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlDibPixelAddressCall {
    HtmlDibPixelAddressCalled called{};
    uint8_t argument_count{};
    HtmlDibPixelAddressRef arguments[1]{};
    HtmlDibPixelAddressRef result{};
};

inline constexpr HtmlDibPixelAddressCall html_dib_pixel_address_calls[] = {
    {html_dib_pixel_address_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_dib_pixel_address_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_dib_pixel_address_calls_gdi_flush, 0, {}, {-1, 1}},
};
// End of reference cases wzngjxhgsn.

// Reference cases, generated: set pzwytpxvsm, 3 cases. Do not edit by hand.
enum HtmlSelectMarkupFontBuffer : int8_t {
    html_select_markup_font_canvas,
    html_select_markup_font_font
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlSelectMarkupFontRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlSelectMarkupFontCase {
    const char* name{};
    HtmlSelectMarkupFontRef obj{};
    HtmlSelectMarkupFontRef font_arg{};
    uint32_t canvas_hdc{};
    uint32_t canvas_prev_obj{};
    uint32_t canvas_hfont{};
    HtmlSelectMarkupFontRef canvas_current_font{};
    uint8_t canvas_dirty{};
    int32_t canvas_space_cx{};
    int32_t canvas_space_cy{};
    uint32_t font_colorref{};
    uint32_t iat_set_text_color{};
    uint32_t iat_get_text_extent{};
    uint32_t iat_select_object{};
    bool iat_set_text_color_written{};
    uint32_t iat_set_text_color_after{};
    bool iat_get_text_extent_written{};
    uint32_t iat_get_text_extent_after{};
    bool iat_select_object_written{};
    uint32_t iat_select_object_after{};
    /// Index into html_select_markup_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_select_markup_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlSelectMarkupFontCase html_select_markup_font_cases[] = {
    {"switch to new font",
     {html_select_markup_font_canvas, 0},
     {html_select_markup_font_font, 0},
     100u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0,
     15132390u,
     8900624u,
     15416336u,
     10342672u,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     9,
     0,
     4},
    {"same font only reselects",
     {html_select_markup_font_canvas, 0},
     {html_select_markup_font_font, 0},
     100u,
     0u,
     777u,
     {html_select_markup_font_font, 0},
     0u,
     5,
     14,
     15132390u,
     8900624u,
     15416336u,
     10342672u,
     false,
     0,
     false,
     0,
     false,
     0,
     9,
     2,
     4,
     1},
    {"null hfont skips select",
     {html_select_markup_font_canvas, 0},
     {html_select_markup_font_font, 0},
     100u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0,
     255u,
     8900624u,
     15416336u,
     10342672u,
     false,
     0,
     false,
     0,
     false,
     0,
     11,
     5,
     5,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlSelectMarkupFontChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlSelectMarkupFontChange html_select_markup_font_changes[] = {
    {html_select_markup_font_canvas, 20, 0x2b},
    {html_select_markup_font_canvas, 21, 0x02},
    {html_select_markup_font_canvas, 44, 0x09},
    {html_select_markup_font_canvas, 45, 0x03},
    {html_select_markup_font_canvas, 49, 0x11},
    {html_select_markup_font_canvas, 51, 0x38},
    {html_select_markup_font_canvas, 105, 0x01},
    {html_select_markup_font_canvas, 106, 0x05},
    {html_select_markup_font_canvas, 110, 0x0e},
    {html_select_markup_font_canvas, 20, 0x2b},
    {html_select_markup_font_canvas, 21, 0x02},
    {html_select_markup_font_canvas, 49, 0x11},
    {html_select_markup_font_canvas, 51, 0x38},
    {html_select_markup_font_canvas, 105, 0x01},
    {html_select_markup_font_canvas, 106, 0x05},
    {html_select_markup_font_canvas, 110, 0x0e},
};

enum HtmlSelectMarkupFontCalled : uint8_t {
    html_select_markup_font_calls_bind_font,
    html_select_markup_font_calls_set_text_color,
    html_select_markup_font_calls_get_text_extent,
    html_select_markup_font_calls_select_object
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlSelectMarkupFontCall {
    HtmlSelectMarkupFontCalled called{};
    uint8_t argument_count{};
    HtmlSelectMarkupFontRef arguments[4]{};
    HtmlSelectMarkupFontRef result{};
};

inline constexpr HtmlSelectMarkupFontCall html_select_markup_font_calls[] = {
    {html_select_markup_font_calls_set_text_color, 2, {{-1, 100}, {-1, 15132390}}, {-1, 0}},
    {html_select_markup_font_calls_bind_font, 1, {{html_select_markup_font_font, 0}}, {-1, 777}},
    {html_select_markup_font_calls_get_text_extent,
     4,
     {{-1, 100}, {-3, 0}, {-1, 1}, {-2, 0}},
     {-1, 1}},
    {html_select_markup_font_calls_select_object, 2, {{-1, 100}, {-1, 777}}, {-1, 555}},
    {html_select_markup_font_calls_select_object, 2, {{-1, 100}, {-1, 777}}, {-1, 555}},
    {html_select_markup_font_calls_set_text_color, 2, {{-1, 100}, {-1, 255}}, {-1, 0}},
    {html_select_markup_font_calls_bind_font, 1, {{html_select_markup_font_font, 0}}, {-1, 0}},
    {html_select_markup_font_calls_get_text_extent,
     4,
     {{-1, 100}, {-3, 0}, {-1, 1}, {-2, 0}},
     {-1, 1}},
};
// End of reference cases pzwytpxvsm.

// Reference cases, generated: set pwjmkszwrh, 2 cases. Do not edit by hand.
enum HtmlClearPreviousFontBuffer : int8_t { html_clear_previous_font_canvas };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlClearPreviousFontRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlClearPreviousFontCase {
    const char* name{};
    HtmlClearPreviousFontRef obj{};
    uint32_t canvas_prev_obj{};
    /// Index into html_clear_previous_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr HtmlClearPreviousFontCase html_clear_previous_font_cases[] = {
    {"nonzero cleared", {html_clear_previous_font_canvas, 0}, 555u, 0, 2},
    {"already zero", {html_clear_previous_font_canvas, 0}, 0u, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlClearPreviousFontChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlClearPreviousFontChange html_clear_previous_font_changes[] = {
    {html_clear_previous_font_canvas, 20, 0x00},
    {html_clear_previous_font_canvas, 21, 0x00},
};
// End of reference cases pwjmkszwrh.

// Reference cases, generated: set pyjxjtmvpv, 2 cases. Do not edit by hand.
enum HtmlRefreshTextMetricsBuffer : int8_t { html_refresh_text_metrics_canvas };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlRefreshTextMetricsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlRefreshTextMetricsCase {
    const char* name{};
    HtmlRefreshTextMetricsRef obj{};
    uint32_t canvas_hdc{};
    int32_t canvas_tm_height{};
    int32_t canvas_tm_ascent{};
    uint8_t canvas_dirty{};
    uint32_t iat_get_text_metrics{};
    HtmlRefreshTextMetricsRef result{};
    bool iat_get_text_metrics_written{};
    uint32_t iat_get_text_metrics_after{};
    /// Index into html_refresh_text_metrics_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_refresh_text_metrics_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlRefreshTextMetricsCase html_refresh_text_metrics_cases[] = {
    {"dirty refreshes metrics",
     {html_refresh_text_metrics_canvas, 0},
     100u,
     0,
     0,
     1u,
     8900624u,
     {html_refresh_text_metrics_canvas, 52},
     false,
     0,
     0,
     3,
     0,
     1},
    {"clean keeps cached metrics",
     {html_refresh_text_metrics_canvas, 0},
     100u,
     18,
     14,
     0u,
     8900624u,
     {html_refresh_text_metrics_canvas, 52},
     false,
     0,
     3,
     0,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlRefreshTextMetricsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlRefreshTextMetricsChange html_refresh_text_metrics_changes[] = {
    {html_refresh_text_metrics_canvas, 52, 0x10},
    {html_refresh_text_metrics_canvas, 56, 0x0d},
    {html_refresh_text_metrics_canvas, 105, 0x00},
};

enum HtmlRefreshTextMetricsCalled : uint8_t { html_refresh_text_metrics_calls_get_text_metrics };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlRefreshTextMetricsCall {
    HtmlRefreshTextMetricsCalled called{};
    uint8_t argument_count{};
    HtmlRefreshTextMetricsRef arguments[2]{};
    HtmlRefreshTextMetricsRef result{};
};

inline constexpr HtmlRefreshTextMetricsCall html_refresh_text_metrics_calls[] = {
    {html_refresh_text_metrics_calls_get_text_metrics,
     2,
     {{-1, 100}, {html_refresh_text_metrics_canvas, 52}},
     {-1, 1}},
};
// End of reference cases pyjxjtmvpv.

// Reference cases, generated: set wkzwtxpysy, 5 cases. Do not edit by hand.
enum HtmlTableCellAtBuffer : int8_t { html_table_cell_at_record, html_table_cell_at_cells };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlTableCellAtRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlTableCellAtCase {
    const char* name{};
    HtmlTableCellAtRef obj{};
    int32_t row{};
    int32_t col{};
    int32_t record_columns{};
    int32_t record_rows{};
    HtmlTableCellAtRef record_cells{};
    HtmlTableCellAtRef record_end{};
    HtmlTableCellAtRef result{};
};

inline constexpr HtmlTableCellAtCase html_table_cell_at_cases[] = {
    {"top left",
     {html_table_cell_at_record, 0},
     0,
     0,
     3,
     2,
     {html_table_cell_at_cells, 0},
     {html_table_cell_at_cells, 24},
     {html_table_cell_at_cells, 0}},
    {"top right",
     {html_table_cell_at_record, 0},
     0,
     2,
     3,
     2,
     {html_table_cell_at_cells, 0},
     {html_table_cell_at_cells, 24},
     {html_table_cell_at_cells, 8}},
    {"second row middle",
     {html_table_cell_at_record, 0},
     1,
     1,
     3,
     2,
     {html_table_cell_at_cells, 0},
     {html_table_cell_at_cells, 24},
     {html_table_cell_at_cells, 16}},
    {"row out of range",
     {html_table_cell_at_record, 0},
     2,
     0,
     3,
     2,
     {html_table_cell_at_cells, 0},
     {html_table_cell_at_cells, 24},
     {html_table_cell_at_cells, 24}},
    {"col out of range",
     {html_table_cell_at_record, 0},
     0,
     3,
     3,
     2,
     {html_table_cell_at_cells, 0},
     {html_table_cell_at_cells, 24},
     {html_table_cell_at_cells, 24}},
};
// End of reference cases wkzwtxpysy.

// Reference cases, generated: set rgtzwrwzwj, 3 cases. Do not edit by hand.
enum HtmlLayoutCellBuffer : int8_t {
    html_layout_cell_record,
    html_layout_cell_flow,
    html_layout_cell_doc,
    html_layout_cell_canvas
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlLayoutCellRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlLayoutCellCase {
    const char* name{};
    HtmlLayoutCellRef obj{};
    uint32_t record_first_word{};
    int32_t record_bottom{};
    int32_t record_left{};
    HtmlLayoutCellRef record_flow{};
    int32_t record_height{};
    int32_t record_width{};
    HtmlLayoutCellRef flow_doc{};
    HtmlLayoutCellRef doc_canvas{};
    /// Index into html_layout_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlLayoutCellCase html_layout_cell_cases[] = {
    {"nonzero cell box",
     {html_layout_cell_record, 0},
     12098320u,
     100,
     24,
     {html_layout_cell_flow, 0},
     40,
     120,
     {html_layout_cell_doc, 0},
     {html_layout_cell_canvas, 0},
     0,
     1},
    {"origin cell",
     {html_layout_cell_record, 0},
     12098320u,
     15,
     0,
     {html_layout_cell_flow, 0},
     15,
     80,
     {html_layout_cell_doc, 0},
     {html_layout_cell_canvas, 0},
     1,
     1},
    {"tall offset cell",
     {html_layout_cell_record, 0},
     12098320u,
     450,
     310,
     {html_layout_cell_flow, 0},
     180,
     250,
     {html_layout_cell_doc, 0},
     {html_layout_cell_canvas, 0},
     2,
     1},
};

enum HtmlLayoutCellCalled : uint8_t { html_layout_cell_calls_layout_text };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlLayoutCellCall {
    HtmlLayoutCellCalled called{};
    uint8_t argument_count{};
    HtmlLayoutCellRef arguments[3]{};
    HtmlLayoutCellRef result{};
};

inline constexpr HtmlLayoutCellCall html_layout_cell_calls[] = {
    {html_layout_cell_calls_layout_text,
     3,
     {{html_layout_cell_flow, 0}, {html_layout_cell_canvas, 0}, {-2, 0}},
     {-1, 1}},
    {html_layout_cell_calls_layout_text,
     3,
     {{html_layout_cell_flow, 0}, {html_layout_cell_canvas, 0}, {-2, 0}},
     {-1, 1}},
    {html_layout_cell_calls_layout_text,
     3,
     {{html_layout_cell_flow, 0}, {html_layout_cell_canvas, 0}, {-2, 0}},
     {-1, 1}},
};
// End of reference cases rgtzwrwzwj.

// Reference cases, generated: set nhntnhytsz, 1 case. Do not edit by hand.
enum HtmlConstructGameImageBuffer : int8_t { html_construct_game_image_record };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlConstructGameImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlConstructGameImageCase {
    const char* name{};
    HtmlConstructGameImageRef obj{};
    HtmlConstructGameImageRef result{};
    /// Index into html_construct_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_construct_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlConstructGameImageCase html_construct_game_image_cases[] = {
    {"initialises dirty storage",
     {html_construct_game_image_record, 0},
     {html_construct_game_image_record, 0},
     0,
     55,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlConstructGameImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlConstructGameImageChange html_construct_game_image_changes[] = {
    {html_construct_game_image_record, 0, 0x10},  {html_construct_game_image_record, 1, 0xe0},
    {html_construct_game_image_record, 2, 0x99},  {html_construct_game_image_record, 3, 0x00},
    {html_construct_game_image_record, 21, 0x00}, {html_construct_game_image_record, 22, 0x00},
    {html_construct_game_image_record, 23, 0x00}, {html_construct_game_image_record, 24, 0x00},
    {html_construct_game_image_record, 25, 0x00}, {html_construct_game_image_record, 26, 0x00},
    {html_construct_game_image_record, 27, 0x00}, {html_construct_game_image_record, 28, 0x00},
    {html_construct_game_image_record, 29, 0x00}, {html_construct_game_image_record, 30, 0x00},
    {html_construct_game_image_record, 31, 0x00}, {html_construct_game_image_record, 32, 0x00},
    {html_construct_game_image_record, 33, 0xff}, {html_construct_game_image_record, 34, 0xff},
    {html_construct_game_image_record, 35, 0xff}, {html_construct_game_image_record, 36, 0xff},
    {html_construct_game_image_record, 37, 0xff}, {html_construct_game_image_record, 38, 0xff},
    {html_construct_game_image_record, 39, 0xff}, {html_construct_game_image_record, 40, 0xff},
    {html_construct_game_image_record, 41, 0x00}, {html_construct_game_image_record, 42, 0x00},
    {html_construct_game_image_record, 43, 0x00}, {html_construct_game_image_record, 44, 0x00},
    {html_construct_game_image_record, 45, 0x00}, {html_construct_game_image_record, 46, 0x38},
    {html_construct_game_image_record, 50, 0x00}, {html_construct_game_image_record, 51, 0x00},
    {html_construct_game_image_record, 52, 0x00}, {html_construct_game_image_record, 53, 0x00},
    {html_construct_game_image_record, 54, 0x00}, {html_construct_game_image_record, 55, 0x00},
    {html_construct_game_image_record, 56, 0x00}, {html_construct_game_image_record, 57, 0x00},
    {html_construct_game_image_record, 58, 0x00}, {html_construct_game_image_record, 59, 0x00},
    {html_construct_game_image_record, 60, 0x00}, {html_construct_game_image_record, 61, 0x00},
    {html_construct_game_image_record, 62, 0x38}, {html_construct_game_image_record, 66, 0x00},
    {html_construct_game_image_record, 67, 0x00}, {html_construct_game_image_record, 68, 0x00},
    {html_construct_game_image_record, 69, 0x00}, {html_construct_game_image_record, 70, 0x00},
    {html_construct_game_image_record, 71, 0x00}, {html_construct_game_image_record, 72, 0x00},
    {html_construct_game_image_record, 73, 0x00}, {html_construct_game_image_record, 74, 0x00},
    {html_construct_game_image_record, 75, 0x00}, {html_construct_game_image_record, 76, 0x00},
    {html_construct_game_image_record, 77, 0x00},
};

enum HtmlConstructGameImageCalled : uint8_t { html_construct_game_image_calls_base_construct };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlConstructGameImageCall {
    HtmlConstructGameImageCalled called{};
    uint8_t argument_count{};
    HtmlConstructGameImageRef arguments[2]{};
    HtmlConstructGameImageRef result{};
};

inline constexpr HtmlConstructGameImageCall html_construct_game_image_calls[] = {
    {html_construct_game_image_calls_base_construct,
     2,
     {{html_construct_game_image_record, 0}, {-1, 3722248196}},
     {-1, 0}},
};
// End of reference cases nhntnhytsz.

// Reference cases, generated: set wmzvnwrhkz, 2 cases. Do not edit by hand.
enum HtmlDestroyGameImageBuffer : int8_t {
    html_destroy_game_image_record,
    html_destroy_game_image_bitmap,
    html_destroy_game_image_kind_store,
    html_destroy_game_image_param_store
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlDestroyGameImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlDestroyGameImageCase {
    const char* name{};
    HtmlDestroyGameImageRef obj{};
    HtmlDestroyGameImageRef record_bitmap{};
    HtmlDestroyGameImageRef record_kind_store{};
    HtmlDestroyGameImageRef record_param_store{};
    uint8_t kind_store_refcount{};
    uint8_t param_store_refcount{};
    /// Index into html_destroy_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_destroy_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlDestroyGameImageCase html_destroy_game_image_cases[] = {
    {"frees bitmap and unshared strings",
     {html_destroy_game_image_record, 0},
     {html_destroy_game_image_bitmap, 0},
     {html_destroy_game_image_kind_store, 1},
     {html_destroy_game_image_param_store, 1},
     0u,
     0u,
     0,
     11,
     0,
     4},
    {"null bitmap and shared strings decrement only",
     {html_destroy_game_image_record, 0},
     {-1, 0},
     {html_destroy_game_image_kind_store, 1},
     {html_destroy_game_image_param_store, 1},
     2u,
     3u,
     11,
     11,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlDestroyGameImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlDestroyGameImageChange html_destroy_game_image_changes[] = {
    {html_destroy_game_image_record, 0, 0x10},     {html_destroy_game_image_record, 1, 0xe0},
    {html_destroy_game_image_record, 2, 0x99},     {html_destroy_game_image_record, 22, 0x00},
    {html_destroy_game_image_record, 24, 0x00},    {html_destroy_game_image_record, 50, 0x00},
    {html_destroy_game_image_record, 51, 0x00},    {html_destroy_game_image_record, 53, 0x00},
    {html_destroy_game_image_record, 66, 0x00},    {html_destroy_game_image_record, 67, 0x00},
    {html_destroy_game_image_record, 69, 0x00},    {html_destroy_game_image_record, 0, 0x10},
    {html_destroy_game_image_record, 1, 0xe0},     {html_destroy_game_image_record, 2, 0x99},
    {html_destroy_game_image_record, 50, 0x00},    {html_destroy_game_image_record, 51, 0x00},
    {html_destroy_game_image_record, 53, 0x00},    {html_destroy_game_image_record, 66, 0x00},
    {html_destroy_game_image_record, 67, 0x00},    {html_destroy_game_image_record, 69, 0x00},
    {html_destroy_game_image_kind_store, 0, 0x01}, {html_destroy_game_image_param_store, 0, 0x02},
};

enum HtmlDestroyGameImageCalled : uint8_t {
    html_destroy_game_image_calls_free,
    html_destroy_game_image_calls_base_destroy
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlDestroyGameImageCall {
    HtmlDestroyGameImageCalled called{};
    uint8_t argument_count{};
    HtmlDestroyGameImageRef arguments[2]{};
    HtmlDestroyGameImageRef result{};
};

inline constexpr HtmlDestroyGameImageCall html_destroy_game_image_calls[] = {
    {html_destroy_game_image_calls_free, 1, {{html_destroy_game_image_bitmap, 0}}, {-1, 0}},
    {html_destroy_game_image_calls_free, 1, {{html_destroy_game_image_param_store, 0}}, {-1, 0}},
    {html_destroy_game_image_calls_free, 1, {{html_destroy_game_image_kind_store, 0}}, {-1, 0}},
    {html_destroy_game_image_calls_base_destroy,
     2,
     {{html_destroy_game_image_record, 0}, {-1, 3722248196}},
     {-1, 0}},
    {html_destroy_game_image_calls_base_destroy,
     2,
     {{html_destroy_game_image_record, 0}, {-1, 3722248196}},
     {-1, 0}},
};
// End of reference cases wmzvnwrhkz.

// Reference cases, generated: set zqngrgggvy, 4 cases. Do not edit by hand.
enum HtmlPrepareGameImageBuffer : int8_t {
    html_prepare_game_image_record,
    html_prepare_game_image_kind_text,
    html_prepare_game_image_param_text,
    html_prepare_game_image_href_text,
    html_prepare_game_image_bitmap,
    html_prepare_game_image_kind_store,
    html_prepare_game_image_param_store
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlPrepareGameImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlPrepareGameImageCase {
    const char* name{};
    HtmlPrepareGameImageRef obj{};
    HtmlPrepareGameImageRef kind{};
    int32_t width{};
    int32_t height{};
    HtmlPrepareGameImageRef param{};
    uint32_t callback{};
    HtmlPrepareGameImageRef href{};
    HtmlPrepareGameImageRef record_kind_store{};
    HtmlPrepareGameImageRef record_param_store{};
    uint8_t result{};
    /// Index into html_prepare_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_prepare_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlPrepareGameImageCase html_prepare_game_image_cases[] = {
    {"normal with callback and href",
     {html_prepare_game_image_record, 0},
     {html_prepare_game_image_kind_text, 0},
     11,
     11,
     {html_prepare_game_image_param_text, 0},
     8900624u,
     {html_prepare_game_image_href_text, 0},
     {html_prepare_game_image_kind_store, 0},
     {html_prepare_game_image_param_store, 0},
     1u,
     0,
     19,
     0,
     4},
    {"nonpositive clamped to zero without callback",
     {html_prepare_game_image_record, 0},
     {html_prepare_game_image_kind_text, 0},
     0,
     -4,
     {html_prepare_game_image_param_text, 0},
     0u,
     {-1, 0},
     {html_prepare_game_image_kind_store, 0},
     {html_prepare_game_image_param_store, 0},
     1u,
     19,
     13,
     4,
     3},
    {"rectangular size",
     {html_prepare_game_image_record, 0},
     {html_prepare_game_image_kind_text, 0},
     5,
     3,
     {html_prepare_game_image_param_text, 0},
     8900624u,
     {-1, 0},
     {html_prepare_game_image_kind_store, 0},
     {html_prepare_game_image_param_store, 0},
     1u,
     32,
     20,
     7,
     4},
    {"negative width clamped with positive height",
     {html_prepare_game_image_record, 0},
     {html_prepare_game_image_kind_text, 0},
     -3,
     4,
     {html_prepare_game_image_param_text, 0},
     8900624u,
     {-1, 0},
     {html_prepare_game_image_kind_store, 0},
     {html_prepare_game_image_param_store, 0},
     1u,
     52,
     14,
     11,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlPrepareGameImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlPrepareGameImageChange html_prepare_game_image_changes[] = {
    {html_prepare_game_image_record, 9, 0x13},      {html_prepare_game_image_record, 11, 0x38},
    {html_prepare_game_image_record, 22, 0x14},     {html_prepare_game_image_record, 24, 0x38},
    {html_prepare_game_image_record, 25, 0x0b},     {html_prepare_game_image_record, 29, 0x0b},
    {html_prepare_game_image_record, 33, 0x0b},     {html_prepare_game_image_record, 37, 0x0b},
    {html_prepare_game_image_record, 42, 0x10},     {html_prepare_game_image_record, 43, 0x40},
    {html_prepare_game_image_record, 45, 0x01},     {html_prepare_game_image_record, 54, 0x04},
    {html_prepare_game_image_record, 70, 0x02},     {html_prepare_game_image_kind_store, 0, 0x72},
    {html_prepare_game_image_kind_store, 1, 0x61},  {html_prepare_game_image_kind_store, 2, 0x6e},
    {html_prepare_game_image_kind_store, 3, 0x6b},  {html_prepare_game_image_param_store, 0, 0x2d},
    {html_prepare_game_image_param_store, 1, 0x31}, {html_prepare_game_image_record, 22, 0x14},
    {html_prepare_game_image_record, 24, 0x38},     {html_prepare_game_image_record, 45, 0x01},
    {html_prepare_game_image_record, 54, 0x07},     {html_prepare_game_image_record, 70, 0x01},
    {html_prepare_game_image_kind_store, 0, 0x6d},  {html_prepare_game_image_kind_store, 1, 0x69},
    {html_prepare_game_image_kind_store, 2, 0x6e},  {html_prepare_game_image_kind_store, 3, 0x69},
    {html_prepare_game_image_kind_store, 4, 0x6d},  {html_prepare_game_image_kind_store, 5, 0x61},
    {html_prepare_game_image_kind_store, 6, 0x70},  {html_prepare_game_image_param_store, 0, 0x37},
    {html_prepare_game_image_record, 22, 0x14},     {html_prepare_game_image_record, 24, 0x38},
    {html_prepare_game_image_record, 25, 0x05},     {html_prepare_game_image_record, 29, 0x03},
    {html_prepare_game_image_record, 33, 0x05},     {html_prepare_game_image_record, 37, 0x03},
    {html_prepare_game_image_record, 42, 0x10},     {html_prepare_game_image_record, 43, 0x40},
    {html_prepare_game_image_record, 45, 0x01},     {html_prepare_game_image_record, 54, 0x08},
    {html_prepare_game_image_record, 70, 0x01},     {html_prepare_game_image_kind_store, 0, 0x6d},
    {html_prepare_game_image_kind_store, 1, 0x65},  {html_prepare_game_image_kind_store, 2, 0x74},
    {html_prepare_game_image_kind_store, 3, 0x61},  {html_prepare_game_image_kind_store, 4, 0x72},
    {html_prepare_game_image_kind_store, 5, 0x61},  {html_prepare_game_image_kind_store, 6, 0x6e},
    {html_prepare_game_image_kind_store, 7, 0x6b},  {html_prepare_game_image_param_store, 0, 0x32},
    {html_prepare_game_image_record, 22, 0x14},     {html_prepare_game_image_record, 24, 0x38},
    {html_prepare_game_image_record, 29, 0x04},     {html_prepare_game_image_record, 37, 0x04},
    {html_prepare_game_image_record, 42, 0x10},     {html_prepare_game_image_record, 43, 0x40},
    {html_prepare_game_image_record, 45, 0x01},     {html_prepare_game_image_record, 54, 0x04},
    {html_prepare_game_image_record, 70, 0x01},     {html_prepare_game_image_kind_store, 0, 0x72},
    {html_prepare_game_image_kind_store, 1, 0x61},  {html_prepare_game_image_kind_store, 2, 0x6e},
    {html_prepare_game_image_kind_store, 3, 0x6b},  {html_prepare_game_image_param_store, 0, 0x30},
};

enum HtmlPrepareGameImageCalled : uint8_t {
    html_prepare_game_image_calls_alloc,
    html_prepare_game_image_calls_assign_string,
    html_prepare_game_image_calls_render_cb
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlPrepareGameImageCall {
    HtmlPrepareGameImageCalled called{};
    uint8_t argument_count{};
    HtmlPrepareGameImageRef arguments[5]{};
    HtmlPrepareGameImageRef result{};
};

inline constexpr HtmlPrepareGameImageCall html_prepare_game_image_calls[] = {
    {html_prepare_game_image_calls_alloc, 1, {{-1, 242}}, {html_prepare_game_image_bitmap, 0}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 46}, {-1, 4}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 62}, {-1, 2}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_render_cb,
     5,
     {{html_prepare_game_image_kind_store, 0},
      {html_prepare_game_image_bitmap, 0},
      {-1, 11},
      {-1, 11},
      {html_prepare_game_image_param_store, 0}},
     {-1, 0}},
    {html_prepare_game_image_calls_alloc, 1, {{-1, 0}}, {html_prepare_game_image_bitmap, 0}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 46}, {-1, 7}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 62}, {-1, 1}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_alloc, 1, {{-1, 30}}, {html_prepare_game_image_bitmap, 0}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 46}, {-1, 8}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 62}, {-1, 1}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_render_cb,
     5,
     {{html_prepare_game_image_kind_store, 0},
      {html_prepare_game_image_bitmap, 0},
      {-1, 5},
      {-1, 3},
      {html_prepare_game_image_param_store, 0}},
     {-1, 0}},
    {html_prepare_game_image_calls_alloc, 1, {{-1, 0}}, {html_prepare_game_image_bitmap, 0}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 46}, {-1, 4}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_assign_string,
     3,
     {{html_prepare_game_image_record, 62}, {-1, 1}, {-1, 1}},
     {-1, 1}},
    {html_prepare_game_image_calls_render_cb,
     5,
     {{html_prepare_game_image_kind_store, 0},
      {html_prepare_game_image_bitmap, 0},
      {-1, 0},
      {-1, 4},
      {html_prepare_game_image_param_store, 0}},
     {-1, 0}},
};
// End of reference cases zqngrgggvy.

// Reference cases, generated: set hnkkrpgksw, 4 cases. Do not edit by hand.
enum HtmlSubdivideImagePlaceholderBuffer : int8_t {
    html_subdivide_image_placeholder_canvas,
    html_subdivide_image_placeholder_pixels,
    html_subdivide_image_placeholder_row_ptrs,
    html_subdivide_image_placeholder_field,
    html_subdivide_image_placeholder_seed
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlSubdivideImagePlaceholderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlSubdivideImagePlaceholderCase {
    const char* name{};
    HtmlSubdivideImagePlaceholderRef surface{};
    HtmlSubdivideImagePlaceholderRef rows{};
    HtmlSubdivideImagePlaceholderRef seed_ptr{};
    int32_t origin_x{};
    int32_t origin_y{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    HtmlSubdivideImagePlaceholderRef canvas_pixels{};
    int32_t canvas_width{};
    HtmlSubdivideImagePlaceholderRef row_ptrs_r0{};
    HtmlSubdivideImagePlaceholderRef row_ptrs_r1{};
    HtmlSubdivideImagePlaceholderRef row_ptrs_r2{};
    HtmlSubdivideImagePlaceholderRef row_ptrs_r3{};
    HtmlSubdivideImagePlaceholderRef row_ptrs_r4{};
    /// Bit pattern.
    uint32_t field_seed_cell_0{};
    /// Bit pattern.
    uint32_t field_seed_cell_1{};
    /// Bit pattern.
    uint32_t field_seed_cell_2{};
    /// Bit pattern.
    uint32_t field_seed_cell_3{};
    /// Bit pattern.
    uint32_t field_seed_cell_4{};
    /// Bit pattern.
    uint32_t field_seed_cell_5{};
    /// Bit pattern.
    uint32_t field_seed_cell_6{};
    uint32_t seed_value{};
    uint32_t iat_gdi_flush{};
    /// Bit pattern.
    uint32_t shimmer_phase{};
    bool iat_gdi_flush_written{};
    uint32_t iat_gdi_flush_after{};
    bool shimmer_phase_written{};
    uint32_t shimmer_phase_after{};
    /// Index into html_subdivide_image_placeholder_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_subdivide_image_placeholder_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlSubdivideImagePlaceholderCase html_subdivide_image_placeholder_cases[] = {
    {"5x5 midpoint subdivision",
     {html_subdivide_image_placeholder_canvas, 0},
     {html_subdivide_image_placeholder_row_ptrs, 0},
     {html_subdivide_image_placeholder_seed, 0},
     0,
     0,
     0,
     0,
     4,
     4,
     {html_subdivide_image_placeholder_pixels, 0},
     6,
     {html_subdivide_image_placeholder_field, 0},
     {html_subdivide_image_placeholder_field, 20},
     {html_subdivide_image_placeholder_field, 40},
     {html_subdivide_image_placeholder_field, 60},
     {html_subdivide_image_placeholder_field, 80},
     0x3dcccccdu,
     0x3f666666u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x3e99999au,
     0x3f333333u,
     12345u,
     8900624u,
     0x3e800000u,
     false,
     0,
     false,
     0,
     0,
     130,
     0,
     21},
    {"6x3 wide rectangle with high phase",
     {html_subdivide_image_placeholder_canvas, 0},
     {html_subdivide_image_placeholder_row_ptrs, 0},
     {html_subdivide_image_placeholder_seed, 0},
     0,
     0,
     0,
     0,
     5,
     2,
     {html_subdivide_image_placeholder_pixels, 0},
     7,
     {html_subdivide_image_placeholder_field, 0},
     {html_subdivide_image_placeholder_field, 24},
     {html_subdivide_image_placeholder_field, 48},
     {html_subdivide_image_placeholder_field, 72},
     {html_subdivide_image_placeholder_field, 96},
     0x3d4ccccdu,
     0x00000000u,
     0x3f733333u,
     0x3e4ccccdu,
     0x3f4ccccdu,
     0x00000000u,
     0x00000000u,
     777u,
     8900624u,
     0x3f400000u,
     false,
     0,
     false,
     0,
     130,
     88,
     21,
     14},
    {"empty range does nothing",
     {html_subdivide_image_placeholder_canvas, 0},
     {html_subdivide_image_placeholder_row_ptrs, 0},
     {html_subdivide_image_placeholder_seed, 0},
     0,
     0,
     2,
     0,
     2,
     2,
     {html_subdivide_image_placeholder_pixels, 0},
     6,
     {html_subdivide_image_placeholder_field, 0},
     {html_subdivide_image_placeholder_field, 20},
     {html_subdivide_image_placeholder_field, 40},
     {html_subdivide_image_placeholder_field, 60},
     {html_subdivide_image_placeholder_field, 80},
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     99u,
     8900624u,
     0x3e800000u,
     false,
     0,
     false,
     0,
     218,
     0,
     35,
     0},
    {"wide rectangle away from the page corner",
     {html_subdivide_image_placeholder_canvas, 0},
     {html_subdivide_image_placeholder_row_ptrs, 0},
     {html_subdivide_image_placeholder_seed, 0},
     3,
     2,
     3,
     2,
     8,
     4,
     {html_subdivide_image_placeholder_pixels, 0},
     11,
     {html_subdivide_image_placeholder_field, 0},
     {html_subdivide_image_placeholder_field, 24},
     {html_subdivide_image_placeholder_field, 48},
     {html_subdivide_image_placeholder_field, 72},
     {html_subdivide_image_placeholder_field, 96},
     0x3d4ccccdu,
     0x00000000u,
     0x3f733333u,
     0x3e4ccccdu,
     0x3f4ccccdu,
     0x00000000u,
     0x00000000u,
     4242u,
     8900624u,
     0x3f000000u,
     false,
     0,
     false,
     0,
     218,
     87,
     35,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlSubdivideImagePlaceholderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlSubdivideImagePlaceholderChange html_subdivide_image_placeholder_changes[] = {
    {html_subdivide_image_placeholder_pixels, 2, 0xfc},
    {html_subdivide_image_placeholder_pixels, 3, 0x1c},
    {html_subdivide_image_placeholder_pixels, 4, 0xb1},
    {html_subdivide_image_placeholder_pixels, 5, 0x14},
    {html_subdivide_image_placeholder_pixels, 6, 0x86},
    {html_subdivide_image_placeholder_pixels, 7, 0x10},
    {html_subdivide_image_placeholder_pixels, 12, 0xf9},
    {html_subdivide_image_placeholder_pixels, 13, 0x1c},
    {html_subdivide_image_placeholder_pixels, 14, 0xfc},
    {html_subdivide_image_placeholder_pixels, 15, 0x1c},
    {html_subdivide_image_placeholder_pixels, 16, 0xd2},
    {html_subdivide_image_placeholder_pixels, 17, 0x18},
    {html_subdivide_image_placeholder_pixels, 18, 0x88},
    {html_subdivide_image_placeholder_pixels, 19, 0x10},
    {html_subdivide_image_placeholder_pixels, 20, 0x89},
    {html_subdivide_image_placeholder_pixels, 21, 0x10},
    {html_subdivide_image_placeholder_pixels, 24, 0xfc},
    {html_subdivide_image_placeholder_pixels, 25, 0x1c},
    {html_subdivide_image_placeholder_pixels, 26, 0xfa},
    {html_subdivide_image_placeholder_pixels, 27, 0x1c},
    {html_subdivide_image_placeholder_pixels, 28, 0xd2},
    {html_subdivide_image_placeholder_pixels, 29, 0x18},
    {html_subdivide_image_placeholder_pixels, 30, 0x89},
    {html_subdivide_image_placeholder_pixels, 31, 0x10},
    {html_subdivide_image_placeholder_pixels, 32, 0x87},
    {html_subdivide_image_placeholder_pixels, 33, 0x10},
    {html_subdivide_image_placeholder_pixels, 36, 0xff},
    {html_subdivide_image_placeholder_pixels, 37, 0x1c},
    {html_subdivide_image_placeholder_pixels, 38, 0xf9},
    {html_subdivide_image_placeholder_pixels, 39, 0x1c},
    {html_subdivide_image_placeholder_pixels, 40, 0xd2},
    {html_subdivide_image_placeholder_pixels, 41, 0x18},
    {html_subdivide_image_placeholder_pixels, 42, 0xab},
    {html_subdivide_image_placeholder_pixels, 43, 0x14},
    {html_subdivide_image_placeholder_pixels, 44, 0x84},
    {html_subdivide_image_placeholder_pixels, 45, 0x10},
    {html_subdivide_image_placeholder_pixels, 50, 0xd7},
    {html_subdivide_image_placeholder_pixels, 51, 0x18},
    {html_subdivide_image_placeholder_pixels, 52, 0xb1},
    {html_subdivide_image_placeholder_pixels, 53, 0x14},
    {html_subdivide_image_placeholder_pixels, 54, 0xab},
    {html_subdivide_image_placeholder_pixels, 55, 0x14},
    {html_subdivide_image_placeholder_field, 4, 0xc9},
    {html_subdivide_image_placeholder_field, 5, 0x40},
    {html_subdivide_image_placeholder_field, 6, 0x9d},
    {html_subdivide_image_placeholder_field, 7, 0x3e},
    {html_subdivide_image_placeholder_field, 8, 0xd0},
    {html_subdivide_image_placeholder_field, 9, 0x4a},
    {html_subdivide_image_placeholder_field, 10, 0x02},
    {html_subdivide_image_placeholder_field, 11, 0x3f},
    {html_subdivide_image_placeholder_field, 12, 0x42},
    {html_subdivide_image_placeholder_field, 13, 0xeb},
    {html_subdivide_image_placeholder_field, 14, 0x33},
    {html_subdivide_image_placeholder_field, 15, 0x3f},
    {html_subdivide_image_placeholder_field, 20, 0xb4},
    {html_subdivide_image_placeholder_field, 21, 0x77},
    {html_subdivide_image_placeholder_field, 22, 0x10},
    {html_subdivide_image_placeholder_field, 23, 0x3e},
    {html_subdivide_image_placeholder_field, 24, 0x98},
    {html_subdivide_image_placeholder_field, 25, 0x45},
    {html_subdivide_image_placeholder_field, 26, 0xa3},
    {html_subdivide_image_placeholder_field, 27, 0x3e},
    {html_subdivide_image_placeholder_field, 28, 0xb2},
    {html_subdivide_image_placeholder_field, 29, 0x70},
    {html_subdivide_image_placeholder_field, 30, 0xfd},
    {html_subdivide_image_placeholder_field, 31, 0x3e},
    {html_subdivide_image_placeholder_field, 32, 0x9a},
    {html_subdivide_image_placeholder_field, 33, 0x2b},
    {html_subdivide_image_placeholder_field, 34, 0x2c},
    {html_subdivide_image_placeholder_field, 35, 0x3f},
    {html_subdivide_image_placeholder_field, 36, 0x7a},
    {html_subdivide_image_placeholder_field, 37, 0x2e},
    {html_subdivide_image_placeholder_field, 38, 0x5b},
    {html_subdivide_image_placeholder_field, 39, 0x3f},
    {html_subdivide_image_placeholder_field, 40, 0xe9},
    {html_subdivide_image_placeholder_field, 41, 0x89},
    {html_subdivide_image_placeholder_field, 42, 0x44},
    {html_subdivide_image_placeholder_field, 43, 0x3e},
    {html_subdivide_image_placeholder_field, 44, 0x7a},
    {html_subdivide_image_placeholder_field, 45, 0xb3},
    {html_subdivide_image_placeholder_field, 46, 0xb0},
    {html_subdivide_image_placeholder_field, 47, 0x3e},
    {html_subdivide_image_placeholder_field, 48, 0x62},
    {html_subdivide_image_placeholder_field, 49, 0xe4},
    {html_subdivide_image_placeholder_field, 50, 0xfa},
    {html_subdivide_image_placeholder_field, 51, 0x3e},
    {html_subdivide_image_placeholder_field, 52, 0xd0},
    {html_subdivide_image_placeholder_field, 53, 0x61},
    {html_subdivide_image_placeholder_field, 54, 0x25},
    {html_subdivide_image_placeholder_field, 55, 0x3f},
    {html_subdivide_image_placeholder_field, 56, 0x92},
    {html_subdivide_image_placeholder_field, 57, 0x82},
    {html_subdivide_image_placeholder_field, 58, 0x4e},
    {html_subdivide_image_placeholder_field, 59, 0x3f},
    {html_subdivide_image_placeholder_field, 60, 0x84},
    {html_subdivide_image_placeholder_field, 61, 0x69},
    {html_subdivide_image_placeholder_field, 62, 0x80},
    {html_subdivide_image_placeholder_field, 63, 0x3e},
    {html_subdivide_image_placeholder_field, 64, 0xbe},
    {html_subdivide_image_placeholder_field, 65, 0xf4},
    {html_subdivide_image_placeholder_field, 66, 0xbd},
    {html_subdivide_image_placeholder_field, 67, 0x3e},
    {html_subdivide_image_placeholder_field, 68, 0xa2},
    {html_subdivide_image_placeholder_field, 69, 0x25},
    {html_subdivide_image_placeholder_field, 70, 0xfd},
    {html_subdivide_image_placeholder_field, 71, 0x3e},
    {html_subdivide_image_placeholder_field, 72, 0x49},
    {html_subdivide_image_placeholder_field, 73, 0x90},
    {html_subdivide_image_placeholder_field, 74, 0x1e},
    {html_subdivide_image_placeholder_field, 75, 0x3f},
    {html_subdivide_image_placeholder_field, 76, 0xab},
    {html_subdivide_image_placeholder_field, 77, 0x41},
    {html_subdivide_image_placeholder_field, 78, 0x40},
    {html_subdivide_image_placeholder_field, 79, 0x3f},
    {html_subdivide_image_placeholder_field, 84, 0xcd},
    {html_subdivide_image_placeholder_field, 85, 0xe9},
    {html_subdivide_image_placeholder_field, 86, 0xcb},
    {html_subdivide_image_placeholder_field, 87, 0x3e},
    {html_subdivide_image_placeholder_field, 88, 0xa7},
    {html_subdivide_image_placeholder_field, 89, 0x7f},
    {html_subdivide_image_placeholder_field, 90, 0x01},
    {html_subdivide_image_placeholder_field, 91, 0x3f},
    {html_subdivide_image_placeholder_field, 92, 0x36},
    {html_subdivide_image_placeholder_field, 93, 0x48},
    {html_subdivide_image_placeholder_field, 94, 0x1b},
    {html_subdivide_image_placeholder_field, 95, 0x3f},
    {html_subdivide_image_placeholder_seed, 0, 0x98},
    {html_subdivide_image_placeholder_seed, 1, 0x2c},
    {html_subdivide_image_placeholder_seed, 2, 0xa3},
    {html_subdivide_image_placeholder_seed, 3, 0x6e},
    {html_subdivide_image_placeholder_pixels, 2, 0x85},
    {html_subdivide_image_placeholder_pixels, 3, 0x10},
    {html_subdivide_image_placeholder_pixels, 4, 0xb1},
    {html_subdivide_image_placeholder_pixels, 5, 0x14},
    {html_subdivide_image_placeholder_pixels, 6, 0xfe},
    {html_subdivide_image_placeholder_pixels, 7, 0x1c},
    {html_subdivide_image_placeholder_pixels, 8, 0xfb},
    {html_subdivide_image_placeholder_pixels, 9, 0x1c},
    {html_subdivide_image_placeholder_pixels, 16, 0xab},
    {html_subdivide_image_placeholder_pixels, 17, 0x14},
    {html_subdivide_image_placeholder_pixels, 18, 0x86},
    {html_subdivide_image_placeholder_pixels, 19, 0x10},
    {html_subdivide_image_placeholder_pixels, 20, 0xb1},
    {html_subdivide_image_placeholder_pixels, 21, 0x14},
    {html_subdivide_image_placeholder_pixels, 22, 0xfc},
    {html_subdivide_image_placeholder_pixels, 23, 0x1c},
    {html_subdivide_image_placeholder_pixels, 24, 0xfe},
    {html_subdivide_image_placeholder_pixels, 25, 0x1c},
    {html_subdivide_image_placeholder_pixels, 26, 0xd8},
    {html_subdivide_image_placeholder_pixels, 27, 0x18},
    {html_subdivide_image_placeholder_pixels, 34, 0x89},
    {html_subdivide_image_placeholder_pixels, 35, 0x10},
    {html_subdivide_image_placeholder_pixels, 36, 0xb1},
    {html_subdivide_image_placeholder_pixels, 37, 0x14},
    {html_subdivide_image_placeholder_pixels, 38, 0xfa},
    {html_subdivide_image_placeholder_pixels, 39, 0x1c},
    {html_subdivide_image_placeholder_pixels, 40, 0xfe},
    {html_subdivide_image_placeholder_pixels, 41, 0x1c},
    {html_subdivide_image_placeholder_field, 4, 0xaf},
    {html_subdivide_image_placeholder_field, 5, 0xfe},
    {html_subdivide_image_placeholder_field, 6, 0x8b},
    {html_subdivide_image_placeholder_field, 7, 0x3e},
    {html_subdivide_image_placeholder_field, 8, 0x87},
    {html_subdivide_image_placeholder_field, 9, 0xad},
    {html_subdivide_image_placeholder_field, 10, 0xf9},
    {html_subdivide_image_placeholder_field, 11, 0x3e},
    {html_subdivide_image_placeholder_field, 12, 0x3e},
    {html_subdivide_image_placeholder_field, 13, 0xef},
    {html_subdivide_image_placeholder_field, 14, 0x37},
    {html_subdivide_image_placeholder_field, 15, 0x3f},
    {html_subdivide_image_placeholder_field, 16, 0xec},
    {html_subdivide_image_placeholder_field, 17, 0xc9},
    {html_subdivide_image_placeholder_field, 18, 0x55},
    {html_subdivide_image_placeholder_field, 19, 0x3f},
    {html_subdivide_image_placeholder_field, 24, 0xd2},
    {html_subdivide_image_placeholder_field, 25, 0xea},
    {html_subdivide_image_placeholder_field, 26, 0xf7},
    {html_subdivide_image_placeholder_field, 27, 0x3d},
    {html_subdivide_image_placeholder_field, 28, 0x3c},
    {html_subdivide_image_placeholder_field, 29, 0x3f},
    {html_subdivide_image_placeholder_field, 30, 0x9a},
    {html_subdivide_image_placeholder_field, 31, 0x3e},
    {html_subdivide_image_placeholder_field, 32, 0x53},
    {html_subdivide_image_placeholder_field, 33, 0x4a},
    {html_subdivide_image_placeholder_field, 34, 0xfa},
    {html_subdivide_image_placeholder_field, 35, 0x3e},
    {html_subdivide_image_placeholder_field, 36, 0x45},
    {html_subdivide_image_placeholder_field, 37, 0xac},
    {html_subdivide_image_placeholder_field, 38, 0x2e},
    {html_subdivide_image_placeholder_field, 39, 0x3f},
    {html_subdivide_image_placeholder_field, 40, 0xb1},
    {html_subdivide_image_placeholder_field, 41, 0x5c},
    {html_subdivide_image_placeholder_field, 42, 0x48},
    {html_subdivide_image_placeholder_field, 43, 0x3f},
    {html_subdivide_image_placeholder_field, 44, 0x4e},
    {html_subdivide_image_placeholder_field, 45, 0x3b},
    {html_subdivide_image_placeholder_field, 46, 0x61},
    {html_subdivide_image_placeholder_field, 47, 0x3f},
    {html_subdivide_image_placeholder_field, 52, 0xfd},
    {html_subdivide_image_placeholder_field, 53, 0x95},
    {html_subdivide_image_placeholder_field, 54, 0xb1},
    {html_subdivide_image_placeholder_field, 55, 0x3e},
    {html_subdivide_image_placeholder_field, 56, 0xe4},
    {html_subdivide_image_placeholder_field, 57, 0x38},
    {html_subdivide_image_placeholder_field, 58, 0xfc},
    {html_subdivide_image_placeholder_field, 59, 0x3e},
    {html_subdivide_image_placeholder_field, 60, 0x9e},
    {html_subdivide_image_placeholder_field, 61, 0xa8},
    {html_subdivide_image_placeholder_field, 62, 0x26},
    {html_subdivide_image_placeholder_field, 63, 0x3f},
    {html_subdivide_image_placeholder_field, 64, 0x4c},
    {html_subdivide_image_placeholder_field, 65, 0xa8},
    {html_subdivide_image_placeholder_field, 66, 0x3a},
    {html_subdivide_image_placeholder_field, 67, 0x3f},
    {html_subdivide_image_placeholder_seed, 0, 0x0c},
    {html_subdivide_image_placeholder_seed, 1, 0x61},
    {html_subdivide_image_placeholder_seed, 2, 0x67},
    {html_subdivide_image_placeholder_seed, 3, 0x6e},
    {html_subdivide_image_placeholder_pixels, 56, 0xb0},
    {html_subdivide_image_placeholder_pixels, 57, 0x14},
    {html_subdivide_image_placeholder_pixels, 58, 0x84},
    {html_subdivide_image_placeholder_pixels, 59, 0x10},
    {html_subdivide_image_placeholder_pixels, 60, 0xb0},
    {html_subdivide_image_placeholder_pixels, 61, 0x14},
    {html_subdivide_image_placeholder_pixels, 62, 0xd6},
    {html_subdivide_image_placeholder_pixels, 63, 0x18},
    {html_subdivide_image_placeholder_pixels, 78, 0xf9},
    {html_subdivide_image_placeholder_pixels, 79, 0x1c},
    {html_subdivide_image_placeholder_pixels, 80, 0xae},
    {html_subdivide_image_placeholder_pixels, 81, 0x14},
    {html_subdivide_image_placeholder_pixels, 82, 0x84},
    {html_subdivide_image_placeholder_pixels, 83, 0x10},
    {html_subdivide_image_placeholder_pixels, 84, 0xae},
    {html_subdivide_image_placeholder_pixels, 85, 0x14},
    {html_subdivide_image_placeholder_pixels, 86, 0xd4},
    {html_subdivide_image_placeholder_pixels, 87, 0x18},
    {html_subdivide_image_placeholder_pixels, 88, 0xf9},
    {html_subdivide_image_placeholder_pixels, 89, 0x1c},
    {html_subdivide_image_placeholder_pixels, 104, 0xab},
    {html_subdivide_image_placeholder_pixels, 105, 0x14},
    {html_subdivide_image_placeholder_pixels, 106, 0x84},
    {html_subdivide_image_placeholder_pixels, 107, 0x10},
    {html_subdivide_image_placeholder_pixels, 108, 0xac},
    {html_subdivide_image_placeholder_pixels, 109, 0x14},
    {html_subdivide_image_placeholder_pixels, 110, 0xb0},
    {html_subdivide_image_placeholder_pixels, 111, 0x14},
    {html_subdivide_image_placeholder_field, 4, 0x8c},
    {html_subdivide_image_placeholder_field, 5, 0x5d},
    {html_subdivide_image_placeholder_field, 6, 0x8c},
    {html_subdivide_image_placeholder_field, 7, 0x3e},
    {html_subdivide_image_placeholder_field, 8, 0x63},
    {html_subdivide_image_placeholder_field, 9, 0x06},
    {html_subdivide_image_placeholder_field, 10, 0xfa},
    {html_subdivide_image_placeholder_field, 11, 0x3e},
    {html_subdivide_image_placeholder_field, 12, 0x2f},
    {html_subdivide_image_placeholder_field, 13, 0x0b},
    {html_subdivide_image_placeholder_field, 14, 0x39},
    {html_subdivide_image_placeholder_field, 15, 0x3f},
    {html_subdivide_image_placeholder_field, 16, 0x3a},
    {html_subdivide_image_placeholder_field, 17, 0xc6},
    {html_subdivide_image_placeholder_field, 18, 0x55},
    {html_subdivide_image_placeholder_field, 19, 0x3f},
    {html_subdivide_image_placeholder_field, 24, 0xe9},
    {html_subdivide_image_placeholder_field, 25, 0x72},
    {html_subdivide_image_placeholder_field, 26, 0xfb},
    {html_subdivide_image_placeholder_field, 27, 0x3d},
    {html_subdivide_image_placeholder_field, 28, 0x34},
    {html_subdivide_image_placeholder_field, 29, 0x63},
    {html_subdivide_image_placeholder_field, 30, 0xa1},
    {html_subdivide_image_placeholder_field, 31, 0x3e},
    {html_subdivide_image_placeholder_field, 32, 0x07},
    {html_subdivide_image_placeholder_field, 33, 0x4b},
    {html_subdivide_image_placeholder_field, 35, 0x3f},
    {html_subdivide_image_placeholder_field, 36, 0x04},
    {html_subdivide_image_placeholder_field, 37, 0xd6},
    {html_subdivide_image_placeholder_field, 38, 0x31},
    {html_subdivide_image_placeholder_field, 39, 0x3f},
    {html_subdivide_image_placeholder_field, 40, 0xaf},
    {html_subdivide_image_placeholder_field, 41, 0x7c},
    {html_subdivide_image_placeholder_field, 42, 0x4a},
    {html_subdivide_image_placeholder_field, 43, 0x3f},
    {html_subdivide_image_placeholder_field, 44, 0xf9},
    {html_subdivide_image_placeholder_field, 45, 0xce},
    {html_subdivide_image_placeholder_field, 46, 0x60},
    {html_subdivide_image_placeholder_field, 47, 0x3f},
    {html_subdivide_image_placeholder_field, 52, 0xf4},
    {html_subdivide_image_placeholder_field, 53, 0x9d},
    {html_subdivide_image_placeholder_field, 54, 0xb6},
    {html_subdivide_image_placeholder_field, 55, 0x3e},
    {html_subdivide_image_placeholder_field, 56, 0xd6},
    {html_subdivide_image_placeholder_field, 57, 0x17},
    {html_subdivide_image_placeholder_field, 58, 0x03},
    {html_subdivide_image_placeholder_field, 59, 0x3f},
    {html_subdivide_image_placeholder_field, 60, 0x65},
    {html_subdivide_image_placeholder_field, 61, 0x3c},
    {html_subdivide_image_placeholder_field, 62, 0x28},
    {html_subdivide_image_placeholder_field, 63, 0x3f},
    {html_subdivide_image_placeholder_field, 64, 0x1c},
    {html_subdivide_image_placeholder_field, 65, 0xea},
    {html_subdivide_image_placeholder_field, 66, 0x3a},
    {html_subdivide_image_placeholder_field, 67, 0x3f},
    {html_subdivide_image_placeholder_seed, 0, 0x76},
    {html_subdivide_image_placeholder_seed, 1, 0x87},
    {html_subdivide_image_placeholder_seed, 2, 0xd3},
    {html_subdivide_image_placeholder_seed, 3, 0x53},
};

enum HtmlSubdivideImagePlaceholderCalled : uint8_t {
    html_subdivide_image_placeholder_calls_gdi_flush
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlSubdivideImagePlaceholderCall {
    HtmlSubdivideImagePlaceholderCalled called{};
    uint8_t argument_count{};
    HtmlSubdivideImagePlaceholderRef arguments[1]{};
    HtmlSubdivideImagePlaceholderRef result{};
};

inline constexpr HtmlSubdivideImagePlaceholderCall html_subdivide_image_placeholder_calls[] = {
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_subdivide_image_placeholder_calls_gdi_flush, 0, {}, {-1, 1}},
};
// End of reference cases hnkkrpgksw.

// Reference cases, generated: set ksmmvtqsgz, 4 cases. Do not edit by hand.
enum HtmlDrawGameImageBuffer : int8_t {
    html_draw_game_image_image,
    html_draw_game_image_canvas,
    html_draw_game_image_pixels,
    html_draw_game_image_bitmap,
    html_draw_game_image_field_cells,
    html_draw_game_image_field_rows
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlDrawGameImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlDrawGameImageCase {
    const char* name{};
    HtmlDrawGameImageRef obj{};
    HtmlDrawGameImageRef surface{};
    uint32_t image_first_word{};
    int32_t image_bottom{};
    int32_t image_left{};
    HtmlDrawGameImageRef image_bitmap{};
    int32_t image_src_w{};
    int32_t image_src_h{};
    int32_t image_disp_w{};
    int32_t image_disp_h{};
    uint32_t image_callback{};
    HtmlDrawGameImageRef canvas_pixels{};
    int32_t canvas_width{};
    uint32_t iat_gdi_flush{};
    uint32_t shimmer_frame{};
    /// Bit pattern.
    uint32_t shimmer_phase{};
    bool iat_gdi_flush_written{};
    uint32_t iat_gdi_flush_after{};
    bool shimmer_frame_written{};
    uint32_t shimmer_frame_after{};
    bool shimmer_phase_written{};
    uint32_t shimmer_phase_after{};
    /// Index into html_draw_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_draw_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlDrawGameImageCase html_draw_game_image_cases[] = {
    {"bottom up 3x2 bitmap copy",
     {html_draw_game_image_image, 0},
     {html_draw_game_image_canvas, 0},
     10084368u,
     3,
     1,
     {html_draw_game_image_bitmap, 0},
     3,
     2,
     3,
     2,
     1u,
     {html_draw_game_image_pixels, 0},
     5,
     8900624u,
     0u,
     0x00000000u,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     6,
     0,
     1},
    {"clipped right edge copy",
     {html_draw_game_image_image, 0},
     {html_draw_game_image_canvas, 0},
     10084368u,
     2,
     4,
     {html_draw_game_image_bitmap, 0},
     3,
     2,
     3,
     2,
     1u,
     {html_draw_game_image_pixels, 0},
     5,
     8900624u,
     0u,
     0x00000000u,
     false,
     0,
     false,
     0,
     false,
     0,
     6,
     2,
     1,
     1},
    {"missing callback draws placeholder",
     {html_draw_game_image_image, 0},
     {html_draw_game_image_canvas, 0},
     10084368u,
     4,
     0,
     {html_draw_game_image_bitmap, 0},
     4,
     4,
     4,
     4,
     0u,
     {html_draw_game_image_pixels, 0},
     6,
     8900624u,
     0u,
     0x00000000u,
     false,
     0,
     true,
     1u,
     true,
     0x3b800000u,
     8,
     32,
     2,
     23},
    {"missing bitmap draws placeholder",
     {html_draw_game_image_image, 0},
     {html_draw_game_image_canvas, 0},
     10084368u,
     4,
     1,
     {-1, 0},
     3,
     3,
     3,
     3,
     1u,
     {html_draw_game_image_pixels, 0},
     6,
     8900624u,
     0u,
     0x00000000u,
     false,
     0,
     true,
     1u,
     true,
     0x3b800000u,
     40,
     18,
     25,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlDrawGameImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlDrawGameImageChange html_draw_game_image_changes[] = {
    {html_draw_game_image_pixels, 26, 0x11}, {html_draw_game_image_pixels, 28, 0x22},
    {html_draw_game_image_pixels, 30, 0x33}, {html_draw_game_image_pixels, 38, 0x44},
    {html_draw_game_image_pixels, 40, 0x55}, {html_draw_game_image_pixels, 42, 0x66},
    {html_draw_game_image_pixels, 20, 0x11}, {html_draw_game_image_pixels, 32, 0x44},
    {html_draw_game_image_pixels, 0, 0x84},  {html_draw_game_image_pixels, 1, 0x10},
    {html_draw_game_image_pixels, 2, 0x84},  {html_draw_game_image_pixels, 3, 0x10},
    {html_draw_game_image_pixels, 4, 0x84},  {html_draw_game_image_pixels, 5, 0x10},
    {html_draw_game_image_pixels, 6, 0xd8},  {html_draw_game_image_pixels, 7, 0x18},
    {html_draw_game_image_pixels, 12, 0x84}, {html_draw_game_image_pixels, 13, 0x10},
    {html_draw_game_image_pixels, 14, 0x84}, {html_draw_game_image_pixels, 15, 0x10},
    {html_draw_game_image_pixels, 16, 0x84}, {html_draw_game_image_pixels, 17, 0x10},
    {html_draw_game_image_pixels, 18, 0x84}, {html_draw_game_image_pixels, 19, 0x10},
    {html_draw_game_image_pixels, 24, 0x84}, {html_draw_game_image_pixels, 25, 0x10},
    {html_draw_game_image_pixels, 26, 0x84}, {html_draw_game_image_pixels, 27, 0x10},
    {html_draw_game_image_pixels, 28, 0x84}, {html_draw_game_image_pixels, 29, 0x10},
    {html_draw_game_image_pixels, 30, 0x84}, {html_draw_game_image_pixels, 31, 0x10},
    {html_draw_game_image_pixels, 36, 0xd5}, {html_draw_game_image_pixels, 37, 0x18},
    {html_draw_game_image_pixels, 38, 0x84}, {html_draw_game_image_pixels, 39, 0x10},
    {html_draw_game_image_pixels, 40, 0x84}, {html_draw_game_image_pixels, 41, 0x10},
    {html_draw_game_image_pixels, 42, 0xd5}, {html_draw_game_image_pixels, 43, 0x18},
    {html_draw_game_image_pixels, 14, 0x84}, {html_draw_game_image_pixels, 15, 0x10},
    {html_draw_game_image_pixels, 16, 0x84}, {html_draw_game_image_pixels, 17, 0x10},
    {html_draw_game_image_pixels, 18, 0x88}, {html_draw_game_image_pixels, 19, 0x10},
    {html_draw_game_image_pixels, 26, 0x84}, {html_draw_game_image_pixels, 27, 0x10},
    {html_draw_game_image_pixels, 28, 0x84}, {html_draw_game_image_pixels, 29, 0x10},
    {html_draw_game_image_pixels, 30, 0x84}, {html_draw_game_image_pixels, 31, 0x10},
    {html_draw_game_image_pixels, 38, 0x84}, {html_draw_game_image_pixels, 39, 0x10},
    {html_draw_game_image_pixels, 40, 0x84}, {html_draw_game_image_pixels, 41, 0x10},
    {html_draw_game_image_pixels, 42, 0xd7}, {html_draw_game_image_pixels, 43, 0x18},
};

enum HtmlDrawGameImageCalled : uint8_t {
    html_draw_game_image_calls_gdi_flush,
    html_draw_game_image_calls_alloc,
    html_draw_game_image_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlDrawGameImageCall {
    HtmlDrawGameImageCalled called{};
    uint8_t argument_count{};
    HtmlDrawGameImageRef arguments[1]{};
    HtmlDrawGameImageRef result{};
};

inline constexpr HtmlDrawGameImageCall html_draw_game_image_calls[] = {
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_alloc, 1, {{-1, 100}}, {html_draw_game_image_field_cells, 0}},
    {html_draw_game_image_calls_alloc, 1, {{-1, 20}}, {html_draw_game_image_field_rows, 0}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_free, 1, {{html_draw_game_image_field_rows, 0}}, {-1, 0}},
    {html_draw_game_image_calls_free, 1, {{html_draw_game_image_field_cells, 0}}, {-1, 0}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_alloc, 1, {{-1, 64}}, {html_draw_game_image_field_cells, 0}},
    {html_draw_game_image_calls_alloc, 1, {{-1, 16}}, {html_draw_game_image_field_rows, 0}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_game_image_calls_free, 1, {{html_draw_game_image_field_rows, 0}}, {-1, 0}},
    {html_draw_game_image_calls_free, 1, {{html_draw_game_image_field_cells, 0}}, {-1, 0}},
};
// End of reference cases ksmmvtqsgz.

// Reference cases, generated: set trwhxksmqt, 8 cases. Do not edit by hand.
enum BoneyardsLoadSurfaceByExtensionBuffer : int8_t {
    boneyards_load_surface_by_extension_handler,
    boneyards_load_surface_by_extension_path_buf,
    boneyards_load_surface_by_extension_name_buf,
    boneyards_load_surface_by_extension_pcx_obj,
    boneyards_load_surface_by_extension_pcx_copy,
    boneyards_load_surface_by_extension_gaf_frame,
    boneyards_load_surface_by_extension_gaf_pal
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoneyardsLoadSurfaceByExtensionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoneyardsLoadSurfaceByExtensionCase {
    const char* name{};
    BoneyardsLoadSurfaceByExtensionRef obj{};
    BoneyardsLoadSurfaceByExtensionRef path{};
    BoneyardsLoadSurfaceByExtensionRef sequence{};
    int32_t frame{};
    int32_t pcx_obj_w{};
    int32_t pcx_obj_h{};
    int32_t result{};
    /// Index into boneyards_load_surface_by_extension_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoneyardsLoadSurfaceByExtensionCase boneyards_load_surface_by_extension_cases[] = {
    {"png path",
     {boneyards_load_surface_by_extension_handler, 0},
     {boneyards_load_surface_by_extension_path_buf, 0},
     {boneyards_load_surface_by_extension_name_buf, 0},
     0,
     0,
     0,
     3,
     0,
     2},
    {"uppercase PNG path",
     {boneyards_load_surface_by_extension_handler, 0},
     {boneyards_load_surface_by_extension_path_buf, 0},
     {boneyards_load_surface_by_extension_name_buf, 0},
     0,
     0,
     0,
     3,
     2,
     2},
    {"pcx path",
     {boneyards_load_surface_by_extension_handler, 0},
     {boneyards_load_surface_by_extension_path_buf, 0},
     {boneyards_load_surface_by_extension_name_buf, 0},
     0,
     4,
     2,
     3,
     4,
     7},
    {"jpg path",
     {boneyards_load_surface_by_extension_handler, 0},
     {boneyards_load_surface_by_extension_path_buf, 0},
     {boneyards_load_surface_by_extension_name_buf, 0},
     0,
     0,
     0,
     3,
     11,
     2},
    {"gaf path",
     {boneyards_load_surface_by_extension_handler, 0},
     {boneyards_load_surface_by_extension_path_buf, 0},
     {boneyards_load_surface_by_extension_name_buf, 0},
     2,
     0,
     0,
     3,
     13,
     8},
    {"unknown extension returns minus one",
     {boneyards_load_surface_by_extension_handler, 0},
     {boneyards_load_surface_by_extension_path_buf, 0},
     {boneyards_load_surface_by_extension_name_buf, 0},
     0,
     0,
     0,
     -1,
     21,
     0},
    {"null path returns minus one",
     {boneyards_load_surface_by_extension_handler, 0},
     {-1, 0},
     {boneyards_load_surface_by_extension_name_buf, 0},
     0,
     0,
     0,
     -1,
     21,
     0},
    {"null sequence returns minus one",
     {boneyards_load_surface_by_extension_handler, 0},
     {boneyards_load_surface_by_extension_path_buf, 0},
     {-1, 0},
     0,
     0,
     0,
     -1,
     21,
     0},
};

enum BoneyardsLoadSurfaceByExtensionCalled : uint8_t {
    boneyards_load_surface_by_extension_calls_gaf_open,
    boneyards_load_surface_by_extension_calls_gaf_seq_name,
    boneyards_load_surface_by_extension_calls_gaf_seq_idx,
    boneyards_load_surface_by_extension_calls_gaf_frame_idx,
    boneyards_load_surface_by_extension_calls_gaf_palette,
    boneyards_load_surface_by_extension_calls_gaf_data,
    boneyards_load_surface_by_extension_calls_alloc_slot,
    boneyards_load_surface_by_extension_calls_upload_slot,
    boneyards_load_surface_by_extension_calls_load_pcx,
    boneyards_load_surface_by_extension_calls_mem_alloc,
    boneyards_load_surface_by_extension_calls_copy_pcx,
    boneyards_load_surface_by_extension_calls_mem_free,
    boneyards_load_surface_by_extension_calls_free_pcx,
    boneyards_load_surface_by_extension_calls_load_png,
    boneyards_load_surface_by_extension_calls_load_jpg
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoneyardsLoadSurfaceByExtensionCall {
    BoneyardsLoadSurfaceByExtensionCalled called{};
    uint8_t argument_count{};
    BoneyardsLoadSurfaceByExtensionRef arguments[4]{};
    BoneyardsLoadSurfaceByExtensionRef result{};
};

inline constexpr BoneyardsLoadSurfaceByExtensionCall boneyards_load_surface_by_extension_calls[] = {
    {boneyards_load_surface_by_extension_calls_alloc_slot,
     1,
     {{boneyards_load_surface_by_extension_handler, 0}},
     {-1, 3}},
    {boneyards_load_surface_by_extension_calls_load_png,
     4,
     {{boneyards_load_surface_by_extension_handler, 0},
      {boneyards_load_surface_by_extension_path_buf, 0},
      {-1, 3},
      {-1, 9}},
     {-1, 1}},
    {boneyards_load_surface_by_extension_calls_alloc_slot,
     1,
     {{boneyards_load_surface_by_extension_handler, 0}},
     {-1, 3}},
    {boneyards_load_surface_by_extension_calls_load_png,
     4,
     {{boneyards_load_surface_by_extension_handler, 0},
      {boneyards_load_surface_by_extension_path_buf, 0},
      {-1, 3},
      {-1, 9}},
     {-1, 1}},
    {boneyards_load_surface_by_extension_calls_alloc_slot,
     1,
     {{boneyards_load_surface_by_extension_handler, 0}},
     {-1, 3}},
    {boneyards_load_surface_by_extension_calls_load_pcx,
     2,
     {{boneyards_load_surface_by_extension_path_buf, 0}, {-2, 0}},
     {boneyards_load_surface_by_extension_pcx_obj, 0}},
    {boneyards_load_surface_by_extension_calls_mem_alloc,
     1,
     {{-1, 32}},
     {boneyards_load_surface_by_extension_pcx_copy, 0}},
    {boneyards_load_surface_by_extension_calls_copy_pcx,
     2,
     {{boneyards_load_surface_by_extension_pcx_copy, 0},
      {boneyards_load_surface_by_extension_pcx_obj, 0}},
     {-1, 0}},
    {boneyards_load_surface_by_extension_calls_upload_slot,
     4,
     {{boneyards_load_surface_by_extension_handler, 0},
      {boneyards_load_surface_by_extension_pcx_copy, 0},
      {-2, 0},
      {boneyards_load_surface_by_extension_handler, 88}},
     {-1, 1}},
    {boneyards_load_surface_by_extension_calls_mem_free,
     1,
     {{boneyards_load_surface_by_extension_pcx_copy, 0}},
     {-1, 0}},
    {boneyards_load_surface_by_extension_calls_free_pcx,
     1,
     {{boneyards_load_surface_by_extension_pcx_obj, 0}},
     {-1, 0}},
    {boneyards_load_surface_by_extension_calls_alloc_slot,
     1,
     {{boneyards_load_surface_by_extension_handler, 0}},
     {-1, 3}},
    {boneyards_load_surface_by_extension_calls_load_jpg,
     3,
     {{boneyards_load_surface_by_extension_handler, 0},
      {boneyards_load_surface_by_extension_path_buf, 0},
      {-1, 3}},
     {-1, 1}},
    {boneyards_load_surface_by_extension_calls_gaf_open,
     2,
     {{-3, 0}, {boneyards_load_surface_by_extension_path_buf, 0}},
     {-1, 1}},
    {boneyards_load_surface_by_extension_calls_gaf_seq_name,
     2,
     {{-3, 0}, {boneyards_load_surface_by_extension_name_buf, 0}},
     {-1, 1}},
    {boneyards_load_surface_by_extension_calls_gaf_frame_idx, 2, {{-3, 0}, {-1, 2}}, {-1, 1}},
    {boneyards_load_surface_by_extension_calls_gaf_palette,
     1,
     {{-3, 0}},
     {boneyards_load_surface_by_extension_gaf_pal, 0}},
    {boneyards_load_surface_by_extension_calls_gaf_palette,
     1,
     {{-3, 0}},
     {boneyards_load_surface_by_extension_gaf_pal, 0}},
    {boneyards_load_surface_by_extension_calls_alloc_slot,
     1,
     {{boneyards_load_surface_by_extension_handler, 0}},
     {-1, 3}},
    {boneyards_load_surface_by_extension_calls_gaf_data,
     1,
     {{-3, 0}},
     {boneyards_load_surface_by_extension_gaf_frame, 0}},
    {boneyards_load_surface_by_extension_calls_upload_slot,
     4,
     {{boneyards_load_surface_by_extension_handler, 0},
      {boneyards_load_surface_by_extension_gaf_frame, 0},
      {boneyards_load_surface_by_extension_gaf_pal, 0},
      {boneyards_load_surface_by_extension_handler, 88}},
     {-1, 1}},
};
// End of reference cases trwhxksmqt.

// Reference cases, generated: set knngtjqpmx, 4 cases. Do not edit by hand.
enum BoneyardsParsePageTextBuffer : int8_t { boneyards_parse_page_text_text_buf };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoneyardsParsePageTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoneyardsParsePageTextCase {
    const char* name{};
    BoneyardsParsePageTextRef text{};
    /// Index into boneyards_parse_page_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoneyardsParsePageTextCase boneyards_parse_page_text_cases[] = {
    {"two words before hash comment", {boneyards_parse_page_text_text_buf, 0}, 0, 1},
    {"leading hash gives zero words", {boneyards_parse_page_text_text_buf, 0}, 1, 1},
    {"mixed whitespace three words", {boneyards_parse_page_text_text_buf, 0}, 2, 1},
    {"empty string gives zero words", {boneyards_parse_page_text_text_buf, 0}, 3, 1},
};

enum BoneyardsParsePageTextCalled : uint8_t { boneyards_parse_page_text_calls_handle_page_command };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoneyardsParsePageTextCall {
    BoneyardsParsePageTextCalled called{};
    uint8_t argument_count{};
    BoneyardsParsePageTextRef arguments[1]{};
    BoneyardsParsePageTextRef result{};
};

inline constexpr BoneyardsParsePageTextCall boneyards_parse_page_text_calls[] = {
    {boneyards_parse_page_text_calls_handle_page_command, 1, {{-2, 0}}, {-1, 0}},
    {boneyards_parse_page_text_calls_handle_page_command, 1, {{-2, 0}}, {-1, 0}},
    {boneyards_parse_page_text_calls_handle_page_command, 1, {{-2, 0}}, {-1, 0}},
    {boneyards_parse_page_text_calls_handle_page_command, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases knngtjqpmx.

// Reference cases, generated: set xmrsgmmhxr, 3 cases. Do not edit by hand.
enum HtmlDrawBlockTextBuffer : int8_t {
    html_draw_block_text_record,
    html_draw_block_text_canvas,
    html_draw_block_text_font,
    html_draw_block_text_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlDrawBlockTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlDrawBlockTextCase {
    const char* name{};
    HtmlDrawBlockTextRef obj{};
    HtmlDrawBlockTextRef page{};
    uint32_t record_kind{};
    int32_t record_bottom{};
    int32_t record_left{};
    int32_t record_width{};
    int32_t record_height{};
    HtmlDrawBlockTextRef record_text{};
    HtmlDrawBlockTextRef record_font{};
    uint32_t canvas_hdc{};
    uint32_t canvas_prev_obj{};
    uint32_t canvas_hfont{};
    HtmlDrawBlockTextRef canvas_current_font{};
    uint8_t canvas_dirty{};
    int32_t canvas_space_cx{};
    int32_t canvas_space_cy{};
    uint32_t font_colorref{};
    uint32_t iat_set_text_color{};
    uint32_t iat_get_text_extent{};
    uint32_t iat_select_object{};
    uint32_t iat_text_out{};
    bool iat_set_text_color_written{};
    uint32_t iat_set_text_color_after{};
    bool iat_get_text_extent_written{};
    uint32_t iat_get_text_extent_after{};
    bool iat_select_object_written{};
    uint32_t iat_select_object_after{};
    bool iat_text_out_written{};
    uint32_t iat_text_out_after{};
    /// Index into html_draw_block_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_draw_block_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlDrawBlockTextCase html_draw_block_text_cases[] = {
    {"word in the default colour",
     {html_draw_block_text_record, 0},
     {html_draw_block_text_canvas, 0},
     14553872u,
     40,
     7,
     12,
     15,
     {html_draw_block_text_text, 0},
     {html_draw_block_text_font, 0},
     100u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0,
     15132390u,
     8900624u,
     15416336u,
     10342672u,
     10615824u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     7,
     0,
     5},
    {"pink word at the top left",
     {html_draw_block_text_record, 0},
     {html_draw_block_text_canvas, 0},
     14553872u,
     15,
     0,
     18,
     15,
     {html_draw_block_text_text, 0},
     {html_draw_block_text_font, 0},
     100u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0,
     12599551u,
     8900624u,
     15416336u,
     10342672u,
     10615824u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     7,
     7,
     5,
     5},
    {"word part way down",
     {html_draw_block_text_record, 0},
     {html_draw_block_text_canvas, 0},
     14553872u,
     121,
     33,
     42,
     19,
     {html_draw_block_text_text, 0},
     {html_draw_block_text_font, 0},
     100u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0,
     65296u,
     8900624u,
     15416336u,
     10342672u,
     10615824u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     14,
     7,
     10,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlDrawBlockTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlDrawBlockTextChange html_draw_block_text_changes[] = {
    {html_draw_block_text_canvas, 44, 0x09},  {html_draw_block_text_canvas, 45, 0x03},
    {html_draw_block_text_canvas, 49, 0x12},  {html_draw_block_text_canvas, 51, 0x38},
    {html_draw_block_text_canvas, 105, 0x01}, {html_draw_block_text_canvas, 106, 0x05},
    {html_draw_block_text_canvas, 110, 0x0e}, {html_draw_block_text_canvas, 44, 0x09},
    {html_draw_block_text_canvas, 45, 0x03},  {html_draw_block_text_canvas, 49, 0x12},
    {html_draw_block_text_canvas, 51, 0x38},  {html_draw_block_text_canvas, 105, 0x01},
    {html_draw_block_text_canvas, 106, 0x05}, {html_draw_block_text_canvas, 110, 0x0e},
    {html_draw_block_text_canvas, 44, 0x09},  {html_draw_block_text_canvas, 45, 0x03},
    {html_draw_block_text_canvas, 49, 0x12},  {html_draw_block_text_canvas, 51, 0x38},
    {html_draw_block_text_canvas, 105, 0x01}, {html_draw_block_text_canvas, 106, 0x05},
    {html_draw_block_text_canvas, 110, 0x0e},
};

enum HtmlDrawBlockTextCalled : uint8_t {
    html_draw_block_text_calls_bind_font,
    html_draw_block_text_calls_set_text_color,
    html_draw_block_text_calls_get_text_extent,
    html_draw_block_text_calls_select_object,
    html_draw_block_text_calls_text_out
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlDrawBlockTextCall {
    HtmlDrawBlockTextCalled called{};
    uint8_t argument_count{};
    HtmlDrawBlockTextRef arguments[5]{};
    HtmlDrawBlockTextRef result{};
};

inline constexpr HtmlDrawBlockTextCall html_draw_block_text_calls[] = {
    {html_draw_block_text_calls_set_text_color, 2, {{-1, 100}, {-1, 15132390}}, {-1, 0}},
    {html_draw_block_text_calls_bind_font, 1, {{html_draw_block_text_font, 0}}, {-1, 777}},
    {html_draw_block_text_calls_get_text_extent,
     4,
     {{-1, 100}, {-3, 0}, {-1, 1}, {-2, 0}},
     {-1, 1}},
    {html_draw_block_text_calls_select_object, 2, {{-1, 100}, {-1, 777}}, {-1, 555}},
    {html_draw_block_text_calls_text_out,
     5,
     {{-1, 100}, {-1, 7}, {-1, 25}, {html_draw_block_text_text, 0}, {-1, 2}},
     {-1, 1}},
    {html_draw_block_text_calls_set_text_color, 2, {{-1, 100}, {-1, 12599551}}, {-1, 0}},
    {html_draw_block_text_calls_bind_font, 1, {{html_draw_block_text_font, 0}}, {-1, 777}},
    {html_draw_block_text_calls_get_text_extent,
     4,
     {{-1, 100}, {-3, 0}, {-1, 1}, {-2, 0}},
     {-1, 1}},
    {html_draw_block_text_calls_select_object, 2, {{-1, 100}, {-1, 777}}, {-1, 555}},
    {html_draw_block_text_calls_text_out,
     5,
     {{-1, 100}, {-1, 0}, {-1, 0}, {html_draw_block_text_text, 0}, {-1, 3}},
     {-1, 1}},
    {html_draw_block_text_calls_set_text_color, 2, {{-1, 100}, {-1, 65296}}, {-1, 0}},
    {html_draw_block_text_calls_bind_font, 1, {{html_draw_block_text_font, 0}}, {-1, 777}},
    {html_draw_block_text_calls_get_text_extent,
     4,
     {{-1, 100}, {-3, 0}, {-1, 1}, {-2, 0}},
     {-1, 1}},
    {html_draw_block_text_calls_select_object, 2, {{-1, 100}, {-1, 777}}, {-1, 555}},
    {html_draw_block_text_calls_text_out,
     5,
     {{-1, 100}, {-1, 33}, {-1, 102}, {html_draw_block_text_text, 0}, {-1, 7}},
     {-1, 1}},
};
// End of reference cases xmrsgmmhxr.

// Reference cases, generated: set ythmkmrwmg, 2 cases. Do not edit by hand.
enum HtmlMeasureTextWidthBuffer : int8_t {
    html_measure_text_width_record,
    html_measure_text_width_canvas,
    html_measure_text_width_font,
    html_measure_text_width_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlMeasureTextWidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlMeasureTextWidthCase {
    const char* name{};
    HtmlMeasureTextWidthRef obj{};
    HtmlMeasureTextWidthRef page{};
    uint32_t record_kind{};
    int32_t record_bottom{};
    int32_t record_left{};
    int32_t record_width{};
    int32_t record_height{};
    HtmlMeasureTextWidthRef record_text{};
    HtmlMeasureTextWidthRef record_font{};
    int32_t record_ascent{};
    uint32_t canvas_hdc{};
    uint32_t canvas_prev_obj{};
    uint32_t canvas_hfont{};
    HtmlMeasureTextWidthRef canvas_current_font{};
    uint8_t canvas_dirty{};
    int32_t canvas_space_cx{};
    int32_t canvas_space_cy{};
    uint32_t font_colorref{};
    uint32_t iat_set_text_color{};
    uint32_t iat_get_text_extent{};
    uint32_t iat_select_object{};
    uint32_t iat_get_text_metrics{};
    int32_t result{};
    bool iat_set_text_color_written{};
    uint32_t iat_set_text_color_after{};
    bool iat_get_text_extent_written{};
    uint32_t iat_get_text_extent_after{};
    bool iat_select_object_written{};
    uint32_t iat_select_object_after{};
    bool iat_get_text_metrics_written{};
    uint32_t iat_get_text_metrics_after{};
    /// Index into html_measure_text_width_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_measure_text_width_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlMeasureTextWidthCase html_measure_text_width_cases[] = {
    {"unmeasured word",
     {html_measure_text_width_record, 0},
     {html_measure_text_width_canvas, 0},
     14553872u,
     15,
     0,
     -1,
     -1,
     {html_measure_text_width_text, 0},
     {html_measure_text_width_font, 0},
     -1,
     100u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0,
     12599551u,
     8900624u,
     15416336u,
     10342672u,
     10615824u,
     5,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     20,
     0,
     6},
    {"measured word is kept",
     {html_measure_text_width_record, 0},
     {html_measure_text_width_canvas, 0},
     14553872u,
     40,
     7,
     12,
     15,
     {html_measure_text_width_text, 0},
     {html_measure_text_width_font, 0},
     11,
     100u,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0,
     15132390u,
     8900624u,
     15416336u,
     10342672u,
     10615824u,
     12,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     20,
     0,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlMeasureTextWidthChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlMeasureTextWidthChange html_measure_text_width_changes[] = {
    {html_measure_text_width_record, 21, 0x05},  {html_measure_text_width_record, 22, 0x00},
    {html_measure_text_width_record, 23, 0x00},  {html_measure_text_width_record, 24, 0x00},
    {html_measure_text_width_record, 25, 0x0e},  {html_measure_text_width_record, 26, 0x00},
    {html_measure_text_width_record, 27, 0x00},  {html_measure_text_width_record, 28, 0x00},
    {html_measure_text_width_record, 29, 0x0d},  {html_measure_text_width_record, 30, 0x00},
    {html_measure_text_width_record, 31, 0x00},  {html_measure_text_width_record, 32, 0x00},
    {html_measure_text_width_canvas, 44, 0x09},  {html_measure_text_width_canvas, 45, 0x03},
    {html_measure_text_width_canvas, 49, 0x12},  {html_measure_text_width_canvas, 51, 0x38},
    {html_measure_text_width_canvas, 52, 0x10},  {html_measure_text_width_canvas, 56, 0x0d},
    {html_measure_text_width_canvas, 106, 0x05}, {html_measure_text_width_canvas, 110, 0x0e},
};

enum HtmlMeasureTextWidthCalled : uint8_t {
    html_measure_text_width_calls_bind_font,
    html_measure_text_width_calls_set_text_color,
    html_measure_text_width_calls_get_text_extent,
    html_measure_text_width_calls_select_object,
    html_measure_text_width_calls_get_text_metrics
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlMeasureTextWidthCall {
    HtmlMeasureTextWidthCalled called{};
    uint8_t argument_count{};
    HtmlMeasureTextWidthRef arguments[4]{};
    HtmlMeasureTextWidthRef result{};
};

inline constexpr HtmlMeasureTextWidthCall html_measure_text_width_calls[] = {
    {html_measure_text_width_calls_set_text_color, 2, {{-1, 100}, {-1, 12599551}}, {-1, 0}},
    {html_measure_text_width_calls_bind_font, 1, {{html_measure_text_width_font, 0}}, {-1, 777}},
    {html_measure_text_width_calls_get_text_extent,
     4,
     {{-1, 100}, {-3, 0}, {-1, 1}, {-2, 0}},
     {-1, 1}},
    {html_measure_text_width_calls_select_object, 2, {{-1, 100}, {-1, 777}}, {-1, 555}},
    {html_measure_text_width_calls_get_text_extent,
     4,
     {{-1, 100}, {html_measure_text_width_text, 0}, {-1, 3}, {-2, 0}},
     {-1, 1}},
    {html_measure_text_width_calls_get_text_metrics,
     2,
     {{-1, 100}, {html_measure_text_width_canvas, 52}},
     {-1, 1}},
};
// End of reference cases ythmkmrwmg.

// Reference cases, generated: set vqwqhynvzz, 2 cases. Do not edit by hand.
enum HtmlDrawMissingGameImageBuffer : int8_t {
    html_draw_missing_game_image_image,
    html_draw_missing_game_image_canvas,
    html_draw_missing_game_image_pixels,
    html_draw_missing_game_image_bitmap,
    html_draw_missing_game_image_field_cells,
    html_draw_missing_game_image_field_rows
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HtmlDrawMissingGameImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HtmlDrawMissingGameImageCase {
    const char* name{};
    HtmlDrawMissingGameImageRef obj{};
    HtmlDrawMissingGameImageRef surface{};
    uint32_t image_kind{};
    int32_t image_bottom{};
    int32_t image_left{};
    HtmlDrawMissingGameImageRef image_bitmap{};
    int32_t image_src_w{};
    int32_t image_src_h{};
    int32_t image_disp_w{};
    int32_t image_disp_h{};
    uint32_t image_callback{};
    HtmlDrawMissingGameImageRef canvas_pixels{};
    int32_t canvas_width{};
    uint32_t iat_gdi_flush{};
    uint32_t shimmer_frame{};
    /// Bit pattern.
    uint32_t shimmer_phase{};
    bool iat_gdi_flush_written{};
    uint32_t iat_gdi_flush_after{};
    bool shimmer_frame_written{};
    uint32_t shimmer_frame_after{};
    bool shimmer_phase_written{};
    uint32_t shimmer_phase_after{};
    /// Index into html_draw_missing_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_draw_missing_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HtmlDrawMissingGameImageCase html_draw_missing_game_image_cases[] = {
    {"wide box on an odd page",
     {html_draw_missing_game_image_image, 0},
     {html_draw_missing_game_image_canvas, 0},
     10084368u,
     7,
     2,
     {-1, 0},
     5,
     4,
     5,
     4,
     0u,
     {html_draw_missing_game_image_pixels, 0},
     9,
     8900624u,
     37u,
     0x3e140000u,
     false,
     0,
     true,
     38u,
     true,
     0x3e180000u,
     0,
     45,
     0,
     26},
    {"tall box at the last frame",
     {html_draw_missing_game_image_image, 0},
     {html_draw_missing_game_image_canvas, 0},
     10084368u,
     9,
     3,
     {-1, 0},
     3,
     7,
     3,
     7,
     0u,
     {html_draw_missing_game_image_pixels, 0},
     8,
     8900624u,
     255u,
     0x3f7f0000u,
     false,
     0,
     true,
     0u,
     true,
     0x00000000u,
     45,
     45,
     26,
     30},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HtmlDrawMissingGameImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HtmlDrawMissingGameImageChange html_draw_missing_game_image_changes[] = {
    {html_draw_missing_game_image_pixels, 64, 0xac},
    {html_draw_missing_game_image_pixels, 65, 0x14},
    {html_draw_missing_game_image_pixels, 66, 0xac},
    {html_draw_missing_game_image_pixels, 67, 0x14},
    {html_draw_missing_game_image_pixels, 68, 0xac},
    {html_draw_missing_game_image_pixels, 69, 0x14},
    {html_draw_missing_game_image_pixels, 70, 0xac},
    {html_draw_missing_game_image_pixels, 71, 0x14},
    {html_draw_missing_game_image_pixels, 72, 0x89},
    {html_draw_missing_game_image_pixels, 73, 0x10},
    {html_draw_missing_game_image_pixels, 84, 0xac},
    {html_draw_missing_game_image_pixels, 85, 0x14},
    {html_draw_missing_game_image_pixels, 86, 0xac},
    {html_draw_missing_game_image_pixels, 87, 0x14},
    {html_draw_missing_game_image_pixels, 88, 0xac},
    {html_draw_missing_game_image_pixels, 89, 0x14},
    {html_draw_missing_game_image_pixels, 90, 0xac},
    {html_draw_missing_game_image_pixels, 91, 0x14},
    {html_draw_missing_game_image_pixels, 92, 0xac},
    {html_draw_missing_game_image_pixels, 93, 0x14},
    {html_draw_missing_game_image_pixels, 104, 0xac},
    {html_draw_missing_game_image_pixels, 105, 0x14},
    {html_draw_missing_game_image_pixels, 106, 0xac},
    {html_draw_missing_game_image_pixels, 107, 0x14},
    {html_draw_missing_game_image_pixels, 108, 0xac},
    {html_draw_missing_game_image_pixels, 109, 0x14},
    {html_draw_missing_game_image_pixels, 110, 0xac},
    {html_draw_missing_game_image_pixels, 111, 0x14},
    {html_draw_missing_game_image_pixels, 112, 0xac},
    {html_draw_missing_game_image_pixels, 113, 0x14},
    {html_draw_missing_game_image_pixels, 124, 0xfe},
    {html_draw_missing_game_image_pixels, 125, 0x1c},
    {html_draw_missing_game_image_pixels, 126, 0xac},
    {html_draw_missing_game_image_pixels, 127, 0x14},
    {html_draw_missing_game_image_pixels, 128, 0xac},
    {html_draw_missing_game_image_pixels, 129, 0x14},
    {html_draw_missing_game_image_pixels, 130, 0xac},
    {html_draw_missing_game_image_pixels, 131, 0x14},
    {html_draw_missing_game_image_pixels, 132, 0xd6},
    {html_draw_missing_game_image_pixels, 133, 0x18},
    {html_draw_missing_game_image_pixels, 144, 0x00},
    {html_draw_missing_game_image_pixels, 145, 0x00},
    {html_draw_missing_game_image_pixels, 146, 0x00},
    {html_draw_missing_game_image_pixels, 147, 0x00},
    {html_draw_missing_game_image_pixels, 148, 0x00},
    {html_draw_missing_game_image_pixels, 38, 0x84},
    {html_draw_missing_game_image_pixels, 39, 0x10},
    {html_draw_missing_game_image_pixels, 40, 0x84},
    {html_draw_missing_game_image_pixels, 41, 0x10},
    {html_draw_missing_game_image_pixels, 42, 0xd4},
    {html_draw_missing_game_image_pixels, 43, 0x18},
    {html_draw_missing_game_image_pixels, 54, 0x84},
    {html_draw_missing_game_image_pixels, 55, 0x10},
    {html_draw_missing_game_image_pixels, 56, 0x84},
    {html_draw_missing_game_image_pixels, 57, 0x10},
    {html_draw_missing_game_image_pixels, 58, 0x84},
    {html_draw_missing_game_image_pixels, 59, 0x10},
    {html_draw_missing_game_image_pixels, 70, 0x84},
    {html_draw_missing_game_image_pixels, 71, 0x10},
    {html_draw_missing_game_image_pixels, 72, 0x84},
    {html_draw_missing_game_image_pixels, 73, 0x10},
    {html_draw_missing_game_image_pixels, 74, 0x84},
    {html_draw_missing_game_image_pixels, 75, 0x10},
    {html_draw_missing_game_image_pixels, 86, 0x84},
    {html_draw_missing_game_image_pixels, 87, 0x10},
    {html_draw_missing_game_image_pixels, 88, 0x84},
    {html_draw_missing_game_image_pixels, 89, 0x10},
    {html_draw_missing_game_image_pixels, 90, 0x84},
    {html_draw_missing_game_image_pixels, 91, 0x10},
    {html_draw_missing_game_image_pixels, 102, 0x84},
    {html_draw_missing_game_image_pixels, 103, 0x10},
    {html_draw_missing_game_image_pixels, 104, 0x84},
    {html_draw_missing_game_image_pixels, 105, 0x10},
    {html_draw_missing_game_image_pixels, 106, 0x84},
    {html_draw_missing_game_image_pixels, 107, 0x10},
    {html_draw_missing_game_image_pixels, 118, 0x84},
    {html_draw_missing_game_image_pixels, 119, 0x10},
    {html_draw_missing_game_image_pixels, 120, 0x84},
    {html_draw_missing_game_image_pixels, 121, 0x10},
    {html_draw_missing_game_image_pixels, 122, 0x84},
    {html_draw_missing_game_image_pixels, 123, 0x10},
    {html_draw_missing_game_image_pixels, 134, 0xb1},
    {html_draw_missing_game_image_pixels, 135, 0x14},
    {html_draw_missing_game_image_pixels, 136, 0x84},
    {html_draw_missing_game_image_pixels, 137, 0x10},
    {html_draw_missing_game_image_pixels, 138, 0xae},
    {html_draw_missing_game_image_pixels, 139, 0x14},
    {html_draw_missing_game_image_pixels, 150, 0x00},
    {html_draw_missing_game_image_pixels, 151, 0x00},
    {html_draw_missing_game_image_pixels, 152, 0x00},
};

enum HtmlDrawMissingGameImageCalled : uint8_t {
    html_draw_missing_game_image_calls_gdi_flush,
    html_draw_missing_game_image_calls_alloc,
    html_draw_missing_game_image_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HtmlDrawMissingGameImageCall {
    HtmlDrawMissingGameImageCalled called{};
    uint8_t argument_count{};
    HtmlDrawMissingGameImageRef arguments[1]{};
    HtmlDrawMissingGameImageRef result{};
};

inline constexpr HtmlDrawMissingGameImageCall html_draw_missing_game_image_calls[] = {
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_alloc,
     1,
     {{-1, 120}},
     {html_draw_missing_game_image_field_cells, 0}},
    {html_draw_missing_game_image_calls_alloc,
     1,
     {{-1, 20}},
     {html_draw_missing_game_image_field_rows, 0}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_free,
     1,
     {{html_draw_missing_game_image_field_rows, 0}},
     {-1, 0}},
    {html_draw_missing_game_image_calls_free,
     1,
     {{html_draw_missing_game_image_field_cells, 0}},
     {-1, 0}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_alloc,
     1,
     {{-1, 128}},
     {html_draw_missing_game_image_field_cells, 0}},
    {html_draw_missing_game_image_calls_alloc,
     1,
     {{-1, 32}},
     {html_draw_missing_game_image_field_rows, 0}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_gdi_flush, 0, {}, {-1, 1}},
    {html_draw_missing_game_image_calls_free,
     1,
     {{html_draw_missing_game_image_field_rows, 0}},
     {-1, 0}},
    {html_draw_missing_game_image_calls_free,
     1,
     {{html_draw_missing_game_image_field_cells, 0}},
     {-1, 0}},
};
// End of reference cases vqwqhynvzz.

} // namespace html_recorded_cases
