// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reference-case checks for the 16-bit markup page routines, table cell
// layout, font device selection, extension-based surface dispatch and
// page-command tokenization.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "oa/boneyards/html.hpp"
#include "oa/test/check.hpp"
#include "recorded_cases.hpp"
#include "test_support.hpp"

using namespace oa::boneyards::html;
using namespace html_recorded_cases;

namespace {

void test_html_even_pixel_pitch() {
    for (const auto& c : html_even_pixel_pitch_cases) {
        PixelSurface surface{};
        surface.width = c.record_width;
        OA_CHECK(html_even_pixel_pitch(surface) == c.result);
    }
}

void test_html_dib_pixel_address() {
    for (const auto& c : html_dib_pixel_address_cases) {
        std::vector<uint16_t> pixels(256, 0);
        int32_t flushes = 0;
        PixelSurface surface{};
        surface.pixels = pixels.data();
        surface.width = c.canvas_width;
        surface.flush_user = &flushes;
        surface.flush = [](void* user) { ++*static_cast<int32_t*>(user); };

        uint16_t* addr = html_dib_pixel_address(surface, c.x, c.y);
        OA_CHECK(addr != nullptr);
        const int64_t byte_offset = reinterpret_cast<const uint8_t*>(addr) -
                                    reinterpret_cast<const uint8_t*>(pixels.data());
        OA_CHECK(byte_offset == c.result.offset);
        OA_CHECK(flushes == static_cast<int32_t>(c.call_count));
    }

    // Null pixels and out-of-bounds coordinates return null.
    PixelSurface empty{};
    empty.width = 4;
    empty.height = 4;
    OA_CHECK(html_dib_pixel_address(empty, 0, 0) == nullptr);
    std::vector<uint16_t> buf(16, 0);
    empty.pixels = buf.data();
    OA_CHECK(html_dib_pixel_address(empty, -1, 0) == nullptr);
    OA_CHECK(html_dib_pixel_address(empty, 0, -1) == nullptr);
    OA_CHECK(html_dib_pixel_address(empty, 4, 0) == nullptr);
    OA_CHECK(html_dib_pixel_address(empty, 0, 4) == nullptr);
}

void test_html_select_markup_font() {
    struct Log {
        std::vector<HtmlSelectMarkupFontCalled> called;
        std::vector<uint32_t> color_args;
        std::vector<uint32_t> select_args;
        uint32_t bind_result{};
        uint32_t select_result{};
    };

    for (const auto& c : html_select_markup_font_cases) {
        Log log{};
        log.bind_result = 777u;
        log.select_result = 555u;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = html_select_markup_font_calls[c.first_call + i];
            if (call.called == html_select_markup_font_calls_bind_font)
                log.bind_result = static_cast<uint32_t>(call.result.offset);
            if (call.called == html_select_markup_font_calls_select_object)
                log.select_result = static_cast<uint32_t>(call.result.offset);
        }

        Environment env{};
        env.text.user = &log;
        env.text.stock_space = [](void* user) {
            static_cast<Log*>(user)->called.push_back(
                html_select_markup_font_calls_get_text_extent
            );
            return TextExtent{5, 14};
        };
        env.font_device.user = &log;
        env.font_device.set_text_color = [](void* user, uint32_t colorref) {
            auto* l = static_cast<Log*>(user);
            l->called.push_back(html_select_markup_font_calls_set_text_color);
            l->color_args.push_back(colorref);
        };
        env.font_device.bind_font = [](void* user, const MarkupFont&) {
            auto* l = static_cast<Log*>(user);
            l->called.push_back(html_select_markup_font_calls_bind_font);
            return l->bind_result;
        };
        env.font_device.select_object = [](void* user, uint32_t handle) {
            auto* l = static_cast<Log*>(user);
            l->called.push_back(html_select_markup_font_calls_select_object);
            l->select_args.push_back(handle);
            return l->select_result;
        };

        Document doc;
        document_init(doc, env);
        MarkupFont font{};
        font.colorref = c.font_colorref;
        doc.fonts.push_back(font);
        doc.canvas.font = (c.canvas_current_font.buffer == html_select_markup_font_font) ? 0 : -1;
        doc.canvas.bound_font = c.canvas_hfont;
        doc.canvas.previous_font = c.canvas_prev_obj;
        doc.canvas.metrics_dirty = c.canvas_dirty != 0;
        doc.canvas.space_cx = c.canvas_space_cx;
        doc.canvas.space_cy = c.canvas_space_cy;

        html_select_markup_font(doc, 0);

        OA_CHECK(log.called.size() == c.call_count);
        std::size_t color_i = 0;
        std::size_t select_i = 0;
        for (uint32_t i = 0; i < c.call_count && i < log.called.size(); ++i) {
            const auto& expected = html_select_markup_font_calls[c.first_call + i];
            OA_CHECK(log.called[i] == expected.called);
            if (expected.called == html_select_markup_font_calls_set_text_color) {
                OA_CHECK(color_i < log.color_args.size());
                OA_CHECK(
                    log.color_args[color_i++] == static_cast<uint32_t>(expected.arguments[1].offset)
                );
            } else if (expected.called == html_select_markup_font_calls_select_object) {
                OA_CHECK(select_i < log.select_args.size());
                OA_CHECK(
                    log.select_args[select_i++] ==
                    static_cast<uint32_t>(expected.arguments[1].offset)
                );
            }
        }

        // Verify changed canvas fields from recorded byte changes.
        uint32_t expected_prev = c.canvas_prev_obj;
        uint32_t expected_hfont = c.canvas_hfont;
        uint8_t expected_dirty = c.canvas_dirty;
        int32_t expected_cx = c.canvas_space_cx;
        int32_t expected_cy = c.canvas_space_cy;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& ch = html_select_markup_font_changes[c.first_change + i];
            if (ch.offset >= 20 && ch.offset < 24) {
                const uint32_t shift = (ch.offset - 20) * 8u;
                expected_prev = (expected_prev & ~(0xffu << shift)) |
                                (static_cast<uint32_t>(ch.value) << shift);
            } else if (ch.offset >= 44 && ch.offset < 48) {
                const uint32_t shift = (ch.offset - 44) * 8u;
                expected_hfont = (expected_hfont & ~(0xffu << shift)) |
                                 (static_cast<uint32_t>(ch.value) << shift);
            } else if (ch.offset == 105) {
                expected_dirty = ch.value;
            } else if (ch.offset == 106) {
                expected_cx = ch.value;
            } else if (ch.offset == 110) {
                expected_cy = ch.value;
            }
        }
        OA_CHECK(doc.canvas.font == 0);
        OA_CHECK(doc.canvas.previous_font == expected_prev);
        OA_CHECK(doc.canvas.bound_font == expected_hfont);
        OA_CHECK(doc.canvas.metrics_dirty == (expected_dirty != 0));
        OA_CHECK(doc.canvas.space_cx == expected_cx);
        OA_CHECK(doc.canvas.space_cy == expected_cy);
    }
}

// A word is drawn at its left edge with its top at its bottom less its
// height, in its font's colour, and the device's previous font is forgotten.
void test_html_draw_block_text() {
    constexpr const char* k_words[3] = {"ab", "War", "Kingdom"};
    // The recorded colours E6E6E6, FF40C0 and 10FF00 in RGB555.
    constexpr uint16_t k_colors[3] = {0x739c, 0x7d18, 0x0be0};

    struct Log {
        std::vector<HtmlDrawBlockTextCalled> called;
        uint32_t colorref{};
        std::string text;
        int32_t x{};
        int32_t y{};
        uint16_t color{};
    };

    for (std::size_t i = 0; i < std::size(html_draw_block_text_cases); ++i) {
        const auto& c = html_draw_block_text_cases[i];
        Log log{};
        Environment env{};
        env.pictures.game_render = true;
        env.text.user = &log;
        env.text.stock_space = [](void* user) {
            static_cast<Log*>(user)->called.push_back(html_draw_block_text_calls_get_text_extent);
            return TextExtent{5, 14};
        };
        env.text.draw_16 = [](void* user,
                              PixelSurface&,
                              const MarkupFont&,
                              const char* text,
                              int32_t length,
                              int32_t x,
                              int32_t y,
                              uint16_t color) {
            auto* l = static_cast<Log*>(user);
            l->called.push_back(html_draw_block_text_calls_text_out);
            l->text.assign(text, static_cast<std::size_t>(length));
            l->x = x;
            l->y = y;
            l->color = color;
        };
        env.font_device.user = &log;
        env.font_device.set_text_color = [](void* user, uint32_t colorref) {
            auto* l = static_cast<Log*>(user);
            l->called.push_back(html_draw_block_text_calls_set_text_color);
            l->colorref = colorref;
        };
        env.font_device.bind_font = [](void* user, const MarkupFont&) {
            static_cast<Log*>(user)->called.push_back(html_draw_block_text_calls_bind_font);
            return 777u;
        };
        env.font_device.select_object = [](void* user, uint32_t) {
            static_cast<Log*>(user)->called.push_back(html_draw_block_text_calls_select_object);
            return 555u;
        };

        Document doc;
        document_init(doc, env);
        doc.canvas.font = -1;
        MarkupFont font{};
        font.colorref = c.font_colorref;
        doc.fonts.push_back(font);
        TextRun run{};
        run.head.x = c.record_left;
        run.head.y = c.record_bottom;
        run.cx = c.record_width;
        run.cy = c.record_height;
        run.text = k_words[i];
        doc.texts.push_back(run);
        doc.flows[0].items.push_back(NodeRef{NodeKind::text, 0});
        doc.flows[0].laid_out = true;

        flow_draw(doc, 0);

        OA_CHECK(log.called.size() == c.call_count);
        for (uint32_t k = 0; k < c.call_count && k < log.called.size(); ++k) {
            const auto& expected = html_draw_block_text_calls[c.first_call + k];
            OA_CHECK(log.called[k] == expected.called);
            if (expected.called == html_draw_block_text_calls_set_text_color)
                OA_CHECK(log.colorref == static_cast<uint32_t>(expected.arguments[1].offset));
            if (expected.called != html_draw_block_text_calls_text_out)
                continue;
            OA_CHECK(log.x == expected.arguments[1].offset);
            OA_CHECK(log.y == expected.arguments[2].offset);
            OA_CHECK(static_cast<int64_t>(log.text.size()) == expected.arguments[4].offset);
        }
        OA_CHECK(log.text == k_words[i]);
        OA_CHECK(log.color == k_colors[i]);
        // The recorded call leaves no previous font behind.
        OA_CHECK(doc.canvas.previous_font == c.canvas_prev_obj);
        OA_CHECK(doc.canvas.bound_font == 777u);
    }
}

// Measuring a word selects its font, keeps its size and ascent and forgets the
// device's previous font; a measured word is not measured again.
void test_html_measure_text_width() {
    constexpr const char* k_words[2] = {"War", "ab"};

    for (std::size_t i = 0; i < std::size(html_measure_text_width_cases); ++i) {
        const auto& c = html_measure_text_width_cases[i];
        std::vector<HtmlMeasureTextWidthCalled> called;
        Environment env{};
        env.text.user = &called;
        env.text.stock_space = [](void* user) {
            static_cast<std::vector<HtmlMeasureTextWidthCalled>*>(user)->push_back(
                html_measure_text_width_calls_get_text_extent
            );
            return TextExtent{5, 14};
        };
        env.text.extent = [](void* user, const MarkupFont&, const char*, int32_t) {
            static_cast<std::vector<HtmlMeasureTextWidthCalled>*>(user)->push_back(
                html_measure_text_width_calls_get_text_extent
            );
            return TextExtent{5, 14};
        };
        env.text.metrics = [](void* user, const MarkupFont&) {
            static_cast<std::vector<HtmlMeasureTextWidthCalled>*>(user)->push_back(
                html_measure_text_width_calls_get_text_metrics
            );
            return TextMetrics{16, 13};
        };
        env.font_device.user = &called;
        env.font_device.set_text_color = [](void* user, uint32_t) {
            static_cast<std::vector<HtmlMeasureTextWidthCalled>*>(user)->push_back(
                html_measure_text_width_calls_set_text_color
            );
        };
        env.font_device.bind_font = [](void* user, const MarkupFont&) {
            static_cast<std::vector<HtmlMeasureTextWidthCalled>*>(user)->push_back(
                html_measure_text_width_calls_bind_font
            );
            return 777u;
        };
        env.font_device.select_object = [](void* user, uint32_t) {
            static_cast<std::vector<HtmlMeasureTextWidthCalled>*>(user)->push_back(
                html_measure_text_width_calls_select_object
            );
            return 555u;
        };
        Document doc;
        document_init(doc, env);
        doc.canvas.font = -1;
        MarkupFont font{};
        font.colorref = c.font_colorref;
        doc.fonts.push_back(font);
        TextRun run{};
        run.cx = c.record_width;
        run.cy = c.record_height;
        run.ascent = c.record_ascent;
        run.text = k_words[i];
        doc.texts.push_back(run);

        OA_CHECK(node_width(doc, NodeRef{NodeKind::text, 0}) == c.result);

        OA_CHECK(called.size() == c.call_count);
        for (uint32_t k = 0; k < c.call_count && k < called.size(); ++k)
            OA_CHECK(called[k] == html_measure_text_width_calls[c.first_call + k].called);
        // The recorded word fields, low byte of each.
        int32_t cx = c.record_width;
        int32_t cy = c.record_height;
        int32_t ascent = c.record_ascent;
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const auto& change = html_measure_text_width_changes[c.first_change + k];
            if (change.buffer != html_measure_text_width_record)
                continue;
            if (change.offset == 21)
                cx = change.value;
            else if (change.offset == 25)
                cy = change.value;
            else if (change.offset == 29)
                ascent = change.value;
        }
        OA_CHECK(doc.texts[0].cx == cx);
        OA_CHECK(doc.texts[0].cy == cy);
        OA_CHECK(doc.texts[0].ascent == ascent);
        OA_CHECK(doc.canvas.previous_font == c.canvas_prev_obj);
    }
}

void test_html_clear_previous_font() {
    for (const auto& c : html_clear_previous_font_cases) {
        Document doc;
        doc.canvas.previous_font = c.canvas_prev_obj;
        html_clear_previous_font(doc);
        OA_CHECK(doc.canvas.previous_font == 0u);
        OA_CHECK((c.canvas_prev_obj != 0u) == (c.change_count > 0u));
    }
}

void test_html_refresh_text_metrics() {
    for (const auto& c : html_refresh_text_metrics_cases) {
        int32_t metric_calls = 0;
        Environment env{};
        env.text.user = &metric_calls;
        env.text.metrics = [](void* user, const MarkupFont&) {
            ++*static_cast<int32_t*>(user);
            return TextMetrics{16, 13};
        };
        Document doc;
        document_init(doc, env);
        doc.fonts.push_back(MarkupFont{});
        doc.canvas.font = 0;
        doc.canvas.metrics = TextMetrics{c.canvas_tm_height, c.canvas_tm_ascent};
        doc.canvas.metrics_dirty = c.canvas_dirty != 0;

        const TextMetrics& result = html_refresh_text_metrics(doc);
        OA_CHECK(metric_calls == static_cast<int32_t>(c.call_count));
        OA_CHECK(!doc.canvas.metrics_dirty);
        if (c.change_count > 0) {
            OA_CHECK(result.height == html_refresh_text_metrics_changes[c.first_change].value);
            OA_CHECK(result.ascent == html_refresh_text_metrics_changes[c.first_change + 1].value);
        } else {
            OA_CHECK(result.height == c.canvas_tm_height);
            OA_CHECK(result.ascent == c.canvas_tm_ascent);
        }
    }
}

void test_html_table_cell_at() {
    for (const auto& c : html_table_cell_at_cases) {
        Table table{};
        table.columns = c.record_columns;
        table.rows = c.record_rows;
        const int32_t count = table.columns * table.rows;
        for (int32_t i = 0; i < count; ++i)
            table.cells.push_back(NodeRef{NodeKind::cell, i});

        const NodeRef found = html_table_cell_at(table, c.row, c.col);
        if (c.result.offset == c.record_end.offset) {
            OA_CHECK(found.kind == NodeKind::none);
        } else {
            OA_CHECK(found.kind == NodeKind::cell);
            OA_CHECK(found.index == static_cast<int32_t>(c.result.offset / 4));
        }
    }
    Table small{};
    small.columns = 2;
    small.rows = 2;
    small.cells.push_back(NodeRef{NodeKind::cell, 0});
    OA_CHECK(html_table_cell_at(small, -1, 0).kind == NodeKind::none);
    OA_CHECK(html_table_cell_at(small, 0, -1).kind == NodeKind::none);
    OA_CHECK(html_table_cell_at(small, 1, 1).kind == NodeKind::none);
}

void test_html_layout_cell() {
    // Expected {left, top, right, bottom} rects logged in layoutcell-cases.jsonl:
    // case 0: {24, 60, 144, 100}, case 1: {0, 0, 80, 15}, case 2: {310, 270, 560, 450}.
    constexpr int32_t k_expected_top[3] = {60, 0, 270};
    constexpr int32_t k_expected_left[3] = {24, 0, 310};
    constexpr int32_t k_expected_right[3] = {144, 80, 560};
    for (std::size_t i = 0; i < std::size(html_layout_cell_cases); ++i) {
        const auto& c = html_layout_cell_cases[i];
        html_test::FixedBackend backend;
        Environment env{};
        env.text = html_test::fixed_backend(&backend);
        env.palette = html_test::grey_palette();
        Document doc;
        document_init(doc, env);
        document_set_width(doc, 640);
        OA_CHECK(document_load(doc, "<BODY><TABLE><TR><TD>ab</TD></TR></TABLE></BODY>"));
        // Force a canvas so text measurement works.
        document_height(doc);

        Cell& cell = doc.cells[0];
        cell.head.x = c.record_left;
        cell.head.y = c.record_bottom;
        cell.width = c.record_width;
        cell.height = c.record_height;
        doc.flows[static_cast<std::size_t>(cell.flow)].laid_out = false;

        html_layout_cell(doc, 0);

        OA_CHECK(doc.flows[static_cast<std::size_t>(cell.flow)].laid_out);
        // Word "ab" sits at x = rect.left, baseline = rect.top + 2 + ascent(12),
        // bottom = baseline - ascent(12) + height(15) = rect.top + 17.
        OA_CHECK(doc.texts[0].head.x == k_expected_left[i]);
        OA_CHECK(doc.texts[0].head.y == k_expected_top[i] + 17);

        // Aligned right, the word (12 wide) and the space after it (4 wide)
        // end at the rectangle's right edge.
        doc.flows[static_cast<std::size_t>(cell.flow)].flags |= k_flow_align_right;
        html_layout_cell(doc, 0);
        OA_CHECK(doc.texts[0].head.x == k_expected_right[i] - 16);
        OA_CHECK(c.call_count == 1u);
    }
}

void test_html_construct_game_image() {
    for (const auto& c : html_construct_game_image_cases) {
        GameImage image{};
        image.head.x = 42;
        image.head.y = 99;
        image.width = 10;
        image.height = 20;
        image.source_width = 10;
        image.source_height = 20;
        image.bitmap = {1, 2, 3};
        image.kind = "rank";
        image.param = "1";
        image.ready = true;
        image.callback = [](void*, const char*, uint16_t*, int32_t, int32_t, const char*) {};

        html_construct_game_image(image);

        OA_CHECK(image.head.x == -1);
        OA_CHECK(image.head.y == -1);
        OA_CHECK(image.bitmap.empty());
        OA_CHECK(image.source_width == 0);
        OA_CHECK(image.source_height == 0);
        OA_CHECK(image.width == -1);
        OA_CHECK(image.height == -1);
        OA_CHECK(image.kind.empty());
        OA_CHECK(image.param.empty());
        OA_CHECK(image.callback == nullptr);
        OA_CHECK(!image.ready);
        OA_CHECK(c.call_count == 1u);
    }
}

void test_html_destroy_game_image() {
    for (const auto& c : html_destroy_game_image_cases) {
        GameImage image{};
        html_construct_game_image(image);
        if (c.record_bitmap.buffer == html_destroy_game_image_bitmap)
            image.bitmap.assign(16, 0x1234u);
        image.kind = "rank";
        image.param = "-1";
        image.source_width = 4;
        image.source_height = 4;
        image.ready = true;

        html_destroy_game_image(image);

        OA_CHECK(image.bitmap.empty());
        OA_CHECK(image.bitmap.capacity() == 0);
        OA_CHECK(image.kind.empty());
        OA_CHECK(image.param.empty());
        OA_CHECK(image.source_width == 0);
        OA_CHECK(image.source_height == 0);
        OA_CHECK(image.callback == nullptr);
        OA_CHECK(!image.ready);
        OA_CHECK(c.call_count >= 1u);
    }
}

void test_html_prepare_game_image() {
    constexpr const char* k_kinds[4] = {"rank", "minimap", "metarank", "rank"};
    constexpr const char* k_params[4] = {"-1", "7", "2", "0"};
    constexpr const char* k_hrefs[4] = {"target.htm", nullptr, nullptr, nullptr};

    struct CallbackLog {
        int32_t calls{};
        std::string kind;
        std::string param;
        int32_t width{};
        int32_t height{};
        uint16_t* bitmap{};
    };

    for (std::size_t i = 0; i < std::size(html_prepare_game_image_cases); ++i) {
        const auto& c = html_prepare_game_image_cases[i];
        GameImage image{};
        html_construct_game_image(image);
        CallbackLog log{};
        auto cb = [](void* user,
                     const char* kind,
                     uint16_t* bitmap,
                     int32_t width,
                     int32_t height,
                     const char* param) {
            auto* l = static_cast<CallbackLog*>(user);
            ++l->calls;
            l->kind = kind;
            l->param = param;
            l->width = width;
            l->height = height;
            l->bitmap = bitmap;
        };

        const bool ok = html_prepare_game_image(
            image,
            k_kinds[i],
            c.width,
            c.height,
            k_params[i],
            &log,
            c.callback != 0 ? +cb : nullptr,
            k_hrefs[i]
        );
        OA_CHECK(ok == (c.result != 0));
        OA_CHECK(image.ready);
        OA_CHECK(image.kind == k_kinds[i]);
        OA_CHECK(image.param == k_params[i]);

        // Verify allocated byte count from the recorded alloc call argument.
        const auto& alloc_call = html_prepare_game_image_calls[c.first_call];
        OA_CHECK(alloc_call.called == html_prepare_game_image_calls_alloc);
        OA_CHECK(
            static_cast<int64_t>(image.bitmap.size() * sizeof(uint16_t)) ==
            alloc_call.arguments[0].offset
        );

        // Verify callback invocation and dimensions from recorded render_cb call.
        bool expected_cb = false;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const auto& call = html_prepare_game_image_calls[c.first_call + k];
            if (call.called == html_prepare_game_image_calls_render_cb) {
                expected_cb = true;
                OA_CHECK(log.calls == 1);
                OA_CHECK(log.width == static_cast<int32_t>(call.arguments[2].offset));
                OA_CHECK(log.height == static_cast<int32_t>(call.arguments[3].offset));
                OA_CHECK(log.kind == k_kinds[i]);
                OA_CHECK(log.param == k_params[i]);
                OA_CHECK(log.bitmap == image.bitmap.data());
            }
        }
        if (!expected_cb)
            OA_CHECK(log.calls == 0);
        if (k_hrefs[i] != nullptr)
            OA_CHECK(image.head.href == k_hrefs[i]);
        else
            OA_CHECK(image.head.href == nullptr);
    }
}

// A side over 256 is refused and leaves nothing of the picture before it.
void test_refused_game_image() {
    int32_t calls{};
    const auto fill = [](void* user, const char*, uint16_t*, int32_t, int32_t, const char*) {
        ++*static_cast<int32_t*>(user);
    };
    GameImage image{};
    html_construct_game_image(image);
    for (const auto& [width, height] : {std::pair{257, 1}, std::pair{1, 0x7fffffff}}) {
        OA_CHECK(html_prepare_game_image(image, "rank", 256, 2, "1", &calls, fill));
        OA_CHECK(image.ready && image.bitmap.size() == 512);
        OA_CHECK(!html_prepare_game_image(image, "rank", width, height, "1", &calls, fill));
        OA_CHECK(!image.ready && image.bitmap.empty() && image.width == 0 && image.height == 0);
    }
    OA_CHECK(calls == 2);
}

void test_html_subdivide_image_placeholder() {
    for (const auto& c : html_subdivide_image_placeholder_cases) {
        std::vector<uint8_t> pixels_bytes(512, 0);
        std::vector<uint8_t> field_bytes(256, 0);
        auto write_f32 = [&](std::size_t off, uint32_t bits) {
            std::memcpy(field_bytes.data() + off, &bits, sizeof(bits));
        };
        write_f32(0, c.field_seed_cell_0);
        write_f32(16, c.field_seed_cell_1);
        write_f32(20, c.field_seed_cell_2);
        write_f32(48, c.field_seed_cell_3);
        write_f32(68, c.field_seed_cell_4);
        write_f32(80, c.field_seed_cell_5);
        write_f32(96, c.field_seed_cell_6);

        float* rows[5] = {
            reinterpret_cast<float*>(field_bytes.data() + c.row_ptrs_r0.offset),
            reinterpret_cast<float*>(field_bytes.data() + c.row_ptrs_r1.offset),
            reinterpret_cast<float*>(field_bytes.data() + c.row_ptrs_r2.offset),
            reinterpret_cast<float*>(field_bytes.data() + c.row_ptrs_r3.offset),
            reinterpret_cast<float*>(field_bytes.data() + c.row_ptrs_r4.offset),
        };

        std::vector<uint8_t> expected_pixels = pixels_bytes;
        std::vector<uint8_t> expected_field = field_bytes;
        uint32_t expected_seed = c.seed_value;
        uint8_t expected_seed_bytes[4]{};
        std::memcpy(expected_seed_bytes, &expected_seed, 4);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& ch = html_subdivide_image_placeholder_changes[c.first_change + i];
            if (ch.buffer == html_subdivide_image_placeholder_pixels)
                expected_pixels[ch.offset] = ch.value;
            else if (ch.buffer == html_subdivide_image_placeholder_field)
                expected_field[ch.offset] = ch.value;
            else if (ch.buffer == html_subdivide_image_placeholder_seed && ch.offset < 4)
                expected_seed_bytes[ch.offset] = ch.value;
        }
        std::memcpy(&expected_seed, expected_seed_bytes, 4);

        int32_t flushes = 0;
        PixelSurface surface{};
        surface.pixels = reinterpret_cast<uint16_t*>(pixels_bytes.data());
        surface.width = c.canvas_width;
        surface.flush_user = &flushes;
        surface.flush = [](void* user) { ++*static_cast<int32_t*>(user); };

        uint32_t seed = c.seed_value;
        const float phase = std::bit_cast<float>(c.shimmer_phase);
        html_subdivide_image_placeholder(
            surface, rows, &seed, phase, c.origin_x, c.origin_y, c.left, c.top, c.right, c.bottom
        );

        OA_CHECK(flushes == static_cast<int32_t>(c.call_count));
        OA_CHECK(seed == expected_seed);
        OA_CHECK(pixels_bytes == expected_pixels);
        OA_CHECK(field_bytes == expected_field);
    }
}

void test_html_draw_game_image() {
    const uint16_t sample_bitmap[6] = {0x0011u, 0x0022u, 0x0033u, 0x0044u, 0x0055u, 0x0066u};

    for (const auto& c : html_draw_game_image_cases) {
        std::vector<uint8_t> pixels_bytes(512, 0);
        std::vector<uint8_t> expected_pixels = pixels_bytes;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& ch = html_draw_game_image_changes[c.first_change + i];
            if (ch.buffer == html_draw_game_image_pixels)
                expected_pixels[ch.offset] = ch.value;
        }
        int32_t expected_flushes = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            if (html_draw_game_image_calls[c.first_call + i].called ==
                html_draw_game_image_calls_gdi_flush)
                ++expected_flushes;
        }

        int32_t flushes = 0;
        PixelSurface surface{};
        surface.pixels = reinterpret_cast<uint16_t*>(pixels_bytes.data());
        surface.width = c.canvas_width;
        surface.flush_user = &flushes;
        surface.flush = [](void* user) { ++*static_cast<int32_t*>(user); };

        GameImage image{};
        html_construct_game_image(image);
        image.head.x = c.image_left;
        image.head.y = c.image_bottom;
        image.source_width = c.image_src_w;
        image.source_height = c.image_src_h;
        image.width = c.image_disp_w;
        image.height = c.image_disp_h;
        if (c.image_bitmap.buffer == html_draw_game_image_bitmap) {
            const std::size_t count =
                static_cast<std::size_t>(c.image_src_w) * static_cast<std::size_t>(c.image_src_h);
            image.bitmap.assign(count, 0);
            for (std::size_t k = 0; k < count && k < 6; ++k)
                image.bitmap[k] = sample_bitmap[k];
        }
        if (c.image_callback != 0u) {
            image.callback = [](void*, const char*, uint16_t*, int32_t, int32_t, const char*) {};
        }

        Shimmer shimmer{};
        shimmer.frame = c.shimmer_frame;
        shimmer.phase = std::bit_cast<float>(c.shimmer_phase);

        html_draw_game_image(image, surface, shimmer);

        OA_CHECK(flushes == expected_flushes);
        OA_CHECK(pixels_bytes == expected_pixels);
        if (c.shimmer_frame_written)
            OA_CHECK(shimmer.frame == c.shimmer_frame_after);
        if (c.shimmer_phase_written)
            OA_CHECK(std::bit_cast<uint32_t>(shimmer.phase) == c.shimmer_phase_after);
    }
}

// A picture with no bitmap and no supplier, off the page's left edge and not
// square: its pattern, and the half of its bottom row that turns black.
void test_html_draw_missing_game_image() {
    for (const auto& c : html_draw_missing_game_image_cases) {
        std::vector<uint8_t> pixels_bytes(512, 0xee);
        std::vector<uint8_t> expected_pixels = pixels_bytes;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& ch = html_draw_missing_game_image_changes[c.first_change + i];
            if (ch.buffer == html_draw_missing_game_image_pixels)
                expected_pixels[ch.offset] = ch.value;
        }
        PixelSurface surface{};
        surface.pixels = reinterpret_cast<uint16_t*>(pixels_bytes.data());
        surface.width = c.canvas_width;
        GameImage image{};
        html_construct_game_image(image);
        image.head.x = c.image_left;
        image.head.y = c.image_bottom;
        image.source_width = c.image_src_w;
        image.source_height = c.image_src_h;
        image.width = c.image_disp_w;
        image.height = c.image_disp_h;
        Shimmer shimmer{};
        shimmer.frame = c.shimmer_frame;
        shimmer.phase = std::bit_cast<float>(c.shimmer_phase);

        html_draw_game_image(image, surface, shimmer);

        OA_CHECK(pixels_bytes == expected_pixels);
        OA_CHECK(shimmer.frame == c.shimmer_frame_after);
        OA_CHECK(std::bit_cast<uint32_t>(shimmer.phase) == c.shimmer_phase_after);
    }
}

void test_html_copy_keyed_picture_pages() {
    const std::vector<uint16_t> sources[3] = {
        {0x7c1fu, 0x1234u, 0x0056u, 0x0000u, 0x0078u, 0x7c1fu, 0x009au, 0x0000u},
        {0x0001u,
         0x0002u,
         0x0003u,
         0x0000u,
         0x0004u,
         0x0005u,
         0x0006u,
         0x0000u,
         0x0007u,
         0x7c1fu,
         0x0009u,
         0x0000u},
        {}
    };

    struct DeviceLog {
        int32_t locks{};
        int32_t unlocks{};
        std::vector<uint32_t> submits;
    };

    for (std::size_t i = 0; i < std::size(html_copy_keyed_picture_pages_cases); ++i) {
        const auto& c = html_copy_keyed_picture_pages_cases[i];
        const int32_t w0 = c.page0_desc_width;
        const int32_t w1 = c.page1_desc_width;
        std::vector<uint16_t> page0(static_cast<std::size_t>(w0 * k_keyed_page_rows), 0);
        std::vector<uint16_t> page1(static_cast<std::size_t>(w1 * k_keyed_page_rows), 0);

        std::vector<uint8_t> expected_page0(page0.size() * 2, 0);
        std::vector<uint8_t> expected_page1(page1.size() * 2, 0);
        constexpr uint32_t k_page0_offset = 20u;
        constexpr uint32_t k_page1_offset = 262164u;
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const auto& ch = html_copy_keyed_picture_pages_changes[c.first_change + k];
            if (ch.buffer != html_copy_keyed_picture_pages_owner)
                continue;
            if (ch.offset >= k_page0_offset && ch.offset < k_page0_offset + expected_page0.size()) {
                expected_page0[ch.offset - k_page0_offset] = ch.value;
            } else if (
                ch.offset >= k_page1_offset && ch.offset < k_page1_offset + expected_page1.size()
            ) {
                expected_page1[ch.offset - k_page1_offset] = ch.value;
            }
        }

        PixelSurface source{};
        source.pixels = (c.dib_pixels.buffer == html_copy_keyed_picture_pages_source)
                            ? const_cast<uint16_t*>(sources[i].data())
                            : nullptr;
        source.width = c.dib_width;
        source.height = c.dib_height;

        DeviceLog log{};
        KeyedPageDevice device{};
        device.user = &log;
        device.lock = [](void* user) { ++static_cast<DeviceLog*>(user)->locks; };
        device.submit = [](void* user, uint32_t tex) {
            static_cast<DeviceLog*>(user)->submits.push_back(tex);
        };
        device.unlock = [](void* user) { ++static_cast<DeviceLog*>(user)->unlocks; };

        html_copy_keyed_picture_pages(
            source,
            c.owner_scroll_rng,
            c.owner_scroll_idx,
            c.owner_max_rows,
            page0.data(),
            w0,
            page1.data(),
            w1,
            c.owner_tex0,
            c.owner_tex1,
            device
        );

        std::vector<uint8_t> actual_page0(expected_page0.size(), 0);
        std::vector<uint8_t> actual_page1(expected_page1.size(), 0);
        std::memcpy(actual_page0.data(), page0.data(), actual_page0.size());
        std::memcpy(actual_page1.data(), page1.data(), actual_page1.size());
        OA_CHECK(actual_page0 == expected_page0);
        OA_CHECK(actual_page1 == expected_page1);

        if (c.call_count == 0) {
            OA_CHECK(log.locks == 0);
            OA_CHECK(log.unlocks == 0);
            OA_CHECK(log.submits.empty());
        } else {
            OA_CHECK(log.locks == 1);
            OA_CHECK(log.unlocks == 1);
            OA_CHECK(log.submits.size() == 2);
            OA_CHECK(log.submits[0] == c.owner_tex0);
            OA_CHECK(log.submits[1] == c.owner_tex1);
        }
    }
}

void test_boneyards_load_surface_by_extension() {
    constexpr const char* k_paths[8] = {
        "a.png", "a.PNG", "a.pcx", "a.jpg", "a.gaf", "a.bmp", nullptr, "a.png"
    };
    constexpr const char* k_seqs[8] = {"", "", "", "", "seq", "", "", nullptr};

    struct DispatchLog {
        std::string kind;
        int32_t alloc_calls{};
        int32_t key_index{};
        int32_t frame{};
        std::string sequence;
    };

    for (std::size_t i = 0; i < std::size(boneyards_load_surface_by_extension_cases); ++i) {
        const auto& c = boneyards_load_surface_by_extension_cases[i];
        DispatchLog log{};
        SurfaceExtensionHandlers handlers{};
        handlers.user = &log;
        handlers.alloc_slot = [](void* user) {
            ++static_cast<DispatchLog*>(user)->alloc_calls;
            return 3;
        };
        handlers.load_gaf = [](void* user, const char*, const char* seq, int32_t frame) {
            auto* l = static_cast<DispatchLog*>(user);
            l->kind = "gaf";
            l->sequence = seq;
            l->frame = frame;
            return 3;
        };
        handlers.load_tsf = [](void* user, const char*, const char*, int32_t, int32_t) {
            static_cast<DispatchLog*>(user)->kind = "tsf";
            return true;
        };
        handlers.load_pcx = [](void* user, const char*, int32_t) {
            static_cast<DispatchLog*>(user)->kind = "pcx";
            return true;
        };
        handlers.load_png = [](void* user, const char*, int32_t, int32_t key) {
            auto* l = static_cast<DispatchLog*>(user);
            l->kind = "png";
            l->key_index = key;
            return true;
        };
        handlers.load_jpg = [](void* user, const char*, int32_t) {
            static_cast<DispatchLog*>(user)->kind = "jpg";
            return true;
        };

        const int32_t slot =
            boneyards_load_surface_by_extension(k_paths[i], k_seqs[i], c.frame, handlers);
        OA_CHECK(slot == c.result);
        if (c.result == -1) {
            OA_CHECK(log.kind.empty());
            OA_CHECK(log.alloc_calls == 0);
        } else if (i == 0 || i == 1) {
            OA_CHECK(log.kind == "png");
            OA_CHECK(log.alloc_calls == 1);
            OA_CHECK(log.key_index == k_png_surface_key_index);
        } else if (i == 2) {
            OA_CHECK(log.kind == "pcx");
            OA_CHECK(log.alloc_calls == 1);
        } else if (i == 3) {
            OA_CHECK(log.kind == "jpg");
            OA_CHECK(log.alloc_calls == 1);
        } else if (i == 4) {
            OA_CHECK(log.kind == "gaf");
            OA_CHECK(log.sequence == "seq");
            OA_CHECK(log.frame == 2);
        }
    }

    // TSF dispatch also allocates a slot and calls load_tsf.
    DispatchLog tsf_log{};
    SurfaceExtensionHandlers tsf_handlers{};
    tsf_handlers.user = &tsf_log;
    tsf_handlers.alloc_slot = [](void* user) {
        ++static_cast<DispatchLog*>(user)->alloc_calls;
        return 5;
    };
    tsf_handlers.load_tsf = [](void* user, const char*, const char* seq, int32_t frame, int32_t) {
        auto* l = static_cast<DispatchLog*>(user);
        l->kind = "tsf";
        l->sequence = seq;
        l->frame = frame;
        return true;
    };
    OA_CHECK(boneyards_load_surface_by_extension("x.TSF", "idle", 1, tsf_handlers) == 5);
    OA_CHECK(tsf_log.kind == "tsf" && tsf_log.sequence == "idle" && tsf_log.frame == 1);
    OA_CHECK(boneyards_load_surface_by_extension("ab", "", 0, tsf_handlers) == -1);
}

// Boundary behaviour around the recorded cases: a default game picture
// keeps unknown sizes, a 1x1 picture prepares and draws at the bottom row,
// the page-command word list stops at its fixed capacity, and a missing
// first keyed page still submits both pages.
void test_routine_boundaries() {
    GameImage fresh{};
    OA_CHECK(fresh.width == -1 && fresh.height == -1);

    struct PrepareLog {
        int32_t calls{};
        int32_t width{};
        int32_t height{};
    } log{};

    GameImage one{};
    html_construct_game_image(one);
    OA_CHECK(html_prepare_game_image(
        one,
        "kind",
        1,
        1,
        "param",
        &log,
        [](void* user, const char*, uint16_t* bitmap, int32_t width, int32_t height, const char*) {
            auto* l = static_cast<PrepareLog*>(user);
            ++l->calls;
            l->width = width;
            l->height = height;
            if (bitmap != nullptr && width > 0 && height > 0)
                bitmap[0] = 0x1234u;
        },
        nullptr
    ));
    OA_CHECK(log.calls == 1 && log.width == 1 && log.height == 1);
    OA_CHECK(one.bitmap.size() == 1 && one.source_width == 1 && one.source_height == 1);

    std::vector<uint16_t> pixels(16, k_canvas_clear_16);
    PixelSurface surface{};
    surface.pixels = pixels.data();
    surface.width = 4;
    surface.height = 4;
    Shimmer shimmer{};
    one.head.x = 0;
    one.head.y = 0;
    html_draw_game_image(one, surface, shimmer);
    OA_CHECK(pixels[0] == 0x1234u);

    std::string many;
    for (int32_t i = 0; i < 200; ++i) {
        if (i > 0)
            many += ' ';
        many += 'w';
        many += std::to_string(i);
    }

    struct Capture {
        int32_t count{};
        std::string first;
    } capture{};

    boneyards_parse_page_text(
        many.c_str(), &capture, [](void* user, const PageCommandTokens& tokens) {
            auto* out = static_cast<Capture*>(user);
            out->count = tokens.count;
            if (tokens.count > 0) {
                out->first = tokens.words[0];
            }
        }
    );
    OA_CHECK(capture.count == k_page_command_max_words);
    OA_CHECK(capture.first == "w0");

    // A game picture whose bottom row sits above the surface draws nothing.
    GameImage above{};
    html_construct_game_image(above);
    OA_CHECK(html_prepare_game_image(
        above,
        "kind",
        1,
        2,
        "",
        nullptr,
        [](void*, const char*, uint16_t* bitmap, int32_t, int32_t, const char*) {
            bitmap[0] = 0x1111u;
            bitmap[1] = 0x2222u;
        },
        nullptr
    ));
    above.head.x = 0;
    above.head.y = -1;
    std::vector<uint16_t> above_pixels(16, k_canvas_clear_16);
    PixelSurface above_surface{};
    above_surface.pixels = above_pixels.data();
    above_surface.width = 4;
    above_surface.height = 4;
    html_draw_game_image(above, above_surface, shimmer);
    OA_CHECK(std::all_of(above_pixels.begin(), above_pixels.end(), [](uint16_t v) {
        return v == k_canvas_clear_16;
    }));

    std::vector<uint16_t> source_pixels{
        0x7c1fu, 0x1234u, 0x0056u, 0x0000u, 0x0078u, 0x7c1fu, 0x009au, 0x0000u
    };
    PixelSurface source{};
    source.pixels = source_pixels.data();
    source.width = 3;
    source.height = 2;
    std::vector<uint16_t> page1(static_cast<std::size_t>(2 * k_keyed_page_rows), 0);

    struct DeviceLog {
        std::vector<uint32_t> submits;
    } device_log{};

    KeyedPageDevice device{};
    device.user = &device_log;
    device.submit = [](void* user, uint32_t tex) {
        static_cast<DeviceLog*>(user)->submits.push_back(tex);
    };
    html_copy_keyed_picture_pages(source, 0, 0, 2, nullptr, 2, page1.data(), 2, 101, 202, device);
    // A picture whose bottom row is the surface's first row past its end
    // copies only the row that lands inside, and a missing picture there
    // fills nothing.
    {
        GameImage bottom_edge{};
        html_construct_game_image(bottom_edge);
        OA_CHECK(html_prepare_game_image(
            bottom_edge,
            "kind",
            1,
            2,
            "",
            nullptr,
            [](void*, const char*, uint16_t* bitmap, int32_t, int32_t, const char*) {
                bitmap[0] = 0x1111u;
                bitmap[1] = 0x2222u;
            },
            nullptr
        ));
        bottom_edge.head.x = 0;
        bottom_edge.head.y = 4;
        // Four sentinel pixels past the surface catch a row written too far.
        std::vector<uint16_t> edge_surface(20, 0xbeefu);
        std::fill(edge_surface.begin(), edge_surface.begin() + 16, k_canvas_clear_16);
        PixelSurface edge_surf{};
        edge_surf.pixels = edge_surface.data();
        edge_surf.width = 4;
        edge_surf.height = 4;
        Shimmer edge_shimmer2{};
        html_draw_game_image(bottom_edge, edge_surf, edge_shimmer2);
        OA_CHECK(edge_surface[3 * 4] == 0x1111u);
        OA_CHECK(edge_surface[0] == k_canvas_clear_16);
        OA_CHECK(edge_surface[16] == 0xbeefu);

        GameImage missing_edge{};
        html_construct_game_image(missing_edge);
        OA_CHECK(
            html_prepare_game_image(missing_edge, "kind", 2, 2, "", nullptr, nullptr, nullptr)
        );
        missing_edge.head.x = 0;
        missing_edge.head.y = 4;
        std::vector<uint16_t> blank_surface(20, 0xbeefu);
        std::fill(blank_surface.begin(), blank_surface.begin() + 16, k_canvas_clear_16);
        PixelSurface blank_surf{};
        blank_surf.pixels = blank_surface.data();
        blank_surf.width = 4;
        blank_surf.height = 4;
        Shimmer blank_shimmer2{};
        html_draw_game_image(missing_edge, blank_surf, blank_shimmer2);
        // Its rectangle's rows inside the surface still get the fill.
        OA_CHECK(blank_surface[3 * 4] != k_canvas_clear_16);
        OA_CHECK(blank_surface[16] == 0xbeefu);
    }

    // A missing picture past the right edge of a height-free surface runs
    // its fill (the shimmer frame advances) but writes no pixel.
    {
        GameImage past_edge{};
        html_construct_game_image(past_edge);
        past_edge.width = 2;
        past_edge.height = 2;
        past_edge.head.x = 99;
        past_edge.head.y = 0;
        std::vector<uint16_t> surf_pixels(16, k_canvas_clear_16);
        PixelSurface surf{};
        surf.pixels = surf_pixels.data();
        surf.width = 4;
        surf.height = 0;
        Shimmer shimmer_past{};
        html_draw_game_image(past_edge, surf, shimmer_past);
        OA_CHECK(shimmer_past.frame == 1);
        OA_CHECK(std::all_of(surf_pixels.begin(), surf_pixels.end(), [](uint16_t v) {
            return v == k_canvas_clear_16;
        }));
    }

    // A path that is exactly the extension still dispatches, a word longer
    // than the token storage keeps 126 bytes, a picture above the surface
    // with no bitmap draws nothing, and a cell past a short row is empty.
    {
        struct GafLog {
            int32_t calls{};
        } gaf_log{};

        SurfaceExtensionHandlers gaf_handlers{};
        gaf_handlers.user = &gaf_log;
        gaf_handlers.load_gaf = [](void* user, const char*, const char*, int32_t) {
            ++static_cast<GafLog*>(user)->calls;
            return 7;
        };
        OA_CHECK(boneyards_load_surface_by_extension("gaf", "seq", 0, gaf_handlers) == 7);
        OA_CHECK(gaf_log.calls == 1);
    }
    {
        struct Capture {
            int32_t count{};
            std::size_t first_length{};
        } long_capture{};

        const std::string long_word(200, 'a');
        boneyards_parse_page_text(
            long_word.c_str(), &long_capture, [](void* user, const PageCommandTokens& tokens) {
                auto* out = static_cast<Capture*>(user);
                out->count = tokens.count;
                if (tokens.count > 0)
                    out->first_length = std::strlen(tokens.words[0]);
            }
        );
        OA_CHECK(long_capture.count == 1);
        OA_CHECK(long_capture.first_length == 126);
    }
    {
        GameImage missing{};
        html_construct_game_image(missing);
        OA_CHECK(html_prepare_game_image(missing, "kind", 4, 4, "", nullptr, nullptr, nullptr));
        missing.head.x = 0;
        missing.head.y = -1;
        std::vector<uint16_t> blank(16, k_canvas_clear_16);
        PixelSurface blank_surface{};
        blank_surface.pixels = blank.data();
        blank_surface.width = 4;
        blank_surface.height = 4;
        Shimmer blank_shimmer{};
        html_draw_game_image(missing, blank_surface, blank_shimmer);
        OA_CHECK(std::all_of(blank.begin(), blank.end(), [](uint16_t v) {
            return v == k_canvas_clear_16;
        }));
    }
    {
        Table table{};
        table.columns = 3;
        table.rows = 2;
        table.cells = {
            NodeRef{NodeKind::cell, 0},
            NodeRef{NodeKind::cell, 1},
            NodeRef{NodeKind::cell, 2},
            NodeRef{NodeKind::cell, 3}
        };
        OA_CHECK(html_table_cell_at(table, 1, 1).kind == NodeKind::none);
        OA_CHECK(html_table_cell_at(table, 0, 2).index == 2);
    }
    {
        // A picture at the surface's right edge flushes but copies nothing.
        struct FlushLog {
            int32_t calls{};
        } flush_log{};

        std::vector<uint16_t> edge_pixels(16, k_canvas_clear_16);
        PixelSurface edge{};
        edge.pixels = edge_pixels.data();
        edge.width = 4;
        edge.height = 4;
        edge.flush_user = &flush_log;
        edge.flush = [](void* user) { ++static_cast<FlushLog*>(user)->calls; };
        GameImage at_edge{};
        html_construct_game_image(at_edge);
        OA_CHECK(html_prepare_game_image(
            at_edge,
            "kind",
            2,
            2,
            "",
            nullptr,
            [](void*, const char*, uint16_t* bitmap, int32_t, int32_t, const char*) {
                bitmap[0] = 0x1111u;
            },
            nullptr
        ));
        at_edge.head.x = 4;
        at_edge.head.y = 0;
        Shimmer edge_shimmer{};
        html_draw_game_image(at_edge, edge, edge_shimmer);
        OA_CHECK(flush_log.calls == 1);
        OA_CHECK(std::all_of(edge_pixels.begin(), edge_pixels.end(), [](uint16_t v) {
            return v == k_canvas_clear_16;
        }));
    }

    OA_CHECK(page1[0] == 0x8056u);
    OA_CHECK((device_log.submits == std::vector<uint32_t>{101u, 202u}));
}

void test_boneyards_parse_page_text() {
    constexpr const char* k_inputs[4] = {"alpha beta#gamma", "#only", "  one\ttwo\r\nthree  ", ""};
    const std::vector<std::string> k_expected[4] = {
        {"alpha", "beta"}, {}, {"one", "two", "three"}, {}
    };

    for (std::size_t i = 0; i < std::size(boneyards_parse_page_text_cases); ++i) {
        const auto& c = boneyards_parse_page_text_cases[i];

        struct Capture {
            int32_t calls{};
            std::vector<std::string> words;
        } capture{};

        boneyards_parse_page_text(
            k_inputs[i], &capture, [](void* user, const PageCommandTokens& tokens) {
                auto* out = static_cast<Capture*>(user);
                ++out->calls;
                for (int32_t k = 0; k < tokens.count; ++k)
                    out->words.emplace_back(tokens.words[k]);
            }
        );

        OA_CHECK(capture.calls == static_cast<int32_t>(c.call_count));
        OA_CHECK(capture.words == k_expected[i]);
    }
}

} // namespace

int main() {
    test_html_even_pixel_pitch();
    test_html_dib_pixel_address();
    test_html_select_markup_font();
    test_html_draw_block_text();
    test_html_measure_text_width();
    test_html_clear_previous_font();
    test_html_refresh_text_metrics();
    test_html_table_cell_at();
    test_html_layout_cell();
    test_html_construct_game_image();
    test_html_destroy_game_image();
    test_html_prepare_game_image();
    test_refused_game_image();
    test_routine_boundaries();
    test_html_subdivide_image_placeholder();
    test_html_draw_game_image();
    test_html_draw_missing_game_image();
    test_html_copy_keyed_picture_pages();
    test_boneyards_load_surface_by_extension();
    test_boneyards_parse_page_text();
    return oa::test::check_exit_status();
}
