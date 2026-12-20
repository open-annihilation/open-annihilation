// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Textured quad projection and span sampling for 3DO primitives.
#include "oa/present/model/mesh_raster.hpp"

#include "oa/present/display.hpp"
#include "oa/present/drawing/span_sample.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/surface.hpp"

#include <algorithm>
#include <span>
#include <vector>

namespace oa::present::model {
namespace {

constexpr int32_t no_vertex_low = 999999;
constexpr int32_t no_vertex_high = -999999;
constexpr int32_t quad_corners = 4;
// Masked row samplers address this much texture from the frame start.
constexpr uint32_t sampler_window = 0x10000;

int32_t wrap_add(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

int32_t wrap_sub(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

int32_t wrap_mul(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
}

// Texel at (u, v) of a raw texture, as the unmasked loops address it.
// An offset outside the 64 KiB window the samplers may address reads
// as 0.
uint8_t texel(const Sprite& texture, int32_t u, int32_t v) noexcept {
    const int32_t offset = wrap_add(u >> 16, wrap_mul(v >> 16, texture.width));
    if (offset < 0 || static_cast<uint32_t>(offset) >= sampler_window)
        return 0;
    return static_cast<const uint8_t*>(texture.data)[offset];
}

// The width-dispatched row fill used when no depth plane exists. With
// `repeat_w64` the 128-wide case also runs the 64-wide pass: after the 128-wide
// pass the row is filled again at 64 wide (the shaded sampler does the
// same).
void sample_row_unmasked(
    uint8_t* out,
    const Sprite& texture,
    int32_t count,
    int32_t u,
    int32_t v,
    int32_t du,
    int32_t dv,
    bool repeat_w64
) noexcept {
    drawing::sample_texture_row_for_width(
        out,
        static_cast<const uint8_t*>(texture.data),
        static_cast<int32_t>(texture.width),
        [&texture](uint32_t u, uint32_t v) noexcept {
            return texel(texture, static_cast<int32_t>(u), static_cast<int32_t>(v));
        },
        static_cast<uint32_t>(count),
        static_cast<uint32_t>(u),
        static_cast<uint32_t>(v),
        static_cast<uint32_t>(du),
        static_cast<uint32_t>(dv),
        repeat_w64
    );
}

// Shared body of the two depth span samplers; `shaded` adds the shade-table remap.
void sample_depth_span(
    int32_t y, MeshSpanRow& row, Sprite& target, const Sprite& texture, bool shaded
) noexcept {
    const uint8_t* shade_table = nullptr;
    if (shaded) {
        const present::DisplayContext* display = present::display_context();
        shade_table = display != nullptr ? display->shade_table : nullptr;
    }
    const int32_t clip_right = static_cast<int32_t>(target.width) - 1;
    if (target.aux == nullptr) {
        const auto steps = drawing::step_and_clip_textured_span(
            row, 0, clip_right, true, drawing::divide_steps, shaded
        );
        const int32_t count = wrap_sub(row.right, row.left);
        if (count <= 0)
            return;
        const int32_t offset = wrap_add(wrap_mul(static_cast<int32_t>(target.width), y), row.left);
        uint8_t* out = static_cast<uint8_t*>(target.data) + offset;
        sample_row_unmasked(
            out,
            texture,
            count,
            row.left_u,
            row.left_v,
            static_cast<int32_t>(steps.u),
            static_cast<int32_t>(steps.v),
            true
        );
        return;
    }
    const auto address = [&texture](uint32_t u, uint32_t v) noexcept {
        return texel(texture, static_cast<int32_t>(u), static_cast<int32_t>(v));
    };
    const auto shade = [shaded, shade_table](uint8_t value, uint32_t shade_value) noexcept {
        if (shaded && shade_table != nullptr) {
            const uint32_t index =
                static_cast<uint32_t>(
                    wrap_add(value, wrap_mul(static_cast<int32_t>(shade_value) >> 16, 0x100))
                ) %
                present::shade_table_size;
            return shade_table[index];
        }
        return value;
    };
    const drawing::TexturedSpanSource<uint8_t, decltype(address), decltype(shade)> source{
        address, shade, uint8_t{}, false, shaded, false
    };
    const int32_t row_offset = wrap_mul(static_cast<int32_t>(target.width), y);
    drawing::sample_textured_span(
        row,
        static_cast<uint8_t*>(target.data) + row_offset,
        static_cast<uint8_t*>(target.aux) + row_offset,
        0,
        clip_right,
        true,
        source,
        drawing::divide_steps
    );
}

// A projected corner as the edge walkers read it.
struct Corner {
    int32_t x{};
    int32_t y{};
    int32_t depth{};
    int32_t shade{};
};

// Per-thread span table for a quad that reads `rows` rows. The rows read are
// cleared first, so a row no edge reaches is empty. The edge walkers may
// write past them for a twisted quad, so the table is sized beyond them.
std::vector<MeshSpanRow>& span_table(int32_t rows) {
    thread_local std::vector<MeshSpanRow> table;
    const auto needed = static_cast<std::size_t>(rows) * quad_corners + quad_corners;
    if (table.size() < needed)
        table.resize(needed);
    std::fill(table.begin(), table.begin() + static_cast<std::ptrdiff_t>(rows) + 1, MeshSpanRow{});
    return table;
}

void default_texture_points(const Sprite& texture, TexturePoint (&points)[quad_corners]) noexcept {
    const int32_t right = static_cast<int32_t>(texture.width) - 1;
    const int32_t bottom = static_cast<int32_t>(texture.height) - 1;
    points[0] = {0, 0};
    points[1] = {right, 0};
    points[2] = {right, bottom};
    points[3] = {0, bottom};
}

// One corner's texture point in 16.16, in the shape the shared edge walk takes.
struct FixedPoint {
    uint32_t u{}, v{};
};

auto fixed_points(const TexturePoint* uv) noexcept {
    return [uv](int32_t i) noexcept {
        return FixedPoint{drawing::polygon::fixed(uv[i].u), drawing::polygon::fixed(uv[i].v)};
    };
}

// Shared body of the depth projectors. `shaded` selects the shade-carrying
// variant.
void project_depth_quad(
    Sprite* target,
    const Sprite* texture,
    const Corner (&quad)[quad_corners],
    const TexturePoint* uv,
    bool shaded
) noexcept {
    TexturePoint corners[quad_corners];
    if (uv == nullptr) {
        default_texture_points(*texture, corners);
        uv = corners;
    }
    const auto bounds = drawing::polygon_bounds(
        quad, quad_corners, {no_vertex_low, no_vertex_high, no_vertex_low, no_vertex_high}
    );
    int32_t top = bounds.min_y;
    int32_t bottom = bounds.max_y;
    const int32_t last_row = static_cast<int32_t>(target->height) - 1;
    if (bounds.max_x < 0 || bounds.min_x > static_cast<int32_t>(target->width) - 1 || bottom < 0 ||
        top > last_row)
        return;
    if (top < 0)
        top = 0;
    if (last_row < bottom)
        bottom = last_row;
    if (bottom == top)
        return;
    auto& table = span_table(bottom - top);
    drawing::scan_polygon(
        std::span<MeshSpanRow>(table.data(), table.size()),
        quad,
        quad_corners,
        bounds,
        top,
        bottom,
        drawing::divide_steps,
        fixed_points(uv)
    );
    std::size_t cursor = 0;
    for (int32_t y = top; y < bottom; ++y, ++cursor) {
        MeshSpanRow& r = table[cursor];
        const int32_t span = wrap_sub(r.right, r.left);
        if (r.right != r.left && span > -1) {
            if (shaded)
                sample_shaded_mesh_span(y, r, *target, *texture);
            else
                sample_mesh_span(y, r, *target, *texture);
        }
    }
}

} // namespace

void sample_mesh_span(int32_t y, MeshSpanRow& row, Sprite& target, const Sprite& texture) noexcept {
    sample_depth_span(y, row, target, texture, false);
}

void sample_shaded_mesh_span(
    int32_t y, MeshSpanRow& row, Sprite& target, const Sprite& texture
) noexcept {
    sample_depth_span(y, row, target, texture, true);
}

void texture_depth_quad(
    Sprite* target, const Sprite* texture, const present::DepthVertex* quad, const TexturePoint* uv
) noexcept {
    if (target == nullptr || texture == nullptr || quad == nullptr)
        return;
    Corner corners[quad_corners];
    for (int32_t i = 0; i < quad_corners; ++i)
        corners[i] = {quad[i].x, quad[i].y, quad[i].depth, 0};
    project_depth_quad(target, texture, corners, uv, false);
}

void texture_shaded_depth_quad(
    Sprite* target, const Sprite* texture, const present::ShadedVertex* quad, const TexturePoint* uv
) noexcept {
    if (target == nullptr || texture == nullptr || quad == nullptr)
        return;
    Corner corners[quad_corners];
    for (int32_t i = 0; i < quad_corners; ++i)
        corners[i] = {quad[i].x, quad[i].y, quad[i].depth, quad[i].shade};
    project_depth_quad(target, texture, corners, uv, true);
}

void sample_texture_span(
    int32_t y, MeshSpanRow& row, Surface& target, const Sprite& texture
) noexcept {
    const Rect32 clip = present::surface_clip(target);
    const auto steps = drawing::step_and_clip_textured_span(
        row, clip.x1, clip.x2, true, drawing::divide_steps, false
    );
    const int32_t count = wrap_sub(row.right, row.left);
    if (count <= 0)
        return;
    uint8_t* out = target.pixels + wrap_add(wrap_mul(target.pitch, y), row.left);
    sample_row_unmasked(
        out,
        texture,
        count,
        row.left_u,
        row.left_v,
        static_cast<int32_t>(steps.u),
        static_cast<int32_t>(steps.v),
        false
    );
}

void texture_quad(
    Surface* target,
    const Sprite* texture,
    const present::PolygonVertex* quad,
    const TexturePoint* uv
) noexcept {
    if (texture == nullptr || quad == nullptr)
        return;
    Surface locked{};
    bool unlock = false;
    if (target == nullptr) {
        if (present::lock_display_surface(locked) == 0)
            return;
        target = &locked;
        unlock = true;
    }
    TexturePoint corners[quad_corners];
    if (uv == nullptr) {
        default_texture_points(*texture, corners);
        uv = corners;
    }
    const auto bounds = drawing::polygon_bounds(
        quad, quad_corners, {no_vertex_low, no_vertex_high, no_vertex_low, no_vertex_high}
    );
    int32_t top = bounds.min_y;
    int32_t bottom = bounds.max_y;
    const Rect32 clip = present::surface_clip(*target);
    // The rows the clip gives are worked out whole; a band (surface_band)
    // only leaves the rows outside it unsampled.
    const present::SurfaceRows band = present::surface_band(*target);
    if (clip.x1 <= bounds.max_x && bounds.min_x <= clip.x2 && clip.y1 <= bottom && top <= clip.y2) {
        if (top < clip.y1)
            top = clip.y1;
        if (clip.y2 < bottom)
            bottom = clip.y2;
        const int32_t first = std::max(top, band.first);
        const int32_t end = std::min(bottom, band.end);
        if (bottom != top && first < end) {
            auto& table = span_table(bottom - top);
            drawing::scan_polygon(
                std::span<MeshSpanRow>(table.data(), table.size()),
                quad,
                quad_corners,
                bounds,
                top,
                bottom,
                drawing::divide_steps,
                fixed_points(uv)
            );
            auto cursor = static_cast<std::size_t>(first - top);
            for (int32_t y = first; y < end; ++y, ++cursor) {
                MeshSpanRow& r = table[cursor];
                if (r.right != r.left && wrap_sub(r.right, r.left) > -1)
                    sample_texture_span(y, r, *target, *texture);
            }
        }
    }
    if (unlock)
        present::unlock_display_surface();
}

} // namespace oa::present::model
