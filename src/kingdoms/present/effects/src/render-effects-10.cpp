// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/effects.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/orders/order_reach.hpp"

#include <array>
#include <cmath>
#include <cstring>
#include <utility>

namespace oa::kingdoms::present::effects {
using oa::base::game_math::wrap_abs;
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;

namespace {

using core::HandlerVertex;
using core::PicturePoint;
using sim::map::CellPoint;
namespace battle = sim::core::battle;
namespace math = base::game_math;

constexpr uint32_t texture = 1;
constexpr uint32_t magnify = 17;
constexpr uint32_t minify = 18;
constexpr uint32_t source_blend = 19;
constexpr uint32_t destination_blend = 20;
constexpr uint32_t texture_blend = 21;
constexpr uint32_t alpha_blend = 27;
constexpr uint32_t linear = 2;
constexpr uint32_t nearest = 1;
constexpr uint32_t decal = 1;
constexpr uint32_t modulate = 2;
constexpr uint32_t source_alpha = 5;
constexpr uint32_t inverse_source_alpha = 6;
constexpr int32_t plain_lines = 4;
constexpr uint32_t line_list = 2;
constexpr uint32_t triangle_fan = 6;
constexpr uint32_t white = 0xffffffffu;
constexpr int32_t margin = 500;
constexpr uint32_t point_target = 0x7fffffffu;
constexpr int32_t fixed_unit = 65536;
constexpr int32_t full_turn = 65536;
constexpr int32_t sample_range = base::rand15::kRand15Max + 1;

using core::require_hook;

/// Measures a truncated screen delta, keeping the signed minimum on overflow.
int32_t magnitude(double delta) {
    const auto value = math::truncate_low32(delta);
    return wrap_abs(value);
}

/// Draws the centre line and the two pairs of parallel edges.
/// @param lines the display
/// @param device its backend
/// @param a the segment's first pixel
/// @param b its last pixel
/// @param ends the map points at both
/// @param style the lines' colours
void draw_segment(
    const view::OutlineHooks& lines,
    oa_ref32 device,
    PicturePoint a,
    PicturePoint b,
    const std::array<CellPoint, 2>& ends,
    const LightningStyle& style
) {
    const float x = static_cast<float>(a.x);
    const float u = static_cast<float>(b.x);
    const float v = static_cast<float>(b.y);
    // Only the first height stays exact through the displacement sums.
    const double y = a.y;
    const bool steep = magnitude(double{u} - x) < magnitude(double{v} - y);
    std::array<HandlerVertex, 10> vertices{};
    auto* next = vertices.data();
    const auto pair = [&](int32_t offset, uint32_t colour) {
        const auto dx = static_cast<float>(steep ? offset : 0);
        const auto dy = static_cast<float>(steep ? 0 : offset);
        *next++ = {x + dx, static_cast<float>(y + dy), 0, 1, colour, 0, 0, 0};
        *next++ = {u + dx, v + dy, 0, 1, colour, 0, 0, 0};
    };
    pair(0, style.inner_color);
    pair(1, style.middle_color);
    pair(-1, style.middle_color);
    pair(2, style.outer_color);
    pair(-2, style.outer_color);
    if (lines.draw.places) {
        // Each parallel edge lies as far beside the centre line on the map.
        std::array<CellPoint, vertices.size()> places{};
        for (size_t i = 0; i < places.size(); ++i) {
            const auto& vertex = vertices[i];
            const auto& end = i % 2 == 0 ? a : b;
            places[i] = ends[i % 2];
            places[i].x += static_cast<int32_t>(vertex.x - static_cast<float>(end.x)) * fixed_unit;
            places[i].z += static_cast<int32_t>(vertex.y - static_cast<float>(end.y)) * fixed_unit;
        }
        lines.draw.places(lines.draw.context, places);
    }
    require_hook(lines.submit, "submit", not_implemented)(
        lines.context, device, line_list, vertices
    );
}

/// Orders and clips one axis. The quotient is integral before the double product.
bool clip_axis(int32_t& low, int32_t& high, int32_t& a, int32_t& b, int32_t size) {
    if (low > high) {
        std::swap(low, high);
        std::swap(a, b);
    }
    if (low < -margin) {
        if (low == high)
            return false;
        const auto fraction = wrap_sub(-margin, low) / wrap_sub(high, low);
        a = math::truncate_low32(static_cast<double>(fraction) * wrap_sub(b, a) + a);
        low = -margin;
    }
    const auto limit = wrap_add(size, margin);
    if (high > limit) {
        if (low == high)
            return false;
        const auto fraction = wrap_sub(high, limit) / wrap_sub(high, low);
        b = math::truncate_low32(b - static_cast<double>(fraction) * wrap_sub(b, a));
        high = limit;
    }
    return true;
}

/// Rotates a local rectangle and winds its corners from the negative half-height.
core::HandlerQuad beam_quad(PicturePoint a, PicturePoint b, const KingdomsEffect& effect) {
    const int32_t dx = wrap_sub(b.x, a.x);
    const int32_t dy = wrap_sub(b.y, a.y);
    const auto angle = static_cast<int16_t>(math::direction(dy, dx));
    const auto x = static_cast<uint32_t>(dx);
    const auto y = static_cast<uint32_t>(dy);
    const auto square = static_cast<int32_t>(y * y + x * x);
    const auto length = math::truncate_low32(std::sqrt(static_cast<double>(square)));
    const int32_t half = effect.height / 2;
    const auto corner = [&](int32_t along, int32_t across) {
        math::rotate_xz(angle, &along, &across);
        return HandlerVertex{
            static_cast<float>(wrap_add(along, a.x)),
            static_cast<float>(wrap_add(across, a.y)),
            0,
            1,
            white,
            0,
            0,
            0
        };
    };
    core::HandlerQuad quad{};
    quad[3] = corner(0, half);
    quad[2] = corner(length, half);
    quad[1] = corner(length, -half);
    quad[0] = corner(0, -half);
    const auto u = static_cast<float>(
        static_cast<double>(effect.width) / static_cast<int32_t>(effect.surface)
    );
    const auto v =
        static_cast<float>(static_cast<double>(effect.height) / static_cast<int32_t>(effect.pitch));
    quad[1].u = u;
    quad[2].u = u;
    quad[0].v = v;
    quad[1].v = v;
    return quad;
}

/// Draws the textured fan, then restores modulation and nearest sampling.
void draw_fan(
    const view::OutlineHooks& lines, const KingdomsEffect& effect, const core::HandlerQuad& quad
) {
    const core::DrawingLock lock(lines.draw, not_implemented);
    const auto device = lock.device;
    const auto state = require_hook(lines.state, "state", not_implemented);
    state(lines.context, device, magnify, linear);
    state(lines.context, device, minify, linear);
    state(lines.context, device, texture, effect.tail_a);
    state(lines.context, device, alpha_blend, 1);
    state(lines.context, device, texture_blend, decal);
    state(lines.context, device, source_blend, source_alpha);
    state(lines.context, device, destination_blend, inverse_source_alpha);
    require_hook(lines.submit, "submit", not_implemented)(
        lines.context, device, triangle_fan, quad
    );
    state(lines.context, device, texture_blend, modulate);
    state(lines.context, device, magnify, nearest);
    state(lines.context, device, minify, nearest);
}

/// Gets the definition from the shot's nonzero slot.
const KingdomsWeapon& definition(const KingdomsShot& shot, const sim::combat::ShotEnv& match) {
    if (!shot.weapon || shot.weapon >= static_cast<uint32_t>(match.weapons.count))
        not_implemented("lightning weapon");
    return require_hook(match.weapons.items, "weapons", not_implemented)[shot.weapon];
}

/// Queries the selected muzzle in world space.
CellPoint muzzle(const KingdomsUnit& owner, const KingdomsShot& shot, const LightningDraw& draw) {
    constexpr uint32_t slot_shift = 2;
    constexpr uint32_t slot_mask = 3;
    constexpr int32_t query_piece = -1;
    const auto slot = (shot.flags >> slot_shift) & slot_mask;
    return sim::script::calls::query_weapon_world(
        owner, draw.pieces, slot, query_piece, draw.scripts
    );
}

/// Draws the shot's current picture with no tint.
void picture(
    const KingdomsShot& shot,
    PicturePoint at,
    const CellPoint& place,
    const view::SpriteHooks& sprites
) {
    KingdomsFeatureCursor cursor{};
    std::memcpy(&cursor, shot.weapon_art_state, sizeof cursor);
    oa::sim::sprite_animation::Cursor animation{};
    animation.frame_index = cursor.frame;
    if (cursor.sequence)
        animation.sequence = &require_hook(sprites.sequence, "sequence", not_implemented)(
            sprites.context, cursor.sequence
        );
    const auto* frame = oa::sim::sprite_animation::current_frame(animation);
    if (sprites.place)
        sprites.place(sprites.context, place);
    require_hook(sprites.draw, "draw_scene_node", not_implemented)(
        sprites.context, frame, at.x, at.y, 0, 0, 0
    );
}

/// Reads the common style of a line-of-sight or remote bolt.
LightningStyle style_of(const auto& weapon) {
    return {
        weapon.bolt_count,
        weapon.jagginess,
        weapon.inner_color,
        weapon.middle_color,
        weapon.outer_color
    };
}

/// Returns a unit's centre in world coordinates.
CellPoint centre(const KingdomsUnit& unit) {
    return {unit.pos_x, unit.pos_y, unit.pos_z};
}

/// Scales the next match draw to a half-open interval.
int32_t sample(uint32_t* stream, int32_t limit) {
    const auto roll =
        base::rand15::rand15_step(require_hook(stream, "random_state", not_implemented));
    return static_cast<int32_t>(int64_t{roll} * limit / sample_range);
}

/// Selects or retains the target shared by the two area bolt behaviours.
void area_bolt(const KingdomsRemoteBolt& weapon, KingdomsShot& shot, LightningDraw& draw) {
    if (!weapon.show_effect)
        return;
    const auto& match = draw.match;
    const auto& game = *require_hook(match.game, "game", not_implemented);
    const auto& owner = *require_hook(
        sim::combat::unit_from(match.units, shot.owner), "shot owner", not_implemented
    );
    const auto& def = definition(shot, match);

    struct Visit {
        battle::ForeignUnitList targets;
        const KingdomsGame& game;
    } visit{{draw.area.storage}, game};

    const auto collect = [](void* context, const KingdomsUnit& unit) {
        auto& walk = *static_cast<Visit*>(context);
        battle::sim_push_unit_if_foreign(walk.targets, walk.game, unit);
    };
    require_hook(draw.area.visit, "sim_visit_area", not_implemented)(
        draw.area.context, centre(owner), (def.area_of_effect / 2) * fixed_unit, collect, &visit
    );
    const auto from = muzzle(owner, shot, draw);
    uint32_t index{};
    std::memcpy(&index, shot.block_after_objects, sizeof index);
    CellPoint target{};
    if (visit.targets.count) {
        if (index >= static_cast<uint32_t>(visit.targets.count)) {
            index = static_cast<uint32_t>(sample(match.random_state, visit.targets.count));
            std::memcpy(shot.block_after_objects, &index, sizeof index);
        }
        target = centre(*visit.targets.storage[index]);
    } else if (index == point_target) {
        std::memcpy(&target, shot.block_after_live, sizeof target);
    } else {
        const auto angle = static_cast<uint16_t>(sample(match.random_state, full_turn));
        const auto radius = sample(match.random_state, def.area_of_effect / 2) * fixed_unit;
        target = centre(owner);
        target.x = wrap_sub(target.x, math::sine_scaled(angle, radius));
        target.z = wrap_sub(target.z, math::cosine_scaled(angle, radius));
        std::memcpy(shot.block_after_objects, &point_target, sizeof point_target);
        std::memcpy(shot.block_after_live, &target, sizeof target);
    }
    render_draw_lightning(from, target, style_of(weapon), draw);
}
} // namespace

void render_draw_lightning(
    CellPoint from, CellPoint to, const LightningStyle& style, LightningDraw& draw
) {
    const auto& game = *require_hook(draw.match.game, "game", not_implemented);
    const auto first = view::project_world_point(game, from);
    const auto last = view::project_world_point(game, to);
    const auto count =
        sim::orders::sim_order_axis_reach(wrap_sub(last.x, first.x), wrap_sub(last.y, first.y));
    const auto size = static_cast<size_t>(count) + 1;
    if (size > draw.points.size())
        not_implemented("lightning points");
    auto points = draw.points.first(size);
    points.front() = first;
    points.back() = last;
    // The bolt climbs evenly from one end to the other, however it bends.
    const auto placed = [&](size_t i, PicturePoint at) {
        const auto climb = int64_t{to.y} - from.y;
        const auto height = static_cast<int32_t>(
            from.y + (count == 0 ? 0 : climb * static_cast<int64_t>(i) / count)
        );
        return view::unproject_point(at, height, game.view_x, game.view_y);
    };
    const auto& lines = draw.lines;
    const core::DrawingLock lock(lines.draw, not_implemented);
    const auto device = lock.device;
    require_hook(lines.state, "state", not_implemented)(lines.context, device, texture, 0);
    require_hook(lines.draw.set_state, "set_state", not_implemented)(
        lines.draw.context, device, plain_lines
    );
    for (int32_t pass = 0; pass < style.bolt_count; ++pass) {
        require_hook(draw.hooks.subdivide, "render_subdivide_lightning", not_implemented)(
            draw.hooks.context,
            points,
            0,
            count,
            style.jagginess,
            *require_hook(draw.match.random_state, "random_state", not_implemented)
        );
        for (size_t i = 1; i < size; ++i) {
            const auto a = points[i - 1];
            const auto b = points[i];
            if (base::geometry::rect_contains_point(&draw.clip, a.x, a.y) ||
                base::geometry::rect_contains_point(&draw.clip, b.x, b.y))
                draw_segment(lines, device, a, b, {placed(i - 1, a), placed(i, b)}, style);
        }
    }
}

bool start_beam_at_muzzle(KingdomsShot& shot, const LightningDraw& draw) {
    const auto& match = draw.match;
    if (require_hook(match.game, "game", not_implemented)->sim_tick < shot.ready_tick)
        return false;
    const auto& owner = *require_hook(
        sim::combat::unit_from(match.units, shot.owner), "shot owner", not_implemented
    );
    const auto from = muzzle(owner, shot, draw);
    std::memcpy(shot.block_after_live, &from, sizeof from);
    return true;
}

void render_draw_textured_beam(
    const KingdomsLightningWeapon& weapon, KingdomsShot& shot, LightningDraw& draw
) {
    if (!start_beam_at_muzzle(shot, draw))
        return;
    const auto& match = draw.match;
    const auto& game = *match.game;
    CellPoint from{};
    std::memcpy(&from, shot.block_after_live, sizeof from);
    const CellPoint to{shot.live_x, shot.live_y, shot.live_z};
    const auto visible =
        require_hook(draw.lines.visible, "console_test_point_in_view", not_implemented);
    if (!visible(draw.lines.context, from) && !visible(draw.lines.context, to))
        return;
    const auto seen = [&](const CellPoint& point) {
        const auto& settings = *require_hook(draw.settings, "settings", not_implemented);
        const auto seat = game.periodic_seat;
        return sim::visibility::local_seat_sees_point(
            game.players[seat], point, settings, draw.sight_grid, draw.seat_sight, seat
        );
    };
    if (!seen(from) && !seen(to))
        return;
    if (definition(shot, match).weapon_art)
        picture(shot, view::project_world_point(game, to), to, draw.sprites);
    if (!shot.effect) {
        render_draw_lightning(to, from, style_of(weapon), draw);
        return;
    }
    auto a = view::project_world_point(game, from);
    auto b = view::project_world_point(game, to);
    int32_t x1 = a.x, x2 = b.x, y1 = a.y, y2 = b.y;
    if (!clip_axis(x1, x2, y1, y2, draw.width) || !clip_axis(y1, y2, x1, x2, draw.height))
        return;
    const auto& effect =
        require_hook(draw.hooks.effect, "effect", not_implemented)(draw.hooks.context, shot.effect);
    const auto quad = beam_quad({x1, y1}, {x2, y2}, effect);
    render_expand_effect_picture(effect, draw.picture_memory);
    draw_fan(draw.lines, effect, quad);
}

void render_draw_mind_control_lightning(
    const KingdomsRemoteBolt& weapon, KingdomsShot& shot, LightningDraw& draw
) {
    area_bolt(weapon, shot, draw);
}

void render_draw_freeze_lightning(
    const KingdomsRemoteBolt& weapon, KingdomsShot& shot, LightningDraw& draw
) {
    area_bolt(weapon, shot, draw);
}

std::span<const std::string_view> not_implemented_render_effects_10() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::effects
