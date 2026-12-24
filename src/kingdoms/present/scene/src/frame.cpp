// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/frame.hpp"

#include "oa/kingdoms/present/scene/device_state.hpp"
#include "oa/base/game_math.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/present/effects_shared/effects.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace oa::kingdoms::present::scene {
namespace {

using base::game_math::truncate_low32;
using oa::present::scene::BoltDraw;
using oa::present::scene::Draw;
using oa::present::scene::DrawKind;
using oa::present::scene::FramePoint;
using oa::present::scene::LineDraw;
using oa::present::scene::RingDraw;
using oa::present::scene::SpriteDraw;

constexpr uint32_t mark_bit = 1u << 31;
constexpr int32_t fixed_bits = 16;

/// Appends one draw of a list and its place in the frame's order.
template <class Item>
void append(KingdomsFrame& frame, DrawKind kind, std::vector<Item>& list, const Item& item) {
    frame.draws.push_back({kind, static_cast<uint32_t>(list.size())});
    list.push_back(item);
}

/// Reduces a vertex's colour to the device's bits, as the player sees them.
oa::present::scene::Rgb ink(uint32_t colour) noexcept {
    return widen_sample(
        palette::pack_sample(
            static_cast<uint8_t>(colour >> 16),
            static_cast<uint8_t>(colour >> 8),
            static_cast<uint8_t>(colour)
        )
    );
}

/// Returns the frame pixel that shows the middle of a map pixel at the view's scale.
///
/// @param frame the frame, whose view holds the scale
/// @param place the map pixel, counted from the camera
FramePoint shown_at(const KingdomsFrame& frame, FramePoint place) noexcept {
    const double scale = frame.view.scale;
    if (scale == 1.0)
        return place;
    constexpr double middle = 0.5;
    const auto shown = [&](int32_t pixel) {
        return truncate_low32(std::floor((pixel + middle) * scale));
    };
    return {shown(place.x), shown(place.y)};
}

/// Returns the first frame pixel of a map pixel at the view's scale.
int32_t first_shown(const KingdomsFrame& frame, int32_t pixel) noexcept {
    const double scale = frame.view.scale;
    return scale == 1.0 ? pixel : truncate_low32(std::floor(pixel * scale));
}

/// Turns map pixels into the shared record's 16.16 with 32-bit wrap.
int32_t fixed(int32_t pixels) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(pixels) << fixed_bits);
}

/// Returns a map place as the shared record holds it.
oa::present::scene::FixedPoint map_place(const KingdomsPoint& point) noexcept {
    return {point.x, point.y, point.z};
}

/// Hands a point the device would draw to the shared effect draws, as a
/// square of one pixel with its place in the world.
/// @param place where it is in the world, or null for the map's floor under it
void record_point(
    KingdomsFrame& frame, const core::HandlerVertex& vertex, const KingdomsPoint* place
) {
    const auto& clip = frame.view.clip;
    const double x = vertex.x;
    const double y = vertex.y;
    const bool inside = x >= clip.left && x < clip.right && y >= clip.top && y < clip.bottom;
    if (!inside || !(vertex.colour & mark_bit))
        return;
    oa::present::effects::EffectItem pixel{};
    pixel.kind = oa::present::effects::EffectKind::pixel;
    const int32_t column = truncate_low32(x);
    const int32_t row = truncate_low32(y);
    pixel.left = first_shown(frame, column);
    pixel.top = first_shown(frame, row);
    pixel.right = std::max(pixel.left + 1, first_shown(frame, column + 1));
    pixel.bottom = std::max(pixel.top + 1, first_shown(frame, row + 1));
    pixel.color = ink(vertex.colour);
    if (place) {
        pixel.world = map_place(*place);
    } else {
        pixel.world = {fixed(column + frame.view.camera_x), 0, fixed(row + frame.view.camera_y)};
        ++frame.unplaced_points;
    }
    // The colour is the device's own, and the device draws a point only with its mark.
    oa::present::effects::EffectTables tables{};
    tables.marked = true;
    oa::present::effects::dispatch_effects(frame, {&pixel, 1}, tables);
}

/// A line takes the colour of the end it arrives at. Its ends are map pixels
/// from the camera, as a selection box's are, which every backend draws at the
/// view's scale.
void record_line(
    KingdomsFrame& frame,
    std::span<const core::HandlerVertex, 2> ends,
    std::span<const KingdomsPoint> places
) {
    const auto& from = ends[0];
    const auto& to = ends[1];
    LineDraw line{
        truncate_low32(from.x),
        truncate_low32(from.y),
        truncate_low32(to.x),
        truncate_low32(to.y),
        ink(to.colour),
        (to.colour & mark_bit) != 0
    };
    if (!places.empty())
        line.world = {map_place(places[0]), map_place(places[1])};
    append(frame, DrawKind::selection_line, frame.lines, line);
}

/// The map pixel a vertex is drawn at, counted from the camera.
FramePoint pixel(const core::HandlerVertex& vertex) noexcept {
    return {truncate_low32(vertex.x), truncate_low32(vertex.y)};
}

bool marked(const core::HandlerVertex& vertex) noexcept {
    return (vertex.colour & mark_bit) != 0;
}

/// Appends a point of a ring or a bolt.
///
/// @param place the map pixel it is drawn at, counted from the camera
/// @param places where the batch's vertices are in the world, or none
/// @param vertex its vertex in the batch. One with no place lies on the map
///     pixel it shows over; the sums wrap, as the frame's places do
void append_path_point(
    KingdomsFrame& frame,
    FramePoint place,
    std::span<const KingdomsPoint> places,
    std::size_t vertex
) {
    if (vertex < places.size()) {
        frame.path_points.push_back({shown_at(frame, place), map_place(places[vertex])});
        return;
    }
    const auto on_map = [](int32_t shown, int32_t camera) {
        const auto sum = static_cast<uint32_t>(shown) + static_cast<uint32_t>(camera);
        return fixed(static_cast<int32_t>(sum));
    };
    const auto& view = frame.view;
    frame.path_points.push_back(
        {shown_at(frame, place),
         {on_map(place.x, view.camera_x), 0, on_map(place.y, view.camera_y)}}
    );
    ++frame.unplaced_points;
}

/// What the walk of one picture needs at each of its leaves.
struct SpriteWalk {
    KingdomsFrame& frame;
    const SpriteRequest& request;
    core::SoftwareBackend& backend;
    const DevicePictures& pictures;
    KingdomsDrawHolder holder{0, 0, 1};
    oa_ref32 fan{}; ///< the texture bound for a picture drawn as a fan

    static SpriteWalk& of(void* context) { return *static_cast<SpriteWalk*>(context); }

    /// Records the leaf whose texture is about to be drawn.
    /// @param texture its texture
    /// @param colour the corners' colour, whose highest byte is the fade
    /// @param mixes the device's blend state applies to it
    void leaf(oa_ref32 texture, uint32_t colour, bool mixes) {
        const auto& picture = pictures.leaf(pictures.context, texture);
        const auto& state = backend.record;
        const bool weighted = mixes && state.weighted_blend;
        const bool half = mixes && !weighted && state.blend_enabled;
        const bool stands = mixes && !request.lies &&
                            ((request.elevation && !half && !weighted) ||
                             (request.attached && (half || (weighted && request.scenery))));
        std::optional<oa::present::scene::FixedPoint> world;
        if (request.elevation) {
            const auto height = *request.elevation;
            world = oa::present::scene::FixedPoint{
                fixed(request.at.x + frame.view.camera_x),
                fixed(height),
                fixed(request.at.y + frame.view.camera_y + (height >> 1))
            };
        } else if (request.place) {
            world = map_place(*request.place);
        }
        // What stands over the units faces the camera, clear of the ground.
        const bool level = stands && request.label;
        if (level)
            frame.labels.push_back(static_cast<uint32_t>(frame.sprites.size()));
        if (request.effect) {
            // A layer of an effect both games draw goes to the frame as theirs do.
            oa::present::effects::EffectItem item{};
            item.kind = oa::present::effects::EffectKind::sprite;
            item.picture = picture.frame;
            item.packed = picture.packed;
            item.use = picture.use;
            item.key = reinterpret_cast<uintptr_t>(&picture);
            item.name = &picture.name;
            item.place = {request.at.x, request.at.y};
            item.terrain_decal = !stands;
            item.half = half;
            if (weighted)
                item.opacity = static_cast<uint8_t>(colour >> 24);
            item.in_world = world.has_value();
            if (world)
                item.world = *world;
            item.surface_effect = level;
            oa::present::effects::dispatch_effects(frame, {&item, 1}, {});
            return;
        }
        SpriteDraw draw{};
        draw.frame = picture.frame;
        draw.packed = picture.packed;
        draw.use = picture.use;
        draw.key = reinterpret_cast<uintptr_t>(&picture);
        draw.name = &picture.name;
        draw.place = {request.at.x, request.at.y};
        draw.terrain_decal = !stands;
        if (weighted)
            draw.opacity = static_cast<uint8_t>(colour >> 24);
        draw.world_position = world;
        draw.surface_effect = level;
        draw.grounded = request.scenery && request.elevation;
        append(frame, half ? DrawKind::blended_sprite : DrawKind::sprite, frame.sprites, draw);
    }
};

} // namespace

oa::present::scene::Rgb widen_sample(uint16_t sample) noexcept {
    const auto shown = output::display_rgb565(sample);
    return {
        static_cast<uint8_t>(shown >> 16),
        static_cast<uint8_t>(shown >> 8),
        static_cast<uint8_t>(shown)
    };
}

uint16_t pack_colour(const oa::present::scene::Rgb& colour, bool marked) noexcept {
    return marked ? palette::pack_opaque(colour[0], colour[1], colour[2])
                  : palette::pack_sample(colour[0], colour[1], colour[2]);
}

void clear_frame(KingdomsFrame& frame) noexcept {
    frame.draws.clear();
    frame.squares.clear();
    frame.spatial_particles.clear();
    frame.sprites.clear();
    frame.lines.clear();
    frame.path_points.clear();
    frame.rings.clear();
    frame.bolts.clear();
    frame.meshes.clear();
    frame.mesh_pieces.clear();
    frame.projectiles.clear();
    frame.points.clear();
    frame.unplaced_points = 0;
    ++frame.revision;
    frame.ground.clear();
    frame.layers.clear();
    frame.shroud.clear();
    frame.labels.clear();
    frame.shimmers.clear();
    frame.pictures.clear();
    frame.shadow_rows.clear();
    frame.fog_tiles.clear();
    frame.fog = {};
    frame.fog_start = std::numeric_limits<std::size_t>::max();
}

void fill_view(
    KingdomsFrame& frame,
    const KingdomsGame& game,
    int32_t width,
    int32_t height,
    const oa::present::scene::FrameArea& clip,
    float scale
) noexcept {
    oa::present::scene::View view{};
    view.camera_x = game.view_x;
    view.camera_y = game.view_y;
    view.width = width;
    view.height = height;
    view.clip = clip;
    view.scale = scale;
    view.shown_map = {
        -game.view_x, -game.view_y, game.screen_div_x - game.view_x, game.screen_div_y - game.view_y
    };
    view.sea_level = static_cast<int32_t>(game.sea_level);
    frame.view = view;
    frame.shown_map_width = game.screen_div_x;
    frame.shown_map_height = game.screen_div_y;
}

void record_lines(
    KingdomsFrame& frame,
    int32_t primitive,
    std::span<const core::HandlerVertex> vertices,
    std::span<const KingdomsPoint> places
) {
    const auto line = [&](std::size_t from) {
        record_line(
            frame,
            vertices.subspan(from).first<2>(),
            from + 2 <= places.size() ? places.subspan(from, 2) : std::span<const KingdomsPoint>{}
        );
    };
    constexpr int32_t points = 1;
    constexpr int32_t pairs = 2;
    constexpr int32_t strip = 3;
    switch (primitive) {
    case points:
        for (std::size_t i = 0; i < vertices.size(); ++i)
            record_point(frame, vertices[i], i < places.size() ? &places[i] : nullptr);
        break;
    case pairs:
        for (std::size_t i = 1; i < vertices.size(); i += 2)
            line(i - 1);
        break;
    case strip:
        for (std::size_t i = 1; i < vertices.size(); ++i)
            line(i - 1);
        break;
    default:
        break;
    }
}

bool record_ring(
    KingdomsFrame& frame,
    int32_t primitive,
    std::span<const core::HandlerVertex> vertices,
    std::span<const KingdomsPoint> places
) {
    constexpr int32_t pairs = 2;
    constexpr int32_t strip = 3;
    if (primitive != pairs && primitive != strip)
        return false;
    const std::size_t step = primitive == pairs ? 2 : 1;
    RingDraw* ring = nullptr;
    for (std::size_t i = 1; i < vertices.size(); i += step) {
        const auto& to = vertices[i];
        const auto colour = ink(to.colour);
        if (!ring || ring->color != colour || ring->marked != marked(to)) {
            const auto first = static_cast<uint32_t>(frame.path_points.size());
            append(frame, DrawKind::ring, frame.rings, RingDraw{first, 0, colour, marked(to)});
            ring = &frame.rings.back();
        }
        append_path_point(frame, pixel(vertices[i - 1]), places, i - 1);
        append_path_point(frame, pixel(to), places, i);
        ring->count += 2;
    }
    return true;
}

bool record_bolt_step(
    KingdomsFrame& frame,
    int32_t primitive,
    std::span<const core::HandlerVertex> vertices,
    std::span<const KingdomsPoint> places
) {
    constexpr int32_t pairs = 2;
    constexpr std::size_t step_points = 10;
    if (primitive != pairs || vertices.size() != step_points)
        return false;
    const auto from = pixel(vertices[0]);
    const auto to = pixel(vertices[1]);
    const BoltDraw step{
        static_cast<uint32_t>(frame.path_points.size()),
        2,
        ink(vertices[1].colour),
        ink(vertices[3].colour),
        ink(vertices[7].colour),
        marked(vertices[1])
    };
    // The batch must be the five lines every backend draws for the step.
    bool same = true;
    std::size_t next = 0;
    oa::present::effects::draw_bolt_lines(
        from,
        to,
        step.inner,
        step.middle,
        step.outer,
        [&](FramePoint a, FramePoint b, const oa::present::scene::Rgb& colour) {
            const auto& start = vertices[next++];
            const auto& end = vertices[next++];
            const auto at = pixel(start);
            const auto reached = pixel(end);
            same = same && at.x == a.x && at.y == a.y && reached.x == b.x && reached.y == b.y &&
                   ink(end.colour) == colour && marked(end) == step.marked;
        }
    );
    if (!same)
        return false;
    // The step goes on from the bolt that was drawn last, if it ends here.
    if (!frame.bolts.empty() && frame.draws.back().kind == DrawKind::bolt) {
        auto& last = frame.bolts.back();
        const auto& end = frame.path_points.back().place;
        const auto start = shown_at(frame, from);
        if (end.x == start.x && end.y == start.y && last.inner == step.inner &&
            last.middle == step.middle && last.outer == step.outer && last.marked == step.marked) {
            append_path_point(frame, to, places, 1);
            ++last.count;
            return true;
        }
    }
    append(frame, DrawKind::bolt, frame.bolts, step);
    append_path_point(frame, from, places, 0);
    append_path_point(frame, to, places, 1);
    return true;
}

void record_quad(
    KingdomsFrame& frame,
    QuadList list,
    oa_ref32 texture,
    const core::HandlerQuad& quad,
    const KingdomsSoftwareBackend& record
) {
    DeviceQuad entry{};
    entry.vertices = quad;
    entry.texture = texture;
    entry.blend = record.blend_enabled;
    entry.weighted = record.weighted_blend;
    entry.keyed = record.key_enabled;
    entry.index_key = record.index_key;
    entry.sample_key = record.sample_key;
    switch (list) {
    case QuadList::ground:
        frame.ground.push_back(entry);
        break;
    case QuadList::layers:
        append(frame, DrawKind::commit, frame.layers, entry);
        break;
    case QuadList::shroud:
        frame.shroud.push_back(entry);
        break;
    }
}

void record_plate(
    KingdomsFrame& frame, const LeafPicture& plate, core::PicturePoint at, const KingdomsPoint& unit
) {
    SpriteDraw draw{};
    draw.frame = plate.frame;
    draw.packed = plate.packed;
    draw.use = plate.use;
    draw.key = reinterpret_cast<uintptr_t>(&plate);
    draw.place = {at.x, at.y};
    draw.world_position = oa::present::scene::FixedPoint{unit.x, unit.y, unit.z};
    frame.labels.push_back(static_cast<uint32_t>(frame.sprites.size()));
    append(frame, DrawKind::sprite, frame.sprites, draw);
}

void record_sprite(
    KingdomsFrame& frame,
    const core::Picture& picture,
    const SpriteRequest& request,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures
) {
    SpriteWalk walk{frame, request, backend, pictures};
    auto scene = device_scene<SpriteWalk>(walk);
    scene.draw.bind = [](void* context, oa_ref32, int32_t stage, oa_ref32 value) {
        constexpr int32_t texture_stage = 1;
        if (stage == texture_stage)
            SpriteWalk::of(context).fan = value;
    };
    scene.draw.lines =
        [](void* context, oa_ref32, int32_t, std::span<const core::HandlerVertex> corners) {
            auto& current = SpriteWalk::of(context);
            current.leaf(current.fan, corners.front().colour, false);
        };
    scene.draw.blit_sprite =
        [](void* context, oa_ref32, oa_ref32 texture, const core::HandlerQuad& quad) {
            SpriteWalk::of(context).leaf(texture, quad.front().colour, true);
        };
    core::ui_hud_draw_scene_node(
        scene, picture, request.at, request.shadow, request.fade, request.alpha
    );
}

const LeafPicture& leaf_of(const SpriteDraw& sprite) noexcept {
    return *reinterpret_cast<const LeafPicture*>(static_cast<uintptr_t>(sprite.key));
}

} // namespace oa::kingdoms::present::scene
