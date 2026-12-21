// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer resources, frame statistics and team-coloured pictures.
#include "oa/kingdoms/present/core.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/present/palette.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <type_traits>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_03() noexcept {
    return {};
}

namespace {

/// Names a missing operation at the point the draw needs it.
template <class T>
T required(T operation, const char* name) {
    if (!operation)
        not_implemented(name);
    return operation;
}

/// Holds the renderer until all changes to the resource are complete.
struct RendererLock {
    const PictureHooks& hooks;

    /// Acquires the active renderer.
    explicit RendererLock(const PictureHooks& operations) : hooks(operations) {
        required(hooks.lock, "lock_renderer")(hooks.context);
    }

    /// Ends a renderer update.
    ~RendererLock() { required(hooks.unlock, "unlock_renderer")(hooks.context); }
};

/// Adds two pixel coordinates with 32-bit wrap.
int32_t add(int32_t x, int32_t y) {
    return static_cast<int32_t>(static_cast<uint32_t>(x) + static_cast<uint32_t>(y));
}

/// Subtracts two pixel coordinates with 32-bit wrap.
int32_t subtract(int32_t x, int32_t y) {
    return static_cast<int32_t>(static_cast<uint32_t>(x) - static_cast<uint32_t>(y));
}

/// Returns a sample offset in the plane, with 32-bit row arithmetic.
int32_t offset(int32_t x, int32_t y, int32_t stride) {
    return static_cast<int32_t>(
        static_cast<uint32_t>(y) * static_cast<uint32_t>(stride) + static_cast<uint32_t>(x)
    );
}

} // namespace

void render_free_picture_cache(PictureCache& cache) {
    cache.clear();
}

oa_ref32 render_upload_cached_image(
    PictureCache& cache,
    const AssetStore& assets,
    std::string_view path,
    uint32_t flag,
    const PictureHooks& hooks
) {
    std::string key(path);
    for (char& c : key)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    const bool reuse = static_cast<uint8_t>(flag) != 0;
    if (reuse) {
        const auto found = cache.find(key);
        if (found != cache.end())
            return found->second;
    }
    auto bytes = assets.read_if_present(path);
    if (!bytes)
        return 0;
    auto decoded = formats::jpeg::decode(bytes->bytes);
    const auto& rgb = decoded.picture;
    constexpr uint32_t rgb_channels = 3;
    if (rgb.color_components != rgb_channels)
        return 0;
    const auto width = static_cast<int32_t>(rgb.width);
    const auto height = static_cast<int32_t>(rgb.height);
    std::optional<surface::Frame> frame(std::in_place, width, height);
    store_picture(
        rgb.pixels.data(), width, height, static_cast<int32_t>(rgb.bytes_per_row), *frame
    );
    const RendererLock lock(hooks);
    constexpr int32_t opaque_picture = 2;
    const oa_ref32 handle = required(hooks.upload, "upload_picture")(
        hooks.context, opaque_picture, width, height, frame->pixels(), 0, 0
    );
    frame.reset();
    decoded = {};
    bytes.reset();
    if (reuse)
        cache.insert_or_assign(key, handle);
    return handle;
}

void render_release_cached_pictures(PictureCache& cache, const PictureHooks& hooks) {
    const RendererLock lock(hooks);
    for (auto& entry : cache)
        required(hooks.release, "release_picture")(hooks.context, entry.second);
    cache.clear();
}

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
        required(hooks.release, "release_picture")(hooks.context, resource);
        piece.resource = 0;
    }
    piece.uploaded_pixels = 0;
}

void render_read_renderinfo(
    const AssetStore& assets, int32_t& transparent_colour, const PictureFileHooks& files
) {
    const auto path =
        required(files.path, "vfs_build_variant_path")(files.context, "gamedata", "Render", "TDF");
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

PictureSurface*
render_bitmap_path(const char* name, ImageColour* palette, const PictureFileHooks& files) {
    const auto path =
        required(files.path, "vfs_build_variant_path")(files.context, "bitmaps", name, "PCX");
    auto* picture =
        required(files.load_pcx, "load_pcx_surface")(files.context, path.c_str(), palette);
    if (!picture) {
        std::fprintf(stderr, "%s\n", path.c_str());
        std::exit(1);
    }
    return picture;
}

namespace {

/// Replaces the palette while locked, optionally dropping an existing handle.
void install_palette(KingdomsEffect& effect, const PictureHooks& hooks, bool replace) {
    const RendererLock lock(hooks);
    if (replace && effect.palette_handle)
        required(hooks.release_palette, "release_palette")(hooks.context, effect);
    effect.palette_handle = required(hooks.create_palette, "create_palette")(hooks.context, effect);
}

/// Takes one unsigned colour component.
int32_t component(uint32_t colour, unsigned shift) {
    return static_cast<uint8_t>(colour >> shift);
}

} // namespace

KingdomsEffect& render_clear_palette(KingdomsEffect& effect, const PictureHooks& hooks) {
    for (int i = 0; i < OA_KINGDOMS_PALETTE_COUNT; ++i)
        effect.palette[i] = 0;
    install_palette(effect, hooks, false);
    return effect;
}

KingdomsEffect& render_copy_palette_256(
    KingdomsEffect& effect, std::span<const uint32_t, 256> source, const PictureHooks& hooks
) {
    for (size_t i = 0; i < source.size(); ++i)
        effect.palette[i] = source[i];
    install_palette(effect, hooks, false);
    return effect;
}

void render_write_palette_ramp(
    KingdomsEffect& effect, const PaletteEdit& edit, uint8_t refresh, const PictureHooks& hooks
) {
    if (!edit.ramp) {
        effect.palette[edit.first] = edit.start;
    } else {
        const int32_t length = subtract(edit.last, edit.first);
        if (length <= 0)
            return;
        constexpr unsigned green_shift = 8, blue_shift = 16;
        constexpr uint32_t high_byte = 0xff000000;
        const auto step = [&](unsigned shift) {
            return (component(edit.end, shift) - component(edit.start, shift)) / length;
        };
        const int32_t dr = step(0), dg = step(green_shift), db = step(blue_shift);
        uint32_t colour = edit.start;
        for (int32_t index = edit.first; index < edit.last; ++index) {
            effect.palette[index] = colour;
            const uint32_t r = static_cast<uint8_t>(component(colour, 0) + dr);
            const uint32_t g = static_cast<uint8_t>(component(colour, green_shift) + dg);
            const uint32_t b = static_cast<uint8_t>(component(colour, blue_shift) + db);
            colour = (colour & high_byte) | r | (g << green_shift) | (b << blue_shift);
        }
        effect.palette[edit.last] = edit.end;
    }
    if (refresh)
        install_palette(effect, hooks, true);
}

void render_log_texture_counts(TextureCounts& counts, bool enabled, const CountFontHooks& font) {
    void* draw = required(font.lock, "lock_font")(font.context);
    if (enabled) {
        constexpr int32_t left = 5, top = 310, spacing = 10, colour = -1, style = 0x200;
        int32_t y = top;
        auto line = [&](const char* format, auto... values) {
            char text[256]{};
            std::snprintf(text, sizeof text, format, values...);
            required(font.line, "draw_text")(font.context, draw, left, y, text, colour, style);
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
    required(font.unlock, "unlock_font")(font.context);
}

namespace {

constexpr int32_t hotspot_x = 15, hotspot_y = 16;
constexpr uint32_t marker_white = 0x00ffffff;
constexpr uint8_t masked_index = 9;
constexpr int32_t block_side = 2;
constexpr int32_t quarter = 4;

/// The selected frame drawn into the rounded surface.
struct FramePixels {
    Picture sprite{};
    const ImageColour* colours{};
    uint8_t* pixels{};
    int32_t pitch{};
    int32_t rows{};
    int32_t x{};
    int32_t y{};
};

/// Draws at the hotspot and masks the frame in column order.
FramePixels prepare(
    const KingdomsGafFile& source,
    const PictureRect* clip,
    int32_t bias,
    bool half,
    const SpriteWorkspace& work
) {
    const auto& access = work.access;
    FramePixels frame{};
    const auto resolve = required(access.resolve, "resolve_picture");
    std::memcpy(&frame.sprite, resolve(access.context, source.frame), sizeof(Picture));
    frame.colours = reinterpret_cast<const ImageColour*>(resolve(access.context, source.palette));
    const auto& sprite = frame.sprite;
    required(work.extent, "render_round_surface_extent")(
        work.context, sprite.width, sprite.height, frame.pitch, frame.rows
    );
    if (frame.pitch <= 0 || frame.rows <= 0 ||
        static_cast<uint64_t>(frame.pitch) * static_cast<uint32_t>(frame.rows) >
            work.scratch.size())
        not_implemented("TmpSurf storage");
    frame.pixels = work.scratch.data();
    PictureSurface target{};
    required(access.refer, "refer_picture");
    init_surface(target, frame.pitch, frame.rows, frame.pitch, frame.pixels, access);
    (void)render_fill_surface(access, target, sprite.key);
    render_blit_frame_tree(
        target, sprite, sprite.origin_x, sprite.origin_y, 0, access, work.display, work.hooks
    );
    frame.x = hotspot_x - sprite.origin_x;
    frame.y = subtract(hotspot_y - sprite.origin_y, bias);
    if (clip) {
        for (int32_t c = 0; c < sprite.width; ++c) {
            const int32_t x = frame.x + (half ? c / block_side + sprite.width / quarter : c);
            for (int32_t r = 0; r < sprite.height; ++r) {
                const int32_t y = add(frame.y, half ? r / block_side + sprite.height / quarter : r);
                if (x < clip->x1 || x + half > clip->x2 || y < clip->y1 || add(y, half) > clip->y2)
                    frame.pixels[offset(c, r, frame.pitch)] = masked_index;
            }
        }
    }
    if (half) {
        // The mask rounds down, but the destination rounds to the nearest quarter.
        frame.x += (sprite.width + block_side) / quarter;
        frame.y += (sprite.height + block_side) / quarter;
    }
    return frame;
}

/// The palette entry a picture index takes in a team's ramp, or -1 where
/// the index has no colour: the masked index 9, an index at or past 32, or,
/// where `direct`, a ramp entry past the palette. Team ramps hold 16
/// entries from entry 16, one ramp a team.
int32_t team_colour_index(uint32_t index, uint32_t team, bool direct) noexcept {
    constexpr uint32_t ramp_first = 16;
    constexpr uint32_t ramp_past = 32;
    if (index == masked_index || index >= ramp_past)
        return -1;
    uint32_t entry = index;
    if (index >= ramp_first) {
        entry = index + team * ramp_first;
        if (direct && entry >= OA_KINGDOMS_PALETTE_COUNT)
            return -1;
    }
    return static_cast<int32_t>(entry);
}

/// Maps a team index only after testing the transparent key and the two ramps.
const ImageColour* lookup(const FramePixels& frame, uint32_t team, uint32_t index, bool direct) {
    const int32_t entry = team_colour_index(index, team, direct);
    return entry < 0 ? nullptr : frame.colours + entry;
}

/// Averages the unquantised components of the visible samples, columns first.
void average_block(const FramePixels& frame, uint32_t team, int32_t start, uint16_t* destination) {
    uint32_t r = 0, g = 0, b = 0, count = 0;
    for (int32_t x = 0; x < block_side; ++x) {
        for (int32_t y = 0; y < block_side; ++y) {
            const auto index = frame.pixels[add(start, offset(x, y, frame.pitch))];
            if (const auto* colour = lookup(frame, team, index, false)) {
                r += colour->red;
                g += colour->green;
                b += colour->blue;
                ++count;
            }
        }
    }
    if (count)
        *destination = palette::pack_opaque(
            static_cast<uint8_t>(r / count),
            static_cast<uint8_t>(g / count),
            static_cast<uint8_t>(b / count)
        );
}

/// Copies the visible part of one frame window into a texture.
void copy_window(
    const FramePixels& frame,
    uint32_t team,
    int32_t sx,
    int32_t sy,
    uint16_t* destination,
    int32_t dx,
    int32_t dy,
    int32_t stride,
    int32_t width,
    int32_t height,
    bool half,
    bool direct
) {
    const int32_t step = half ? block_side : 1;
    for (int32_t row = 0; row < height; ++row) {
        for (int32_t col = 0; col < width; ++col) {
            const int32_t src = offset(add(sx, col * step), add(sy, row * step), frame.pitch);
            auto* out = destination + offset(add(dx, col), add(dy, row), stride);
            if (half)
                average_block(frame, team, src, out);
            else if (const auto* colour = lookup(frame, team, frame.pixels[src], direct))
                *out = palette::pack_opaque(colour->red, colour->green, colour->blue);
        }
    }
}

/// Keeps a non-positive span empty and caps a positive span at the unsigned extent.
int32_t limit(int32_t span, int32_t extent) {
    return span > 0 && static_cast<uint32_t>(extent) < static_cast<uint32_t>(span) ? extent : span;
}

/// Draws all four windows, refreshing even an empty one before starting the next.
uint8_t draw_edges(
    const FramePixels& frame,
    uint32_t team,
    const PictureEdges& edges,
    bool half,
    const PictureAccess& access,
    const PictureHooks& hooks
) {
    const int32_t left = subtract(edges.split_x, frame.x);
    const int32_t top = subtract(edges.split_y, frame.y);
    const int32_t columns = half ? (frame.sprite.width + 1) / block_side : frame.sprite.width;
    const int32_t rows = half ? (frame.sprite.height + 1) / block_side : frame.sprite.height;
    for (size_t i = 0; i < std::extent_v<decltype(PictureEdges::pixels)>; ++i) {
        const bool right = (i % 2) != 0;
        const bool bottom = i >= 2;
        const int32_t width = right ? subtract(edges.width, edges.split_x) : edges.split_x;
        const int32_t height = bottom ? subtract(edges.height, edges.split_y) : edges.split_y;
        const int32_t sx = right ? (half ? add(left, left) : left) : 0;
        const int32_t sy = bottom ? (half ? add(top, top) : top) : 0;
        const int32_t dx = right ? edges.right_shift : frame.x;
        const int32_t dy = bottom ? 0 : frame.y;
        const int32_t across = right ? subtract(columns, half ? sx / block_side : sx) : left;
        int32_t down = bottom ? subtract(rows, half ? sy / block_side : sy) : top;
        if (!half && !bottom && static_cast<uint32_t>(down) > static_cast<uint32_t>(frame.rows))
            down = frame.rows;
        auto* out = reinterpret_cast<uint16_t*>(access.resolve(access.context, edges.pixels[i]));
        copy_window(
            frame,
            team,
            sx,
            sy,
            out,
            dx,
            dy,
            width,
            limit(across, width),
            limit(down, height),
            half,
            false
        );
        const RendererLock lock(hooks);
        required(hooks.refresh, "refresh_texture")(hooks.context, edges.surfaces[i]);
    }
    return 1;
}

} // namespace

uint8_t render_pack_tmpsurf_edges(
    const KingdomsGafFile& source,
    uint32_t team,
    const PictureEdges& edges,
    const PictureRect* clip,
    int32_t bias,
    const SpriteWorkspace& workspace,
    const PictureHooks& hooks
) {
    const auto frame = prepare(source, clip, bias, false, workspace);
    return draw_edges(frame, team, edges, false, workspace.access, hooks);
}

uint8_t render_average_tmpsurf_block(
    const KingdomsGafFile& source,
    uint32_t team,
    const PictureEdges& edges,
    const PictureRect* clip,
    const SpriteWorkspace& workspace,
    const PictureHooks& hooks
) {
    const auto frame = prepare(source, clip, 0, true, workspace);
    return draw_edges(frame, team, edges, true, workspace.access, hooks);
}

uint8_t render_blit_sprite_rgb565(
    const KingdomsGafFile& source,
    uint32_t team,
    uint16_t* destination,
    int32_t stride,
    const PictureRect* clip,
    int32_t bias,
    const SpriteWorkspace& workspace
) {
    constexpr int32_t width = 32, height = 34;
    const auto frame = prepare(source, clip, bias, false, workspace);
    const int32_t across = std::min<int32_t>(frame.sprite.width, subtract(width, frame.x));
    const int32_t down = std::min<int32_t>(frame.sprite.height, subtract(height, frame.y));
    copy_window(
        frame, team, 0, 0, destination, frame.x, frame.y, stride, across, down, false, true
    );
    return 1;
}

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
    const bool fan =
        required(hooks.query, "renderer_capability")(hooks.context, fan_capability) != 0;
    const auto vertex = [](float u, float v, uint32_t colour = marker_white) {
        return MarkerVertex{u, v, 0.0f, 1.0f, colour, 0, 0.0f, 0.0f};
    };
    const float cx = static_cast<float>(x), cy = static_cast<float>(y);
    const float left = static_cast<float>(subtract(x, width)),
                right = static_cast<float>(add(x, width));
    const float top = static_cast<float>(subtract(y, height)),
                bottom = static_cast<float>(add(y, height));
    const auto centre = vertex(cx, cy, (alpha << alpha_shift) | marker_white);
    if (!fan) {
        required(hooks.mode, "marker_mode")(hooks.context, alpha_mode);
        const auto quad = [&](std::array<MarkerVertex, 4> corners) {
            required(hooks.quad, "draw_marker_quad")(hooks.context, texture, corners);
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
    const auto state = required(hooks.state, "marker_state");
    state(hooks.context, texture_state, 0);
    state(hooks.context, blend_enable, 1);
    state(hooks.context, source_blend, source_alpha);
    state(hooks.context, destination_blend, inverse_alpha);
    required(hooks.fan, "draw_marker_fan")(hooks.context, triangle_fan, vertices);
}

} // namespace oa::kingdoms::present::core
