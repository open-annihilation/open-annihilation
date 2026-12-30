// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The captions of a language over the sequences of a GAF file.

#include "oa/present/picture_captions/caption_pictures.hpp"

#include <algorithm>
#include <utility>

namespace oa::present {
namespace {

namespace gaf = oa::formats::gaf;
namespace text_font = oa::platform::text_font;

/// The most drawn lines kept before the store starts again.
constexpr std::size_t kept_caption_lines = 4096;
/// The weight captions are drawn in.
constexpr text_font::Weight caption_weight = text_font::Weight::bold;

/// Draws a picture's caption over a GAF frame drawn in layers: the upper
/// layers are cleared in the caption's spot so that the lowest (a button's
/// blank face) shows there, the frame is drawn into one picture, and the
/// caption is drawn on it in the old words' colour.
///
/// @param frame the frame, made one picture in place
/// @param palette the colours of its indices
/// @param text the caption
/// @param area its spot; empty for the default spot
/// @param align where it lies across the spot
/// @param draw draws the text
/// @return true when the caption was drawn
bool caption_layered_frame(
    gaf::Frame& frame,
    std::span<const uint8_t> palette,
    std::string_view text,
    std::optional<CaptionArea> area,
    CaptionAlign align,
    const CaptionDraw& draw
) {
    if (text.empty() || frame.width == 0 || frame.height == 0)
        return false;
    // A layered frame is drawn opaque: its spot is the frame inset.
    if (!area) {
        const int32_t border = default_caption_border;
        area = CaptionArea{border, border, frame.width - 2 * border, frame.height - 2 * border};
    }
    std::optional<uint8_t> word;
    for (std::size_t index = 1; index < frame.layers.size(); ++index) {
        auto& layer = frame.layers[index];
        const std::size_t pixel_count = static_cast<std::size_t>(layer.width) * layer.height;
        if (!layer.layers.empty() || layer.pixels.size() != pixel_count ||
            layer.coverage.size() != pixel_count)
            continue;
        // The layer lies at the frame's origin less its own.
        const CaptionArea spot{
            area->x - (frame.origin_x - layer.origin_x),
            area->y - (frame.origin_y - layer.origin_y),
            area->width,
            area->height
        };
        const IndexedPicture picture{
            layer.width, layer.height, layer.pixels, layer.coverage, layer.transparency_index
        };
        if (!word)
            word = word_index(picture, palette, spot);
        for (int32_t y = std::max(spot.y, 0);
             y < std::min(spot.y + spot.height, int32_t{layer.height});
             ++y)
            for (int32_t x = std::max(spot.x, 0);
                 x < std::min(spot.x + spot.width, int32_t{layer.width});
                 ++x) {
                const std::size_t at = static_cast<std::size_t>(y) * layer.width + x;
                layer.coverage[at] = 0;
                layer.pixels[at] = layer.transparency_index;
            }
    }
    auto rendered = gaf::render_normal(frame);
    if (!rendered.ok())
        return false;
    frame.pixels = std::move(rendered.frame->pixels);
    frame.coverage = std::move(rendered.frame->coverage);
    frame.layers.clear();
    frame.layer_count = 0;
    frame.compressed = 0;
    const IndexedPicture picture{
        frame.width, frame.height, frame.pixels, frame.coverage, frame.transparency_index
    };
    const auto spot = caption_area(picture, area);
    if (!spot)
        return false;
    CaptionInk ink;
    ink.outline = outline_index(picture, palette);
    ink.text = word.value_or(word_index(picture, palette, *spot).value_or(ink.outline));
    return draw_caption(picture, text, *spot, align, ink, draw);
}

} // namespace

bool CaptionFonts::open(const FollowFonts& follow) {
    if (!opened_) {
        opened_ = true;
        fonts_ = text_font::FontStack::open(text_font::bundled_font_directory());
    }
    if (follow(fonts_.get(), generation_))
        lines_.clear();
    return fonts_ != nullptr;
}

CaptionDraw CaptionFonts::pen() {
    return [this](std::string_view text, int32_t pixel_size) {
        auto key = std::pair{std::string(text), pixel_size};
        if (const auto found = lines_.find(key); found != lines_.end())
            return found->second;
        if (lines_.size() >= kept_caption_lines)
            lines_.clear();
        std::optional<CaptionLine> line;
        text_font::Style style;
        style.pixel_size = pixel_size;
        style.weight = caption_weight;
        style.rendering = text_font::Rendering::mono;
        if (fonts_)
            if (const auto drawn = fonts_->draw(text, style))
                line = CaptionLine{drawn->width, drawn->height, drawn->alpha};
        lines_.emplace(std::move(key), line);
        return line;
    };
}

bool CaptionFonts::draws(std::string_view text) const {
    return fonts_ && fonts_->draws(text, caption_weight);
}

void caption_sequences(
    std::string_view file,
    gaf::Archive& archive,
    std::size_t first_sequence,
    std::span<const uint8_t> palette,
    const FindCaption& find,
    const std::function<CaptionDraw()>& pen
) {
    CaptionDraw draw;
    for (std::size_t index = first_sequence; index < archive.sequences.size(); ++index) {
        auto& sequence = archive.sequences[index];
        const auto* keys = find(picture_name(file, sequence.name));
        if (keys == nullptr)
            continue;
        const auto entry = read_picture_caption(*keys);
        if (entry.texts.empty())
            continue;
        if (!draw)
            draw = pen();
        if (!draw)
            return;
        auto& frames = sequence.frames;
        for (std::size_t at = 0; at < frames.size(); ++at) {
            auto& frame = frames[at];
            // A picture of one frame takes each caption in its own spot.
            for (std::size_t caption = 0; caption < entry.texts.size(); ++caption) {
                if (frames.size() != 1) {
                    const auto shown = frame_caption(entry, at, frames.size());
                    if (!shown || *shown != caption)
                        continue;
                }
                const std::string& text = entry.texts[caption];
                if (!frame.layers.empty()) {
                    caption_layered_frame(
                        frame, palette, text, entry.area(caption), entry.align, draw
                    );
                    continue;
                }
                const std::size_t pixel_count =
                    static_cast<std::size_t>(frame.width) * frame.height;
                if (frame.pixels.size() != pixel_count || frame.coverage.size() != pixel_count)
                    continue;
                caption_picture(
                    {frame.width,
                     frame.height,
                     frame.pixels,
                     frame.coverage,
                     frame.transparency_index},
                    palette,
                    text,
                    entry.area(caption),
                    entry.align,
                    draw
                );
            }
        }
    }
}

} // namespace oa::present
