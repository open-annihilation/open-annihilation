// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The render corpus's rules (render_corpus_rules.hpp): what kind each pixel is,
// what differs between two frames, the limits and the manifest.

#include "render_corpus_rules.hpp"

#include "oa/base/sha256.hpp"
#include "oa/platform/files.hpp"
#include "oa/present/palette_tables.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::render_corpus {

namespace {

namespace wr = oa::present::world_renderer;
using FrameSurface = oa::ui::frontend_renderer::Surface;

/// Window side for luminance SSIM blocks.
constexpr int32_t kSsimWindow = 8;
/// Stride between SSIM windows, overlapping by half a window on each axis.
constexpr int32_t kSsimStride = 4;
/// Luminance dynamic range (8-bit channels) and Wang et al. stabilisers.
constexpr double kSsimC1 = (0.01 * 255.0) * (0.01 * 255.0);
constexpr double kSsimC2 = (0.03 * 255.0) * (0.03 * 255.0);
/// Margin around blended sprites and models in battlefield pixel classification.
constexpr int32_t kMaskMargin = 1;
/// The same around what a model covers: Full 3D draws a few pixels of one two
/// pixels outside the Software outline.
constexpr int32_t kModelMargin = 2;
/// Columns of a manifest row, and what its mesh_share column says.
constexpr std::size_t kManifestColumns = 13;
constexpr std::string_view kShareWithin = "within";
constexpr std::string_view kShareOver = "over";

/// Returns the maximum absolute channel difference between two RGB pixels.
///
/// @param a first frame
/// @param ax column in `a`
/// @param ay row in `a`
/// @param b second frame
/// @param bx column in `b`
/// @param by row in `b`
/// @return largest difference across R, G, B in [0, 255]
[[nodiscard]] int pixel_max_diff(
    const FrameSurface& a, int32_t ax, int32_t ay, const FrameSurface& b, int32_t bx, int32_t by
) noexcept {
    const std::size_t ao =
        (static_cast<std::size_t>(ay) * a.width + static_cast<std::size_t>(ax)) * 3U;
    const std::size_t bo =
        (static_cast<std::size_t>(by) * b.width + static_cast<std::size_t>(bx)) * 3U;
    int best = 0;
    for (std::size_t ch = 0; ch < 3U; ++ch)
        best = std::max(best, std::abs(int{a.rgb[ao + ch]} - int{b.rgb[bo + ch]}));
    return best;
}

/// Returns Rec. 601 luminance in [0, 255] for one RGB pixel.
///
/// @param frame RGB24 surface
/// @param x column
/// @param y row
/// @return luminance
[[nodiscard]] double pixel_luma(const FrameSurface& frame, int32_t x, int32_t y) noexcept {
    const std::size_t at =
        (static_cast<std::size_t>(y) * frame.width + static_cast<std::size_t>(x)) * 3U;
    return 0.299 * static_cast<double>(frame.rgb[at]) +
           0.587 * static_cast<double>(frame.rgb[at + 1U]) +
           0.114 * static_cast<double>(frame.rgb[at + 2U]);
}

/// Sets `bit` across a clipped rectangle inside `field`.
///
/// @param[in,out] mask row-major byte grid of size `field.width * field.height`
/// @param field battlefield dimensions
/// @param left left column in battlefield-local pixels
/// @param top top row in battlefield-local pixels
/// @param width rectangle width in pixels
/// @param height rectangle height in pixels
/// @param margin padding on each side in pixels
/// @param bit bitmask flag to OR into covered cells
void set_rect_bit(
    std::vector<uint8_t>& mask,
    const FrameArea& field,
    int32_t left,
    int32_t top,
    int32_t width,
    int32_t height,
    int32_t margin,
    uint8_t bit
) noexcept {
    const int32_t x0 = std::max<int32_t>(left - margin, 0);
    const int32_t y0 = std::max<int32_t>(top - margin, 0);
    const int32_t x1 = std::min<int32_t>(left + width + margin, field.width);
    const int32_t y1 = std::min<int32_t>(top + height + margin, field.height);
    for (int32_t y = y0; y < y1; ++y) {
        const auto row = static_cast<std::size_t>(y) * static_cast<std::size_t>(field.width);
        for (int32_t x = x0; x < x1; ++x)
            mask[row + static_cast<std::size_t>(x)] |= bit;
    }
}

/// Marks a Bresenham segment's pixels inside `field`.
///
/// @param[in,out] mask row-major byte grid of size `field.width * field.height`
/// @param field battlefield dimensions
/// @param x0 start column in battlefield-local pixels
/// @param y0 start row in battlefield-local pixels
/// @param x1 end column in battlefield-local pixels
/// @param y1 end row in battlefield-local pixels
/// @param bit bitmask flag to OR into covered cells
void set_line_bit(
    std::vector<uint8_t>& mask,
    const FrameArea& field,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    uint8_t bit
) noexcept {
    const int32_t dx = std::abs(x1 - x0);
    const int32_t dy = -std::abs(y1 - y0);
    const int32_t sx = x0 < x1 ? 1 : -1;
    const int32_t sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy;
    int32_t x = x0;
    int32_t y = y0;
    for (;;) {
        set_rect_bit(mask, field, x, y, 1, 1, 0, bit);
        if (x == x1 && y == y1)
            break;
        const int32_t twice = 2 * err;
        if (twice >= dy) {
            err += dy;
            x += sx;
        }
        if (twice <= dx) {
            err += dx;
            y += sy;
        }
    }
}

/// Checks whether any pixel inside the clipped rectangle has a non-zero flag.
///
/// @param grid row-major byte grid of size `field.width * field.height`
/// @param field battlefield dimensions
/// @param left left column in battlefield-local pixels
/// @param top top row in battlefield-local pixels
/// @param width rectangle width
/// @param height rectangle height
/// @return true when any covered cell is non-zero
[[nodiscard]] bool any_set(
    const std::vector<uint8_t>& grid,
    const FrameArea& field,
    int32_t left,
    int32_t top,
    int32_t width,
    int32_t height
) noexcept {
    const int32_t x0 = std::max<int32_t>(left, 0);
    const int32_t y0 = std::max<int32_t>(top, 0);
    const int32_t x1 = std::min<int32_t>(left + width, field.width);
    const int32_t y1 = std::min<int32_t>(top + height, field.height);
    for (int32_t y = y0; y < y1; ++y) {
        const auto row = static_cast<std::size_t>(y) * static_cast<std::size_t>(field.width);
        for (int32_t x = x0; x < x1; ++x)
            if (grid[row + static_cast<std::size_t>(x)] != 0U)
                return true;
    }
    return false;
}

/// Splits a line on horizontal tab characters.
///
/// @param line raw text line without trailing newline
/// @return tab-separated fields
[[nodiscard]] std::vector<std::string> split_tabs(std::string_view line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    for (;;) {
        const std::size_t tab = line.find('\t', start);
        if (tab == std::string_view::npos) {
            fields.emplace_back(line.substr(start));
            break;
        }
        fields.emplace_back(line.substr(start, tab - start));
        start = tab + 1U;
    }
    return fields;
}

/// Parses an unsigned integer from a decimal string, throwing on bad text.
///
/// @param text decimal digits
/// @param what field name for error reporting
/// @return parsed value
[[nodiscard]] uint32_t parse_u32(const std::string& text, std::string_view what) {
    if (text.empty())
        throw std::runtime_error("render corpus manifest: empty " + std::string(what));
    std::size_t end = 0;
    const unsigned long value = std::stoul(text, &end, 10);
    if (end != text.size() || value > std::numeric_limits<uint32_t>::max())
        throw std::runtime_error("render corpus manifest: bad " + std::string(what) + ": " + text);
    return static_cast<uint32_t>(value);
}

} // namespace

std::string frame_sha256_hex(const FrameSurface& frame) {
    const auto digest = oa::base::sha256::digest_of(frame.rgb);
    const auto hex = oa::base::sha256::to_hex(digest);
    return std::string(hex.data(), hex.size());
}

double luminance_ssim(const FrameSurface& a, const FrameSurface& b, const FrameArea& area) {
    if (a.width != b.width || a.height != b.height || a.rgb.size() != b.rgb.size())
        throw std::invalid_argument("render corpus: SSIM frame size mismatch");
    const int32_t x0 = std::max<int32_t>(area.x, 0);
    const int32_t y0 = std::max<int32_t>(area.y, 0);
    const int32_t x1 = std::min<int32_t>(area.x + area.width, static_cast<int32_t>(a.width));
    const int32_t y1 = std::min<int32_t>(area.y + area.height, static_cast<int32_t>(a.height));

    constexpr double kWindowCount = static_cast<double>(kSsimWindow * kSsimWindow);
    constexpr double kVarianceDiv = static_cast<double>(kSsimWindow * kSsimWindow - 1);
    double sum_ssim = 0.0;
    std::size_t windows = 0;
    for (int32_t wy = y0; wy + kSsimWindow <= y1; wy += kSsimStride) {
        for (int32_t wx = x0; wx + kSsimWindow <= x1; wx += kSsimStride) {
            double sum_a = 0.0;
            double sum_b = 0.0;
            for (int32_t dy = 0; dy < kSsimWindow; ++dy) {
                for (int32_t dx = 0; dx < kSsimWindow; ++dx) {
                    sum_a += pixel_luma(a, wx + dx, wy + dy);
                    sum_b += pixel_luma(b, wx + dx, wy + dy);
                }
            }
            const double mu_a = sum_a / kWindowCount;
            const double mu_b = sum_b / kWindowCount;
            double var_a = 0.0;
            double var_b = 0.0;
            double cov_ab = 0.0;
            for (int32_t dy = 0; dy < kSsimWindow; ++dy) {
                for (int32_t dx = 0; dx < kSsimWindow; ++dx) {
                    const double da = pixel_luma(a, wx + dx, wy + dy) - mu_a;
                    const double db = pixel_luma(b, wx + dx, wy + dy) - mu_b;
                    var_a += da * da;
                    var_b += db * db;
                    cov_ab += da * db;
                }
            }
            var_a /= kVarianceDiv;
            var_b /= kVarianceDiv;
            cov_ab /= kVarianceDiv;
            const double num = (2.0 * mu_a * mu_b + kSsimC1) * (2.0 * cov_ab + kSsimC2);
            const double den = (mu_a * mu_a + mu_b * mu_b + kSsimC1) * (var_a + var_b + kSsimC2);
            sum_ssim += num / den;
            ++windows;
        }
    }
    return windows > 0 ? sum_ssim / static_cast<double>(windows) : 1.0;
}

std::vector<uint8_t> mark_models(
    const FrameSurface& bodies, const FrameSurface& with_shadows, const std::array<uint8_t, 3>& key
) {
    if (bodies.width != with_shadows.width || bodies.height != with_shadows.height)
        throw std::invalid_argument("render corpus: model pictures of different sizes");
    const FrameArea area{
        0, 0, static_cast<int32_t>(bodies.width), static_cast<int32_t>(bodies.height)
    };
    std::vector<uint8_t> flags(std::size_t{bodies.width} * bodies.height, kPixelOpaque);
    const auto drawn = [&key](const FrameSurface& picture, std::size_t pixel) {
        return !std::equal(
            key.begin(), key.end(), picture.rgb.begin() + static_cast<std::ptrdiff_t>(pixel * 3U)
        );
    };
    std::size_t pixel = 0;
    for (int32_t y = 0; y < area.height; ++y)
        for (int32_t x = 0; x < area.width; ++x, ++pixel) {
            if (drawn(bodies, pixel))
                set_rect_bit(flags, area, x, y, 1, 1, kModelMargin, kPixelMesh);
            else if (drawn(with_shadows, pixel))
                set_rect_bit(flags, area, x, y, 1, 1, kMaskMargin, kPixelBlend);
        }
    return flags;
}

std::vector<uint8_t> classify_battlefield_pixels(
    const WorldDrawList& draws,
    const wr::FogGrid& fog_grid,
    const FrameArea& field,
    std::span<const uint8_t> models
) {
    if (field.width <= 0 || field.height <= 0)
        throw std::invalid_argument("render corpus: battlefield area must be positive");
    const std::size_t pixels =
        static_cast<std::size_t>(field.width) * static_cast<std::size_t>(field.height);
    if (models.size() != pixels)
        throw std::invalid_argument("render corpus: model bits do not match the battlefield");
    std::vector<uint8_t> flags(models.begin(), models.end());
    std::vector<uint8_t> fogged(pixels, 0U);

    // Fog cells: partial unseen or unmapped masks are edge cells; record all
    // non-clear cells in `fogged` so sprites touching a fog cell are marked.
    const int32_t fog_tile = wr::fog_cell_pixels + 2;
    for (int32_t row = 0; row < fog_grid.height; ++row) {
        for (int32_t col = 0; col < fog_grid.width; ++col) {
            const auto& masks = fog_grid.at(col, row);
            const int32_t fx = fog_grid.offset_x + col * wr::fog_cell_pixels - 1;
            const int32_t fy = fog_grid.offset_z + row * wr::fog_cell_pixels - 1;
            if (masks.unseen != 0U || masks.unmapped != 0U)
                set_rect_bit(fogged, field, fx, fy, fog_tile, fog_tile, 0, 1U);
            const bool unseen_edge = masks.unseen != 0U && masks.unseen != wr::fog_mask_full;
            const bool unmapped_edge = masks.unmapped != 0U && masks.unmapped != wr::fog_mask_full;
            if (unseen_edge || unmapped_edge)
                set_rect_bit(flags, field, fx, fy, fog_tile, fog_tile, 0, kPixelBlend);
        }
    }

    for (const auto& draw : draws.draws) {
        switch (draw.kind) {
        case WorldDrawKind::sprite:
        case WorldDrawKind::blended_sprite:
        case WorldDrawKind::lit_sprite: {
            const auto& sprite = draws.sprites[draw.index];
            if (sprite.frame == nullptr)
                break;
            const SceneRect rect = sprite_scene_rect(sprite, 1.0F);
            const int32_t left = static_cast<int32_t>(rect.left);
            const int32_t top = static_cast<int32_t>(rect.top);
            const int32_t w = std::max<int32_t>(1, static_cast<int32_t>(rect.right - rect.left));
            const int32_t h = std::max<int32_t>(1, static_cast<int32_t>(rect.bottom - rect.top));
            const bool effect_styled =
                sprite.soft_effect || sprite.effect_scale != 1.0F || sprite.effect_opacity != 1.0F;
            const bool fog_cut = any_set(
                fogged,
                field,
                left - kMaskMargin,
                top - kMaskMargin,
                w + 2 * kMaskMargin,
                h + 2 * kMaskMargin
            );
            if (draw.kind == WorldDrawKind::sprite && !sprite.shadow && !effect_styled && !fog_cut)
                break;
            set_rect_bit(flags, field, left, top, w, h, kMaskMargin, kPixelBlend);
            break;
        }
        case WorldDrawKind::lens: {
            const auto& centre = draws.lenses[draw.index];
            set_rect_bit(
                flags,
                field,
                centre.x - projectile_lens_side / 2,
                centre.y - projectile_lens_side / 2,
                projectile_lens_side,
                projectile_lens_side,
                kMaskMargin,
                kPixelMesh
            );
            break;
        }
        case WorldDrawKind::line:
        case WorldDrawKind::selection_line: {
            const auto& line = draws.lines[draw.index];
            set_line_bit(flags, field, line.x0, line.y0, line.x1, line.y1, kPixelLine);
            break;
        }
        // mark_models marked what the models cover.
        case WorldDrawKind::model:
        case WorldDrawKind::projectile:
        case WorldDrawKind::debris:
        case WorldDrawKind::fragment:
        case WorldDrawKind::pixel_square:
        case WorldDrawKind::commit:
        case WorldDrawKind::commit_always:
        case WorldDrawKind::ring:
        case WorldDrawKind::bolt:
        case WorldDrawKind::beam:
        case WorldDrawKind::model_shadow:
            break;
        }
    }
    return flags;
}

/// Pre-sorted brightness index of a 256-entry palette for exact nearest-colour
/// lookup matching TA's alpha_table and shadow_table construction.
struct SortedPalette {
    oa::Palette palette{};
    int32_t brightness[OA_PALETTE_COLORS]{};
    uint8_t order[OA_PALETTE_COLORS]{};

    explicit SortedPalette(const oa::PaletteBytes& bytes) noexcept
        : palette(oa::present::palette_from_bytes(bytes)) {
        oa::present::sort_palette_by_brightness(palette, brightness, order);
    }
};

/// Checks whether `sw_rgb` equals TA's nearest palette colour
/// (`oa::present::find_nearest_sorted_color`, using the exact brightness window
/// of `build_alpha_table`) for at least one RGB colour within `tolerance`
/// levels per channel of `full_rgb`.
///
/// @param sw_rgb Software RGB pixel (a palette colour)
/// @param full_rgb Full 3D RGB pixel
/// @param sorted pre-sorted 256-entry palette
/// @param tolerance per-channel tolerance around `full_rgb`
/// @return true when `sw_rgb` matches `full_rgb` within `tolerance` directly
///     or through TA's 8-bit palette quantization
[[nodiscard]] bool palette_blend_matches(
    const uint8_t* sw_rgb, const uint8_t* full_rgb, const SortedPalette& sorted, int tolerance
) noexcept {
    const auto matches_at = [&](int r, int g, int b) noexcept {
        const uint8_t idx = oa::present::find_nearest_sorted_color(
            sorted.palette,
            sorted.brightness,
            sorted.order,
            static_cast<uint8_t>(std::clamp(r, 0, 255)),
            static_cast<uint8_t>(std::clamp(g, 0, 255)),
            static_cast<uint8_t>(std::clamp(b, 0, 255))
        );
        const auto& e = sorted.palette.entries[idx];
        return e.r == sw_rgb[0] && e.g == sw_rgb[1] && e.b == sw_rgb[2];
    };
    if (matches_at(full_rgb[0], full_rgb[1], full_rgb[2]))
        return true;
    for (int dr = -tolerance; dr <= tolerance; ++dr)
        for (int dg = -tolerance; dg <= tolerance; ++dg)
            for (int db = -tolerance; db <= tolerance; ++db)
                if (matches_at(int{full_rgb[0]} + dr, int{full_rgb[1]} + dg, int{full_rgb[2]} + db))
                    return true;
    return false;
}

FrameComparison compare_corpus_frames(
    const FrameSurface& software,
    const FrameSurface& full,
    const FrameArea& field,
    int32_t camera_x,
    int32_t camera_z,
    std::span<const uint8_t> pixel_flags,
    const oa::PaletteBytes& palette,
    std::span<const std::array<uint8_t, 3>> line_colours,
    int max_channel_diff
) {
    if (software.width != full.width || software.height != full.height ||
        software.rgb.size() != full.rgb.size())
        throw std::invalid_argument("render corpus: compared frames have different sizes");
    if (field.width <= 0 || field.height <= 0 || field.x < 0 || field.y < 0 ||
        static_cast<uint32_t>(field.x + field.width) > software.width ||
        static_cast<uint32_t>(field.y + field.height) > software.height)
        throw std::invalid_argument("render corpus: battlefield area lies outside frame");
    const std::size_t expected_flags =
        static_cast<std::size_t>(field.width) * static_cast<std::size_t>(field.height);
    if (pixel_flags.size() != expected_flags)
        throw std::invalid_argument("render corpus: pixel_flags size does not match battlefield");

    FrameComparison out;
    out.max_channel_diff = max_channel_diff;
    out.battlefield_pixels = expected_flags;
    const SortedPalette sorted_palette(palette);

    const auto matches_line_colour =
        [&](const FrameSurface& surface, int32_t fx, int32_t fy) noexcept {
            const std::size_t off =
                (static_cast<std::size_t>(fy) * surface.width + static_cast<std::size_t>(fx)) * 3U;
            for (const auto& colour : line_colours) {
                const int dr = std::abs(int{surface.rgb[off]} - int{colour[0]});
                const int dg = std::abs(int{surface.rgb[off + 1U]} - int{colour[1]});
                const int db = std::abs(int{surface.rgb[off + 2U]} - int{colour[2]});
                if (std::max({dr, dg, db}) <= kMaxChannelDiff)
                    return true;
            }
            return false;
        };

    const auto beside_line = [&](int32_t bx, int32_t by) noexcept {
        for (int32_t ny = std::max(by - kCoverRadius, 0);
             ny <= std::min(by + kCoverRadius, field.height - 1);
             ++ny)
            for (int32_t nx = std::max(bx - kCoverRadius, 0);
                 nx <= std::min(bx + kCoverRadius, field.width - 1);
                 ++nx)
                if ((pixel_flags
                         [static_cast<std::size_t>(ny) * static_cast<std::size_t>(field.width) +
                          static_cast<std::size_t>(nx)] &
                     kPixelLine) != 0U)
                    return true;
        return false;
    };

    const auto covered_within_radius = [&](const FrameSurface& source,
                                           const FrameSurface& target,
                                           int32_t fx,
                                           int32_t fy) noexcept {
        const int32_t nx0 = std::max<int32_t>(fx - kCoverRadius, field.x);
        const int32_t ny0 = std::max<int32_t>(fy - kCoverRadius, field.y);
        const int32_t nx1 = std::min<int32_t>(fx + kCoverRadius, field.x + field.width - 1);
        const int32_t ny1 = std::min<int32_t>(fy + kCoverRadius, field.y + field.height - 1);
        for (int32_t ny = ny0; ny <= ny1; ++ny)
            for (int32_t nx = nx0; nx <= nx1; ++nx)
                if (pixel_max_diff(source, fx, fy, target, nx, ny) <= kMaxChannelDiff)
                    return true;
        return false;
    };

    for (int32_t by = 0; by < field.height; ++by) {
        const int32_t fy = field.y + by;
        const int32_t map_z = camera_z + by;
        const int32_t z_mod = map_z & (kTerrainTileEdge - 1);
        const bool z_seam = z_mod == 0 || z_mod == kTerrainTileEdge - 1;
        const auto row_offset =
            static_cast<std::size_t>(by) * static_cast<std::size_t>(field.width);
        for (int32_t bx = 0; bx < field.width; ++bx) {
            const int32_t fx = field.x + bx;
            const uint8_t kind = pixel_flags[row_offset + static_cast<std::size_t>(bx)];
            const int diff = pixel_max_diff(software, fx, fy, full, fx, fy);
            const bool over = diff > max_channel_diff;
            const int32_t x_mod = (camera_x + bx) & (kTerrainTileEdge - 1);
            const bool on_seam = z_seam || x_mod == 0 || x_mod == kTerrainTileEdge - 1;
            const bool on_mesh = (kind & kPixelMesh) != 0U;
            // A pixel on or beside a line belongs to it where either frame
            // shows the line's colour: Full 3D draws a slanted line a pixel
            // wider. Any other pixel there is held to what it shows instead.
            const bool near_line = over && beside_line(bx, by);
            const bool sw_is_line = near_line && matches_line_colour(software, fx, fy);
            const bool full_is_line = near_line && matches_line_colour(full, fx, fy);
            if (sw_is_line || full_is_line) {
                ++out.line_over;
                if (sw_is_line && !covered_within_radius(software, full, fx, fy))
                    ++out.line_uncovered;
            } else if (on_mesh) {
                ++out.mesh_pixels;
                out.mesh_max_diff = std::max(out.mesh_max_diff, diff);
                if (!over)
                    continue;
                ++out.mesh_over;
                if (on_seam)
                    ++out.mesh_seam_over;
                if (!covered_within_radius(software, full, fx, fy) ||
                    !covered_within_radius(full, software, fx, fy))
                    ++out.mesh_over_outside_one_px;
            } else if ((kind & kPixelBlend) != 0U) {
                ++out.blend_pixels;
                out.blend_max_diff = std::max(out.blend_max_diff, diff);
                if (!over)
                    continue;
                ++out.blend_over;
                const std::size_t off =
                    (static_cast<std::size_t>(fy) * software.width + static_cast<std::size_t>(fx)) *
                    3U;
                if (!palette_blend_matches(
                        &software.rgb[off], &full.rgb[off], sorted_palette, max_channel_diff
                    ))
                    ++out.blend_unmatched;
            } else {
                ++out.opaque_pixels;
                out.opaque_max_diff = std::max(out.opaque_max_diff, diff);
                if (on_seam)
                    ++out.seam_pixels;
                if (diff == 0)
                    continue;
                ++out.opaque_mismatches;
                if (on_seam)
                    ++out.seam_mismatches;
            }
        }
    }

    out.battlefield_ssim = luminance_ssim(software, full, field);
    out.whole_frame_ssim = luminance_ssim(
        software,
        full,
        FrameArea{0, 0, static_cast<int32_t>(software.width), static_cast<int32_t>(software.height)}
    );
    return out;
}

std::vector<std::string>
check_limits(const FrameComparison& comparison, const SceneCeilings& ceilings) {
    std::vector<std::string> failures;
    const std::string over = " over " + std::to_string(comparison.max_channel_diff) + " levels";
    const auto hold = [&failures](std::size_t count, std::size_t most, std::string_view what) {
        if (count > most)
            failures.push_back(
                std::string(what) + ": " + std::to_string(count) + " pixels, at most " +
                std::to_string(most)
            );
    };
    hold(comparison.opaque_mismatches, 0, "terrain and opaque sprites that differ");
    hold(comparison.seam_mismatches, 0, "terrain and opaque sprites that differ on a tile seam");
    hold(comparison.line_uncovered, 0, "lines not covered within a pixel");
    hold(comparison.line_over, ceilings.line_over, "lines" + over);
    hold(comparison.mesh_over, ceilings.mesh_over, "meshes" + over);
    hold(comparison.mesh_seam_over, ceilings.mesh_seam_over, "meshes" + over + " on a tile seam");
    hold(comparison.blend_over, ceilings.blend_over, "blends" + over);
    hold(
        comparison.blend_unmatched,
        ceilings.blend_unmatched,
        "blends" + over + " and not the palette's nearest colour"
    );
    const auto fixed = [](double value, int digits) {
        std::ostringstream text;
        text << std::fixed << std::setprecision(digits) << value;
        return text.str();
    };
    if (!ceilings.mesh_share_over && comparison.mesh_share() > kMaxMeshBattlefieldShare)
        failures.push_back(
            "meshes" + over + ": " + fixed(comparison.mesh_share() * 100.0, 4) +
            "% of the battlefield, at most " + fixed(kMaxMeshBattlefieldShare * 100.0, 4) + "%"
        );
    const auto hold_ssim = [&](double ssim, std::string_view what) {
        if (ssim < kMinLuminanceSsim)
            failures.push_back(
                std::string(what) + " luminance SSIM: " + fixed(ssim, 6) + ", at least " +
                fixed(kMinLuminanceSsim, 6)
            );
    };
    hold_ssim(comparison.battlefield_ssim, "battlefield");
    hold_ssim(comparison.whole_frame_ssim, "whole-frame");
    return failures;
}

std::string manifest_row(const PinnedScene& row) {
    std::ostringstream text;
    text << row.scene << '\t' << row.width << '\t' << row.height << '\t' << row.tick << '\t'
         << row.world_hash << '\t' << row.software_sha256 << '\t' << row.full_software_sha256
         << '\t' << row.ceilings.mesh_over << '\t'
         << (row.ceilings.mesh_share_over ? kShareOver : kShareWithin) << '\t'
         << row.ceilings.mesh_seam_over << '\t' << row.ceilings.blend_over << '\t'
         << row.ceilings.blend_unmatched << '\t' << row.ceilings.line_over;
    return text.str();
}

std::vector<PinnedScene> load_pinned_scenes(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input)
        throw std::runtime_error(
            "render corpus manifest: cannot open " + oa::platform::path_to_utf8(path)
        );
    std::vector<PinnedScene> rows;
    std::string line;
    std::size_t line_no = 0;
    while (std::getline(input, line)) {
        ++line_no;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        const auto fields = split_tabs(line);
        if (fields.size() != kManifestColumns)
            throw std::runtime_error(
                "render corpus manifest: line " + std::to_string(line_no) + " has " +
                std::to_string(fields.size()) + " columns (expected " +
                std::to_string(kManifestColumns) + ")"
            );
        if (fields[0] == "scene")
            continue;
        PinnedScene row;
        row.scene = fields[0];
        row.width = static_cast<int32_t>(parse_u32(fields[1], "width"));
        row.height = static_cast<int32_t>(parse_u32(fields[2], "height"));
        row.tick = parse_u32(fields[3], "tick");
        row.world_hash = fields[4];
        row.software_sha256 = fields[5];
        row.full_software_sha256 = fields[6];
        row.ceilings.mesh_over = parse_u32(fields[7], "mesh_over");
        row.ceilings.mesh_share_over = fields[8] == kShareOver;
        if (!row.ceilings.mesh_share_over && fields[8] != kShareWithin)
            throw std::runtime_error("render corpus manifest: bad mesh_share: " + fields[8]);
        row.ceilings.mesh_seam_over = parse_u32(fields[9], "mesh_seam_over");
        row.ceilings.blend_over = parse_u32(fields[10], "blend_over");
        row.ceilings.blend_unmatched = parse_u32(fields[11], "blend_unmatched");
        row.ceilings.line_over = parse_u32(fields[12], "line_over");
        rows.push_back(std::move(row));
    }
    return rows;
}

} // namespace oa::app::render_corpus
