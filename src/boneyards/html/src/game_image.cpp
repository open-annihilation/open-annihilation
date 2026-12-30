// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 16-bit page surface, game pictures, keyed page copy, extension-based
// surface dispatch and page-command tokenization.

#include <algorithm>
#include <cctype>
#include <cstring>
#include <new>

#include "internal.hpp"

namespace oa::boneyards::html {

namespace {

constexpr int32_t k_extension_length = 3;

/// Copies one horizontal slice of a 16-bit surface into a 256-row keyed page
/// buffer, leaving `k_canvas_clear_16` unchanged and setting
/// `k_opaque_pixel_bit` on every other pixel.
void copy_one_keyed_page(
    const uint16_t* source_base,
    int32_t source_pitch,
    int32_t source_width,
    int32_t source_height,
    int32_t column_offset,
    int32_t max_rows,
    uint16_t* dest,
    int32_t dest_width
) noexcept {
    if (dest == nullptr || dest_width < 1)
        return;
    const int32_t available_cols = source_width - column_offset;
    const int32_t copy_cols = std::clamp(available_cols, 0, dest_width);
    const int32_t row_limit = std::min({source_height, max_rows, k_keyed_page_rows});
    int32_t row = 0;
    for (; row < row_limit; ++row) {
        const uint16_t* src_row =
            source_base + static_cast<std::ptrdiff_t>(row) * source_pitch + column_offset;
        uint16_t* dst_row = dest + static_cast<std::ptrdiff_t>(row) * dest_width;
        for (int32_t col = 0; col < copy_cols; ++col) {
            uint16_t pixel = src_row[col];
            if (pixel != k_canvas_clear_16)
                pixel = static_cast<uint16_t>(pixel | k_opaque_pixel_bit);
            dst_row[col] = pixel;
        }
        std::fill_n(dst_row + copy_cols, dest_width - copy_cols, k_canvas_clear_16);
    }
    std::fill(
        dest + static_cast<std::ptrdiff_t>(row) * dest_width,
        dest + static_cast<std::ptrdiff_t>(k_keyed_page_rows) * dest_width,
        k_canvas_clear_16
    );
}

/// Tests whether `path` ends with the three-character extension `ext`,
/// ignoring ASCII case.
bool ends_with_extension_3(const char* path, const char* ext) noexcept {
    const std::size_t length = std::strlen(path);
    if (length < static_cast<std::size_t>(k_extension_length))
        return false;
    const char* tail = path + (length - static_cast<std::size_t>(k_extension_length));
    return std::equal(tail, tail + k_extension_length, ext, [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) ==
               std::tolower(static_cast<unsigned char>(b));
    });
}

} // namespace

namespace detail {

uint16_t* surface_row_16(const PixelSurface& surface, int32_t y) noexcept {
    if (surface.pixels == nullptr || y < 0 || (surface.height > 0 && y >= surface.height))
        return nullptr;
    return surface.pixels + static_cast<std::ptrdiff_t>(html_even_pixel_pitch(surface)) * y;
}

void draw_picture_16(PixelSurface& surface, Shimmer& shimmer, const PagePicture& picture) {
    if (surface.flush != nullptr)
        surface.flush(surface.flush_user);
    if (surface.pixels == nullptr)
        return;
    if (picture.pixels == nullptr) {
        draw_placeholder_16(surface, shimmer, picture.x, picture.y, picture.width, picture.height);
        return;
    }
    if (picture.x < 0)
        return;
    const int32_t columns =
        std::min({picture.source_width, picture.row_pixels, surface.width - picture.x});
    int32_t y = picture.y;
    for (int32_t row = picture.source_height - 1; row >= 0; --row, --y) {
        uint16_t* target = surface_row_16(surface, y);
        if (target == nullptr)
            continue;
        const uint16_t* source =
            picture.pixels + static_cast<std::ptrdiff_t>(row) * picture.row_pixels;
        for (int32_t column = 0; column < columns; ++column)
            target[picture.x + column] = source[column];
    }
}

} // namespace detail

int32_t html_even_pixel_pitch(const PixelSurface& surface) noexcept {
    uint32_t width = static_cast<uint32_t>(surface.width);
    if ((width & 1u) != 0u)
        width += 1u;
    return static_cast<int32_t>(width);
}

uint16_t* html_dib_pixel_address(PixelSurface& surface, int32_t x, int32_t y) noexcept {
    if (surface.flush != nullptr)
        surface.flush(surface.flush_user);
    if (x < 0 || x >= html_even_pixel_pitch(surface))
        return nullptr;
    uint16_t* row = detail::surface_row_16(surface, y);
    return row != nullptr ? row + x : nullptr;
}

void html_select_markup_font(Document& doc, int32_t font) {
    Canvas& canvas = doc.canvas;
    if (canvas.font != font) {
        const MarkupFont& style = doc.fonts[static_cast<std::size_t>(font)];
        if (doc.env.font_device.set_text_color != nullptr)
            doc.env.font_device.set_text_color(doc.env.font_device.user, style.colorref);
        canvas.font = font;
        if (doc.env.font_device.bind_font != nullptr)
            canvas.bound_font = doc.env.font_device.bind_font(doc.env.font_device.user, style);
        const TextExtent space = doc.env.text.stock_space(doc.env.text.user);
        canvas.space_cx = space.cx;
        canvas.space_cy = space.cy;
        canvas.metrics_dirty = true;
    }
    if (canvas.bound_font != 0 && doc.env.font_device.select_object != nullptr) {
        canvas.previous_font =
            doc.env.font_device.select_object(doc.env.font_device.user, canvas.bound_font);
    }
}

void html_clear_previous_font(Document& doc) noexcept {
    doc.canvas.previous_font = 0;
}

const TextMetrics& html_refresh_text_metrics(Document& doc) {
    Canvas& canvas = doc.canvas;
    if (canvas.metrics_dirty) {
        canvas.metrics = doc.env.text.metrics(
            doc.env.text.user, doc.fonts[static_cast<std::size_t>(canvas.font)]
        );
        canvas.metrics_dirty = false;
    }
    return canvas.metrics;
}

void html_construct_game_image(GameImage& image) noexcept {
    image.head = detail::fresh_header();
    image.bitmap.clear();
    image.source_width = 0;
    image.source_height = 0;
    image.width = -1;
    image.height = -1;
    image.kind.clear();
    image.param.clear();
    image.callback_user = nullptr;
    image.callback = nullptr;
    image.ready = false;
}

void html_destroy_game_image(GameImage& image) noexcept {
    image.bitmap.clear();
    image.bitmap.shrink_to_fit();
    image.kind.clear();
    image.param.clear();
    image.source_width = 0;
    image.source_height = 0;
    image.callback_user = nullptr;
    image.callback = nullptr;
    image.ready = false;
    image.head.next = NodeRef{};
}

bool html_prepare_game_image(
    GameImage& image,
    const char* kind,
    int32_t width,
    int32_t height,
    const char* param,
    void* callback_user,
    void (*callback)(
        void* user,
        const char* kind,
        uint16_t* bitmap,
        int32_t width,
        int32_t height,
        const char* param
    ),
    const char* href
) {
    const auto refuse = [&image] {
        image.bitmap.clear();
        image.width = image.height = 0;
        image.source_width = image.source_height = 0;
        image.ready = false;
        return false;
    };
    if (width > k_image_max_side || height > k_image_max_side)
        return refuse();
    image.width = width < 1 ? 0 : width;
    image.height = height < 1 ? 0 : height;
    image.source_width = image.width;
    image.source_height = image.height;
    try {
        image.bitmap.assign(
            static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height), 0
        );
    } catch (const std::bad_alloc&) {
        return refuse();
    }
    image.callback_user = callback_user;
    image.callback = callback;
    image.kind = kind != nullptr ? kind : "";
    image.param = param != nullptr ? param : "";
    if (image.callback != nullptr) {
        image.callback(
            image.callback_user,
            image.kind.c_str(),
            image.bitmap.data(),
            image.width,
            image.height,
            image.param.c_str()
        );
    }
    if (href != nullptr)
        image.head.href = href;
    image.ready = true;
    return true;
}

void html_draw_game_image(const GameImage& image, PixelSurface& surface, Shimmer& shimmer) {
    const bool filled = !image.bitmap.empty() && image.callback != nullptr;
    const detail::PagePicture picture{
        filled ? image.bitmap.data() : nullptr,
        image.source_width,
        image.source_height,
        image.source_width,
        image.head.x,
        image.head.y,
        image.width,
        image.height
    };
    detail::draw_picture_16(surface, shimmer, picture);
}

void html_copy_keyed_picture_pages(
    const PixelSurface& source,
    int32_t scroll_range,
    int32_t scroll_index,
    int32_t max_rows,
    uint16_t* first_page,
    int32_t first_width,
    uint16_t* second_page,
    int32_t second_width,
    uint32_t first_texture,
    uint32_t second_texture,
    const KeyedPageDevice& device
) {
    const int32_t pitch = html_even_pixel_pitch(source);
    if (source.pixels == nullptr)
        return;
    const int32_t start_row = scroll_range - scroll_index;
    const uint16_t* base = source.pixels + static_cast<std::ptrdiff_t>(pitch) * start_row;
    copy_one_keyed_page(
        base, pitch, source.width, source.height, 0, max_rows, first_page, first_width
    );
    copy_one_keyed_page(
        base, pitch, source.width, source.height, first_width, max_rows, second_page, second_width
    );
    if (device.lock != nullptr)
        device.lock(device.user);
    if (device.submit != nullptr) {
        device.submit(device.user, first_texture);
        device.submit(device.user, second_texture);
    }
    if (device.unlock != nullptr)
        device.unlock(device.user);
}

int32_t boneyards_load_surface_by_extension(
    const char* path, const char* sequence, int32_t frame, const SurfaceExtensionHandlers& handlers
) {
    if (path == nullptr || sequence == nullptr)
        return -1;
    void* user = handlers.user;
    if (ends_with_extension_3(path, "gaf"))
        return handlers.load_gaf(user, path, sequence, frame);
    const auto into_new_slot = [&](auto load) {
        const int32_t slot = handlers.alloc_slot(user);
        return slot != -1 && load(slot) ? slot : -1;
    };
    if (ends_with_extension_3(path, "tsf"))
        return into_new_slot([&](int32_t slot) {
            return handlers.load_tsf(user, path, sequence, frame, slot);
        });
    if (ends_with_extension_3(path, "pcx"))
        return into_new_slot([&](int32_t slot) { return handlers.load_pcx(user, path, slot); });
    if (ends_with_extension_3(path, "png"))
        return into_new_slot([&](int32_t slot) {
            return handlers.load_png(user, path, slot, k_png_surface_key_index);
        });
    if (ends_with_extension_3(path, "jpg"))
        return into_new_slot([&](int32_t slot) { return handlers.load_jpg(user, path, slot); });
    return -1;
}

void boneyards_parse_page_text(
    const char* text,
    void* handler_user,
    void (*handler)(void* user, const PageCommandTokens& tokens)
) {
    PageCommandTokens tokens{};
    if (text != nullptr) {
        const char* p = text;
        char* out = tokens.storage;
        char* const copy_limit = tokens.storage + (k_page_command_storage_bytes - 2);
        while (*p != '\0') {
            while (*p != '\0' && std::isspace(static_cast<unsigned char>(*p)) != 0)
                ++p;
            if (*p == '\0' || *p == '#')
                break;
            if (tokens.count < k_page_command_max_words) {
                tokens.words[tokens.count] = out;
                ++tokens.count;
            }
            while (*p != '\0' && std::isspace(static_cast<unsigned char>(*p)) == 0 && *p != '#' &&
                   out < copy_limit) {
                *out++ = *p++;
            }
            *out = '\0';
            if (out < tokens.storage + k_page_command_storage_bytes - 1)
                ++out;
            // Skip any tail of a word that exceeded the fixed storage buffer.
            while (*p != '\0' && std::isspace(static_cast<unsigned char>(*p)) == 0 && *p != '#')
                ++p;
        }
    }
    if (handler != nullptr)
        handler(handler_user, tokens);
}

} // namespace oa::boneyards::html
