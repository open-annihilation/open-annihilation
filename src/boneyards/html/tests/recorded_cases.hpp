// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>

#include "oa/test/reference_cases.hpp"
#include "copypages_cases.hpp"

namespace html_recorded_cases {

inline constexpr oa::test::ReferenceCases recorded_cases_file{
    "src/boneyards/html/tests/cases/recorded_cases.txt"
};

enum HtmlEvenPixelPitchBuffer : int8_t { html_even_pixel_pitch_record };

struct HtmlEvenPixelPitchCase {
    const char* name{};
    oa::test::Ref obj{};
    int32_t record_width{};
    int32_t result{};
};

inline const auto& html_even_pixel_pitch_cases =
    recorded_cases_file.cases<HtmlEvenPixelPitchCase, 8>("html_even_pixel_pitch");

enum HtmlDibPixelAddressBuffer : int8_t {
    html_dib_pixel_address_canvas,
    html_dib_pixel_address_pixels
};

struct HtmlDibPixelAddressCase {
    const char* name{};
    oa::test::Ref obj{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref canvas_pixels{};
    int32_t canvas_width{};
    uint32_t iat_gdi_flush{};
    oa::test::Ref result{};
    bool iat_gdi_flush_written{};
    uint32_t iat_gdi_flush_after{};
    /// Index into html_dib_pixel_address_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HtmlDibPixelAddressCalled : uint8_t { html_dib_pixel_address_calls_gdi_flush };

inline const auto& html_dib_pixel_address_cases =
    recorded_cases_file.cases<HtmlDibPixelAddressCase, 3>("html_dib_pixel_address");
inline const auto& html_dib_pixel_address_calls =
    recorded_cases_file.calls<HtmlDibPixelAddressCalled, 1, 3>("html_dib_pixel_address");

enum HtmlSelectMarkupFontBuffer : int8_t {
    html_select_markup_font_canvas,
    html_select_markup_font_font
};

struct HtmlSelectMarkupFontCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref font_arg{};
    uint32_t canvas_hdc{};
    uint32_t canvas_prev_obj{};
    uint32_t canvas_hfont{};
    oa::test::Ref canvas_current_font{};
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

enum HtmlSelectMarkupFontCalled : uint8_t {
    html_select_markup_font_calls_bind_font,
    html_select_markup_font_calls_set_text_color,
    html_select_markup_font_calls_get_text_extent,
    html_select_markup_font_calls_select_object
};

inline const auto& html_select_markup_font_cases =
    recorded_cases_file.cases<HtmlSelectMarkupFontCase, 3>("html_select_markup_font");
inline const auto& html_select_markup_font_changes =
    recorded_cases_file.changes<16>("html_select_markup_font");
inline const auto& html_select_markup_font_calls =
    recorded_cases_file.calls<HtmlSelectMarkupFontCalled, 4, 8>("html_select_markup_font");

enum HtmlClearPreviousFontBuffer : int8_t { html_clear_previous_font_canvas };

struct HtmlClearPreviousFontCase {
    const char* name{};
    oa::test::Ref obj{};
    uint32_t canvas_prev_obj{};
    /// Index into html_clear_previous_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& html_clear_previous_font_cases =
    recorded_cases_file.cases<HtmlClearPreviousFontCase, 2>("html_clear_previous_font");
inline const auto& html_clear_previous_font_changes =
    recorded_cases_file.changes<2>("html_clear_previous_font");

enum HtmlRefreshTextMetricsBuffer : int8_t { html_refresh_text_metrics_canvas };

struct HtmlRefreshTextMetricsCase {
    const char* name{};
    oa::test::Ref obj{};
    uint32_t canvas_hdc{};
    int32_t canvas_tm_height{};
    int32_t canvas_tm_ascent{};
    uint8_t canvas_dirty{};
    uint32_t iat_get_text_metrics{};
    oa::test::Ref result{};
    bool iat_get_text_metrics_written{};
    uint32_t iat_get_text_metrics_after{};
    /// Index into html_refresh_text_metrics_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_refresh_text_metrics_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HtmlRefreshTextMetricsCalled : uint8_t { html_refresh_text_metrics_calls_get_text_metrics };

inline const auto& html_refresh_text_metrics_cases =
    recorded_cases_file.cases<HtmlRefreshTextMetricsCase, 2>("html_refresh_text_metrics");
inline const auto& html_refresh_text_metrics_changes =
    recorded_cases_file.changes<3>("html_refresh_text_metrics");
inline const auto& html_refresh_text_metrics_calls =
    recorded_cases_file.calls<HtmlRefreshTextMetricsCalled, 2, 1>("html_refresh_text_metrics");

enum HtmlTableCellAtBuffer : int8_t { html_table_cell_at_record, html_table_cell_at_cells };

struct HtmlTableCellAtCase {
    const char* name{};
    oa::test::Ref obj{};
    int32_t row{};
    int32_t col{};
    int32_t record_columns{};
    int32_t record_rows{};
    oa::test::Ref record_cells{};
    oa::test::Ref record_end{};
    oa::test::Ref result{};
};

inline const auto& html_table_cell_at_cases =
    recorded_cases_file.cases<HtmlTableCellAtCase, 5>("html_table_cell_at");

enum HtmlLayoutCellBuffer : int8_t {
    html_layout_cell_record,
    html_layout_cell_flow,
    html_layout_cell_doc,
    html_layout_cell_canvas
};

struct HtmlLayoutCellCase {
    const char* name{};
    oa::test::Ref obj{};
    uint32_t record_first_word{};
    int32_t record_bottom{};
    int32_t record_left{};
    oa::test::Ref record_flow{};
    int32_t record_height{};
    int32_t record_width{};
    oa::test::Ref flow_doc{};
    oa::test::Ref doc_canvas{};
    /// Index into html_layout_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HtmlLayoutCellCalled : uint8_t { html_layout_cell_calls_layout_text };

inline const auto& html_layout_cell_cases =
    recorded_cases_file.cases<HtmlLayoutCellCase, 3>("html_layout_cell");
inline const auto& html_layout_cell_calls =
    recorded_cases_file.calls<HtmlLayoutCellCalled, 3, 3>("html_layout_cell");

enum HtmlConstructGameImageBuffer : int8_t { html_construct_game_image_record };

struct HtmlConstructGameImageCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref result{};
    /// Index into html_construct_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_construct_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HtmlConstructGameImageCalled : uint8_t { html_construct_game_image_calls_base_construct };

inline const auto& html_construct_game_image_cases =
    recorded_cases_file.cases<HtmlConstructGameImageCase, 1>("html_construct_game_image");
inline const auto& html_construct_game_image_changes =
    recorded_cases_file.changes<55>("html_construct_game_image");
inline const auto& html_construct_game_image_calls =
    recorded_cases_file.calls<HtmlConstructGameImageCalled, 2, 1>("html_construct_game_image");

enum HtmlDestroyGameImageBuffer : int8_t {
    html_destroy_game_image_record,
    html_destroy_game_image_bitmap,
    html_destroy_game_image_kind_store,
    html_destroy_game_image_param_store
};

struct HtmlDestroyGameImageCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref record_bitmap{};
    oa::test::Ref record_kind_store{};
    oa::test::Ref record_param_store{};
    uint8_t kind_store_refcount{};
    uint8_t param_store_refcount{};
    /// Index into html_destroy_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_destroy_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HtmlDestroyGameImageCalled : uint8_t {
    html_destroy_game_image_calls_free,
    html_destroy_game_image_calls_base_destroy
};

inline const auto& html_destroy_game_image_cases =
    recorded_cases_file.cases<HtmlDestroyGameImageCase, 2>("html_destroy_game_image");
inline const auto& html_destroy_game_image_changes =
    recorded_cases_file.changes<22>("html_destroy_game_image");
inline const auto& html_destroy_game_image_calls =
    recorded_cases_file.calls<HtmlDestroyGameImageCalled, 2, 5>("html_destroy_game_image");

enum HtmlPrepareGameImageBuffer : int8_t {
    html_prepare_game_image_record,
    html_prepare_game_image_kind_text,
    html_prepare_game_image_param_text,
    html_prepare_game_image_href_text,
    html_prepare_game_image_bitmap,
    html_prepare_game_image_kind_store,
    html_prepare_game_image_param_store
};

struct HtmlPrepareGameImageCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref kind{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref param{};
    uint32_t callback{};
    oa::test::Ref href{};
    oa::test::Ref record_kind_store{};
    oa::test::Ref record_param_store{};
    uint8_t result{};
    /// Index into html_prepare_game_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_prepare_game_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HtmlPrepareGameImageCalled : uint8_t {
    html_prepare_game_image_calls_alloc,
    html_prepare_game_image_calls_assign_string,
    html_prepare_game_image_calls_render_cb
};

inline const auto& html_prepare_game_image_cases =
    recorded_cases_file.cases<HtmlPrepareGameImageCase, 4>("html_prepare_game_image");
inline const auto& html_prepare_game_image_changes =
    recorded_cases_file.changes<66>("html_prepare_game_image");
inline const auto& html_prepare_game_image_calls =
    recorded_cases_file.calls<HtmlPrepareGameImageCalled, 5, 15>("html_prepare_game_image");

enum HtmlSubdivideImagePlaceholderBuffer : int8_t {
    html_subdivide_image_placeholder_canvas,
    html_subdivide_image_placeholder_pixels,
    html_subdivide_image_placeholder_row_ptrs,
    html_subdivide_image_placeholder_field,
    html_subdivide_image_placeholder_seed
};

struct HtmlSubdivideImagePlaceholderCase {
    const char* name{};
    oa::test::Ref surface{};
    oa::test::Ref rows{};
    oa::test::Ref seed_ptr{};
    int32_t origin_x{};
    int32_t origin_y{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    oa::test::Ref canvas_pixels{};
    int32_t canvas_width{};
    oa::test::Ref row_ptrs_r0{};
    oa::test::Ref row_ptrs_r1{};
    oa::test::Ref row_ptrs_r2{};
    oa::test::Ref row_ptrs_r3{};
    oa::test::Ref row_ptrs_r4{};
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

enum HtmlSubdivideImagePlaceholderCalled : uint8_t {
    html_subdivide_image_placeholder_calls_gdi_flush
};

inline const auto& html_subdivide_image_placeholder_cases =
    recorded_cases_file.cases<HtmlSubdivideImagePlaceholderCase, 4>(
        "html_subdivide_image_placeholder"
    );
inline const auto& html_subdivide_image_placeholder_changes =
    recorded_cases_file.changes<305>("html_subdivide_image_placeholder");
inline const auto& html_subdivide_image_placeholder_calls =
    recorded_cases_file.calls<HtmlSubdivideImagePlaceholderCalled, 1, 49>(
        "html_subdivide_image_placeholder"
    );

enum HtmlDrawGameImageBuffer : int8_t {
    html_draw_game_image_image,
    html_draw_game_image_canvas,
    html_draw_game_image_pixels,
    html_draw_game_image_bitmap,
    html_draw_game_image_field_cells,
    html_draw_game_image_field_rows
};

struct HtmlDrawGameImageCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref surface{};
    uint32_t image_first_word{};
    int32_t image_bottom{};
    int32_t image_left{};
    oa::test::Ref image_bitmap{};
    int32_t image_src_w{};
    int32_t image_src_h{};
    int32_t image_disp_w{};
    int32_t image_disp_h{};
    uint32_t image_callback{};
    oa::test::Ref canvas_pixels{};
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

enum HtmlDrawGameImageCalled : uint8_t {
    html_draw_game_image_calls_gdi_flush,
    html_draw_game_image_calls_alloc,
    html_draw_game_image_calls_free
};

inline const auto& html_draw_game_image_cases =
    recorded_cases_file.cases<HtmlDrawGameImageCase, 4>("html_draw_game_image");
inline const auto& html_draw_game_image_changes =
    recorded_cases_file.changes<58>("html_draw_game_image");
inline const auto& html_draw_game_image_calls =
    recorded_cases_file.calls<HtmlDrawGameImageCalled, 1, 39>("html_draw_game_image");

enum BoneyardsLoadSurfaceByExtensionBuffer : int8_t {
    boneyards_load_surface_by_extension_handler,
    boneyards_load_surface_by_extension_path_buf,
    boneyards_load_surface_by_extension_name_buf,
    boneyards_load_surface_by_extension_pcx_obj,
    boneyards_load_surface_by_extension_pcx_copy,
    boneyards_load_surface_by_extension_gaf_frame,
    boneyards_load_surface_by_extension_gaf_pal
};

struct BoneyardsLoadSurfaceByExtensionCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref path{};
    oa::test::Ref sequence{};
    int32_t frame{};
    int32_t pcx_obj_w{};
    int32_t pcx_obj_h{};
    int32_t result{};
    /// Index into boneyards_load_surface_by_extension_calls.
    uint32_t first_call{};
    uint32_t call_count{};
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

inline const auto& boneyards_load_surface_by_extension_cases =
    recorded_cases_file.cases<BoneyardsLoadSurfaceByExtensionCase, 8>(
        "boneyards_load_surface_by_extension"
    );
inline const auto& boneyards_load_surface_by_extension_calls =
    recorded_cases_file.calls<BoneyardsLoadSurfaceByExtensionCalled, 4, 21>(
        "boneyards_load_surface_by_extension"
    );

enum BoneyardsParsePageTextBuffer : int8_t { boneyards_parse_page_text_text_buf };

struct BoneyardsParsePageTextCase {
    const char* name{};
    oa::test::Ref text{};
    /// Index into boneyards_parse_page_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoneyardsParsePageTextCalled : uint8_t { boneyards_parse_page_text_calls_handle_page_command };

inline const auto& boneyards_parse_page_text_cases =
    recorded_cases_file.cases<BoneyardsParsePageTextCase, 4>("boneyards_parse_page_text");
inline const auto& boneyards_parse_page_text_calls =
    recorded_cases_file.calls<BoneyardsParsePageTextCalled, 1, 4>("boneyards_parse_page_text");

enum HtmlDrawBlockTextBuffer : int8_t {
    html_draw_block_text_record,
    html_draw_block_text_canvas,
    html_draw_block_text_font,
    html_draw_block_text_text
};

struct HtmlDrawBlockTextCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref page{};
    uint32_t record_kind{};
    int32_t record_bottom{};
    int32_t record_left{};
    int32_t record_width{};
    int32_t record_height{};
    oa::test::Ref record_text{};
    oa::test::Ref record_font{};
    uint32_t canvas_hdc{};
    uint32_t canvas_prev_obj{};
    uint32_t canvas_hfont{};
    oa::test::Ref canvas_current_font{};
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

enum HtmlDrawBlockTextCalled : uint8_t {
    html_draw_block_text_calls_bind_font,
    html_draw_block_text_calls_set_text_color,
    html_draw_block_text_calls_get_text_extent,
    html_draw_block_text_calls_select_object,
    html_draw_block_text_calls_text_out
};

inline const auto& html_draw_block_text_cases =
    recorded_cases_file.cases<HtmlDrawBlockTextCase, 3>("html_draw_block_text");
inline const auto& html_draw_block_text_changes =
    recorded_cases_file.changes<21>("html_draw_block_text");
inline const auto& html_draw_block_text_calls =
    recorded_cases_file.calls<HtmlDrawBlockTextCalled, 5, 15>("html_draw_block_text");

enum HtmlMeasureTextWidthBuffer : int8_t {
    html_measure_text_width_record,
    html_measure_text_width_canvas,
    html_measure_text_width_font,
    html_measure_text_width_text
};

struct HtmlMeasureTextWidthCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref page{};
    uint32_t record_kind{};
    int32_t record_bottom{};
    int32_t record_left{};
    int32_t record_width{};
    int32_t record_height{};
    oa::test::Ref record_text{};
    oa::test::Ref record_font{};
    int32_t record_ascent{};
    uint32_t canvas_hdc{};
    uint32_t canvas_prev_obj{};
    uint32_t canvas_hfont{};
    oa::test::Ref canvas_current_font{};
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

enum HtmlMeasureTextWidthCalled : uint8_t {
    html_measure_text_width_calls_bind_font,
    html_measure_text_width_calls_set_text_color,
    html_measure_text_width_calls_get_text_extent,
    html_measure_text_width_calls_select_object,
    html_measure_text_width_calls_get_text_metrics
};

inline const auto& html_measure_text_width_cases =
    recorded_cases_file.cases<HtmlMeasureTextWidthCase, 2>("html_measure_text_width");
inline const auto& html_measure_text_width_changes =
    recorded_cases_file.changes<20>("html_measure_text_width");
inline const auto& html_measure_text_width_calls =
    recorded_cases_file.calls<HtmlMeasureTextWidthCalled, 4, 6>("html_measure_text_width");

enum HtmlDrawMissingGameImageBuffer : int8_t {
    html_draw_missing_game_image_image,
    html_draw_missing_game_image_canvas,
    html_draw_missing_game_image_pixels,
    html_draw_missing_game_image_bitmap,
    html_draw_missing_game_image_field_cells,
    html_draw_missing_game_image_field_rows
};

struct HtmlDrawMissingGameImageCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref surface{};
    uint32_t image_kind{};
    int32_t image_bottom{};
    int32_t image_left{};
    oa::test::Ref image_bitmap{};
    int32_t image_src_w{};
    int32_t image_src_h{};
    int32_t image_disp_w{};
    int32_t image_disp_h{};
    uint32_t image_callback{};
    oa::test::Ref canvas_pixels{};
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

enum HtmlDrawMissingGameImageCalled : uint8_t {
    html_draw_missing_game_image_calls_gdi_flush,
    html_draw_missing_game_image_calls_alloc,
    html_draw_missing_game_image_calls_free
};

inline const auto& html_draw_missing_game_image_cases =
    recorded_cases_file.cases<HtmlDrawMissingGameImageCase, 2>("html_draw_missing_game_image");
inline const auto& html_draw_missing_game_image_changes =
    recorded_cases_file.changes<90>("html_draw_missing_game_image");
inline const auto& html_draw_missing_game_image_calls =
    recorded_cases_file.calls<HtmlDrawMissingGameImageCalled, 1, 56>(
        "html_draw_missing_game_image"
    );

} // namespace html_recorded_cases
