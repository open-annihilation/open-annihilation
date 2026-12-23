// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/view/projection.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/present/drawing/bitmap.hpp"
#include "oa/kingdoms/present/view.hpp"
#include "oa/sim/selection_shared.hpp"

#include <algorithm>
#include <vector>

namespace oa::kingdoms::present::view {
using oa::base::game_math::wrap_sub;

namespace {
namespace battle = sim::core::battle;
using core::PicturePoint;
using sim::map::CellPoint;
using sim::visibility::world_short;

constexpr unsigned fraction_bits = 16;
constexpr unsigned cell_shift = 20;
constexpr uint8_t blended = 1;
constexpr uint8_t plain = 0;

using core::require_hook;

} // namespace

/// Projects the integral parts of a world point, halving height toward minus infinity.
PicturePoint project_world_point(const KingdomsGame& game, CellPoint point) noexcept {
    return {
        wrap_sub(world_short(point.x), game.view_x),
        oa::base::geometry::whole_view_row(point.y, point.z, game.view_y)
    };
}

CellPoint
unproject_point(PicturePoint screen, int32_t height, int32_t origin_x, int32_t origin_z) noexcept {
    constexpr int fraction_bits = 16;
    const auto whole = [](int32_t pixels) {
        return static_cast<int32_t>(static_cast<uint32_t>(pixels) << fraction_bits);
    };
    const auto raised = oa::base::geometry::view_pixel(height) >> 1;
    return {whole(screen.x + origin_x), height, whole(screen.y + origin_z + raised)};
}

namespace {
/// Clips the projected center unless the caller has tested the world position.
void draw_cursor(
    const KingdomsGame& game,
    const Rect32* clip,
    CellPoint position,
    KingdomsFeatureCursor cursor,
    uint8_t blend,
    const SpriteHooks& hooks
) {
    const auto p = project_world_point(game, position);
    if (clip && !base::geometry::rect_contains_point(clip, p.x, p.y))
        return;
    oa::sim::sprite_animation::Cursor animation{};
    animation.frame_index = cursor.frame;
    if (cursor.sequence)
        animation.sequence = &require_hook(hooks.sequence, "sequence", not_implemented)(
            hooks.context, cursor.sequence
        );
    const auto* frame = oa::sim::sprite_animation::current_frame(animation);
    // Only the visible world list has already tested the sprite in map space.
    if (!clip && hooks.standing)
        hooks.standing(hooks.context, frame, p.x, p.y, world_short(position.y));
    else if (blend && hooks.blended)
        hooks.blended(hooks.context, frame, p.x, p.y, world_short(position.y));
    else {
        if (hooks.place)
            hooks.place(hooks.context, position);
        require_hook(hooks.draw, "draw_scene_node", not_implemented)(
            hooks.context, frame, p.x, p.y, blend, 0, 0
        );
    }
}
} // namespace

void render_list_playfield_units(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    Rect32 clip,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    std::span<const sim::map::MapPlot> plots,
    const sim::visibility::SightBuffers& sight,
    std::span<uint16_t> ids
) {
    constexpr uint32_t occupancy = 3;
    constexpr uint32_t airborne = 1;
    if (game.unit_array_end < game.unit_array_begin) {
        game.hot_index = 0;
        return;
    }
    const auto count = (game.unit_array_end - game.unit_array_begin) / sizeof(KingdomsUnit) + 1;
    if (count > units.size())
        not_implemented("playfield unit range");
    game.hot_index = oa::sim::selection_shared::collect_visible_units(
        units.data(),
        static_cast<uint32_t>(count),
        clip,
        game.view_x,
        game.view_y,
        [&](const KingdomsUnit& unit, const auto& inside) {
            if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
                return false;
            if (unit.def >= definitions.size())
                not_implemented("playfield unit definition");
            const auto& def = definitions[unit.def];
            const sim::map::MapPlot* plot = nullptr;
            if ((unit.flags & occupancy) != airborne)
                plot = sim::map::map_plot_cell_at_world(
                    game, plots, {unit.pos_x, unit.pos_y, unit.pos_z}
                );
            if (!inside(
                    world_short(unit.pos_x),
                    world_short(unit.pos_y),
                    world_short(unit.pos_z),
                    world_short(def.extent_min_x),
                    world_short(def.extent_min_y),
                    world_short(def.extent_min_z),
                    world_short(def.extent_max_x),
                    world_short(def.extent_or_model),
                    world_short(def.extent_max_z),
                    plot
                ))
                return false;
            return unit.seat_byte == game.periodic_seat ||
                   sim::visibility::ui_hud_format_unit_number(
                       game, game.periodic_seat, unit, def, settings, sight
                   );
        },
        [&](const KingdomsUnit& unit, uint32_t index) {
            if (index >= ids.size())
                not_implemented("playfield unit list full");
            ids[index] = unit.slot_index;
        }
    );
}

bool render_point_batch_visible(
    const KingdomsGame& game, Rect32 clip, ParticlePoint& point
) noexcept {
    point.screen = project_world_point(game, point.position);
    return base::geometry::rect_contains_point(&clip, point.screen.x, point.screen.y);
}

bool render_spray_point_visible(
    const KingdomsGame& game, Rect32 clip, ParticlePoint& point
) noexcept {
    return render_point_batch_visible(game, clip, point);
}

bool render_particle_point_visible(
    const KingdomsGame& game, Rect32 clip, ParticlePoint& point
) noexcept {
    return render_point_batch_visible(game, clip, point);
}

void draw_visible_sprite(
    const KingdomsGame& game, const WorldSprite& sprite, const SpriteHooks& hooks
) {
    draw_cursor(game, nullptr, sprite.position, sprite.cursor, plain, hooks);
}

void render_blit_world_sprite(
    const KingdomsGame& game, Rect32 clip, const WorldSprite& sprite, const SpriteHooks& hooks
) {
    draw_cursor(game, &clip, sprite.position, sprite.cursor, blended, hooks);
}

void render_blit_keyed_sprite(
    const KingdomsGame& game, Rect32 clip, const KeyedSprite& sprite, const SpriteHooks& hooks
) {
    draw_cursor(game, &clip, sprite.position, sprite.cursor, plain, hooks);
}

void render_blit_timed_sprite(
    const KingdomsGame& game, Rect32 clip, const TimedSprite& sprite, const SpriteHooks& hooks
) {
    const auto p = project_world_point(game, sprite.position);
    if (!base::geometry::rect_contains_point(&clip, p.x, p.y))
        return;
    const auto& frames =
        require_hook(hooks.sequence, "sequence", not_implemented)(hooks.context, sprite.sequence)
            .frames;
    const uint32_t elapsed =
        static_cast<uint32_t>(sprite.total) - static_cast<uint32_t>(sprite.remaining);
    const auto scaled = static_cast<int32_t>(elapsed * static_cast<uint16_t>(frames.size()));
    if (!sprite.total)
        not_implemented("zero circle duration");
    const auto index = static_cast<int64_t>(scaled) / sprite.total;
    if (static_cast<uint64_t>(index) >= frames.size())
        not_implemented("circle frame");
    require_hook(hooks.draw, "draw_scene_node", not_implemented)(
        hooks.context, &frames[static_cast<size_t>(index)], p.x, p.y, blended, 0, 0
    );
}

void render_draw_due_sprite(
    const KingdomsGame& game,
    Rect32 clip,
    std::span<const sim::map::MapPlot> plots,
    DueSprite& sprite,
    const SpriteHooks& hooks
) {
    if (sprite.tick > game.sim_tick)
        return;
    auto position = sprite.position;
    const auto height = sim::map::map_ground_height(game, plots, position);
    position.y = static_cast<int32_t>(static_cast<uint32_t>(height) << fraction_bits);
    sprite.position.y = position.y;
    draw_cursor(game, &clip, position, sprite.cursor, plain, hooks);
}

bool render_project_unit_quad(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    const KingdomsUnit& unit,
    PicturePoint mouse,
    const ModelHooks& hooks
) {
    auto& loaded =
        require_hook(hooks.definition, "definition", not_implemented)(hooks.context, unit.def);
    auto& def = loaded.def;
    if (!def.model) {
        require_hook(hooks.prepare, "prepare_models", not_implemented)(hooks.context);
        const auto& name = loaded.assets.object_name;
        const char* key = def.object_name && !name.empty() ? name.c_str() : def.unitname;
        def.model = require_hook(hooks.load, "load_model", not_implemented)(hooks.context, key);
        def.extent_or_model =
            require_hook(hooks.extent, "render_max_piece_extent", not_implemented)(
                hooks.context, def.model
            );
    }
    battle::AxisVector low{}, high{};
    require_hook(hooks.bounds, "render_node_bounds", not_implemented)(
        hooks.context, def.model, low, high, 0
    );
    const battle::AxisVector corners[] = {
        low, {high.x, low.y, low.z}, {high.x, low.y, high.z}, {low.x, low.y, high.z}
    };
    const battle::AxisAngles angles{
        static_cast<int16_t>(unit.bank),
        static_cast<int16_t>(unit.heading),
        static_cast<int16_t>(unit.pitch)
    };
    const uint32_t x =
        static_cast<uint32_t>(unit.pos_x) - (static_cast<uint32_t>(game.view_x) << fraction_bits);
    const uint32_t z =
        static_cast<uint32_t>(unit.pos_z) - (static_cast<uint32_t>(game.view_y) << fraction_bits);
    PicturePoint points[std::size(corners)]{};
    auto* next = points;
    for (const auto& corner : corners) {
        battle::AxisVector rotated{};
        battle::sim_rotate_vector_three_axes(corner, rotated, angles);
        const auto height = static_cast<int32_t>(
            static_cast<uint32_t>(unit.pos_y) + static_cast<uint32_t>(rotated.y)
        );
        *next++ = {
            world_short(static_cast<int32_t>(x + static_cast<uint32_t>(rotated.x))),
            oa::base::geometry::whole_view_row(
                height, static_cast<int32_t>(z - static_cast<uint32_t>(rotated.z))
            )
        };
    }
    if (!core::render_point_in_polygon(
            points, static_cast<int32_t>(std::size(points)), mouse.x, mouse.y
        ))
        return false;
    const auto* plot =
        sim::map::map_plot_cell_at_world(game, plots, {game.point_x, game.point_z, game.point_y});
    constexpr uint16_t obscured = 0x2000;
    constexpr uint8_t hidden_on_marked_plot = 4;
    return !plot || !(plot->marks & obscured) || !(unit.script_bits & hidden_on_marked_plot);
}

void render_pick_hovered_feature(
    KingdomsGame& game,
    Rect32 clip,
    std::span<const sim::map::MapPlot> plots,
    PicturePoint mouse,
    sim::map::CellIndex& cell,
    const RadarHooks& hooks
) {
    constexpr uint32_t on_radar = 1;
    constexpr uint32_t on_field = 2;
    constexpr uint32_t active = 4;
    constexpr uint32_t bypass_radar = 8;
    uint8_t expanded{};
    const auto& area = require_hook(hooks.radar, "radar", not_implemented)(hooks.context, expanded);
    PicturePoint pixel{};
    if (!expanded &&
        (!static_cast<uint8_t>(sim::orders::command_rect_contains(area, mouse.x, mouse.y)) ||
         (game.command_flags & bypass_radar))) {
        const auto from_view =
            [](int32_t origin, int32_t value, int32_t near_edge, int32_t far_edge) {
                const auto clamped = std::min(std::max(value, near_edge), far_edge);
                return static_cast<int32_t>(
                    static_cast<uint32_t>(origin) - static_cast<uint32_t>(near_edge) +
                    static_cast<uint32_t>(clamped)
                );
            };
        pixel = {
            from_view(game.view_x, mouse.x, clip.x1, clip.x2),
            from_view(game.view_y, mouse.y, clip.y1, clip.y2)
        };
        game.command_flags &= ~(on_radar | on_field);
        if (base::geometry::rect_contains_point(&clip, mouse.x, mouse.y))
            game.command_flags |= on_field;
    } else {
        pixel = require_hook(hooks.project, "render_project_widget_to_world", not_implemented)(
            hooks.context, area, mouse
        );
        pixel.x = pixel.x < 0 ? 0 : std::min(pixel.x, static_cast<int32_t>(game.screen_div_x));
        pixel.y = pixel.y < 0 ? 0 : std::min(pixel.y, static_cast<int32_t>(game.screen_div_y));
        game.command_flags = (game.command_flags | on_radar) & ~on_field;
    }
    game.command_flags = (game.command_flags & ~active) |
                         ((game.command_flags & (on_radar | on_field)) ? active : 0u);
    CellPoint picked{};
    sim::map::map_pick_point_on_height(game, plots, pixel.x, pixel.y, picked);
    game.point_x = picked.x;
    game.point_z = picked.y;
    game.point_y = picked.z;
    cell.x = static_cast<int16_t>(static_cast<uint32_t>(picked.x) >> cell_shift);
    cell.z = static_cast<int16_t>(static_cast<uint32_t>(picked.z) >> cell_shift);
    const auto* plot = sim::map::map_plot_cell(game, plots, cell.x, cell.z);
    game.hover_feature = plot ? sim::map::feature_index(game, *plot) : sim::map::feature_none;
}

namespace {
using PosterWriter =
    oa::present::drawing::BitmapWriter<oa::present::drawing::BitmapLayout::tiled_bgr>;
constexpr int32_t tile_pixels = 16;

/// Refills sight with the current match settings.
void refresh(const CaptureState& state) {
    sim::visibility::refill_sight(
        state.game,
        state.match,
        state.units.begin,
        state.units.end,
        state.sight.buffers,
        state.queue,
        state.sight
    );
}

/// Rebuilds the visible unit list and draws the frame.
void draw_view(const CaptureHooks& hooks, int32_t interface_visible) {
    require_hook(hooks.list_units, "render_list_playfield_units", not_implemented)(hooks.context);
    require_hook(hooks.draw, "ui_hud_refresh_ingame_desktop", not_implemented)(
        hooks.context, 1, interface_visible
    );
}

} // namespace

namespace detail {
std::ofstream open_bitmap(
    std::string_view folder, std::string_view stem, CaptureRegion region, const CaptureHooks& hooks
) {
    const auto path = require_hook(hooks.numbered, "numbered_file", not_implemented)(
        hooks.context, folder, stem, "bmp"
    );
    std::ofstream file(path, std::ios::binary);
    if (file)
        PosterWriter{region.width, region.height}.begin(file);
    return file;
}

TileScene::TileScene(
    std::ofstream& file, CaptureRegion region, const CaptureState& state, const CaptureHooks& hooks
) noexcept
    : state_(state), hooks_(hooks), file_(file), region_(region),
      width_(static_cast<int32_t>(static_cast<uint32_t>(state.columns) * tile_pixels)),
      height_(static_cast<int32_t>(static_cast<uint32_t>(state.rows) * tile_pixels)) {
}

void TileScene::enter() {
    start_ = file_.tellp();
    refresh(state_);
    if (width_ <= 0 || height_ <= 0)
        not_implemented("empty playfield");
    pixels_.resize(static_cast<size_t>(width_) * static_cast<size_t>(height_));
    require_hook(hooks_.acquire, "acquire_display", not_implemented)(hooks_.context);
    require_hook(hooks_.begin, "begin_frame", not_implemented)(hooks_.context);
    require_hook(hooks_.lock, "lock_frame", not_implemented)(hooks_.context);
    constexpr int32_t capture_pass = 9;
    require_hook(hooks_.select_pass, "select_pass", not_implemented)(hooks_.context, capture_pass);
    state_.capturing = 1;
}

oa::present::drawing::PosterPoint TileScene::view(int32_t x, int32_t y) {
    require_hook(hooks_.move, "render_set_view_or_target", not_implemented)(
        hooks_.context, state_.game, x, y, 0
    );
    draw_view(hooks_, 0);
    require_hook(hooks_.read, "read_pixels", not_implemented)(
        hooks_.context, state_.clip.x1, state_.clip.y1, width_, height_, pixels_
    );
    return {state_.game.view_x, state_.game.view_y};
}

void TileScene::tile(const oa::present::drawing::PosterTile& drawn) {
    // A camera held back by the map's edge leaves the tile further along the
    // view; one that stands past the tile's first column has none of it.
    const int64_t dx = int64_t{drawn.area.left} - drawn.view_left;
    if (dx < 0 || dx > width_)
        return;
    const auto count = std::min<int64_t>(drawn.area.width, width_ - dx);
    // The rows are the view's first ones wherever the camera stands; one held
    // back only leaves fewer of them.
    const auto rows =
        std::min<int64_t>(drawn.area.height, height_ - (int64_t{drawn.area.top} - drawn.view_top));
    if (rows <= 0 || count <= 0)
        return;
    const CaptureRegion area{
        drawn.area.left, drawn.area.top, static_cast<int32_t>(count), static_cast<int32_t>(rows)
    };
    PosterWriter{region_.width, region_.height}.rows(
        file_, start_, area, pixels_.data() + dx, width_
    );
}

void TileScene::leave() {
    state_.capturing = 0;
    file_.close();
}

void restore_view(
    const CaptureState& state, PicturePoint origin, uint16_t pause, const CaptureHooks& hooks
) {
    require_hook(hooks.move, "render_set_view_or_target", not_implemented)(
        hooks.context, state.game, origin.x, origin.y, 0
    );
    state.game.pause_bit =
        static_cast<uint16_t>((state.game.pause_bit & ~OA_KINGDOMS_PAUSE_BIT) | pause);
    refresh(state);
    draw_view(hooks, 1);
    require_hook(hooks.unlock, "unlock_frame", not_implemented)(hooks.context);
    require_hook(hooks.end, "end_frame", not_implemented)(hooks.context);
    require_hook(hooks.release, "release_display", not_implemented)(hooks.context);
}
} // namespace detail

std::span<const std::string_view> projection_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_center_view_on_commander",
    };
    return names;
}
} // namespace oa::kingdoms::present::view
