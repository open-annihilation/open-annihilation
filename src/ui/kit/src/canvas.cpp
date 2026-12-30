// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The canvas's primitives in both forms: the crisp form through the artless
// painter at a whole scale in the game's fonts, the smooth form through the
// painter at any scale, every edge on a whole pixel; and
// a coverage map blended at either form's own pixels. In the modern look
// both forms draw text in Barlow, laid out at its measure in points.

#include "oa/ui/kit/canvas.hpp"

#include "oa/platform/text_font.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/paint/painter.hpp"

#include "glyphs.hpp"
#include "kept_coverage.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::kit {

namespace renderer = artless;
namespace paint = oa::ui::paint;
namespace text_font = oa::platform::text_font;

namespace {

/// Tells whether a canvas draws in its smooth form.
///
/// @param canvas the canvas
/// @return true while its smooth form has a painter
bool is_smooth(const Canvas& canvas) noexcept {
    return canvas.smooth.painter != nullptr;
}

/// Returns a rectangle of a smooth canvas's points as the painter's pixels:
/// each edge lround((origin + edge) * scale) on its own (to_canvas).
///
/// @param canvas the canvas, smooth
/// @param rect the rectangle, in points
/// @return the pixels
paint::Box pixels_of(const Canvas& canvas, const Rect& rect) noexcept {
    const SmoothCanvas& smooth = canvas.smooth;
    const Rect drawn = to_canvas(
        {smooth.origin.x + rect.x, smooth.origin.y + rect.y, rect.width, rect.height},
        smooth.scale_percent
    );
    return {drawn.x, drawn.y, drawn.width, drawn.height};
}

/// Returns a length in points as whole pixels on a smooth canvas, never
/// below one: max(1, lround(points * scale)).
///
/// @param canvas the canvas, smooth
/// @param points the length, in points
/// @return the pixels
int32_t pixel_length(const Canvas& canvas, int32_t points) noexcept {
    return std::max(int32_t{1}, to_canvas({0, 0, points, 0}, canvas.smooth.scale_percent).width);
}

/// Readies a smooth canvas's painter for one primitive: its clip set to the
/// canvas's own.
///
/// @param canvas the canvas, smooth
/// @return the painter; null when the canvas's clip holds no pixel
paint::Painter* painter_of(const Canvas& canvas) noexcept {
    paint::Painter* painter = canvas.smooth.painter;
    if (!canvas.smooth.clip) {
        painter->reset_clip();
        return painter;
    }
    if (canvas.smooth.clip->empty())
        return nullptr;
    painter->set_clip(*canvas.smooth.clip);
    return painter;
}

/// Paints a raised edge of whole pixels round the inside of a box: the light
/// edges along the top and left stop short of the dark ones, which run the
/// box's whole width and height.
///
/// @param painter the painter
/// @param box the box
/// @param thickness each edge's pixels
/// @param light the top and left edges' colour
/// @param dark the bottom and right edges' colour
void paint_bevel(
    paint::Painter& painter, paint::Box box, int32_t thickness, paint::Rgba light, paint::Rgba dark
) noexcept {
    if (box.empty())
        return;
    const int32_t edge = std::min({thickness, box.width, box.height});
    painter.fill_rect({box.x, box.y, box.width - edge, edge}, light);
    painter.fill_rect({box.x, box.y, edge, box.height - edge}, light);
    painter.fill_rect({box.x, box.y + box.height - edge, box.width, edge}, dark);
    painter.fill_rect({box.x + box.width - edge, box.y, edge, box.height}, dark);
}

/// The pixel size of a font's text on a smooth canvas, and its weight.
struct SmoothFace {
    int32_t pixel_size{}; ///< pixels per em
    bool bold{};          ///< the bold face goes first
};

/// Returns the size and weight a font's text takes on a smooth canvas.
///
/// @param canvas the canvas, smooth
/// @param role which font
/// @return lround(smooth_text_points * scale), at least 1, and smooth_text_bold
SmoothFace smooth_face(const Canvas& canvas, FontRole role) noexcept {
    return {pixel_length(canvas, smooth_text_points(role)), smooth_text_bold(role)};
}

/// Returns a line's width in pixels with extra pixels after each character
/// but the last.
///
/// @param fonts the modern fonts
/// @param text the text, in UTF-8
/// @param face its size and weight
/// @param tracking the extra pixels
/// @return the width, in pixels
int32_t tracked_line_width(
    text_font::FontStack& fonts, std::string_view text, SmoothFace face, int32_t tracking
) {
    if (tracking == 0)
        return paint::text_width(fonts, text, face.pixel_size, face.bold);
    int32_t width = 0;
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t bytes = character_bytes(text.substr(at));
        if (bytes == 0)
            break;
        if (at > 0)
            width += tracking;
        width += paint::text_width(fonts, text.substr(at, bytes), face.pixel_size, face.bold);
        at += bytes;
    }
    return width;
}

/// Returns the rows a face's capitals stand above its baseline: those of its
/// capital H at least half covered.
///
/// @param fonts the modern fonts
/// @param face the size and weight
/// @return the rows; 0 when the fonts cannot draw it
int32_t capital_rows(text_font::FontStack& fonts, SmoothFace face) {
    const paint::TextLine line = paint::draw_line(fonts, "H", face.pixel_size, face.bold);
    const text_font::Coverage& drawn = line.coverage;
    if (!line.drawn || drawn.width <= 0)
        return 0;
    constexpr uint8_t half_covered = 128;
    for (int32_t row = 0; row < drawn.height && row < drawn.baseline; ++row)
        for (int32_t column = 0; column < drawn.width; ++column)
            if (drawn.alpha[static_cast<std::size_t>(row * drawn.width + column)] >= half_covered)
                return drawn.baseline - row;
    return 0;
}

/// Tells whether a canvas's text is in the modern look.
///
/// @param canvas the canvas
/// @return true when its fonts hold the modern look's stack
bool modern_canvas(const Canvas& canvas) noexcept {
    return canvas.fonts != nullptr && modern_look(*canvas.fonts);
}

/// Records a line at the painter's pixel positions, including its clip.
void note_smooth_line(
    const Canvas& canvas,
    std::string_view text,
    paint::Box pixels,
    int32_t pen,
    int32_t width,
    int32_t baseline,
    int32_t capitals_tall
) {
    // Capitals only. The line box is taller than the glyphs, and two boxes
    // that share that padding are not two texts crossing.
    int32_t ink_y = pixels.y;
    int32_t ink_height = pixels.height;
    if (capitals_tall > 0) {
        ink_y = baseline - capitals_tall;
        ink_height = capitals_tall;
    }
    // The face stays at its size. A line wider than its box is recorded, not
    // shrunk. Ink the clip hides crosses nothing.
    if (canvas.smooth.clip && canvas.smooth.clip->empty())
        note_text_fit(text, width, pixels.x, ink_y, pixels.width, ink_height, pen, 0, 0, -1, 0);
    else if (canvas.smooth.clip)
        note_text_fit(
            text,
            width,
            pixels.x,
            ink_y,
            pixels.width,
            ink_height,
            pen,
            static_cast<int32_t>(canvas.smooth.clip->x),
            static_cast<int32_t>(canvas.smooth.clip->y),
            static_cast<int32_t>(canvas.smooth.clip->width),
            static_cast<int32_t>(canvas.smooth.clip->height)
        );
    else
        note_text_fit(text, width, pixels.x, ink_y, pixels.width, ink_height, pen);
}

/// Draws a line of text in a given modern type on a smooth canvas in a box:
/// aligned in points by its measure, its capitals centred on the box's
/// pixels, each character at its pen in points times the scale.
///
/// @param canvas the canvas, smooth, with fonts in the modern look
/// @param type the modern type to draw
/// @param text the text, in UTF-8
/// @param box the box, in points
/// @param align where the text sits along the box
/// @param ink the colour
/// @param tracking extra points after each character but the last
void modern_smooth_text_type(
    const Canvas& canvas,
    const ModernType& type,
    std::string_view text,
    const Rect& box,
    Align align,
    Colour ink,
    int32_t tracking
) {
    text_font::FontStack& fonts = *canvas.fonts->modern;
    const int32_t percent = std::max(canvas.smooth.scale_percent, int32_t{1});
    const ModernLine line = modern_line(fonts, text, type, tracking, percent);
    int32_t pen_points = box.x;
    if (align == Align::centre)
        pen_points = box.x + (box.width - line.width) / 2;
    else if (align == Align::right)
        pen_points = box.x + box.width - line.width;
    const paint::Box pixels = pixels_of(canvas, box);
    const int32_t pen = pixels_of(canvas, {pen_points, box.y, 0, 0}).x;
    const int32_t width = to_canvas({0, 0, line.width, 0}, percent).width;
    const int32_t capitals_tall = modern_capitals(fonts, type, percent);
    const int32_t baseline = pixels.y + (pixels.height - capitals_tall) / 2 + capitals_tall;
    note_smooth_line(canvas, text, pixels, pen, width, baseline, capitals_tall);
    paint::Painter* painter = painter_of(canvas);
    if (painter == nullptr)
        return;
    for (const ModernGlyph& glyph : line.glyphs)
        paint::paint_line(
            *painter,
            paint::TextLine{glyph.coverage, true},
            pen + glyph.pen,
            baseline,
            canvas.rgba(ink)
        );
}

/// Draws a line of text in the modern look on a smooth canvas in a box:
/// aligned in points by its measure, its capitals centred on the box's
/// pixels, each character at its pen in points times the scale.
///
/// @param canvas the canvas, smooth, with fonts in the modern look
/// @param role which font
/// @param text the text, in UTF-8
/// @param box the box, in points
/// @param align where the text sits along the box
/// @param ink the colour
/// @param tracking extra points after each character but the last
void modern_smooth_text(
    const Canvas& canvas,
    FontRole role,
    std::string_view text,
    const Rect& box,
    Align align,
    Colour ink,
    int32_t tracking
) {
    modern_smooth_text_type(
        canvas,
        modern_type(role, tracking > 0, canvas.fonts->size_class),
        text,
        box,
        align,
        ink,
        tracking
    );
}

/// Tells whether the smooth canvas has a game font for the Classic look.
bool classic_canvas(const Canvas& canvas, FontRole role) {
    if (canvas.fonts == nullptr || modern_canvas(canvas))
        return false;
    const auto& face = role == FontRole::small ? canvas.fonts->small : canvas.fonts->regular;
    return face.font.nominal_height != 0;
}

/// Draws a line of text on a smooth canvas in a given face, as box_text says.
///
/// @param canvas the canvas, smooth, with fonts
/// @param face the size and weight
/// @param text the text, in UTF-8
/// @param box the box, in points
/// @param align where the text sits along the box
/// @param ink the colour
/// @param tracking extra points after each character but the last
/// @param record_line false for a symbol in an already recorded line
void smooth_text_face(
    const Canvas& canvas,
    SmoothFace face,
    std::string_view text,
    const Rect& box,
    Align align,
    Colour ink,
    int32_t tracking,
    bool record_line = true
) {
    text_font::FontStack& fonts = *canvas.smooth.fonts;
    const paint::Box pixels = pixels_of(canvas, box);
    const int32_t spacing = tracking == 0 ? 0 : pixel_length(canvas, tracking);
    const int32_t width = tracked_line_width(fonts, text, face, spacing);
    int32_t pen = pixels.x;
    if (align == Align::centre)
        pen = pixels.x + (pixels.width - width) / 2;
    else if (align == Align::right)
        pen = pixels.x + pixels.width - width;
    const int32_t capitals_tall = capital_rows(fonts, face);
    const int32_t baseline = pixels.y + (pixels.height - capitals_tall) / 2 + capitals_tall;
    if (record_line)
        note_smooth_line(canvas, text, pixels, pen, width, baseline, capitals_tall);
    paint::Painter* painter = painter_of(canvas);
    if (painter == nullptr)
        return;
    if (spacing == 0) {
        paint::paint_line(
            *painter,
            paint::draw_line(fonts, text, face.pixel_size, face.bold),
            pen,
            baseline,
            canvas.rgba(ink)
        );
        return;
    }
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t bytes = character_bytes(text.substr(at));
        if (bytes == 0)
            break;
        const std::string_view character = text.substr(at, bytes);
        paint::paint_line(
            *painter,
            paint::draw_line(fonts, character, face.pixel_size, face.bold),
            pen,
            baseline,
            canvas.rgba(ink)
        );
        pen += paint::text_width(fonts, character, face.pixel_size, face.bold) + spacing;
        at += bytes;
    }
}

/// Measures the bundled face at the pixel size and spacing smooth_text_face
/// draws. Round up to whole points so the next run clears the last pixel.
///
/// @param canvas the smooth canvas
/// @param face the bundled size and weight
/// @param text the UTF-8 run
/// @param tracking extra points between characters
/// @return the advance in points
int32_t
smooth_width(const Canvas& canvas, SmoothFace face, std::string_view text, int32_t tracking) {
    const int32_t spacing = tracking == 0 ? 0 : pixel_length(canvas, tracking);
    const int32_t pixels = tracked_line_width(*canvas.smooth.fonts, text, face, spacing);
    const int32_t percent = std::max(canvas.smooth.scale_percent, int32_t{1});
    return (pixels * 100 + percent - 1) / percent;
}

/// One font's part of a Classic line, placed in points.
struct ClassicRun {
    present::TextRun run;
    int32_t pen{};
    int32_t width{};
};

/// The line after substitutions and its advances in the two faces.
struct ClassicLine {
    std::string shown;
    std::vector<ClassicRun> runs;
    int32_t width{};
};

/// Lays out a fractional Classic line for both measurement and drawing.
/// Game runs have one byte per glyph. The bundled face reads UTF-8 and
/// needs no game text hooks, which Kingdoms leaves unset.
///
/// @param canvas the smooth canvas
/// @param role the Classic face
/// @param text the UTF-8 line
/// @param tracking extra points between characters
/// @return the positioned runs and total advance
ClassicLine
classic_line(const Canvas& canvas, FontRole role, std::string_view text, int32_t tracking) {
    const Fonts& fonts = *canvas.fonts;
    const auto& face = role == FontRole::small ? fonts.small : fonts.regular;
    const auto& characters =
        role == FontRole::small ? fonts.small_characters : fonts.regular_characters;
    ClassicLine line;
    line.shown = with_stand_ins(fonts, role, text);
    for (auto& run : present::split_text(line.shown, characters)) {
        if (!line.runs.empty())
            line.width += tracking;
        const int32_t width =
            run.modern ? smooth_width(canvas, smooth_face(canvas, role), run.text, tracking)
                       : renderer::text_width(face, run.text) +
                             tracking * (static_cast<int32_t>(run.text.size()) - 1);
        line.runs.push_back({std::move(run), line.width, width});
        line.width += width;
    }
    return line;
}

/// Draws each point of the shared game raster between its rounded edges.
void classic_smooth_text(
    const Canvas& canvas,
    FontRole role,
    std::string_view text,
    const Rect& box,
    Align align,
    Colour ink,
    int32_t tracking
) {
    const auto line = classic_line(canvas, role, text, tracking);
    if (line.runs.empty())
        return;
    int32_t left = box.x;
    if (align == Align::centre)
        left += (box.width - line.width) / 2;
    else if (align == Align::right)
        left += box.width - line.width;
    const auto& face = role == FontRole::small ? canvas.fonts->small : canvas.fonts->regular;
    const int32_t height = face.font.nominal_height;
    const int32_t top = box.y + (box.height - height) / 2;
    const auto bounds = pixels_of(canvas, {left, top, line.width, height});
    note_smooth_line(
        canvas,
        line.shown,
        pixels_of(canvas, box),
        bounds.x,
        bounds.width,
        bounds.y + bounds.height,
        bounds.height
    );
    const auto* painter = painter_of(canvas);
    if (!painter)
        return;
    // Allow a point on each side for rounded edges. The painter clips
    // the final blocks to the pixel.
    const auto clip = painter->clip();
    const auto& smooth = canvas.smooth;
    const auto first = to_points({clip.x, clip.y}, smooth.scale_percent);
    const auto last = to_points({clip.x + clip.width, clip.y + clip.height}, smooth.scale_percent);
    const renderer::Span64 visible{
        int64_t{first.x} - smooth.origin.x - 1,
        int64_t{first.y} - smooth.origin.y - 1,
        int64_t{last.x} - smooth.origin.x + 1,
        int64_t{last.y} - smooth.origin.y + 1
    };
    const auto blend = [&](const renderer::SourceRect& point, uint32_t share) {
        blend_rect(canvas, {point.x, point.y, point.width, point.height}, ink, share);
    };
    for (const auto& [run, offset, width] : line.runs) {
        int32_t pen = left + offset;
        if (run.modern) {
            smooth_text_face(
                canvas,
                smooth_face(canvas, role),
                run.text,
                {pen, box.y, width, box.height},
                Align::left,
                ink,
                tracking,
                false
            );
        } else if (tracking == 0) {
            renderer::raster_glyphs(visible, face.font, &face.ink, run.text, pen, top - 1, blend);
        } else {
            for (const char& byte : run.text)
                pen = renderer::raster_glyphs(
                          visible, face.font, &face.ink, {&byte, 1}, pen, top - 1, blend
                      ) +
                      tracking;
        }
    }
}

/// Draws a line of text on a smooth canvas in a box, as box_text says.
///
/// @param canvas the canvas, smooth, with fonts
/// @param role which font
/// @param text the text, in UTF-8
/// @param box the box, in points
/// @param align where the text sits along the box
/// @param ink the colour
/// @param tracking extra points after each character but the last
void smooth_text(
    const Canvas& canvas,
    FontRole role,
    std::string_view text,
    const Rect& box,
    Align align,
    Colour ink,
    int32_t tracking
) {
    smooth_text_face(canvas, smooth_face(canvas, role), text, box, align, ink, tracking);
}

/// Returns the size and weight a level of the type scale takes on a smooth
/// canvas without Fonts::modern.
///
/// @param canvas the canvas, smooth
/// @param level the level of the type scale
/// @return pixel size and weight
SmoothFace smooth_level_face(const Canvas& canvas, TextLevel level) noexcept {
    const SizeClass size_class =
        canvas.fonts != nullptr ? canvas.fonts->size_class : SizeClass::compact;
    const int32_t points = text_size(metrics_of(size_class), level);
    const bool bold = level == TextLevel::title || level == TextLevel::label;
    return {pixel_length(canvas, points), bold};
}

} // namespace

bool can_draw(const Canvas& canvas) noexcept {
    return canvas.surface != nullptr || is_smooth(canvas);
}

Canvas clipped(const Canvas& canvas, const Rect& rect) {
    Canvas out = canvas;
    if (is_smooth(canvas)) {
        const paint::Box pixels = pixels_of(canvas, rect);
        out.smooth.clip =
            canvas.smooth.clip ? paint::intersect(*canvas.smooth.clip, pixels) : pixels;
        if (out.smooth.clip->empty())
            out.smooth.clip = paint::Box{};
        return out;
    }
    const Rect& outer = canvas.placement.clip;
    if (outer.width <= 0 || outer.height <= 0) {
        out.placement.clip = rect;
        return out;
    }
    const int32_t left = std::max(rect.x, outer.x);
    const int32_t top = std::max(rect.y, outer.y);
    const int32_t right = std::min(rect.x + rect.width, outer.x + outer.width);
    const int32_t bottom = std::min(rect.y + rect.height, outer.y + outer.height);
    out.placement.clip = {left, top, std::max(right - left, 0), std::max(bottom - top, 0)};
    if (out.placement.clip.width == 0 || out.placement.clip.height == 0)
        out.placement.scale = 0;
    return out;
}

Canvas placed_at(const Canvas& canvas, Point origin) {
    Canvas shifted = canvas;
    if (is_smooth(canvas)) {
        shifted.smooth.origin.x += origin.x;
        shifted.smooth.origin.y += origin.y;
        return shifted;
    }
    const int32_t scale = canvas.placement.scale;
    shifted.placement.x += origin.x * scale;
    shifted.placement.y += origin.y * scale;
    if (shifted.placement.clip.width > 0 && shifted.placement.clip.height > 0) {
        shifted.placement.clip.x -= origin.x;
        shifted.placement.clip.y -= origin.y;
    }
    return shifted;
}

namespace {

/// Notes that an opaque fill covers the text under a rectangle, in the
/// units the text was noted in: the smooth form's pixels within its clip,
/// or the crisp form's points within its clip.
///
/// @param canvas where the fill was drawn
/// @param rect the rectangle, in points
void cover_text_under(const Canvas& canvas, const Rect& rect) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    if (is_smooth(canvas)) {
        paint::Box pixels = pixels_of(canvas, rect);
        if (canvas.smooth.clip)
            pixels = paint::intersect(pixels, *canvas.smooth.clip);
        cover_text_fit(pixels.x, pixels.y, pixels.width, pixels.height);
        return;
    }
    Rect covered = rect;
    const Rect& clip = canvas.placement.clip;
    if (clip.width > 0 && clip.height > 0) {
        const int32_t left = std::max(rect.x, clip.x);
        const int32_t top = std::max(rect.y, clip.y);
        const int32_t right = std::min(rect.x + rect.width, clip.x + clip.width);
        const int32_t bottom = std::min(rect.y + rect.height, clip.y + clip.height);
        covered = {
            left, top, std::max(right - left, int32_t{0}), std::max(bottom - top, int32_t{0})
        };
    }
    cover_text_fit(covered.x, covered.y, covered.width, covered.height);
}

} // namespace

void fill_rect(const Canvas& canvas, const Rect& rect, Colour ink) {
    if (is_smooth(canvas)) {
        paint::Painter* painter = painter_of(canvas);
        if (painter == nullptr)
            return;
        paint::Box pixels = pixels_of(canvas, rect);
        if (canvas.smooth.clip)
            pixels = paint::intersect(pixels, *canvas.smooth.clip);
        painter->fill_rect(pixels, canvas.rgba(ink));
        // A translucent fill leaves the text under it showing.
        if (canvas.rgba(ink).a == 255)
            cover_text_fit(pixels.x, pixels.y, pixels.width, pixels.height);
        return;
    }
    if (canvas.surface == nullptr || canvas.placement.scale == 0)
        return;
    renderer::fill_source_rect(*canvas.surface, canvas.placement, rect, rgb(canvas.rgba(ink)));
    // The crisp painter fills opaquely. Only the part inside the clip shows,
    // and it covers the text under it.
    cover_text_under(canvas, rect);
}

void blend_rect(const Canvas& canvas, const Rect& rect, Colour ink, uint32_t opacity) {
    if (is_smooth(canvas)) {
        // The share in 256ths as the painter's opacity in 255ths, to the nearest.
        paint::Rgba over = canvas.rgba(ink);
        over.a = static_cast<uint8_t>(std::min<uint32_t>((opacity * 255U + 128U) / 256U, 255U));
        if (paint::Painter* painter = painter_of(canvas))
            painter->fill_rect(pixels_of(canvas, rect), over);
        return;
    }
    if (canvas.surface != nullptr)
        renderer::blend_source_rect(
            *canvas.surface, canvas.placement, rect, rgb(canvas.rgba(ink)), opacity
        );
}

void outline_rect(const Canvas& canvas, const Rect& rect, Colour ink) {
    bevel_rect(canvas, rect, ink, ink);
}

void bevel_rect(const Canvas& canvas, const Rect& rect, Colour light, Colour dark) {
    if (is_smooth(canvas)) {
        if (rect.width <= 0 || rect.height <= 0)
            return;
        if (paint::Painter* painter = painter_of(canvas))
            paint_bevel(
                *painter,
                pixels_of(canvas, rect),
                pixel_length(canvas, 1),
                canvas.rgba(light),
                canvas.rgba(dark)
            );
        return;
    }
    if (canvas.surface != nullptr)
        renderer::draw_bevel(
            *canvas.surface, canvas.placement, rect, rgb(canvas.rgba(light)), rgb(canvas.rgba(dark))
        );
}

namespace {

/// The most pixels across or down a rounded rectangle is sampled at. A
/// larger one is drawn square, rather than not at all.
constexpr int32_t kMostRoundedPixels = 2048;
/// The samples across, and down, each pixel of a rounded rectangle.
constexpr int64_t kRoundSamples = 4;

/// Tells whether a sample, in eighths of a pixel, lies in a capsule.
///
/// @param sx the sample, across
/// @param sy the sample, down
/// @param width8 the capsule's width, in eighths
/// @param height8 the capsule's height, in eighths
/// @param rad8 the ends' radius, in eighths
/// @return true when the sample is inside
bool in_capsule(int64_t sx, int64_t sy, int64_t width8, int64_t height8, int64_t rad8) noexcept {
    if (rad8 <= 0 || width8 <= 0 || height8 <= 0)
        return false;
    const int64_t centre_y = height8 / 2;
    int64_t centre_x = sx;
    if (sx < rad8)
        centre_x = rad8;
    else if (sx > width8 - rad8)
        centre_x = width8 - rad8;
    const int64_t across = sx - centre_x;
    const int64_t down = sy - centre_y;
    return across * across + down * down <= rad8 * rad8;
}

/// Tells whether a sample lies in a rectangle whose four corners are
/// quarter circles of a radius, in eighths of a pixel.
///
/// @param sx the sample's column, in eighths
/// @param sy the sample's row, in eighths
/// @param width8 the rectangle's width, in eighths
/// @param height8 the rectangle's height, in eighths
/// @param rad8 the corners' radius, in eighths
/// @return true when the sample is inside
bool in_cornered(int64_t sx, int64_t sy, int64_t width8, int64_t height8, int64_t rad8) noexcept {
    if (rad8 <= 0 || width8 <= 0 || height8 <= 0)
        return false;
    if (sx < 0 || sy < 0 || sx > width8 || sy > height8)
        return false;
    const int64_t centre_x = std::clamp(sx, rad8, std::max(width8 - rad8, rad8));
    const int64_t centre_y = std::clamp(sy, rad8, std::max(height8 - rad8, rad8));
    const int64_t across = sx - centre_x;
    const int64_t down = sy - centre_y;
    return across * across + down * down <= rad8 * rad8;
}

/// Returns how much of each pixel a capsule covers, or of its outline when
/// the outline is inset by hole pixels.
///
/// Each pixel counts which of its 16 samples, at the middles of a 4 by 4
/// grid, lie in the capsule and, for an outline, outside the inset one.
/// At a stepped scale a pixel more than half covered is covered and the
/// rest are not, so a corner at 1x is a step.
///
/// Only the pixels by the ends or the corners are counted. A sample whose
/// column lies between the ends' centres, radius_px to columns - radius_px
/// in pixels for the shape and its inset one alike, is in or out by its
/// row alone, so every pixel of a row from column radius_px to
/// columns - radius_px - 1 has the first one's share. With corners a
/// sample whose row lies between the corners' centres is in or out by its
/// column alone, so rows radius_px to rows - radius_px - 1 are the first
/// one's copies.
///
/// @param columns the pixels across
/// @param rows the pixels down
/// @param radius_px the ends' radius, in pixels
/// @param hole_px the outline's thickness, in pixels; 0 is the filled capsule
/// @param stepped true rounds each pixel to covered or not
/// @return columns times rows bytes, rows top to bottom
std::vector<uint8_t> capsule_coverage(
    int32_t columns, int32_t rows, int32_t radius_px, int32_t hole_px, bool stepped, bool corners
) {
    const auto inside_shape = [corners](int64_t x, int64_t y, int64_t w, int64_t h, int64_t r) {
        return corners ? in_cornered(x, y, w, h, r) : in_capsule(x, y, w, h, r);
    };
    std::vector<uint8_t> coverage(
        static_cast<std::size_t>(std::max(columns, 0)) * static_cast<std::size_t>(std::max(rows, 0))
    );
    if (columns <= 0 || rows <= 0 || radius_px <= 0)
        return coverage;
    const int64_t rad8 = static_cast<int64_t>(radius_px) * 8;
    const int64_t width8 = static_cast<int64_t>(columns) * 8;
    const int64_t height8 = static_cast<int64_t>(rows) * 8;
    const bool hole = hole_px > 0 && columns > 2 * hole_px && rows > 2 * hole_px;
    const int64_t inner_rad8 =
        hole ? static_cast<int64_t>(std::max(radius_px - hole_px, 0)) * 8 : 0;
    const int64_t inner_w8 = hole ? static_cast<int64_t>(columns - 2 * hole_px) * 8 : 0;
    const int64_t inner_h8 = hole ? static_cast<int64_t>(rows - 2 * hole_px) * 8 : 0;
    const int64_t origin8 = hole ? static_cast<int64_t>(hole_px) * 8 : 0;
    constexpr int64_t samples = kRoundSamples * kRoundSamples;
    const auto share = [&](int32_t column, int32_t row) {
        int64_t inside = 0;
        for (int64_t down = 0; down < kRoundSamples; ++down) {
            for (int64_t across = 0; across < kRoundSamples; ++across) {
                const int64_t sx = static_cast<int64_t>(column) * 8 + 2 * across + 1;
                const int64_t sy = static_cast<int64_t>(row) * 8 + 2 * down + 1;
                if (!inside_shape(sx, sy, width8, height8, rad8))
                    continue;
                if (hole &&
                    inside_shape(sx - origin8, sy - origin8, inner_w8, inner_h8, inner_rad8))
                    continue;
                ++inside;
            }
        }
        const auto byte = static_cast<uint8_t>((inside * 255 + samples / 2) / samples);
        if (stepped)
            return byte >= 128 ? uint8_t{255} : uint8_t{0};
        return byte;
    };
    // Columns middle_first to middle_last_column lie between the centres, and
    // with corners so do rows middle_first to middle_last_row.
    const int32_t middle_first = radius_px;
    const int32_t middle_last_column = columns - radius_px - 1;
    const int32_t middle_last_row = corners ? rows - radius_px - 1 : -1;
    const auto width = static_cast<std::size_t>(columns);
    for (int32_t row = 0; row < rows; ++row) {
        uint8_t* line = coverage.data() + static_cast<std::size_t>(row) * width;
        if (row > middle_first && row <= middle_last_row) {
            const uint8_t* first = coverage.data() + static_cast<std::size_t>(middle_first) * width;
            std::copy_n(first, width, line);
            continue;
        }
        for (int32_t column = 0; column < columns; ++column) {
            if (column == middle_first && middle_first <= middle_last_column) {
                std::fill_n(
                    line + middle_first,
                    static_cast<std::size_t>(middle_last_column - middle_first + 1),
                    share(column, row)
                );
                column = middle_last_column;
                continue;
            }
            line[column] = share(column, row);
        }
    }
    return coverage;
}

/// The most capsules whose coverage a thread keeps. The UI kit gallery, the
/// kit's largest screen, draws about 140 different capsules at 3x and 4x
/// and about 240 at 150%, Tab taken through all its controls.
constexpr std::size_t kKeptCapsules = 512;
/// The most bytes of coverage a thread keeps, all its capsules together:
/// the gallery's take 5 MiB at 3x and 8.5 MiB at 4x on a 3840 by 2160
/// window. No capsule is larger, since a side past kMostRoundedPixels is
/// drawn square.
constexpr std::size_t kKeptCapsuleBytes = std::size_t{16} << 20U;

/// What a capsule's coverage is worked out from.
struct CapsuleKey {
    int32_t columns{};   ///< the pixels across
    int32_t rows{};      ///< the pixels down
    int32_t radius_px{}; ///< the ends' radius, in pixels
    int32_t hole_px{};   ///< the outline's thickness, in pixels
    bool stepped{};      ///< each pixel rounded to covered or not
    bool corners{};      ///< rounded corners instead of round ends

    /// Tells whether two capsules are the same shape.
    bool operator==(const CapsuleKey&) const = default;
};

/// Returns capsule_coverage's bytes for a capsule, kept for the capsules a
/// thread drew most recently (KeptCoverage): up to kKeptCapsules of them in
/// up to kKeptCapsuleBytes.
///
/// @param columns the pixels across
/// @param rows the pixels down
/// @param radius_px the ends' radius, in pixels
/// @param hole_px the outline's thickness, in pixels; 0 is the filled capsule
/// @param stepped true rounds each pixel to covered or not
/// @param corners true rounds the four corners instead of the ends
/// @return the bytes, until the thread asks for another capsule's
const std::vector<uint8_t>& kept_capsule_coverage(
    int32_t columns, int32_t rows, int32_t radius_px, int32_t hole_px, bool stepped, bool corners
) {
    thread_local KeptCoverage<CapsuleKey> kept{kKeptCapsules, kKeptCapsuleBytes};
    const std::size_t bytes = static_cast<std::size_t>(std::max(columns, 0)) *
                              static_cast<std::size_t>(std::max(rows, 0));
    return kept.coverage({columns, rows, radius_px, hole_px, stepped, corners}, bytes, [&] {
        return capsule_coverage(columns, rows, radius_px, hole_px, stepped, corners);
    });
}

/// Returns a rounded rectangle's radius in the canvas's own pixels, clamped
/// to half its shorter side.
///
/// @param canvas the canvas
/// @param rect the rectangle, in points
/// @param radius the radius, in points
/// @return the radius, in pixels; 0 when the rectangle covers none
int32_t round_radius_px(const Canvas& canvas, const Rect& rect, int32_t radius) noexcept {
    const Point size = covered_pixels(canvas, rect);
    if (size.x <= 0 || size.y <= 0 || radius <= 0)
        return 0;
    int32_t pixels = radius;
    if (is_smooth(canvas))
        pixels = std::max(to_canvas({0, 0, radius, 0}, canvas.smooth.scale_percent).width, 0);
    else
        pixels = radius * std::max(canvas.placement.scale, int32_t{1});
    return std::min(pixels, std::min(size.x, size.y) / 2);
}

/// Returns a one-point outline's thickness in the canvas's own pixels.
///
/// @param canvas the canvas
/// @return the pixels
int32_t round_outline_px(const Canvas& canvas) noexcept {
    if (is_smooth(canvas))
        return pixel_length(canvas, 1);
    return std::max(canvas.placement.scale, int32_t{1});
}

/// Tells whether a rounded corner at this canvas is a step: the crisp form
/// at scale 1. Every other scale, and the smooth form, keeps a partial edge.
///
/// @param canvas the canvas
/// @return true for a stepped corner
bool round_stepped(const Canvas& canvas) noexcept {
    return !is_smooth(canvas) && canvas.placement.scale == 1;
}

/// Blends a capsule, or its outline, over a rectangle.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param radius the ends' radius, in points
/// @param hole_px the outline's thickness, in pixels; 0 fills the capsule
/// @param ink the colour
void blend_round(
    const Canvas& canvas,
    const Rect& rect,
    int32_t radius,
    int32_t hole_px,
    Colour ink,
    bool corners = false,
    uint32_t opacity = 256
) {
    const Point size = covered_pixels(canvas, rect);
    if (size.x <= 0 || size.y <= 0)
        return;
    const int32_t radius_px = size.x > kMostRoundedPixels || size.y > kMostRoundedPixels
                                  ? 0
                                  : round_radius_px(canvas, rect, radius);
    if (radius_px <= 0) {
        if (hole_px > 0)
            outline_rect(canvas, rect, ink);
        else if (opacity < 256)
            blend_rect(canvas, rect, ink, opacity);
        else
            fill_rect(canvas, rect, ink);
        return;
    }
    const std::vector<uint8_t>& coverage =
        kept_capsule_coverage(size.x, size.y, radius_px, hole_px, round_stepped(canvas), corners);
    if (opacity >= 256) {
        blend_coverage(canvas, rect, coverage, ink);
        return;
    }
    // Each pixel's share, times the opacity.
    std::vector<uint8_t> shared(coverage.size());
    for (std::size_t at = 0; at < coverage.size(); ++at)
        shared[at] = static_cast<uint8_t>((coverage[at] * opacity + 128U) / 256U);
    blend_coverage(canvas, rect, shared, ink);
}

} // namespace

namespace {

/// Notes that a rounded fill covers the text under it: the rectangle less
/// its corners' squares, as two bands across and down.
///
/// @param canvas where the fill was drawn
/// @param rect the rectangle, in points
/// @param radius the corners' radius, in points
/// @param ink the fill's colour; a translucent one covers nothing
void cover_rounded_text(const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink) {
    if (canvas.rgba(ink).a != 255 || !can_draw(canvas))
        return;
    const int32_t corner = std::clamp(radius, int32_t{0}, std::min(rect.width, rect.height) / 2);
    cover_text_under(canvas, {rect.x + corner, rect.y, rect.width - 2 * corner, rect.height});
    cover_text_under(canvas, {rect.x, rect.y + corner, rect.width, rect.height - 2 * corner});
}

} // namespace

void fill_round_rect(const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink) {
    blend_round(canvas, rect, radius, 0, ink);
    cover_rounded_text(canvas, rect, radius, ink);
}

void outline_round_rect(const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink) {
    blend_round(canvas, rect, radius, round_outline_px(canvas), ink);
}

void fill_corner_rect(const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink) {
    blend_round(canvas, rect, radius, 0, ink, true);
    cover_rounded_text(canvas, rect, radius, ink);
}

void blend_corner_rect(
    const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink, uint32_t opacity
) {
    if (opacity == 0)
        return;
    blend_round(canvas, rect, radius, 0, ink, true, std::min(opacity, 256U));
}

void blend_outside_corners(
    const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink, uint32_t opacity
) {
    const Point size = covered_pixels(canvas, rect);
    if (opacity == 0 || size.x > kMostRoundedPixels || size.y > kMostRoundedPixels)
        return;
    const int32_t radius_px = round_radius_px(canvas, rect, radius);
    if (radius_px <= 0)
        return;
    const uint32_t share = std::min(opacity, 256U);
    std::vector<uint8_t> outside =
        kept_capsule_coverage(size.x, size.y, radius_px, 0, round_stepped(canvas), true);
    for (uint8_t& pixel : outside)
        pixel = static_cast<uint8_t>(((255U - pixel) * share + 128U) / 256U);
    blend_coverage(canvas, rect, outside, ink);
}

void outline_corner_rect(const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink) {
    blend_round(canvas, rect, radius, round_outline_px(canvas), ink, true);
}

void ring_corner_rect(
    const Canvas& canvas, const Rect& rect, int32_t radius, int32_t thickness, Colour ink
) {
    if (thickness <= 0 || rect.width <= 0 || rect.height <= 0)
        return;
    if (2 * thickness >= rect.width || 2 * thickness >= rect.height) {
        fill_corner_rect(canvas, rect, radius, ink);
        return;
    }
    const Point size = covered_pixels(canvas, rect);
    if (radius <= 0 || size.x > kMostRoundedPixels || size.y > kMostRoundedPixels) {
        // Square: four sides, the top and bottom across the whole width.
        fill_rect(canvas, {rect.x, rect.y, rect.width, thickness}, ink);
        fill_rect(canvas, {rect.x, rect.y + rect.height - thickness, rect.width, thickness}, ink);
        const int32_t side = rect.height - 2 * thickness;
        fill_rect(canvas, {rect.x, rect.y + thickness, thickness, side}, ink);
        fill_rect(
            canvas, {rect.x + rect.width - thickness, rect.y + thickness, thickness, side}, ink
        );
        return;
    }
    const int32_t hole_px = is_smooth(canvas)
                                ? pixel_length(canvas, thickness)
                                : thickness * std::max(canvas.placement.scale, int32_t{1});
    blend_round(canvas, rect, radius, hole_px, ink, true);
}

std::vector<uint8_t> corner_coverage(int32_t radius_px, int32_t hole_px, bool stepped) {
    if (radius_px <= 0 || radius_px > kMostRoundedPixels / 2)
        return {};
    // A circle of the radius has the same top left quarter as every
    // rectangle whose corners take it.
    const int32_t side = 2 * radius_px;
    const std::vector<uint8_t> circle =
        capsule_coverage(side, side, radius_px, std::max(hole_px, int32_t{0}), stepped, true);
    std::vector<uint8_t> corner(
        static_cast<std::size_t>(radius_px) * static_cast<std::size_t>(radius_px)
    );
    for (int32_t row = 0; row < radius_px; ++row)
        for (int32_t column = 0; column < radius_px; ++column)
            corner
                [static_cast<std::size_t>(row) * static_cast<std::size_t>(radius_px) +
                 static_cast<std::size_t>(column)] = circle
                    [static_cast<std::size_t>(row) * static_cast<std::size_t>(side) +
                     static_cast<std::size_t>(column)];
    return corner;
}

void rule_rect(const Canvas& canvas, const Rect& rect, Colour ink) {
    if (!is_smooth(canvas)) {
        // A rule is a fill one pixel high or wide at a whole scale.
        fill_rect(canvas, rect, ink);
        return;
    }
    if (rect.width <= 0 || rect.height <= 0)
        return;
    paint::Box pixels = pixels_of(canvas, rect);
    // Across, its rows; down, its columns: as thick as its points make
    // every rule, from its first edge.
    if (rect.height <= rect.width)
        pixels.height = pixel_length(canvas, rect.height);
    else
        pixels.width = pixel_length(canvas, rect.width);
    if (paint::Painter* painter = painter_of(canvas))
        painter->fill_rect(pixels, canvas.rgba(ink));
}

void box_text(
    const Canvas& canvas,
    FontRole role,
    std::string_view text,
    const Rect& box,
    Align align,
    Colour ink,
    int32_t tracking
) {
    if (is_smooth(canvas) && canvas.smooth.fonts != nullptr && classic_canvas(canvas, role)) {
        classic_smooth_text(canvas, role, text, box, align, ink, tracking);
        return;
    }
    if (is_smooth(canvas)) {
        if (canvas.smooth.fonts != nullptr && !text.empty()) {
            if (modern_canvas(canvas))
                modern_smooth_text(canvas, role, text, box, align, ink, tracking);
            else
                smooth_text(canvas, role, text, box, align, ink, tracking);
        }
        return;
    }
    if (canvas.surface == nullptr || canvas.fonts == nullptr)
        return;
    draw_boxed_text(
        *canvas.surface,
        canvas.placement,
        *canvas.fonts,
        role,
        text,
        box,
        align,
        rgb(canvas.rgba(ink)),
        tracking
    );
}

void box_text(
    const Canvas& canvas,
    TextLevel level,
    std::string_view text,
    const Rect& box,
    Align align,
    Colour ink,
    int32_t tracking
) {
    if (is_smooth(canvas) && canvas.smooth.fonts != nullptr &&
        classic_canvas(canvas, classic_font(level))) {
        classic_smooth_text(canvas, classic_font(level), text, box, align, ink, tracking);
        return;
    }
    if (is_smooth(canvas)) {
        if (canvas.smooth.fonts != nullptr && !text.empty()) {
            if (modern_canvas(canvas))
                modern_smooth_text_type(
                    canvas,
                    modern_type(level, canvas.fonts->size_class),
                    text,
                    box,
                    align,
                    ink,
                    tracking
                );
            else
                smooth_text_face(
                    canvas, smooth_level_face(canvas, level), text, box, align, ink, tracking
                );
        }
        return;
    }
    if (canvas.surface == nullptr || canvas.fonts == nullptr)
        return;
    draw_boxed_text(
        *canvas.surface,
        canvas.placement,
        *canvas.fonts,
        level,
        text,
        box,
        align,
        rgb(canvas.rgba(ink)),
        tracking
    );
}

int32_t measure_text(const Canvas& canvas, FontRole role, std::string_view text, int32_t tracking) {
    if (is_smooth(canvas)) {
        if (canvas.smooth.fonts == nullptr || text.empty())
            return 0;
        if (classic_canvas(canvas, role))
            return classic_line(canvas, role, text, tracking).width;
        if (!modern_canvas(canvas))
            return smooth_width(canvas, smooth_face(canvas, role), text, tracking);
    }
    if (canvas.fonts == nullptr)
        return 0;
    return tracking == 0 ? text_width(*canvas.fonts, role, text)
                         : tracked_width(*canvas.fonts, role, text, tracking);
}

int32_t measure_text(const Canvas& canvas, TextLevel level, std::string_view text) {
    if (is_smooth(canvas)) {
        if (canvas.smooth.fonts == nullptr || text.empty())
            return 0;
        if (classic_canvas(canvas, classic_font(level)))
            return measure_text(canvas, classic_font(level), text);
        if (!modern_canvas(canvas))
            return smooth_width(canvas, smooth_level_face(canvas, level), text, 0);
    }
    if (canvas.fonts == nullptr)
        return 0;
    return text_width(*canvas.fonts, level, text);
}

void draw_picture(const Canvas& canvas, const Rect& rect, const renderer::RgbaPicture& picture) {
    if (is_smooth(canvas)) {
        if (!renderer::picture_drawable(picture))
            return;
        if (paint::Painter* painter = painter_of(canvas))
            painter->draw_rgba(
                picture.pixels,
                static_cast<int>(picture.width),
                static_cast<int>(picture.height),
                pixels_of(canvas, rect)
            );
        return;
    }
    if (canvas.surface != nullptr)
        renderer::draw_picture(*canvas.surface, canvas.placement, rect, picture);
}

void draw_picture_cover(
    const Canvas& canvas,
    const Rect& rect,
    const renderer::RgbaPicture& picture,
    int32_t top_radius,
    int32_t vertical_bias_percent
) {
    if (!can_draw(canvas) || !renderer::picture_drawable(picture))
        return;
    const Point dst = covered_pixels(canvas, rect);
    if (dst.x <= 0 || dst.y <= 0)
        return;

    const uint32_t src_w = picture.width;
    const uint32_t src_h = picture.height;
    uint32_t crop_x = 0;
    uint32_t crop_y = 0;
    uint32_t crop_w = src_w;
    uint32_t crop_h = src_h;
    const int64_t left = static_cast<int64_t>(src_w) * static_cast<int64_t>(dst.y);
    const int64_t right = static_cast<int64_t>(src_h) * static_cast<int64_t>(dst.x);
    if (left > right) {
        crop_w =
            std::clamp<uint32_t>(static_cast<uint32_t>((right + dst.y / 2) / dst.y), 1U, src_w);
        crop_x = (src_w - crop_w) / 2U;
    } else if (left < right) {
        crop_h = std::clamp<uint32_t>(static_cast<uint32_t>((left + dst.x / 2) / dst.x), 1U, src_h);
        const int32_t bias = std::clamp(vertical_bias_percent, int32_t{0}, int32_t{100});
        crop_y = static_cast<uint32_t>((static_cast<int64_t>(src_h - crop_h) * bias + 50) / 100);
    }

    std::vector<uint8_t> cropped_bytes;
    renderer::RgbaPicture shown = picture;
    if (crop_w != src_w || crop_h != src_h) {
        cropped_bytes.resize(
            static_cast<std::size_t>(crop_w) * static_cast<std::size_t>(crop_h) * 4U
        );
        for (uint32_t row = 0; row < crop_h; ++row) {
            const std::size_t src_at =
                (static_cast<std::size_t>(crop_y + row) * src_w + crop_x) * 4U;
            const std::size_t dst_at = static_cast<std::size_t>(row) * crop_w * 4U;
            std::copy_n(
                picture.pixels.data() + src_at,
                static_cast<std::size_t>(crop_w) * 4U,
                cropped_bytes.data() + dst_at
            );
        }
        shown = {crop_w, crop_h, cropped_bytes};
    }

    int32_t radius_px = top_radius > 0 ? round_radius_px(canvas, rect, top_radius) : 0;
    radius_px = std::min({radius_px, dst.x / 2, dst.y, kMostRoundedPixels / 2});
    if (radius_px <= 0) {
        draw_picture(canvas, rect, shown);
        return;
    }

    const std::vector<uint8_t> coverage = corner_coverage(radius_px, 0, round_stepped(canvas));
    const auto patch_pixels =
        static_cast<std::size_t>(radius_px) * static_cast<std::size_t>(radius_px);

    if (is_smooth(canvas)) {
        paint::Painter* painter = painter_of(canvas);
        if (painter == nullptr)
            return;
        paint::Canvas& buf = painter->canvas();
        const paint::Box box = pixels_of(canvas, rect);
        const paint::Box clip = painter->clip();
        std::vector<uint8_t> saved_left(patch_pixels * 4U, 0);
        std::vector<uint8_t> saved_right(patch_pixels * 4U, 0);
        const auto in_clip = [&](int32_t px, int32_t py) {
            return px >= clip.x && py >= clip.y && px < clip.x + clip.width &&
                   py < clip.y + clip.height && px >= 0 && py >= 0 && px < buf.width &&
                   py < buf.height;
        };
        const int32_t right_x0 = box.x + box.width - radius_px;
        for (int32_t r = 0; r < radius_px; ++r) {
            for (int32_t c = 0; c < radius_px; ++c) {
                const std::size_t idx =
                    (static_cast<std::size_t>(r) * static_cast<std::size_t>(radius_px) +
                     static_cast<std::size_t>(c)) *
                    4U;
                const int32_t py = box.y + r;
                if (in_clip(box.x + c, py)) {
                    const std::size_t at =
                        (static_cast<std::size_t>(py) * static_cast<std::size_t>(buf.width) +
                         static_cast<std::size_t>(box.x + c)) *
                        4U;
                    std::copy_n(&buf.rgba[at], 4U, &saved_left[idx]);
                }
                if (in_clip(right_x0 + c, py)) {
                    const std::size_t at =
                        (static_cast<std::size_t>(py) * static_cast<std::size_t>(buf.width) +
                         static_cast<std::size_t>(right_x0 + c)) *
                        4U;
                    std::copy_n(&buf.rgba[at], 4U, &saved_right[idx]);
                }
            }
        }
        draw_picture(canvas, rect, shown);
        const auto blend_back = [&](int32_t px, int32_t py, const uint8_t* bg, uint32_t cov) {
            if (!in_clip(px, py))
                return;
            const std::size_t at =
                (static_cast<std::size_t>(py) * static_cast<std::size_t>(buf.width) +
                 static_cast<std::size_t>(px)) *
                4U;
            const uint32_t inv = 255U - cov;
            for (std::size_t ch = 0; ch < 4U; ++ch)
                buf.rgba[at + ch] =
                    static_cast<uint8_t>((buf.rgba[at + ch] * cov + bg[ch] * inv + 127U) / 255U);
        };
        for (int32_t r = 0; r < radius_px; ++r) {
            for (int32_t c = 0; c < radius_px; ++c) {
                const std::size_t cov_l =
                    static_cast<std::size_t>(r) * static_cast<std::size_t>(radius_px) +
                    static_cast<std::size_t>(c);
                const std::size_t cov_r =
                    static_cast<std::size_t>(r) * static_cast<std::size_t>(radius_px) +
                    static_cast<std::size_t>(radius_px - 1 - c);
                const int32_t py = box.y + r;
                blend_back(box.x + c, py, &saved_left[cov_l * 4U], coverage[cov_l]);
                blend_back(right_x0 + c, py, &saved_right[cov_l * 4U], coverage[cov_r]);
            }
        }
        return;
    }

    if (canvas.surface == nullptr || canvas.placement.scale < 1)
        return;
    renderer::Surface& surface = *canvas.surface;
    const int64_t scale = canvas.placement.scale;
    const int64_t left_x0 = canvas.placement.x + static_cast<int64_t>(rect.x) * scale;
    const int64_t top_y0 = canvas.placement.y + static_cast<int64_t>(rect.y) * scale;
    const int64_t right_x0 = left_x0 + dst.x - radius_px;
    const int64_t surf_w = surface.width;
    const int64_t surf_h = surface.height;
    int64_t clip_l = 0;
    int64_t clip_t = 0;
    int64_t clip_r = surf_w;
    int64_t clip_b = surf_h;
    if (canvas.placement.clip.width > 0 && canvas.placement.clip.height > 0) {
        clip_l = std::max(clip_l, canvas.placement.x + canvas.placement.clip.x * scale);
        clip_t = std::max(clip_t, canvas.placement.y + canvas.placement.clip.y * scale);
        clip_r = std::min(
            clip_r,
            canvas.placement.x + (canvas.placement.clip.x + canvas.placement.clip.width) * scale
        );
        clip_b = std::min(
            clip_b,
            canvas.placement.y + (canvas.placement.clip.y + canvas.placement.clip.height) * scale
        );
    }
    const auto in_clip = [&](int64_t px, int64_t py) {
        return px >= clip_l && py >= clip_t && px < clip_r && py < clip_b;
    };
    std::vector<uint8_t> saved_left(patch_pixels * 3U, 0);
    std::vector<uint8_t> saved_right(patch_pixels * 3U, 0);
    for (int32_t r = 0; r < radius_px; ++r) {
        for (int32_t c = 0; c < radius_px; ++c) {
            const std::size_t idx =
                (static_cast<std::size_t>(r) * static_cast<std::size_t>(radius_px) +
                 static_cast<std::size_t>(c)) *
                3U;
            const int64_t py = top_y0 + r;
            if (in_clip(left_x0 + c, py)) {
                const std::size_t at = static_cast<std::size_t>((py * surf_w + left_x0 + c) * 3);
                std::copy_n(&surface.rgb[at], 3U, &saved_left[idx]);
            }
            if (in_clip(right_x0 + c, py)) {
                const std::size_t at = static_cast<std::size_t>((py * surf_w + right_x0 + c) * 3);
                std::copy_n(&surface.rgb[at], 3U, &saved_right[idx]);
            }
        }
    }
    draw_picture(canvas, rect, shown);
    const auto blend_back = [&](int64_t px, int64_t py, const uint8_t* bg, uint32_t cov) {
        if (cov >= 255U || !in_clip(px, py))
            return;
        const std::size_t at = static_cast<std::size_t>((py * surf_w + px) * 3);
        const uint32_t inv = 255U - cov;
        for (std::size_t ch = 0; ch < 3U; ++ch)
            surface.rgb[at + ch] =
                static_cast<uint8_t>((surface.rgb[at + ch] * cov + bg[ch] * inv + 127U) / 255U);
    };
    for (int32_t r = 0; r < radius_px; ++r) {
        for (int32_t c = 0; c < radius_px; ++c) {
            const std::size_t cov_l =
                static_cast<std::size_t>(r) * static_cast<std::size_t>(radius_px) +
                static_cast<std::size_t>(c);
            const std::size_t cov_r =
                static_cast<std::size_t>(r) * static_cast<std::size_t>(radius_px) +
                static_cast<std::size_t>(radius_px - 1 - c);
            const int64_t py = top_y0 + r;
            blend_back(left_x0 + c, py, &saved_left[cov_l * 3U], coverage[cov_l]);
            blend_back(right_x0 + c, py, &saved_right[cov_l * 3U], coverage[cov_r]);
        }
    }
}

Point covered_pixels(const Canvas& canvas, const Rect& rect) noexcept {
    if (rect.width <= 0 || rect.height <= 0)
        return {};
    if (is_smooth(canvas)) {
        const paint::Box pixels = pixels_of(canvas, rect);
        return {std::max(pixels.width, 0), std::max(pixels.height, 0)};
    }
    const int32_t scale = canvas.placement.scale;
    if (scale < 1)
        return {};
    return {rect.width * scale, rect.height * scale};
}

void blend_coverage(
    const Canvas& canvas, const Rect& rect, std::span<const uint8_t> coverage, Colour ink
) {
    const Point size = covered_pixels(canvas, rect);
    if (size.x <= 0 || size.y <= 0)
        return;
    const std::size_t count = static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y);
    if (coverage.size() < count)
        return;
    if (is_smooth(canvas)) {
        paint::Painter* painter = painter_of(canvas);
        if (painter == nullptr)
            return;
        const paint::Box box = pixels_of(canvas, rect);
        painter->draw_coverage(
            coverage.first(count), size.x, size.y, box.x, box.y, canvas.rgba(ink)
        );
        return;
    }
    if (canvas.surface == nullptr)
        return;
    renderer::Surface& surface = *canvas.surface;
    const int64_t surface_width = surface.width;
    const int64_t surface_height = surface.height;
    if (surface.rgb.size() < static_cast<std::size_t>(surface_width * surface_height * 3))
        return;
    // One source pixel a surface pixel, from the rectangle's top left: the
    // placement's clip, in points, becomes the same rows and columns of
    // surface pixels, and the surface's edges bound them too.
    const int64_t scale = canvas.placement.scale;
    const int64_t left = canvas.placement.x + int64_t{rect.x} * scale;
    const int64_t top = canvas.placement.y + int64_t{rect.y} * scale;
    int64_t first_column = std::max<int64_t>(0, -left);
    int64_t first_row = std::max<int64_t>(0, -top);
    int64_t end_column = std::min<int64_t>(size.x, surface_width - left);
    int64_t end_row = std::min<int64_t>(size.y, surface_height - top);
    const Rect& clip = canvas.placement.clip;
    if (clip.width > 0 && clip.height > 0) {
        first_column = std::max<int64_t>(first_column, (int64_t{clip.x} - rect.x) * scale);
        first_row = std::max<int64_t>(first_row, (int64_t{clip.y} - rect.y) * scale);
        end_column = std::min<int64_t>(
            end_column, (int64_t{clip.x} - rect.x) * scale + int64_t{clip.width} * scale
        );
        end_row = std::min<int64_t>(
            end_row, (int64_t{clip.y} - rect.y) * scale + int64_t{clip.height} * scale
        );
    }
    if (first_column >= end_column || first_row >= end_row)
        return;
    const std::array<uint8_t, 3> colour = rgb(canvas.rgba(ink));
    for (int64_t row = first_row; row < end_row; ++row) {
        const uint8_t* covered_at =
            coverage.data() + static_cast<std::size_t>(row * size.x + first_column);
        uint8_t* pixel =
            surface.rgb.data() +
            static_cast<std::size_t>(((top + row) * surface_width + left + first_column) * 3);
        for (int64_t column = first_column; column < end_column;
             ++column, ++covered_at, pixel += 3) {
            const uint32_t covered = *covered_at;
            if (covered == 0)
                continue;
            if (covered == 255U) {
                // The whole share replaces the pixel: (colour * 256 + 128) / 256.
                std::copy(colour.begin(), colour.end(), pixel);
                continue;
            }
            // The share in 255ths as the painter's opacity in 256ths, to the
            // nearest, blended as renderer::blend_rect blends a pixel.
            const uint32_t share =
                std::min((covered * renderer::blend_opaque + 127U) / 255U, renderer::blend_opaque);
            const uint32_t keep = renderer::blend_opaque - share;
            for (std::size_t channel = 0; channel < colour.size(); ++channel)
                pixel[channel] = static_cast<uint8_t>(
                    (pixel[channel] * keep + uint32_t{colour[channel]} * share +
                     renderer::blend_opaque / 2) /
                    renderer::blend_opaque
                );
        }
    }
}

void draw_mark(const Canvas& canvas, const renderer::Mark& bits, Point at, Colour ink) {
    if (is_smooth(canvas)) {
        const auto pixels = static_cast<std::size_t>(std::max(bits.width, 0)) *
                            static_cast<std::size_t>(std::max(bits.height, 0));
        if (bits.bits.size() < pixels)
            return;
        // Each set pixel a point's whole pixels, its edges rounded as a fill's.
        for (int32_t row = 0; row < bits.height; ++row)
            for (int32_t column = 0; column < bits.width; ++column)
                if (bits.bits[static_cast<std::size_t>(row * bits.width + column)] != 0)
                    fill_rect(canvas, {at.x + column, at.y + row, 1, 1}, ink);
        return;
    }
    if (canvas.surface != nullptr)
        renderer::draw_mark(
            *canvas.surface, canvas.placement, bits, at.x, at.y, rgb(canvas.rgba(ink))
        );
}

namespace {

/// The thread's one offscreen buffer. The smooth canvas object stays put so
/// the painter can keep its pointer while the pixel vector grows.
struct OffscreenBuffer {
    renderer::Surface crisp{};
    paint::Canvas smooth{};
    std::optional<paint::Painter> painter{};
    int claims{0};
    bool crisp_ready{false};
    bool smooth_ready{false};
};

/// Returns this thread's buffer.
///
/// @return the buffer
OffscreenBuffer& offscreen_buffer() noexcept {
    thread_local OffscreenBuffer held;
    return held;
}

/// Cosine of an angle in degrees, in thousandths. 1000 is 1.
///
/// @param degrees the angle, in degrees
/// @return the cosine, 0 to 1000 for an angle folded into a quarter turn
int32_t cosine_thousandths(int32_t degrees) noexcept {
    static constexpr int32_t kCosine[91] = {
        1000, 1000, 999, 999, 998, 996, 995, 993, 990, 988, 985, 982, 978, 974, 970, 966,
        961,  956,  951, 946, 940, 934, 927, 921, 914, 906, 899, 891, 883, 875, 866, 857,
        848,  839,  829, 819, 809, 799, 788, 777, 766, 755, 743, 731, 719, 707, 695, 682,
        669,  656,  643, 629, 616, 602, 588, 574, 559, 545, 530, 515, 500, 485, 469, 454,
        438,  423,  407, 391, 375, 358, 342, 326, 309, 292, 276, 259, 242, 225, 208, 191,
        174,  156,  139, 122, 105, 87,  70,  52,  35,  17,  0,
    };
    int32_t turned = degrees % 360;
    if (turned < 0)
        turned += 360;
    if (turned > 180)
        turned = 360 - turned;
    if (turned > 90)
        turned = 180 - turned;
    return kCosine[turned];
}

/// Clears and sizes the crisp buffer. The vector grows and is never shrunk.
///
/// @param[in,out] held the buffer
/// @param width pixels
/// @param height pixels
void prepare_crisp(OffscreenBuffer& held, int32_t width, int32_t height) {
    const auto bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3U;
    if (held.crisp.rgb.size() < bytes)
        held.crisp.rgb.resize(bytes);
    std::fill_n(held.crisp.rgb.begin(), bytes, static_cast<uint8_t>(0));
    held.crisp.width = static_cast<uint32_t>(width);
    held.crisp.height = static_cast<uint32_t>(height);
    held.crisp_ready = true;
}

/// Clears and sizes the smooth buffer. The canvas object is not replaced.
///
/// @param[in,out] held the buffer
/// @param width pixels
/// @param height pixels
void prepare_smooth(OffscreenBuffer& held, int width, int height) {
    const auto bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U;
    if (held.smooth.rgba.size() < bytes)
        held.smooth.rgba.resize(bytes);
    std::fill_n(held.smooth.rgba.begin(), bytes, static_cast<uint8_t>(0));
    held.smooth.width = width;
    held.smooth.height = height;
    if (!held.painter)
        held.painter.emplace(held.smooth);
    held.painter->reset_clip();
    held.smooth_ready = true;
}

/// One pixel of the smooth buffer.
struct Sampled {
    uint8_t r{};
    uint8_t g{};
    uint8_t b{};
    uint8_t a{};
};

/// Returns a smooth pixel, clamped into the buffer.
///
/// @param source the buffer
/// @param column the column
/// @param row the row
/// @return the pixel
Sampled smooth_at(const paint::Canvas& source, int column, int row) noexcept {
    if (source.width <= 0 || source.height <= 0)
        return {};
    if (column < 0)
        column = 0;
    if (row < 0)
        row = 0;
    if (column >= source.width)
        column = source.width - 1;
    if (row >= source.height)
        row = source.height - 1;
    const auto index = (static_cast<std::size_t>(row) * static_cast<std::size_t>(source.width) +
                        static_cast<std::size_t>(column)) *
                       4U;
    return {
        source.rgba[index], source.rgba[index + 1], source.rgba[index + 2], source.rgba[index + 3]
    };
}

/// Mixes two values by a fraction in thousandths.
///
/// @param from the value at 0
/// @param to the value at 1000
/// @param fraction the fraction, 0 to 1000
/// @return the mix
int32_t mix_thousandths(int32_t from, int32_t to, int32_t fraction) noexcept {
    return (from * (1000 - fraction) + to * fraction) / 1000;
}

/// Returns a crisp pixel, clamped into the buffer. Every one is covered.
///
/// @param source the buffer, at least a pixel across and down
/// @param column the column
/// @param row the row
/// @return the pixel
Sampled crisp_at(const renderer::Surface& source, int column, int row) noexcept {
    const int last_column = static_cast<int>(source.width) - 1;
    const int last_row = static_cast<int>(source.height) - 1;
    const auto index = (static_cast<std::size_t>(std::clamp(row, 0, last_row)) * source.width +
                        static_cast<std::size_t>(std::clamp(column, 0, last_column))) *
                       3U;
    return {source.rgb[index], source.rgb[index + 1], source.rgb[index + 2], 255};
}

/// Where a sample lies along one side of a buffer.
struct FilterAxis {
    int index{};    ///< the pixel at or before the sample
    int fraction{}; ///< how far it lies towards the next pixel, in thousandths
};

/// Returns where a sample lies along one side of the smooth buffer.
///
/// The sample runs from 0 at the first destination pixel to 1000 at the
/// last. Its position is that fraction times the side's pixels, so it
/// starts on the first source pixel and reaches one past the last pixel at
/// the far edge. The last sample clamps to the last pixel.
///
/// @param thousandths thousandths along the side
/// @param limit the side's pixels
/// @return the pixel at or before the sample and the fraction past it
FilterAxis filter_axis(int32_t thousandths, int limit) noexcept {
    // No half-pixel bias: a sample on the boundary between two source pixels
    // has to mix them. A centre adjustment lands a same-size copy inside one
    // pixel and the smooth form stays unfiltered.
    const int64_t position = static_cast<int64_t>(thousandths) * limit;
    if (limit <= 1 || position <= 0)
        return {};
    const int64_t last = static_cast<int64_t>(limit - 1) * 1000;
    if (position >= last)
        return {limit - 1, 0};
    return {static_cast<int>(position / 1000), static_cast<int>(position % 1000)};
}

/// Returns where a crisp sample lies along one side of its buffer: the first
/// destination pixel on the first source pixel and the last on the last, so
/// a copy of the same size takes each pixel as it is.
///
/// @param at the destination pixel along the side, from 0
/// @param count the destination side's pixels
/// @param limit the buffer side's pixels
/// @return the pixel at or before the sample and the fraction past it
FilterAxis crisp_axis(int32_t at, int32_t count, int32_t limit) noexcept {
    if (count <= 1 || limit <= 1)
        return {};
    const int64_t position = static_cast<int64_t>(at) * (limit - 1) * 1000 / (count - 1);
    return {static_cast<int>(position / 1000), static_cast<int>(position % 1000)};
}

/// Returns the pixel nearest a crisp sample.
///
/// @param axis where the sample lies (crisp_axis)
/// @return the pixel, from 0
int nearest_pixel(FilterAxis axis) noexcept {
    return axis.index + (axis.fraction >= 500 ? 1 : 0);
}

/// Samples a buffer by blending the source pixels around the sample: a
/// position between two pixels mixes them by the distance.
///
/// @param pixel_at returns the buffer's pixel at a column and a row, clamped
/// @param across where the sample lies across
/// @param down where it lies down
/// @return the sampled pixel
template <typename PixelAt>
Sampled sample_filtered(const PixelAt& pixel_at, FilterAxis across, FilterAxis down) noexcept {
    const Sampled top_left = pixel_at(across.index, down.index);
    const Sampled top_right = pixel_at(across.index + 1, down.index);
    const Sampled bottom_left = pixel_at(across.index, down.index + 1);
    const Sampled bottom_right = pixel_at(across.index + 1, down.index + 1);
    const auto channel = [&](uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
        return static_cast<uint8_t>(mix_thousandths(
            mix_thousandths(a, b, across.fraction),
            mix_thousandths(c, d, across.fraction),
            down.fraction
        ));
    };
    return {
        channel(top_left.r, top_right.r, bottom_left.r, bottom_right.r),
        channel(top_left.g, top_right.g, bottom_left.g, bottom_right.g),
        channel(top_left.b, top_right.b, bottom_left.b, bottom_right.b),
        channel(top_left.a, top_right.a, bottom_left.a, bottom_right.a),
    };
}

/// Blends a colour over one crisp pixel by a share in 256ths.
///
/// @param pixel the pixel's three bytes
/// @param red the colour's red
/// @param green the colour's green
/// @param blue the colour's blue
/// @param share the colour's share, 0 to 256
void blend_crisp(uint8_t* pixel, uint8_t red, uint8_t green, uint8_t blue, int32_t share) noexcept {
    if (share >= 256) {
        pixel[0] = red;
        pixel[1] = green;
        pixel[2] = blue;
        return;
    }
    if (share <= 0)
        return;
    const int32_t keep = 256 - share;
    const uint8_t channels[3] = {red, green, blue};
    for (int channel = 0; channel < 3; ++channel)
        pixel[channel] = static_cast<uint8_t>(
            (static_cast<int32_t>(pixel[channel]) * keep +
             static_cast<int32_t>(channels[channel]) * share + 128) /
            256
        );
}

/// The opacity as a share in 256ths.
///
/// @param opacity the opacity, 0 to 1
/// @return the share
int32_t share_of(float opacity) noexcept {
    const float clamped = std::clamp(opacity, 0.F, 1.F);
    return static_cast<int32_t>(std::lround(static_cast<double>(clamped) * 256.0));
}

/// One column of a trapezoid: where it samples the buffer across, and its
/// rows.
struct WarpColumn {
    bool shown{};        ///< its pixels lie in the clip and on the destination
    int32_t edge{};      ///< its rows
    int32_t top{};       ///< its first row
    FilterAxis sample{}; ///< where it samples the buffer across
};

} // namespace

bool claim_offscreen() noexcept {
    OffscreenBuffer& held = offscreen_buffer();
    if (held.claims != 0)
        return false;
    held.claims = 1;
    return true;
}

void release_offscreen() noexcept {
    OffscreenBuffer& held = offscreen_buffer();
    if (held.claims > 0)
        --held.claims;
}

Canvas begin_offscreen(const Canvas& dest, int32_t width, int32_t height) {
    Canvas off{};
    off.tones = dest.tones;
    if (!can_draw(dest) || width <= 0 || height <= 0 || width > 4096 || height > 4096)
        return off;
    OffscreenBuffer& held = offscreen_buffer();
    if (is_smooth(dest)) {
        const Rect pixels = to_canvas({0, 0, width, height}, dest.smooth.scale_percent);
        if (pixels.width <= 0 || pixels.height <= 0)
            return off;
        prepare_smooth(held, pixels.width, pixels.height);
        off.smooth.painter = &*held.painter;
        off.smooth.fonts = dest.smooth.fonts;
        off.smooth.scale_percent = dest.smooth.scale_percent;
        off.fonts = dest.fonts;
        off.icon = dest.icon;
        return off;
    }
    const int32_t whole = dest.placement.scale;
    if (whole < 1 || dest.surface == nullptr)
        return off;
    prepare_crisp(held, width * whole, height * whole);
    off.surface = &held.crisp;
    off.placement = {0, 0, whole, {}};
    off.fonts = dest.fonts;
    off.icon = dest.icon;
    return off;
}

void warp_offscreen(
    const Canvas& dest,
    int32_t source_width,
    int32_t source_height,
    const Rect& place,
    Perspective how
) {
    if (source_width <= 0 || source_height <= 0 || place.width <= 0 || place.height <= 0)
        return;
    const int32_t share = share_of(how.opacity);
    if (share <= 0)
        return;
    const bool filtered = is_smooth(dest);
    // The game's fonts keep whole pixels. Smooth letters would lose strokes.
    const bool blended = modern_canvas(dest);
    int32_t pixel_width = 0;
    int32_t pixel_height = 0;
    int32_t origin_x = 0;
    int32_t origin_y = 0;
    if (filtered) {
        if (dest.smooth.painter == nullptr)
            return;
        const Rect pixels = to_canvas(
            {dest.smooth.origin.x + place.x,
             dest.smooth.origin.y + place.y,
             place.width,
             place.height},
            dest.smooth.scale_percent
        );
        pixel_width = pixels.width;
        pixel_height = pixels.height;
        origin_x = pixels.x;
        origin_y = pixels.y;
    } else {
        const int32_t whole = dest.placement.scale;
        if (whole < 1 || dest.surface == nullptr)
            return;
        pixel_width = place.width * whole;
        pixel_height = place.height * whole;
        origin_x = dest.placement.x + place.x * whole;
        origin_y = dest.placement.y + place.y * whole;
    }
    if (pixel_width <= 0 || pixel_height <= 0)
        return;
    const int32_t cosine = cosine_thousandths(static_cast<int32_t>(std::lround(how.degrees)));
    int32_t short_edge =
        static_cast<int32_t>((static_cast<int64_t>(pixel_height) * cosine + 500) / 1000);
    if (short_edge < 1)
        short_edge = 1;
    if (short_edge > pixel_height)
        short_edge = pixel_height;
    const bool shorten_right = how.degrees >= 0.F;
    const int32_t left_edge = shorten_right ? pixel_height : short_edge;
    const int32_t right_edge = shorten_right ? short_edge : pixel_height;
    const OffscreenBuffer& held = offscreen_buffer();
    const auto source_columns = static_cast<int32_t>(held.crisp.width);
    const auto source_rows = static_cast<int32_t>(held.crisp.height);
    if (filtered ? !held.smooth_ready || held.smooth.width <= 0 || held.smooth.height <= 0
                 : !held.crisp_ready || source_columns <= 0 || source_rows <= 0)
        return;
    // Only what lies in the clip and on the destination is drawn.
    const Rect& point_clip = dest.placement.clip;
    const bool point_clipped = !filtered && point_clip.width > 0 && point_clip.height > 0;
    const std::optional<paint::Box>& pixel_clip = dest.smooth.clip;
    if (filtered && pixel_clip && pixel_clip->empty())
        return;
    paint::Canvas* smooth_dest = filtered ? &dest.smooth.painter->canvas() : nullptr;
    const int32_t dest_width =
        filtered ? smooth_dest->width : static_cast<int32_t>(dest.surface->width);
    const int32_t dest_height =
        filtered ? smooth_dest->height : static_cast<int32_t>(dest.surface->height);
    const auto lies_in = [](int32_t at, int32_t first, int32_t count) {
        return at >= first && at < first + count;
    };
    // Each column's sample across and its rows, worked out once.
    std::vector<WarpColumn> columns(static_cast<std::size_t>(pixel_width));
    for (int32_t column = 0; column < pixel_width; ++column) {
        WarpColumn& at = columns[static_cast<std::size_t>(column)];
        const int32_t dest_x = origin_x + column;
        at.shown = dest_x >= 0 && dest_x < dest_width;
        if (filtered && pixel_clip)
            at.shown = at.shown && lies_in(dest_x, pixel_clip->x, pixel_clip->width);
        if (point_clipped)
            at.shown =
                at.shown &&
                lies_in(place.x + column / dest.placement.scale, point_clip.x, point_clip.width);
        const int32_t across =
            pixel_width <= 1
                ? 0
                : static_cast<int32_t>((static_cast<int64_t>(column) * 1000) / (pixel_width - 1));
        at.edge =
            left_edge +
            static_cast<int32_t>((static_cast<int64_t>(right_edge - left_edge) * across) / 1000);
        at.top = (pixel_height - at.edge) / 2;
        at.sample = filtered ? filter_axis(across, held.smooth.width)
                             : crisp_axis(column, pixel_width, source_columns);
    }
    for (int32_t row = 0; row < pixel_height; ++row) {
        const int32_t dest_y = origin_y + row;
        if (dest_y < 0 || dest_y >= dest_height)
            continue;
        if (filtered && pixel_clip && !lies_in(dest_y, pixel_clip->y, pixel_clip->height))
            continue;
        if (point_clipped &&
            !lies_in(place.y + row / dest.placement.scale, point_clip.y, point_clip.height))
            continue;
        for (int32_t column = 0; column < pixel_width; ++column) {
            const WarpColumn& at = columns[static_cast<std::size_t>(column)];
            if (!at.shown || row < at.top || row >= at.top + at.edge)
                continue;
            const auto dest_index =
                static_cast<std::size_t>(dest_y) * static_cast<std::size_t>(dest_width) +
                static_cast<std::size_t>(origin_x + column);
            if (filtered) {
                const int32_t down =
                    at.edge <= 1 ? 0
                                 : static_cast<int32_t>(
                                       (static_cast<int64_t>(row - at.top) * 1000) / (at.edge - 1)
                                   );
                const Sampled sampled = sample_filtered(
                    [&held](int from_column, int from_row) {
                        return smooth_at(held.smooth, from_column, from_row);
                    },
                    at.sample,
                    filter_axis(down, held.smooth.height)
                );
                if (sampled.a == 0)
                    continue;
                const auto coverage = static_cast<uint32_t>(
                    (static_cast<int64_t>(share) * sampled.a * 255 + 128 * 255) / (256 * 255)
                );
                paint::blend_pixel(
                    smooth_dest->rgba.data() + dest_index * 4U,
                    paint::Rgba{sampled.r, sampled.g, sampled.b, 255},
                    coverage
                );
                continue;
            }
            const FilterAxis down = crisp_axis(row - at.top, at.edge, source_rows);
            const auto crisp = [&held](int from_column, int from_row) {
                return crisp_at(held.crisp, from_column, from_row);
            };
            const Sampled copied = blended ? sample_filtered(crisp, at.sample, down)
                                           : crisp(nearest_pixel(at.sample), nearest_pixel(down));
            blend_crisp(
                dest.surface->rgb.data() + dest_index * 3U, copied.r, copied.g, copied.b, share
            );
        }
    }
}

} // namespace oa::ui::kit
