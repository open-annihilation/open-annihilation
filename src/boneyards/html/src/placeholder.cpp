// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The animated midpoint-displacement pattern drawn in place of a picture that
// has no pixels. The pattern is the same on the 8-bit and the 16-bit page; a
// pen per page says how a colour is written and how the box is cleared.

#include <algorithm>
#include <cstddef>
#include <vector>

#include "internal.hpp"

namespace oa::boneyards::html {

using namespace detail;

namespace {

constexpr uint32_t k_random_modulus = 0x7fffffff;
constexpr uint32_t k_random_multiplier = 16807;
constexpr double k_random_scale = 4.656612875245797e-10; // 2^-31
constexpr double k_phase_step = 0.00390625;              // 1/256
constexpr float k_displacement = 0.005f;
constexpr int32_t k_ramp_steps = 255;
// Placeholder colour ramp: grey-blue from (32,32,32) to (64,64,255).
constexpr float k_ramp_red_green_span = -32.0f;
constexpr float k_ramp_blue_span = -223.0f;
constexpr int32_t k_ramp_base = 32;

/// Converts a floating-point value to an integer by truncation towards zero.
///
/// @param value value to convert
/// @return the truncated value
int32_t truncate(double value) {
    return static_cast<int32_t>(value);
}

/// Returns the ramp position of a height-field value: the value plus the
/// shimmer phase, folded into a triangle wave.
///
/// @param phase shimmer phase, 0-1
/// @param value height-field value, 0-1
/// @return the position, 0-1
double ramp_position(float phase, float value) {
    double t = static_cast<double>(phase) + static_cast<double>(value);
    if (t > 1.0)
        t -= 1.0;
    if (t > 0.5)
        t = 1.0 - t;
    return t + t;
}

/// A ramp colour; its red and green are equal.
struct RampColor {
    uint8_t red_green{};
    uint8_t blue{};
};

/// Returns the ramp colour at a position, between (32, 32, 32) and
/// (64, 64, 255).
///
/// @param position ramp position, 0-1
/// @return the colour
RampColor ramp_color(double position) {
    return RampColor{
        static_cast<uint8_t>(k_ramp_base - truncate(position * k_ramp_red_green_span)),
        static_cast<uint8_t>(k_ramp_base - truncate(position * k_ramp_blue_span))
    };
}

/// Draws the pattern on the 8-bit page in the palette's nearest ramp colours,
/// which are kept per ramp step.
struct IndexPen {
    Canvas& canvas;
    Shimmer& shimmer;
    const Palette& palette;

    void plot(int32_t x, int32_t y, float value) const {
        const double position = ramp_position(shimmer.phase, value);
        uint8_t& index =
            shimmer.ramp[static_cast<std::size_t>(truncate(position * k_ramp_steps) & 0xff)];
        if (index == 0) {
            const RampColor color = ramp_color(position);
            index = ramp_palette_index(palette, color.red_green, color.red_green, color.blue);
        }
        if (uint8_t* pixel = canvas_pixel(canvas, x, y))
            *pixel = index;
    }

    void clear_row(int32_t x, int32_t y, int32_t width) const {
        canvas_fill_rect(canvas, x, y, x + width, y + 1, 0);
    }
};

/// Draws the pattern on the 16-bit page in the ramp's own colours.
struct Rgb555Pen {
    PixelSurface& surface;
    float phase{};

    void plot(int32_t x, int32_t y, float value) const {
        const RampColor color = ramp_color(ramp_position(phase, value));
        if (uint16_t* pixel = html_dib_pixel_address(surface, x, y))
            *pixel = pack_rgb555(color.red_green, color.red_green, color.blue);
    }

    /// @quirk Kingdoms clears as many bytes as the box has pixels, so only
    ///     the left half of each row turns black.
    void clear_row(int32_t x, int32_t y, int32_t width) const {
        uint16_t* row = surface_row_16(surface, y);
        if (row == nullptr)
            return;
        constexpr int32_t k_pixel_bytes = 2;
        const int32_t first = std::max(x * k_pixel_bytes, 0);
        const int32_t end =
            std::min(x * k_pixel_bytes + width, html_even_pixel_pitch(surface) * k_pixel_bytes);
        auto* bytes = reinterpret_cast<uint8_t*>(row);
        for (int32_t i = first; i < end; ++i)
            bytes[i] = 0;
    }
};

/// Height field behind the pattern: a row pointer per page row from the
/// origin down.
struct HeightField {
    float* const* rows{};
    int32_t origin_x{};
    int32_t origin_y{};

    float& at(int32_t x, int32_t y) const { return rows[y - origin_y][x - origin_x]; }
};

/// Returns the mean of two samples plus a random offset scaled by the side
/// length, clamped to 0-1.
///
/// @param a sample at one end of the side
/// @param b sample at the other end
/// @param random generator value that sets the offset
/// @param span side length in pixels
/// @return the new sample
float displaced(float a, float b, uint32_t random, int32_t span) {
    const double length = span;
    const double offset =
        static_cast<double>(random) * static_cast<double>(k_displacement) * length * k_random_scale;
    const double value = (offset + (static_cast<double>(a) + static_cast<double>(b)) * 0.5) -
                         static_cast<double>(k_displacement) * length * 0.5;
    return std::clamp(static_cast<float>(value), 0.0f, 1.0f);
}

/// Sets and draws the point between two others, unless it is already set.
///
/// @param pen page to draw on
/// @param field height field holding the points
/// @param[in,out] seed shimmer_random state, advanced when the point is set
/// @param x point's column
/// @param y point's row
/// @param ax first neighbour's column
/// @param ay first neighbour's row
/// @param bx second neighbour's column
/// @param by second neighbour's row
/// @param span distance between the neighbours in pixels
template <typename Pen>
void subdivide_point(
    const Pen& pen,
    const HeightField& field,
    uint32_t* seed,
    int32_t x,
    int32_t y,
    int32_t ax,
    int32_t ay,
    int32_t bx,
    int32_t by,
    int32_t span
) {
    float& cell = field.at(x, y);
    if (cell != 0.0f)
        return;
    const uint32_t random = shimmer_random(seed);
    cell = displaced(field.at(ax, ay), field.at(bx, by), random, span);
    pen.plot(x, y, cell);
}

/// Fills a rectangle of the placeholder by midpoint displacement, splitting
/// the longer side first.
///
/// Each new point is the mean of its two neighbours plus a random offset
/// scaled by the side length, clamped to 0-1, and is drawn in its ramp
/// colour; points already set are kept.
///
/// @param pen page to draw on
/// @param field height field covering the rectangle
/// @param[in,out] seed shimmer_random state
/// @param left left column
/// @param top top row
/// @param right right column (inclusive)
/// @param bottom bottom row (inclusive)
template <typename Pen>
void subdivide(
    const Pen& pen,
    const HeightField& field,
    uint32_t* seed,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom
) {
    for (;;) {
        if (right <= left)
            return;
        const int32_t mid_y = (bottom + top) >> 1;
        const int32_t mid_x = (left + right) >> 1;
        if (bottom <= top)
            return;
        const int32_t height = bottom - top;
        const int32_t width = right - left;
        int32_t remaining;
        if (height < width) {
            subdivide_point(pen, field, seed, mid_x, top, left, top, right, top, width);
            subdivide_point(pen, field, seed, mid_x, bottom, left, bottom, right, bottom, width);
            if (mid_x - left > 1 || height > 1)
                subdivide(pen, field, seed, left, top, mid_x, bottom);
            left = mid_x;
            if (right - mid_x > 1)
                continue;
            remaining = height;
        } else {
            subdivide_point(pen, field, seed, left, mid_y, left, top, left, bottom, height);
            subdivide_point(pen, field, seed, right, mid_y, right, top, right, bottom, height);
            if (width > 1 || mid_y - top > 1)
                subdivide(pen, field, seed, left, top, right, mid_y);
            top = mid_y;
            if (width > 1)
                continue;
            remaining = bottom - mid_y;
        }
        if (remaining < 2)
            return;
    }
}

/// Moves the shimmer on by one frame.
///
/// @param[in,out] shimmer state shared by every placeholder
void advance_shimmer(Shimmer& shimmer) {
    shimmer.frame = (shimmer.frame + 1) & 0xffu;
    shimmer.phase = static_cast<float>(static_cast<double>(shimmer.frame) * k_phase_step);
}

/// A box whose corners are drawn and whose inside is still to be filled.
struct Pattern {
    uint32_t seed{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    std::vector<float> cells;
    std::vector<float*> rows;
};

/// Clears the box of a picture whose bottom row is `y`, draws the pattern's
/// corners and returns an empty height field for the rest.
///
/// The generator is seeded from the box, so a box keeps its pattern while the
/// shimmer phase moves its colours. The box's rows are cleared from `y` up;
/// the pattern covers the rows from `y - height` to `y - 1`.
///
/// @param pen page to draw on
/// @param x left column
/// @param y the picture's bottom row
/// @param width box width in pixels, -1 when unknown
/// @param height box height in pixels, -1 when unknown
/// @return the pattern to fill
template <typename Pen>
Pattern start_pattern(const Pen& pen, int32_t x, int32_t y, int32_t width, int32_t height) {
    const auto ux = static_cast<uint32_t>(x);
    const auto uy = static_cast<uint32_t>(y);
    const auto uw = static_cast<uint32_t>(width);
    const auto uh = static_cast<uint32_t>(height);
    Pattern pattern{};
    pattern.seed = (ux + (uy + (uw + uh * 2u) * 2u) * 2u) % k_random_modulus;
    pattern.left = x;
    pattern.top = y - height;
    pattern.right = x + width - 1;
    pattern.bottom = y - 1;
    float corner[4];
    for (float& value : corner)
        value =
            static_cast<float>(static_cast<double>(shimmer_random(&pattern.seed)) * k_random_scale);
    for (int32_t row = 0; row < height; ++row)
        pen.clear_row(x, y - row, width);
    pen.plot(pattern.left, pattern.top, corner[0]);
    pen.plot(pattern.right, pattern.top, corner[1]);
    pen.plot(pattern.left, pattern.bottom, corner[2]);
    pen.plot(pattern.right, pattern.bottom, corner[3]);
    const auto columns = static_cast<std::size_t>(std::max(width, 0)) + 1;
    pattern.rows.resize(static_cast<std::size_t>(std::max(height, 0)) + 1);
    pattern.cells.assign(pattern.rows.size() * columns, 0.0f);
    for (std::size_t row = 0; row < pattern.rows.size(); ++row)
        pattern.rows[row] = pattern.cells.data() + row * columns;
    return pattern;
}

} // namespace

namespace detail {

void draw_placeholder(Document& doc, int32_t x, int32_t y, int32_t width, int32_t height) {
    advance_shimmer(doc.shimmer);
    if (y - height >= doc.canvas.surface.height)
        return; // below the page
    const IndexPen pen{doc.canvas, doc.shimmer, doc.env.palette};
    Pattern box = start_pattern(pen, x, y, width, height);
    const HeightField field{box.rows.data(), box.left, box.top};
    subdivide(pen, field, &box.seed, box.left, box.top, box.right, box.bottom);
}

void draw_placeholder_16(
    PixelSurface& surface, Shimmer& shimmer, int32_t x, int32_t y, int32_t width, int32_t height
) {
    advance_shimmer(shimmer);
    if (surface.height > 0 && y - height >= surface.height)
        return; // below the page
    Pattern box = start_pattern(Rgb555Pen{surface, shimmer.phase}, x, y, width, height);
    html_subdivide_image_placeholder(
        surface,
        box.rows.data(),
        &box.seed,
        shimmer.phase,
        box.left,
        box.top,
        box.left,
        box.top,
        box.right,
        box.bottom
    );
}

} // namespace detail

uint32_t shimmer_random(uint32_t* seed) {
    const uint32_t low = (*seed & 0xffffu) * k_random_multiplier;
    uint32_t high = (*seed >> 16) * k_random_multiplier + (low >> 16);
    high = ((high & 0x7fffu) << 16) + (high >> 15) + (low & 0xffffu);
    *seed = high;
    if (high > k_random_modulus - 1)
        *seed = high + 0x80000001u;
    return *seed;
}

void html_subdivide_image_placeholder(
    PixelSurface& surface,
    float* const* rows,
    uint32_t* seed,
    float phase,
    int32_t origin_x,
    int32_t origin_y,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom
) noexcept {
    const HeightField field{rows, origin_x, origin_y};
    subdivide(Rgb555Pen{surface, phase}, field, seed, left, top, right, bottom);
}

} // namespace oa::boneyards::html
