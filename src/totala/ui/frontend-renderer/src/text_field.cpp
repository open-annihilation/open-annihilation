// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/frontend_renderer/text_field.hpp"

#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/ui/gui_layout.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstring>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace oa::ui::frontend_renderer {
namespace {

// The common list-box tiles frame a list and a text field, grown this far
// past each edge.
constexpr std::string_view kFieldTiles = "Listbox";
constexpr int32_t kFieldFrameMargin = 3;
// The light table holds one row of 256 palette entries per light level.
constexpr std::size_t kLightLevels = 32;
constexpr std::size_t kPaletteEntries = 256;
/// The rows a text field's text stands below its top.
constexpr int32_t kTextDrop = 3;
/// The light level the focused field's text is drawn at.
constexpr uint8_t kFocusedTextLight = 0x1e;

/// Returns the palette a screen is drawn in.
const PaletteBytes& drawn_palette(const ScreenResources& screen) {
    return screen.background.palette.has_value() ? *screen.background.palette : screen.gui_palette;
}

/// Copies a frame's covered pixels into an RGB image through a palette.
///
/// A pixel the frame does not cover keeps what is already there. The frame's
/// origin is not applied: the common panel tiles are drawn with theirs
/// cleared, and these screens draw every other frame at the position given.
///
/// @param rgb the image, three bytes a pixel
/// @param image_width the image width
/// @param image_height the image height
/// @param frame the rendered frame
/// @param x the frame's left column
/// @param y the frame's top row
/// @param palette the palette the frame's indices select from
void blit_covered(
    std::span<uint8_t> rgb,
    uint32_t image_width,
    uint32_t image_height,
    const formats::gaf::RenderedFrame& frame,
    int32_t x,
    int32_t y,
    const PaletteBytes& palette
) {
    const auto pixel_count = static_cast<std::size_t>(frame.width) * frame.height;
    const auto image_bytes = static_cast<uint64_t>(image_width) * image_height * 3U;
    if (frame.pixels.size() != pixel_count || frame.coverage.size() != pixel_count ||
        image_width == 0 || image_height == 0 || image_bytes > rgb.size())
        return;
    const auto frame_w = static_cast<int64_t>(frame.width);
    const auto frame_h = static_cast<int64_t>(frame.height);
    const auto first_column = std::max<int64_t>(0, -static_cast<int64_t>(x));
    const auto first_row = std::max<int64_t>(0, -static_cast<int64_t>(y));
    const auto end_column = std::min<int64_t>(frame_w, static_cast<int64_t>(image_width) - x);
    const auto end_row = std::min<int64_t>(frame_h, static_cast<int64_t>(image_height) - y);
    if (first_column >= end_column || first_row >= end_row)
        return;
    constexpr std::size_t entry_bytes = 4;
    for (auto row = first_row; row < end_row; ++row) {
        const auto source = static_cast<std::size_t>(row * frame_w);
        auto* out = rgb.data() + (static_cast<std::size_t>(y + row) * image_width +
                                  static_cast<std::size_t>(x + first_column)) *
                                     3U;
        for (auto column = first_column; column < end_column; ++column, out += 3) {
            const auto offset = source + static_cast<std::size_t>(column);
            if (frame.coverage[offset] == 0)
                continue;
            const auto* color =
                palette.data() + static_cast<std::size_t>(frame.pixels[offset]) * entry_bytes;
            std::memcpy(out, color, 3);
        }
    }
}

} // namespace

const formats::gaf::Sequence*
gui_sequence(const formats::gaf::Archive& archive, std::string_view name) {
    for (const auto& sequence : archive.sequences)
        if (sequence.name.size() == name.size() &&
            std::equal(name.begin(), name.end(), sequence.name.begin(), [](char a, char b) {
                return std::toupper(static_cast<unsigned char>(a)) ==
                       std::toupper(static_cast<unsigned char>(b));
            }))
            return &sequence;
    return nullptr;
}

bool draw_skin(
    std::span<uint8_t> rgb,
    uint32_t image_width,
    uint32_t image_height,
    const formats::gaf::Sequence& skin,
    int32_t origin_x,
    int32_t origin_y,
    int32_t width,
    int32_t height,
    const PaletteBytes& palette
) {
    if (skin.frames.empty() || width < 1 || height < 1)
        return false;
    std::vector<std::optional<formats::gaf::RenderedFrame>> rendered(skin.frames.size());
    std::vector<char> tried(skin.frames.size(), 0);
    const auto frame_at = [&](std::size_t index) -> const formats::gaf::RenderedFrame* {
        if (index >= skin.frames.size())
            return nullptr;
        if (tried[index] == 0) {
            tried[index] = 1;
            auto result = formats::gaf::render_normal(skin.frames[index]);
            if (result.ok())
                rendered[index] = std::move(result.frame);
        }
        return rendered[index] ? &*rendered[index] : nullptr;
    };

    struct Spot {
        const formats::gaf::RenderedFrame* frame = nullptr;
        int32_t x = 0;
        int32_t y = 0;
    };

    std::vector<Spot> spots;
    if (skin.frames.size() < 2) {
        const auto* frame = frame_at(0);
        if (frame == nullptr)
            return false;
        spots.push_back({frame, origin_x, origin_y});
    } else {
        const auto tiles = oa::ui::gui_layout::skin_tiles(
            width, height, skin.frames[0].width, skin.frames[0].height
        );
        if (tiles.empty())
            return false;
        spots.reserve(tiles.size());
        for (const auto& tile : tiles) {
            const auto* frame = frame_at(tile.frame);
            if (frame == nullptr)
                return false;
            spots.push_back({frame, origin_x + tile.x, origin_y + tile.y});
        }
    }
    for (const auto& spot : spots)
        blit_covered(rgb, image_width, image_height, *spot.frame, spot.x, spot.y, palette);
    return true;
}

void draw_field_frame(
    std::span<uint8_t> rgb,
    uint32_t image_width,
    uint32_t image_height,
    const formats::gaf::Archive& art,
    const SourceRect& rect,
    const PaletteBytes& palette
) {
    const auto* skin = gui_sequence(art, kFieldTiles);
    if (skin == nullptr)
        return;
    std::ignore = draw_skin(
        rgb,
        image_width,
        image_height,
        *skin,
        rect.x - kFieldFrameMargin,
        rect.y - kFieldFrameMargin,
        rect.width + kFieldFrameMargin * 2,
        rect.height + kFieldFrameMargin * 2,
        palette
    );
}

uint8_t lit_entry(const ScreenResources& screen, uint8_t entry, uint8_t level) noexcept {
    const auto& table = screen.light_table;
    if (level == 0 || level >= kLightLevels || table.size() != kLightLevels * kPaletteEntries)
        return entry;
    return table[static_cast<std::size_t>(level) * kPaletteEntries + entry];
}

void draw_box_text(
    Surface& surface,
    const ScreenResources& screen,
    const formats::fnt::Font& font,
    std::string_view text,
    const SourceRect& box,
    uint8_t light_level
) {
    const auto [x, y, width, height] = box;
    if (surface.width == 0 || width <= 0 || height <= 0)
        return;
    const auto& palette = drawn_palette(screen);
    if (needs_text_runs(text, false)) {
        // The modern fonts' letters take the font's own colour, and the
        // font's letters beside them are as lit as they.
        PaletteBytes lit = palette;
        for (std::size_t entry = 0; entry < kPaletteEntries; ++entry)
            std::copy_n(
                &palette
                    [std::size_t{lit_entry(screen, static_cast<uint8_t>(entry), light_level)} * 4U],
                3,
                &lit[entry * 4U]
            );
        const std::size_t ink = std::size_t{fnt_font_ink(font, palette)} * 4U;
        std::ignore = draw_fnt_game_text(
            surface,
            font,
            text,
            x,
            y,
            {lit[ink], lit[ink + 1], lit[ink + 2]},
            lit,
            {x, y, x + width - 1, y + height - 1},
            false
        );
        return;
    }
    std::vector<uint8_t> pixels(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0
    );
    std::vector<uint8_t> coverage(pixels.size(), 0);
    formats::fnt::IndexedSurface target{
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height),
        static_cast<std::size_t>(width),
        pixels,
        coverage
    };
    (void)formats::fnt::raster_text(target, font, text, 0, 0);
    for (int32_t row = 0; row < height; ++row)
        for (int32_t column = 0; column < width; ++column) {
            const auto at = static_cast<std::size_t>(row * width + column);
            if (coverage[at] == 0)
                continue;
            const auto px = x + column;
            const auto py = y + row;
            if (px < 0 || py < 0 || px >= static_cast<int32_t>(surface.width) ||
                py >= static_cast<int32_t>(surface.height))
                continue;
            auto* out = &surface.rgb
                             [(static_cast<std::size_t>(py) * surface.width +
                               static_cast<std::size_t>(px)) *
                              3U];
            const auto index =
                static_cast<std::size_t>(lit_entry(screen, pixels[at], light_level)) * 4U;
            out[0] = palette[index];
            out[1] = palette[index + 1];
            out[2] = palette[index + 2];
        }
}

void draw_text_field(Surface& surface, const ScreenResources& screen, const TextFieldState& field) {
    const auto& font = screen.font;
    const auto& palette = drawn_palette(screen);
    const uint8_t light = field.focused ? kFocusedTextLight : 0;
    const SourceRect box{
        field.rect.x, field.rect.y + kTextDrop, field.rect.width - 1, field.rect.height - kTextDrop
    };
    draw_box_text(surface, screen, font, field.text, box, light);
    if (!field.focused)
        return;
    int32_t pen = box.x + measure_fnt_game_text(font, field.text, false);
    // The input method's composition is drawn in the modern fonts, as the
    // characters it composes are, and underlined.
    if (!field.composition.empty()) {
        const std::size_t ink =
            static_cast<std::size_t>(lit_entry(screen, fnt_font_ink(font, palette), light)) * 4U;
        pen = draw_fnt_composition(
            surface,
            font,
            field.composition,
            pen,
            box.y,
            {palette[ink], palette[ink + 1], palette[ink + 2]},
            palette,
            {box.x, box.y, box.x + box.width - 1, box.y + box.height - 1}
        );
    }
    draw_box_text(
        surface, screen, font, field.after, {pen, box.y, box.x + box.width - pen, box.height}, light
    );
    const int32_t column = std::min(pen, box.x + box.width);
    const int32_t rows = formats::fnt::line_height(font) + 1;
    if (column < 0 || column >= static_cast<int32_t>(surface.width))
        return;
    for (int32_t row = std::max(0, box.y);
         row < std::min(box.y + rows, static_cast<int32_t>(surface.height));
         ++row)
        std::memcpy(
            surface.rgb.data() +
                (static_cast<std::size_t>(row) * surface.width + static_cast<std::size_t>(column)) *
                    3U,
            field.cursor.data(),
            field.cursor.size()
        );
}

} // namespace oa::ui::frontend_renderer
