// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer resources, effect palettes and frame statistics.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/palette.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <limits>

namespace oa::kingdoms::present::core {
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;

namespace {

/// Holds the renderer until all changes to the resource are complete.
struct RendererLock {
    const PictureHooks& hooks;

    /// Acquires the active renderer.
    explicit RendererLock(const PictureHooks& operations) : hooks(operations) {
        require_hook(hooks.lock, "lock_renderer", not_implemented)(hooks.context);
    }

    /// Ends a renderer update.
    ~RendererLock() {
        require_hook(hooks.unlock, "unlock_renderer", not_implemented)(hooks.context);
    }
};

} // namespace

void render_release_surface(
    sim::script::calls::PieceSurface& piece,
    sim::core::cache::ObjectCache* cache,
    oa_ref32 slot,
    const PictureHooks& hooks
) {
    if (cache)
        sim::core::cache::sim_clear_cache_user(*cache, slot);
    piece.picture = 0;
    if (piece.resource) {
        const RendererLock lock(hooks);
        oa_ref32 resource = piece.resource;
        require_hook(hooks.release, "release_picture", not_implemented)(hooks.context, resource);
        piece.resource = 0;
    }
    piece.uploaded_pixels = 0;
}

void render_read_renderinfo(
    const AssetStore& assets, int32_t& transparent_colour, const PictureFileHooks& files
) {
    const auto path = require_hook(files.path, "vfs_build_variant_path", not_implemented)(
        files.context, "gamedata", "Render", "TDF"
    );
    const auto file = assets.read_if_present(path);
    if (!file)
        return;
    data::defs_misc::RenderSettings settings{};
    const std::string_view text(
        reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()
    );
    if (data::defs_misc::read_render_settings(text, &settings) && settings.listed)
        transparent_colour = settings.transparent_color;
}

namespace {

/// Replaces the palette while locked, optionally dropping an existing handle.
void install_palette(KingdomsEffect& effect, const PictureHooks& hooks, bool replace) {
    const RendererLock lock(hooks);
    if (replace && effect.palette_handle)
        require_hook(hooks.release_palette, "release_palette", not_implemented)(
            hooks.context, effect
        );
    effect.palette_handle = require_hook(hooks.create_palette, "create_palette", not_implemented)(
        hooks.context, effect
    );
}

} // namespace

KingdomsEffect& render_copy_palette_256(
    KingdomsEffect& effect, std::span<const uint32_t, 256> source, const PictureHooks& hooks
) {
    for (size_t i = 0; i < source.size(); ++i)
        effect.palette[i] = source[i];
    install_palette(effect, hooks, false);
    return effect;
}

void render_log_texture_counts(TextureCounts& counts, bool enabled, const CountFontHooks& font) {
    void* draw = require_hook(font.lock, "lock_font", not_implemented)(font.context);
    if (enabled) {
        constexpr int32_t left = 5, top = 310, spacing = 10, colour = -1, style = 0x200;
        int32_t y = top;
        auto line = [&](const char* format, auto... values) {
            char text[256]{};
            std::snprintf(text, sizeof text, format, values...);
            require_hook(font.line, "draw_text", not_implemented)(
                font.context, draw, left, y, text, colour, style
            );
            y += spacing;
        };
        const bool any = counts.polys != 0;
        line(
            "Polys rendered : %d ( %d shadow ) ( max %dx%d, min %dx%d, avg %dx%d )",
            counts.polys,
            counts.shadows,
            any ? counts.max_x : -1,
            any ? counts.max_y : -1,
            any ? counts.min_x : -1,
            any ? counts.min_y : -1,
            any ? counts.total_x / counts.polys : 0,
            any ? counts.total_y / counts.polys : 0
        );
        counts.most_polys = std::max(counts.most_polys, counts.polys);
        counts.most_shadows = std::max(counts.most_shadows, counts.shadows);
        line("Max polys rendered : %d ( %d shadow )", counts.most_polys, counts.most_shadows);
        line("Current textures : %d ( %d bytes )", counts.textures, counts.bytes);
        line("Changed textures : %d ( %d bytes )", counts.changed, counts.changed_bytes);
        line("Max textures : %d ( %d bytes )", counts.most_textures, counts.most_bytes);
        counts.most_changed = std::max(counts.most_changed, counts.changed);
        counts.most_changed_bytes = std::max(counts.most_changed_bytes, counts.changed_bytes);
        line(
            "Max changed textures : %d ( %d bytes )", counts.most_changed, counts.most_changed_bytes
        );
        counts.min_x = counts.min_y = std::numeric_limits<int32_t>::max();
        counts.max_x = counts.max_y = std::numeric_limits<int32_t>::min();
        counts.polys = counts.shadows = counts.total_x = counts.total_y = 0;
        counts.changed = counts.changed_bytes = 0;
    }
    require_hook(font.unlock, "unlock_font", not_implemented)(font.context);
}

namespace {

constexpr uint32_t marker_white = 0x00ffffff;

} // namespace

void render_draw_alpha_marker(
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    uint32_t alpha,
    oa_ref32 texture,
    const PictureHooks& hooks
) {
    constexpr unsigned alpha_shift = 24;
    constexpr int32_t fan_capability = 4, alpha_mode = 6;
    const RendererLock lock(hooks);
    const bool fan = require_hook(hooks.query, "renderer_capability", not_implemented)(
                         hooks.context, fan_capability
                     ) != 0;
    const auto vertex = [](float u, float v, uint32_t colour = marker_white) {
        return MarkerVertex{u, v, 0.0f, 1.0f, colour, 0, 0.0f, 0.0f};
    };
    const float cx = static_cast<float>(x), cy = static_cast<float>(y);
    const float left = static_cast<float>(wrap_sub(x, width)),
                right = static_cast<float>(wrap_add(x, width));
    const float top = static_cast<float>(wrap_sub(y, height)),
                bottom = static_cast<float>(wrap_add(y, height));
    const auto centre = vertex(cx, cy, (alpha << alpha_shift) | marker_white);
    if (!fan) {
        require_hook(hooks.mode, "marker_mode", not_implemented)(hooks.context, alpha_mode);
        const auto quad = [&](std::array<MarkerVertex, 4> corners) {
            require_hook(hooks.quad, "draw_marker_quad", not_implemented)(
                hooks.context, texture, corners
            );
        };
        quad({vertex(left, top), vertex(cx, top), centre, vertex(left, cy)});
        quad({vertex(cx, top), vertex(right, top), vertex(right, cy), centre});
        quad({centre, vertex(right, cy), vertex(right, bottom), vertex(cx, bottom)});
        quad({vertex(left, cy), centre, vertex(cx, bottom), vertex(left, bottom)});
        return;
    }
    constexpr float wide = std::bit_cast<float>(0x3f59999au);
    constexpr float low = std::bit_cast<float>(0x3f06db3bu);
    constexpr float narrow = std::bit_cast<float>(0x3ee66666u);
    constexpr float high = std::bit_cast<float>(0x3f649d86u);
    // Store each offset at single precision before adding the integer centre.
    // Keeping a wider product through the addition can move a vertex.
    const volatile float wx = static_cast<float>(static_cast<double>(width) * wide);
    const volatile float nx = static_cast<float>(static_cast<double>(width) * narrow);
    const volatile float ly = static_cast<float>(static_cast<double>(height) * low);
    const volatile float hy = static_cast<float>(height) * high;
    const auto ring = [&](float dx, float dy) {
        return vertex(
            static_cast<float>(static_cast<double>(x) + dx),
            static_cast<float>(static_cast<double>(y) + dy)
        );
    };
    const std::array vertices{
        centre,
        vertex(right, cy),
        ring(wx, ly),
        ring(nx, hy),
        vertex(cx, bottom),
        ring(-nx, hy),
        ring(-wx, ly),
        vertex(left, cy),
        ring(-wx, -ly),
        ring(-nx, -hy),
        vertex(cx, top),
        ring(nx, -hy),
        ring(wx, -ly),
        vertex(right, cy)
    };
    constexpr int32_t texture_state = 1, blend_enable = 27, source_blend = 19,
                      destination_blend = 20;
    constexpr int32_t source_alpha = 5, inverse_alpha = 6, triangle_fan = 6;
    const auto state = require_hook(hooks.state, "marker_state", not_implemented);
    state(hooks.context, texture_state, 0);
    state(hooks.context, blend_enable, 1);
    state(hooks.context, source_blend, source_alpha);
    state(hooks.context, destination_blend, inverse_alpha);
    require_hook(hooks.fan, "draw_marker_fan", not_implemented)(
        hooks.context, triangle_fan, vertices
    );
}

} // namespace oa::kingdoms::present::core
