// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Off-screen canvas, text, cell and image drawing.

#include <algorithm>
#include <cstring>

#include "internal.hpp"
#include "oa/present/surface.hpp"

namespace oa::boneyards::html {

using namespace detail;

namespace {

constexpr int32_t k_row_alignment = 4;
constexpr uint8_t k_reserved_green_first = 1;
constexpr uint8_t k_reserved_green_last = 15;
constexpr uint8_t k_reserved_high_first = 240;
constexpr uint8_t k_reserved_high_last = 254;
constexpr uint8_t k_ramp_first = 0x10;
constexpr uint8_t k_ramp_end = 0xf1;
constexpr int32_t k_ramp_worst_distance = 0x2fa03; // 3 * 255^2

/// Returns the canvas row pitch for a width: the width rounded up to a
/// multiple of 4.
///
/// @param width canvas width in pixels
/// @return the pitch in bytes
int32_t aligned_pitch(int32_t width) {
    if (width % k_row_alignment != 0)
        width = width - width % k_row_alignment + k_row_alignment;
    return width;
}

void put_pixel(Canvas& canvas, int32_t x, int32_t y, uint8_t index) {
    if (uint8_t* pixel = canvas_pixel(canvas, x, y))
        *pixel = index;
}

/// Draws a word in its font and colour with its top at its bottom less its
/// height, on the 16-bit page when the game has one and on the 8-bit page
/// otherwise.
///
/// The 8-bit page takes the palette's nearest entry to the font's colour, the
/// 16-bit page the colour itself.
///
/// @param[in,out] doc document holding the word and the canvas
/// @param index word index
void text_draw(Document& doc, int32_t index) {
    const int32_t font = doc.texts[index].font;
    html_select_markup_font(doc, font);
    const TextRun& run = doc.texts[index];
    const int32_t top = run.head.y - node_box_height(doc, NodeRef{NodeKind::text, index});
    const MarkupFont& style = doc.fonts[font];
    const TextBackend& text = doc.env.text;
    const auto length = static_cast<int32_t>(std::strlen(run.text));
    if (doc.env.pictures.game_render) {
        text.draw_16(
            text.user,
            doc.canvas.surface_16,
            style,
            run.text,
            length,
            run.head.x,
            top,
            colorref_rgb555(style.colorref)
        );
    } else {
        text.draw(
            text.user,
            doc.canvas.surface,
            style,
            run.text,
            length,
            run.head.x,
            top,
            nearest_color_index(doc.env.palette, style.colorref)
        );
    }
    html_clear_previous_font(doc);
}

/// Draws a cell: its TD BGCOLOR background over its box, then its flow.
///
/// @param[in,out] doc document holding the cell and the canvas
/// @param index cell index
void cell_draw(Document& doc, int32_t index) {
    if (doc.cells[index].has_background) {
        const NodeRef ref{NodeKind::cell, index};
        const int32_t height = node_box_height(doc, ref);
        const Cell& cell = doc.cells[index];
        const uint32_t rgb = cell.background_rgb;
        const uint32_t colorref = ((rgb >> 16) & 0xffu) | (rgb & 0xff00u) | ((rgb & 0xffu) << 16);
        const int32_t left = cell.head.x;
        const int32_t top = cell.head.y - height;
        const int32_t right = cell.head.x + node_width_raw(doc, ref);
        const int32_t bottom = cell.head.y;
        if (doc.env.pictures.game_render) {
            const uint16_t color = colorref_rgb555(colorref);
            PixelSurface& page = doc.canvas.surface_16;
            const int32_t last_row = std::min(bottom, page.height);
            const int32_t last_column = std::min(right, html_even_pixel_pitch(page));
            for (int32_t y = std::max(top, 0); y < last_row; ++y)
                for (int32_t x = std::max(left, 0); x < last_column; ++x)
                    if (uint16_t* pixel = html_dib_pixel_address(page, x, y))
                        *pixel = color;
        } else {
            canvas_fill_rect(
                doc.canvas, left, top, right, bottom, nearest_color_index(doc.env.palette, colorref)
            );
        }
    }
    flow_draw(doc, doc.cells[index].flow);
}

/// Draws every cell of a table.
///
/// @param[in,out] doc document holding the table and the canvas
/// @param index table index
void table_draw(Document& doc, int32_t index) {
    for (std::size_t i = 0; i < doc.tables[index].cells.size(); ++i) {
        const NodeRef cell = doc.tables[index].cells[i];
        if (cell.kind != NodeKind::none)
            node_draw(doc, cell);
    }
}

} // namespace

namespace detail {

uint8_t* canvas_pixel(Canvas& canvas, int32_t x, int32_t y) {
    const Surface& s = canvas.surface;
    if (x < 0 || y < 0 || x >= s.width || y >= s.height)
        return nullptr;
    return s.pixels + static_cast<std::ptrdiff_t>(y) * s.pitch + x;
}

void canvas_fill_rect(
    Canvas& canvas, int32_t left, int32_t top, int32_t right, int32_t bottom, uint8_t index
) {
    const int32_t last_row = std::min(bottom, canvas.surface.height);
    const int32_t last_column = std::min(right, canvas.surface.width);
    for (int32_t y = std::max(top, 0); y < last_row; ++y)
        for (int32_t x = std::max(left, 0); x < last_column; ++x)
            put_pixel(canvas, x, y, index);
}

void canvas_forget_font(Document& doc) {
    doc.canvas.font = -1;
    html_clear_previous_font(doc);
}

uint8_t nearest_color_index(const Palette& palette, uint32_t colorref) {
    const int32_t r = static_cast<int32_t>(colorref & 0xffu);
    const int32_t g = static_cast<int32_t>((colorref >> 8) & 0xffu);
    const int32_t b = static_cast<int32_t>((colorref >> 16) & 0xffu);
    int32_t best = -1;
    uint8_t best_index = 0;
    for (int32_t i = 0; i < OA_PALETTE_COLORS; ++i) {
        const PaletteEntry& e = palette.entries[i];
        const int32_t dr = e.r - r;
        const int32_t dg = e.g - g;
        const int32_t db = e.b - b;
        const int32_t distance = dr * dr + dg * dg + db * db;
        if (best < 0 || distance < best) {
            best = distance;
            best_index = static_cast<uint8_t>(i);
        }
    }
    return best_index;
}

bool canvas_create(Document& doc) {
    if (doc.has_canvas && doc.canvas.surface.height < flow_height(doc.flows[k_root_flow]))
        canvas_free(doc);
    if (doc.has_canvas)
        return false;
    int32_t height = flow_height(doc.flows[k_root_flow]);
    if (height < 1)
        height = 1;
    int32_t width = flow_width(doc.flows[k_root_flow]);
    if (width < 0)
        width = 0;
    // Off-screen 8-bit canvas filled with the key colour.
    Canvas& canvas = doc.canvas;
    canvas = Canvas{};
    const int32_t pitch = aligned_pitch(width);
    canvas.pixels.assign(
        static_cast<std::size_t>(pitch) * static_cast<std::size_t>(height), k_canvas_clear_index
    );
    oa::present::init_surface(canvas.surface, width, height, pitch, canvas.pixels.data());
    if (doc.env.pictures.game_render) {
        canvas.surface_16.width = width;
        canvas.surface_16.height = height;
        const int32_t pitch_16 = html_even_pixel_pitch(canvas.surface_16);
        canvas.pixels_16.assign(
            static_cast<std::size_t>(pitch_16) * static_cast<std::size_t>(height), k_canvas_clear_16
        );
        canvas.surface_16.pixels = canvas.pixels_16.data();
    }
    canvas.font = -1;
    canvas.metrics_dirty = true;
    canvas.space_cx = 0;
    canvas.space_cy = 0;
    doc.has_canvas = true;
    return true;
}

void canvas_free(Document& doc) {
    if (!doc.has_canvas)
        return;
    doc.canvas = Canvas{};
    doc.canvas.font = -1;
    doc.has_canvas = false;
}

void node_draw(Document& doc, NodeRef node) {
    switch (node.kind) {
    case NodeKind::text:
        text_draw(doc, node.index);
        break;
    case NodeKind::image:
        image_draw(doc, node.index);
        break;
    case NodeKind::table:
        table_draw(doc, node.index);
        break;
    case NodeKind::cell:
        cell_draw(doc, node.index);
        break;
    case NodeKind::line_break:
    case NodeKind::none:
        break;
    }
}

void image_draw(Document& doc, int32_t index) {
    Image& image = doc.images[static_cast<std::size_t>(index)];
    const int32_t x = image.head.x;
    const int32_t y = image.head.y;
    const int32_t width = image.width;
    const int32_t height = image.height;
    if (doc.env.pictures.game_render) {
        if (image.game_picture) {
            if (!image.game.ready)
                return;
            image.game.head.x = x;
            image.game.head.y = y;
            html_draw_game_image(image.game, doc.canvas.surface_16, doc.shimmer);
            return;
        }
        const PagePicture picture{
            image.pixels_16.empty() ? nullptr : image.pixels_16.data(),
            image.source_width,
            image.source_height,
            image.row_pixels,
            x,
            y,
            width,
            height
        };
        draw_picture_16(doc.canvas.surface_16, doc.shimmer, picture);
        return;
    }
    int32_t copy_width = doc.canvas.surface.width - x;
    if (width < copy_width)
        copy_width = width;
    if (!image.pixels.empty()) {
        int32_t row_y = y;
        for (int32_t row = height - 1; row >= 0; --row, --row_y) {
            if (row >= image.source_height)
                continue;
            const uint8_t* source =
                image.pixels.data() + static_cast<std::size_t>(row) * image.row_bytes;
            for (int32_t column = 0; column < copy_width && column < image.row_bytes; ++column) {
                const uint8_t value = image.raw_indices
                                          ? source[column]
                                          : static_cast<uint8_t>(0xff - source[column]);
                put_pixel(doc.canvas, x + column, row_y, value);
            }
        }
        return;
    }
    draw_placeholder(doc, x, y, width, height);
}

} // namespace detail

uint8_t ramp_palette_index(const Palette& palette, uint8_t r, uint8_t g, uint8_t b) {
    int32_t best = k_ramp_worst_distance;
    uint8_t best_index = 0;
    for (int32_t i = k_ramp_first; i < k_ramp_end; ++i) {
        const PaletteEntry& e = palette.entries[i];
        if (e.r == r && e.g == g && e.b == b)
            return static_cast<uint8_t>(i);
        const int32_t distance =
            (e.r - r) * (e.r - r) + (e.b - b) * (e.b - b) + (e.g - g) * (e.g - g);
        if (distance < best) {
            best = distance;
            best_index = static_cast<uint8_t>(i);
        }
    }
    return best_index;
}

Palette markup_palette(const Palette& game_palette) {
    Palette palette = game_palette;
    const PaletteEntry green{0, 0xff, 0, 0};
    for (int32_t i = k_reserved_green_first; i <= k_reserved_green_last; ++i)
        palette.entries[i] = green;
    for (int32_t i = k_reserved_high_first; i <= k_reserved_high_last; ++i)
        palette.entries[i] = green;
    palette.entries[k_canvas_clear_index] = PaletteEntry{0xff, 0, 0xff, 0};
    for (PaletteEntry& entry : palette.entries)
        entry.flags = 0;
    return palette;
}

/// Draws every node of a run.
///
/// @param[in,out] doc document holding the run and the canvas
/// @param node first node of the run
void run_draw(Document& doc, NodeRef node) {
    for (; node.kind != NodeKind::none; node = header(doc, node).next)
        node_draw(doc, node);
}

void flow_draw(Document& doc, int32_t flow) {
    if (!doc.flows[flow].laid_out)
        flow_layout_padded(doc, flow);
    for (std::size_t i = 0; i < doc.flows[flow].items.size(); ++i)
        run_draw(doc, doc.flows[flow].items[i]);
}

bool document_paint(Document& doc) {
    if (flow_height(doc.flows[k_root_flow]) < 1) {
        canvas_create(doc);
        flow_layout_padded(doc, k_root_flow);
    }
    canvas_create(doc);
    flow_draw(doc, k_root_flow);
    return true;
}

const Surface* document_surface(const Document& doc) {
    return doc.has_canvas ? &doc.canvas.surface : nullptr;
}

const PixelSurface* document_surface_16(const Document& doc) {
    return (doc.has_canvas && doc.env.pictures.game_render) ? &doc.canvas.surface_16 : nullptr;
}

} // namespace oa::boneyards::html
