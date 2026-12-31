// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_display.hpp"

#include "match_radar.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/present/core/texture_size.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/kingdoms/ui/hud/radar_frame.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/geometry.hpp"
#include "oa/present/drawing/health_shade.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace oa::kingdoms::app {
namespace {

/// References to the one display holder resolve within this match.
constexpr oa_ref32 holder_slot = 1;
constexpr oa_ref32 input_slot = 1;
using present::scene::QuadList;
using present::scene::uncovered_sample;

MatchSoftware& screen(void* context) {
    return *static_cast<MatchSoftware*>(context);
}

MatchSoftware& display(void* context, oa_ref32 device) {
    auto& active = screen(context);
    if (!device || device != active.holder.backend)
        ui::hud::not_implemented("battle display reference");
    return active;
}

void draw_quad(
    MatchSoftware& active, oa_ref32 texture, const KingdomsDrawVertex* corners, QuadList list
) {
    present::core::HandlerQuad quad;
    std::copy_n(corners, quad.size(), quad.begin());
    active.submit(texture, quad, list);
}

/// Names a texture's picture in a recorded frame.
void keep_leaf(MatchSoftware& active, const MatchSoftware::AnimationFrame& loaded) {
    active.leaves.insert_or_assign(loaded.binding.handle, &loaded.leaf);
}

} // namespace

MatchSoftware::MatchSoftware(
    int32_t width, int32_t height, const present::core::PictureAccess& pixels
)
    : frame(width, height) {
    backend.hooks.pixels = pixels;
}

MatchSoftware::~MatchSoftware() {
    for (auto& made : health) {
        if (made.texture)
            backend.release_surface(made.texture);
        for (auto& plate : made.plates)
            backend.release_surface(plate.binding.handle);
    }
    if (effect_owner) {
        auto black = effect_owner->fx_black_texture;
        auto white = effect_owner->fx_white_texture;
        backend.release_surface(black);
        backend.release_surface(white);
        effect_owner->fx_black_texture = black;
        effect_owner->fx_white_texture = white;
    }
    for (auto& item : animations) {
        auto& binding = item.second.binding;
        if (binding.owns_texture) {
            auto handle = binding.handle;
            backend.release_surface(handle);
        }
    }
}

void MatchSoftware::load_effect_textures(KingdomsGame& match) {
    constexpr int32_t minimum_height = 10, minimum_width = 9;
    constexpr int32_t argb1555 = 2;
    constexpr uint16_t black = 0x8000, white = 0xffff;
    auto& device = display(this, acquire()).backend;
    const auto& pixels = device.hooks.pixels;
    const auto rows = device.query_value(minimum_height);
    const auto columns = device.query_value(minimum_width);
    std::vector<uint16_t> samples(static_cast<size_t>(rows) * columns, black);
    const auto source = pixels.refer(pixels.context, samples.data());
    const auto upload = [&] {
        const auto height = device.query_value(minimum_height);
        const auto width = device.query_value(minimum_width);
        return device.track_create(argb1555, width, height, source, 0, 0);
    };
    effect_owner = &match;
    match.fx_black_texture = upload();
    std::fill(samples.begin(), samples.end(), white);
    match.fx_white_texture = upload();
    leave();
}

namespace {

/// Picks the colour of a health plate's bar.
/// @param step the bar's length, 1 to steps
/// @param steps its length at full health
/// @param five_colours the five colours of ui.health-bar-colours in place of the game's three
/// @return the opaque 15-bit colour
uint16_t plate_ink(int32_t step, int32_t steps, bool five_colours) noexcept {
    constexpr uint16_t red = 0xfc00, orange = 0xfe00, yellow = 0xffe0, lime = 0xcfe0,
                       green = 0x83e0;
    if (!five_colours)
        return step < steps / 3 ? red : step < steps / 3 * 2 ? yellow : green;
    constexpr std::array<uint16_t, 5> shades{red, orange, yellow, lime, green};
    const auto shade = oa::present::drawing::health_shade(
        static_cast<uint32_t>(step), static_cast<uint32_t>(steps)
    );
    return shades[static_cast<std::size_t>(shade)];
}

} // namespace

void MatchSoftware::bind_health(ui::hud::BattleFrameDisplay& target, bool five_colours) {
    health_bound = five_colours ? 1 : 0;
    auto& made = health[health_bound];
    if (!made.texture) {
        constexpr int32_t steps = 30;
        constexpr int32_t rows = 5;
        constexpr int32_t columns = steps + 2;
        constexpr int32_t height = (steps + 1) * rows;
        int32_t width{}, stride_rows{};
        const auto draw = drawing();
        present::core::render_round_surface_extent(draw, columns, height, width, stride_rows);
        if (width <= 0 || stride_rows <= 0)
            ui::hud::not_implemented("health plate dimensions");
        while (width < columns)
            width *= 2;
        while (stride_rows < height)
            stride_rows *= 2;
        made.scale = static_cast<float>(rows) / static_cast<float>(stride_rows);
        constexpr uint16_t black = 0x8000;
        made.samples.assign(static_cast<size_t>(width) * stride_rows, black);
        for (int32_t step = 1; step <= steps; ++step) {
            const auto ink = plate_ink(step, steps, five_colours);
            for (int32_t y = 1; y < rows - 1; ++y)
                std::fill_n(made.samples.data() + (step * rows + y) * width + 1, step, ink);
        }
        constexpr int32_t rgb555 = 2;
        const auto device = acquire();
        made.texture = draw.bind_surface(this, device, rgb555, width, stride_rows, made.samples, 0);
        const auto& pixels = backend.hooks.pixels;
        constexpr int16_t middle = columns / 2;
        constexpr int16_t above = 2;
        constexpr uint8_t keyed = 5;
        made.plates.resize(steps + 1);
        for (std::size_t step = 0; step < made.plates.size(); ++step) {
            auto& plate = made.plates[step];
            for (std::size_t y = step * rows; y < (step + 1) * rows; ++y) {
                const auto* row = made.samples.data() + y * static_cast<std::size_t>(width);
                plate.samples.insert(plate.samples.end(), row, row + columns);
            }
            auto& binding = plate.binding;
            binding.width = columns;
            binding.height = rows;
            binding.handle = backend.bind_surface(
                rgb555, columns, rows, pixels.refer(pixels.context, plate.samples.data()), 0
            );
            binding.owns_texture = 1;
            auto& picture = plate.picture;
            picture.width = columns;
            picture.height = rows;
            picture.origin_x = middle;
            picture.origin_y = above;
            picture.encoding = keyed;
            picture.after_child_draw_mode = pixels.refer(pixels.context, &binding);
            plate.packed = {
                plate.samples.data(),
                columns,
                rows,
                middle,
                above,
                false,
                oa::present::scene::PackedFormat::argb1555
            };
            plate.leaf = {&picture, nullptr, &plate.packed, oa::present::PictureUse::effect, {}};
        }
        leave();
    }
    target.bar_texture = made.texture;
    target.bar_scale = made.scale;
}

void MatchSoftware::upload_animation(const formats::gaf::Sequence& sequence, bool argb4444) {
    constexpr int32_t rgb555 = 2;
    constexpr int32_t rgba4444 = 3;
    constexpr uint8_t keyed = 5;
    constexpr uint8_t fan = 4;
    const auto device = acquire();
    auto& active = display(this, device);
    const auto& pixels = active.backend.hooks.pixels;
    if (!pixels.refer)
        ui::hud::not_implemented("animation address store");
    for (const auto& cel : sequence.frames) {
        auto [entry, fresh] = animations.try_emplace(&cel);
        if (!fresh)
            continue;
        auto& loaded = entry->second;
        auto& binding = loaded.binding;
        int32_t w{}, h{};
        present::core::render_round_surface_extent(drawing(), cel.width, cel.height, w, h);
        const auto pitch = sizeof(uint16_t) * cel.width;
        if (!cel.layers.empty() || cel.pixels.size() != pitch * cel.height || w < cel.width ||
            h < cel.height)
            ui::hud::not_implemented("truecolour animation samples");
        const auto stride = sizeof(uint16_t) * w;
        upload_pixels.resize(stride * h);
        for (size_t row = 0; row < cel.height; ++row)
            std::copy_n(
                cel.pixels.data() + row * pitch, pitch, upload_pixels.data() + row * stride
            );
        binding.width = w;
        binding.height = h;
        binding.handle = active.backend.track_create(
            argb4444 ? rgba4444 : rgb555,
            w,
            h,
            pixels.refer(pixels.context, upload_pixels.data()),
            0,
            0
        );
        binding.owns_texture = 1;
        loaded.picture = frame_header(cel);
        loaded.picture.encoding = argb4444 ? fan : keyed;
        loaded.picture.after_child_draw_mode = pixels.refer(pixels.context, &binding);
        constexpr uint8_t copied = 255;
        loaded.packed = {
            reinterpret_cast<const uint16_t*>(cel.pixels.data()),
            cel.width,
            cel.height,
            cel.origin_x,
            cel.origin_y,
            argb4444 && loaded.picture.child_draw_mode != copied,
            argb4444 ? oa::present::scene::PackedFormat::argb4444
                     : oa::present::scene::PackedFormat::argb1555
        };
        // These colours are the picture's own, so no palette is read for them.
        loaded.leaf = {
            &loaded.picture,
            nullptr,
            &loaded.packed,
            oa::present::PictureUse::effect,
            present::scene::picture_name(sequence, cel)
        };
        keep_leaf(*this, loaded);
    }
    leave();
}

void cover_black(present::palette::Ramp& ramp) noexcept {
    constexpr uint16_t opaque_black = 0x8000;
    std::ranges::replace(ramp.samples, interface_hole, opaque_black);
}

const present::core::Picture& MatchSoftware::bind_indexed(
    const formats::gaf::Frame& cel, std::optional<oa::present::PictureUse> use
) {
    if (const auto known = animations.find(&cel); known != animations.end())
        return known->second.picture;
    const auto& pixels = backend.hooks.pixels;
    const auto colours = use && profile && profile->colours
                             ? profile->colours(profile->context, *use, 0).palette
                             : std::span<const uint8_t>{};
    if (colours.size() != formats::palette_sets::palette_bytes || !pixels.refer ||
        cel.layers.size() != cel.layer_count)
        ui::hud::not_implemented("indexed animation material");
    auto& loaded = animations[&cel];
    auto& picture = loaded.picture;
    picture = frame_header(cel);
    if (!cel.layers.empty()) {
        loaded.children.reserve(cel.layers.size());
        for (const auto& child : cel.layers)
            loaded.children.push_back(pixels.refer(pixels.context, &bind_indexed(child, use)));
        picture.data = pixels.refer(pixels.context, loaded.children.data());
        return picture;
    }
    const auto size = static_cast<std::size_t>(cel.width) * cel.height;
    if (!size || cel.pixels.size() != size || cel.coverage.size() != size)
        ui::hud::not_implemented("decoded animation plane");
    auto rendered = formats::gaf::render_normal(cel);
    if (!rendered.frame)
        ui::hud::not_implemented("decoded animation picture");
    loaded.rendered = std::move(*rendered.frame);
    present::palette::Ramp ramp;
    present::palette::pack_ramp(colours.first<formats::palette_sets::palette_bytes>(), ramp);
    // A logo is interface: its black covers the battlefield, and the texels
    // its file leaves out are holes.
    const bool logo = use == oa::present::PictureUse::logo;
    if (logo)
        cover_black(ramp);
    const uint16_t uncovered = logo ? interface_hole : uncovered_sample;
    // In compressed rows even the key index can occur as a covered literal.
    loaded.samples.resize(size);
    for (std::size_t i = 0; i < size; ++i)
        loaded.samples[i] = cel.coverage[i] ? ramp.samples[cel.pixels[i]] : uncovered;
    auto& binding = loaded.binding;
    binding.width = cel.width;
    binding.height = cel.height;
    constexpr int32_t rgb555 = 2;
    binding.handle = backend.bind_surface(
        rgb555, cel.width, cel.height, pixels.refer(pixels.context, loaded.samples.data()), 0
    );
    binding.owns_texture = 1;
    constexpr uint8_t bound_picture = 3;
    picture.encoding = bound_picture;
    picture.after_child_draw_mode = pixels.refer(pixels.context, &binding);
    loaded.leaf = {&picture, &loaded.rendered, nullptr, *use, {}};
    if (const auto* sequence = named ? named->sequence_of(cel) : nullptr)
        loaded.leaf.name = present::scene::picture_name(*sequence, cel);
    keep_leaf(*this, loaded);
    return picture;
}

void MatchSoftware::draw_animation(
    const formats::gaf::Frame& cel,
    const present::scene::SpriteRequest& request,
    std::optional<oa::present::PictureUse> use
) {
    // Truecolour frames are uploaded at load time. Bind the decoded indexed
    // plane just once, when it first enters the scene.
    auto entry = animations.find(&cel);
    if (entry == animations.end()) {
        bind_indexed(cel, use);
        entry = animations.find(&cel);
    }
    const auto& picture = entry->second.picture;
    if (recording) {
        auto placed_request = request;
        if (!placed.empty())
            placed_request.place = placed.front();
        placed.clear();
        present::scene::record_sprite(world, picture, placed_request, backend, device_pictures());
        return;
    }
    present::core::ScenePictures scene{};
    scene.draw = drawing();
    scene.access = backend.hooks.pixels;
    scene.key = [](void* context, oa_ref32 device, uint32_t colour) {
        display(context, device).backend.set_color16(colour);
    };
    const auto saved_key = record.sample_key;
    const bool indexed = !entry->second.samples.empty() || !entry->second.children.empty();
    if (indexed)
        record.sample_key = uncovered_sample;
    present::core::ui_hud_draw_scene_node(
        scene, picture, request.at, request.shadow, request.fade, request.alpha
    );
    if (indexed)
        record.sample_key = saved_key;
}

void MatchSoftware::draw_message_logo(
    const KingdomsGame& match,
    const KingdomsPlayer& seat,
    int32_t x,
    int32_t y,
    ui::hud::LogoHooks& hooks
) {
    hooks.draw = drawing();
    const auto saved_key = record.sample_key;
    record.sample_key = interface_hole;
    ui::hud::ui_hud_draw_message_logo(match, seat, x, y, hooks);
    record.sample_key = saved_key;
}

oa_ref32 MatchSoftware::acquire() {
    access.lock();
    if (!holder.use_count)
        holder.flag = 1;
    holder.use_count = static_cast<int32_t>(static_cast<uint32_t>(holder.use_count) + 1u);
    return holder.backend;
}

void MatchSoftware::leave() {
    holder.use_count = static_cast<int32_t>(static_cast<uint32_t>(holder.use_count) - 1u);
    if (!holder.use_count)
        holder.flag = 0;
    access.unlock();
}

present::core::SoftwareTexture& MatchSoftware::texture(oa_ref32 handle) {
    const auto bytes = buffers.bytes(handle);
    if (bytes.size() != sizeof(present::core::SoftwareTexture))
        ui::hud::not_implemented("battle texture slot");
    return *reinterpret_cast<present::core::SoftwareTexture*>(bytes.data());
}

void MatchSoftware::bind_model_layer(KingdomsModelLayer& layer, oa_ref32 palette, uint8_t mode) {
    auto& device = display(this, acquire()).backend;
    if (layer.resource && !mode && layer.texture_width == layer.uploaded_width &&
        layer.texture_height == layer.uploaded_height && layer.pixels == layer.uploaded_pixels) {
        auto& current = texture(layer.resource);
        device.track_bytes(current);
        if (layer.uploaded_palette != palette) {
            device.set_surface_palette(current, palette);
            layer.uploaded_palette = palette;
        }
    } else {
        if (layer.resource) {
            auto handle = layer.resource;
            device.release_surface(handle);
            layer.resource = handle;
        }
        layer.resource = device.bind_surface(
            mode ? 7 : 6, layer.texture_width, layer.texture_height, layer.pixels, palette
        );
        layer.uploaded_width = layer.texture_width;
        layer.uploaded_height = layer.texture_height;
        layer.uploaded_pixels = layer.pixels;
        layer.uploaded_palette = palette;
    }
    leave();
}

present::core::HandlerDrawHooks MatchSoftware::drawing() {
    present::core::HandlerDrawHooks draw{};
    draw.context = this;
    draw.holder = [](void* context) -> KingdomsDrawHolder& { return screen(context).holder; };
    draw.acquire = [](void* context, KingdomsDrawHolder&) { return screen(context).acquire(); };
    draw.leave = [](void* context, KingdomsDrawHolder&) { screen(context).leave(); };
    draw.set_state = [](void* context, oa_ref32 device, int32_t state) {
        display(context, device).backend.set_state(state);
    };
    draw.query_value = [](void* context, oa_ref32 device, int32_t selector) {
        return display(context, device).backend.query_value(selector);
    };
    draw.bind_surface = [](void* context,
                           oa_ref32 device,
                           int32_t format,
                           int32_t width,
                           int32_t height,
                           std::span<const uint16_t> samples,
                           int32_t) {
        auto& backend = display(context, device).backend;
        const auto& pixels = backend.hooks.pixels;
        if (!pixels.refer || width <= 0 || height <= 0 || uint64_t(width) * height > samples.size())
            ui::hud::not_implemented("display sample plane");
        return backend.bind_surface(
            format, width, height, pixels.refer(pixels.context, samples.data()), 0
        );
    };
    draw.release_surface = [](void* context, oa_ref32 device, oa_ref32& handle) {
        auto& active = display(context, device);
        active.replay();
        active.backend.release_surface(handle);
    };
    draw.blit_sprite = [](void* context,
                          oa_ref32 device,
                          oa_ref32 handle,
                          const present::core::HandlerQuad& quad) {
        auto& active = display(context, device);
        active.submit(handle, quad);
    };
    draw.bind = [](void* context, oa_ref32 device, int32_t stage, oa_ref32 texture) {
        software_render_property(
            display(context, device).record, stage, static_cast<int32_t>(texture)
        );
    };
    draw.lines = [](void* context,
                    oa_ref32 device,
                    int32_t primitive,
                    std::span<const KingdomsDrawVertex> vertices) {
        auto& active = display(context, device);
        if (active.recording)
            present::scene::record_lines(
                active.world, primitive, vertices, active.places_of(vertices.size())
            );
        else
            active.backend.draw_batch(primitive, vertices, static_cast<int32_t>(vertices.size()));
        active.placed.clear();
    };
    draw.places = [](void* context, std::span<const KingdomsPoint> points) {
        screen(context).note_places(points);
    };
    return draw;
}

ui::hud::DragHooks selection_drawing(ui::hud::BattleView& view) {
    ui::hud::DragHooks draw{};
    draw.context = &view;
    draw.acquire = [](void* context) {
        const auto& h = static_cast<ui::hud::BattleView*>(context)->hooks;
        return h.acquire(h.context, h.holder(h.context));
    };
    draw.release = [](void* context) {
        const auto& h = static_cast<ui::hud::BattleView*>(context)->hooks;
        h.release(h.context, h.holder(h.context));
    };
    draw.inside =
        [](void*, const present::core::PictureRect& box, int32_t x, int32_t y) -> int32_t {
        const oa::Rect32 area{box.x1, box.y1, box.x2, box.y2};
        return oa::base::geometry::rect_contains_point(&area, x, y);
    };
    draw.radar = [](void* context) -> ui::hud::DragRadar {
        const auto& h = static_cast<ui::hud::BattleView*>(context)->hooks;
        const auto& map = h.cursor(h.context);
        return {map, map.expanded};
    };
    draw.project = [](void* context,
                      const ui::hud::Radar& map,
                      const sim::map::CellPoint& point,
                      int32_t& x,
                      int32_t& y) {
        const auto& game = static_cast<ui::hud::BattleView*>(context)->game;
        const auto pixel = ui::hud::ui_hud_project_radar_point(map.blink.panel, game, point);
        x = pixel.x;
        y = pixel.y;
    };
    draw.texture = [](void* context, oa_ref32 device, uint32_t stage, oa_ref32 picture) {
        const auto& h = static_cast<ui::hud::BattleView*>(context)->hooks;
        h.bind(h.context, device, static_cast<int32_t>(stage), picture);
    };
    draw.lines = [](void* context,
                    oa_ref32 device,
                    uint32_t kind,
                    std::span<const present::core::HandlerVertex> vertices) {
        const auto& h = static_cast<ui::hud::BattleView*>(context)->hooks;
        // The pointer band belongs to the desktop. The selection rings stay on the ground.
        auto& active = display(h.context, device);
        active.replay();
        active.backend.draw_batch(
            static_cast<int32_t>(kind), vertices, static_cast<int32_t>(vertices.size())
        );
    };
    return draw;
}

void MatchSoftware::bind_radar(ui::hud::BattleView& view, const ui::hud::Radar& panel) {
    radar = &panel;
    view.hooks.context = this;
    view.hooks.cursor = [](void* context) -> const ui::hud::Radar& {
        return *screen(context).radar;
    };
    view.hooks.frame = [](void* context, const ui::hud::Radar& current) {
        auto& active = screen(context);
        ui::hud::RadarDraw render{};
        render.draw = active.drawing();
        render.hooks.context = context;
        render.hooks.stage = render.draw.bind;
        render.hooks.primitive = render.draw.lines;
        render.hooks.picture = [](void* owner,
                                  oa_ref32 slot) -> const present::core::PictureSurface& {
            const auto& pixels = screen(owner).backend.hooks.pixels;
            return *reinterpret_cast<const present::core::PictureSurface*>(
                pixels.resolve(pixels.context, slot)
            );
        };
        render.hooks.pixels = [](void* owner, oa_ref32 slot) -> std::span<const uint8_t> {
            const auto& display = screen(owner);
            const auto& pixels = display.backend.hooks.pixels;
            const auto& panel = display.radar->blink.panel;
            // The pictures of a map in tiles have the panel's own size.
            return {
                pixels.resolve(pixels.context, slot),
                static_cast<std::size_t>(panel.width) * static_cast<std::size_t>(panel.height)
            };
        };
        render.hooks.refresh = [](void* owner, oa_ref32, oa_ref32 surface) {
            auto& display = screen(owner);
            display.backend.track_bytes(display.texture(surface));
        };
        render.tile = active.radar_tile;
        render.outline = active.radar_outline ? &*active.radar_outline : nullptr;
        render.shared = active.shared_cameras;
        ui::hud::ui_hud_draw_rect_frame(current, render);
    };
}

oa_ref32 MatchSoftware::keep_radar_tile() {
    constexpr std::size_t longest_side = 512;
    radar_tile.resize(longest_side * longest_side);
    const auto& pixels = backend.hooks.pixels;
    return pixels.refer(pixels.context, radar_tile.data());
}

void MatchSoftware::bind_input(ui::hud::BattleView& view) {
    if (view.game.input_block && view.game.input_block != input_slot)
        ui::hud::not_implemented("battle input record");
    view.game.input_block = input_slot;
    view.hooks.context = this;
    view.hooks.input = [](void* context, oa_ref32 slot) {
        if (slot != input_slot)
            ui::hud::not_implemented("battle input reference");
        ui::hud::HudDragHooks hooks{};
        hooks.context = context;
        hooks.solid = [](void* target, const present::core::PictureRect& rect, uint32_t colour) {
            present::core::ui_hud_draw_cell_quad(screen(target).drawing(), rect, colour);
        };
        hooks.line =
            [](void* target, int32_t x, int32_t y, int32_t end_x, int32_t end_y, uint32_t colour) {
                present::core::render_draw_marker_line(
                    screen(target).drawing(), {x, y}, {end_x, end_y}, colour
                );
            };
        ui::hud::ui_hud_draw_drag_marker(screen(context).drag, hooks);
    };
}

void MatchSoftware::bind_view(
    ui::hud::BattleView& view,
    MatchTerrain& map,
    std::span<const KingdomsTerrainTile> tiles,
    std::span<const uint16_t> ids,
    present::core::PictureRect area
) {
    game = &view.game;
    view.display.width = frame.width();
    view.display.height = frame.height();
    view.terrain_x = area.x1;
    view.terrain_y = area.y1;
    view.sight.frame.origin_x = area.x1;
    view.sight.frame.origin_y = area.y1;
    view.plots = map.plots;
    view.texels = map.texels;
    view.tiles = tiles;
    view.wave_a = map.wave_rates;
    view.wave_b = map.wave_phases;
    view.rows = {
        view.game.sort_columns,
        view.game.sort_rows,
        view.game.sort_unit_list,
        map.sort_units,
        map.sort_indices,
        map.sort_counts
    };
    view.hot_ids = ids;
    view.sight.words = map.sight_words;
    view.overlay.plots = view.plots;
    view.overlay.sight = map.sight_words;

    auto& h = view.hooks;
    h.context = this;
    h.holder = [](void*) { return holder_slot; };
    h.acquire = [](void* context, oa_ref32 slot) {
        if (slot != holder_slot)
            ui::hud::not_implemented("battle display holder");
        return screen(context).acquire();
    };
    h.release = [](void* context, oa_ref32 slot) {
        if (slot != holder_slot)
            ui::hud::not_implemented("battle display holder");
        screen(context).leave();
    };
    h.clip = [](void* context, oa_ref32 device, const sim::orders::CommandRect& rect) {
        auto& active = display(context, device);
        auto& frame = active.frame;
        frame.set_clip(rect.left, rect.top, rect.right, rect.bottom);
        const auto& aim = active.aim;
        oa::present::scene::FrameArea clip{
            frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()
        };
        if (aim)
            clip = {aim->reach.x1, aim->reach.y1, aim->reach.x2 + 1, aim->reach.y2 + 1};
        present::scene::fill_view(
            active.world, *active.game, frame.width(), frame.height(), clip, aim ? aim->zoom : 1.0F
        );
    };
    h.reset = [](void* context, oa_ref32 device) {
        auto& active = display(context, device);
        active.replay();
        active.recording = false;
        if (const auto drawn = std::exchange(active.world_drawn, nullptr))
            drawn(active.owner);
        active.frame.render_apply_surface_extent();
    };
    const auto draw = drawing();
    h.state = draw.set_state;
    h.pass = [](void* context, oa_ref32 device, int32_t index) {
        display(context, device).backend.set_color8(static_cast<uint32_t>(index));
    };
    h.bind = draw.bind;
    h.quad = [](void* context,
                oa_ref32 device,
                oa_ref32 texture,
                std::span<const KingdomsDrawVertex, 4> corners,
                const KingdomsUnit* unit) {
        auto& active = display(context, device);
        if (unit && active.aim) {
            // The picture is not laid pixel on pixel under this display, and the
            // plate keeps its size over it.
            active.backend.blit_sprite(
                active.texture(texture),
                std::to_array({corners[0], corners[1], corners[2], corners[3]})
            );
            return;
        }
        if (!active.recording || !unit) {
            draw_quad(active, texture, corners.data(), QuadList::layers);
            return;
        }
        // A unit's rectangle is its health plate, whose row tells the step.
        const auto& bound = active.health[active.health_bound];
        const auto step = static_cast<std::size_t>(std::lround(corners.front().v / bound.scale));
        const auto& plate = bound.plates.at(step);
        present::scene::record_plate(
            active.world,
            plate.leaf,
            {base::game_math::truncate_low32(corners.front().x) + plate.picture.origin_x,
             base::game_math::truncate_low32(corners.front().y) + plate.picture.origin_y},
            {unit->pos_x, unit->pos_y, unit->pos_z}
        );
    };
    h.lines = draw.lines;
    h.places = draw.places;

    auto& ground = view.terrain;
    ground.context = this;
    // The map looks up the holder before each of acquire and release.
    ground.begin_scene = [](void* context) {
        auto& active = screen(context);
        active.terrain_holder = &active.holder;
        retain_visible_ground(active.owner);
    };
    ground.device = [](void* context) -> void* {
        auto& active = screen(context);
        if (!active.terrain_holder)
            ui::hud::not_implemented("terrain display holder");
        const auto device = active.acquire();
        return &display(context, device).backend;
    };
    ground.begin_pass = [](void* context, int32_t state) {
        screen(context).backend.set_state(state);
    };
    ground.detail_ready = [](void*, int32_t query) {
        return present::core::SoftwareBackend::query_value(query);
    };
    ground.draw_textured = [](void* context, int32_t texture, const KingdomsDrawVertex* corners) {
        if (texture == 0) {
            // Ground without a picture is black.
            constexpr uint32_t black = 0xff000000;
            std::array<KingdomsDrawVertex, 4> bare;
            std::copy_n(corners, bare.size(), bare.begin());
            for (auto& corner : bare)
                corner.colour = black;
            draw_quad(screen(context), 0, bare.data(), QuadList::ground);
            return;
        }
        draw_quad(screen(context), static_cast<oa_ref32>(texture), corners, QuadList::ground);
    };
    ground.end_scene = [](void* context) {
        auto& active = screen(context);
        active.leave();
        active.terrain_holder = nullptr;
        active.replay();
    };
}

} // namespace oa::kingdoms::app
