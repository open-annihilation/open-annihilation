// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/order_overlays.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/ui/order_marks.hpp"
#include "oa/ui/range_rings.hpp"

#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/sim/unit_movement/movement.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace oa::ui::hud {
namespace {

namespace marks = oa::ui::order_marks;

constexpr int32_t kRingDefaultRadius = 0x20;
/// Build sites close in over this many ticks.
constexpr uint32_t kSiteAnimationTicks = 10;
/// Kamikaze blast circle pulse period and minimum radius.
constexpr uint32_t kPulseTicks = 60;
constexpr uint32_t kPulseMinimum = 8;
constexpr int32_t kOneUnit = 0x10000;

using oa::base::game_math::high_word;

uint8_t ui_color(const OverlayContext& context, UiColor slot) noexcept {
    return context.world->game.ui_colors[slot];
}

void line(
    const OverlayContext& context, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color
) {
    if (context.sink.line != nullptr)
        context.sink.line(context.sink.user, x0, y0, x1, y1, color);
}

uint32_t order_age(const OverlayContext& context, const OrderOverlay& order) noexcept {
    return context.world->game.tick - order.issue_tick;
}

const MissionOverlay&
mission_of(const OverlayContext& context, const OrderOverlay& order) noexcept {
    static constexpr MissionOverlay none{};
    return context.missions != nullptr ? context.missions[order.mission] : none;
}

const WeaponDef*
weapon_of(const OverlayContext& context, const Unit& unit, std::size_t slot) noexcept {
    return world_weapon_def(context.world, unit.weapons[slot].def);
}

bool weapon_enabled(const Unit& unit, std::size_t slot) noexcept {
    return (unit.weapons[slot].flags & OA_UNIT_WEAPON_ENABLED) != 0;
}

/// A ring the game already draws is dashed, while shape cues are in effect,
/// when the unit is not the local player's and not an ally's. Every ring
/// with cues off stays solid.
bool range_is_dashed(const OverlayContext& context, const Unit& unit) noexcept {
    if (!oa::present::colour_vision::shape_cues_active())
        return false;
    const auto viewer = context.world->game.local_player_index;
    if (unit.owner_index == viewer)
        return false;
    const Player* owner = world_unit_owner(context.world, &unit);
    if (owner != nullptr && viewer < sizeof owner->alliance && owner->alliance[viewer] != 0)
        return false;
    return true;
}

const UnitDef* type_def(const OverlayContext& context, uint32_t type) noexcept {
    const World* world = context.world;
    return type != 0 && type < world->unit_def_count ? &world->unit_defs[type] : nullptr;
}

const Unit* unit_by_id(const OverlayContext& context, uint16_t id) noexcept {
    return id != 0 ? world_unit_at(context.world, id) : nullptr;
}

bool builds_units(const OverlayContext& context, const Unit* unit) noexcept {
    if (unit == nullptr)
        return false;
    const auto* def = world_unit_def_of(context.world, unit);
    return def != nullptr && def->build_ids != 0;
}

/// Returns where a unit shows in the frame drawn.
///
/// @param context the overlay pass
/// @param unit the unit
/// @return the sink's place, or Unit.position without one
FixedVec3 shown_place(const OverlayContext& context, const Unit& unit) {
    return context.sink.place != nullptr ? context.sink.place(context.sink.user, unit)
                                         : unit.position;
}

/// One side of a queued building's box: the inner line, the outer line a
/// pixel beyond it, and which way that is.
struct SiteSide {
    ScreenPoint inner_from;
    ScreenPoint inner_to;
    ScreenPoint outer_from;
    ScreenPoint outer_to;
    float outward_x{};
    float outward_y{};
};

/// How far along a side's outward direction the projection is asked where it
/// leads, in map pixels: far enough for a view zoomed out to a fraction of a
/// pixel a map pixel to tell its direction.
constexpr int32_t kOutwardReach = 16;

/// Draws the eight lines of a queued building's box: the four outer lines,
/// then the four inner ones.
///
/// @param context World, view and drawing services.
/// @param sides The box's four sides.
/// @param outer_color Palette index of the outer lines.
/// @param inner_color Palette index of the inner lines.
void draw_site_sides(
    const OverlayContext& context,
    const SiteSide (&sides)[4],
    uint8_t outer_color,
    uint8_t inner_color
) {
    for (const bool outer : {true, false})
        for (const auto& side : sides) {
            const auto color = outer ? outer_color : inner_color;
            if (context.sink.site_line != nullptr) {
                context.sink.site_line(
                    context.sink.user,
                    {side.inner_from.x,
                     side.inner_from.y,
                     side.inner_to.x,
                     side.inner_to.y,
                     side.outward_x,
                     side.outward_y,
                     outer,
                     color}
                );
                continue;
            }
            const auto& from = outer ? side.outer_from : side.inner_from;
            const auto& to = outer ? side.outer_to : side.inner_to;
            line(context, from.x, from.y, to.x, to.y, color);
        }
}

/// Returns the sides of a queued building's box in a view with a projection.
///
/// The box is the type's model bounds around the order position, and a side
/// moves across it as it closes in, in the world, as in the classic view. A
/// pixel is a map pixel here, which the projection scales with the zoom.
///
/// @param context World and view; its project is set.
/// @param def The building type.
/// @param position The order's site.
/// @param frames Ticks of closing in, 0 to kSiteAnimationTicks.
/// @param[out] sides The box's four sides.
void projected_site_sides(
    const OverlayContext& context,
    const UnitDef& def,
    const FixedVec3& position,
    uint32_t frames,
    SiteSide (&sides)[4]
) {
    const int32_t left = position.x + def.bounds_min_x;
    const int32_t right = position.x + def.bounds_max_x;
    const int32_t top = position.z + def.bounds_min_z;
    const int32_t bottom = position.z + def.bounds_max_z;
    const auto inset_x = static_cast<int32_t>(int64_t{right - left} * frames / kSiteAnimationTicks);
    const auto inset_z = static_cast<int32_t>(int64_t{bottom - top} * frames / kSiteAnimationTicks);
    const auto at = [&](int32_t x, int32_t z) {
        return overlay_project(context.view, {x, position.y, z});
    };
    // The unit vector from where the projection puts a point to where it
    // puts the point a little way outward in the world; an axis when the
    // two come to the same pixel.
    const auto outward = [&](int32_t x, int32_t z, int32_t across, int32_t down, SiteSide& side) {
        const auto from = at(x, z);
        const auto to =
            at(x + across * kOutwardReach * kOneUnit, z + down * kOutwardReach * kOneUnit);
        const auto dx = static_cast<double>(to.x - from.x);
        const auto dy = static_cast<double>(to.y - from.y);
        const auto length = std::sqrt(dx * dx + dy * dy);
        side.outward_x =
            length > 0.0 ? static_cast<float>(dx / length) : static_cast<float>(across);
        side.outward_y = length > 0.0 ? static_cast<float>(dy / length) : static_cast<float>(down);
    };
    const int32_t line_x[] = {left + inset_x, right - inset_x};
    for (int i = 0; i < 2; ++i) {
        const int32_t x = line_x[i];
        const int32_t step = i == 0 ? -1 : 1;
        auto& side = sides[i];
        side.inner_from = at(x, top);
        side.inner_to = at(x, bottom);
        side.outer_from = at(x + step * kOneUnit, top - kOneUnit);
        side.outer_to = at(x + step * kOneUnit, bottom + kOneUnit);
        outward(x, top + (bottom - top) / 2, step, 0, side);
    }
    const int32_t line_z[] = {top + inset_z, bottom - inset_z};
    for (int i = 0; i < 2; ++i) {
        const int32_t z = line_z[i];
        const int32_t step = i == 0 ? -1 : 1;
        auto& side = sides[2 + i];
        side.inner_from = at(left, z);
        side.inner_to = at(right, z);
        side.outer_from = at(left - kOneUnit, z + step * kOneUnit);
        side.outer_to = at(right + kOneUnit, z + step * kOneUnit);
        outward(left + (right - left) / 2, z, 0, step, side);
    }
}

} // namespace

ScreenPoint overlay_project(const OverlayView& view, const FixedVec3& point) noexcept {
    if (view.project != nullptr)
        return view.project(view.projection_user, point);
    return {
        high_word(point.x) - view.camera_x + kBattlefieldLeft,
        high_word(point.z) - (high_word(point.y) >> 1) - view.camera_y + kBattlefieldTop,
    };
}

void build_site_overlay_bounds(
    const OverlayView& view, const UnitDef& def, const FixedVec3& position, BuildSiteBounds& bounds
) noexcept {
    if (view.project != nullptr) {
        int32_t left = INT32_MAX, top = INT32_MAX, right = INT32_MIN, bottom = INT32_MIN;
        for (const auto x : {def.bounds_min_x, def.bounds_max_x})
            for (const auto z : {def.bounds_min_z, def.bounds_max_z}) {
                const auto p = overlay_project(
                    view, {position.x + x, position.y + def.bounds_min_y, position.z + z}
                );
                left = std::min(left, p.x);
                right = std::max(right, p.x);
                top = std::min(top, p.y);
                bottom = std::max(bottom, p.y);
            }
        bounds = {
            static_cast<uint32_t>(left),
            static_cast<uint32_t>(top),
            static_cast<uint32_t>(right),
            static_cast<uint32_t>(bottom)
        };
        return;
    }
    const int32_t lift = high_word(position.y + def.bounds_min_y) >> 1;
    bounds.top = static_cast<uint32_t>(
        high_word(position.z + def.bounds_min_z) - lift - view.camera_y + kBattlefieldTop
    );
    bounds.bottom = static_cast<uint32_t>(
        high_word(position.z + def.bounds_max_z) - lift - view.camera_y + kBattlefieldTop
    );
    bounds.left = static_cast<uint32_t>(
        high_word(def.bounds_min_x + position.x) - view.camera_x + kBattlefieldLeft
    );
    bounds.right = static_cast<uint32_t>(
        high_word(position.x + def.bounds_max_x) - view.camera_x + kBattlefieldLeft
    );
}

namespace {

/// The two colours of a queued building's outline.
struct SiteColors {
    uint8_t outer{};
    uint8_t inner{};
};

void draw_site_outline(
    const OverlayContext& context,
    const OrderOverlay& order,
    const SiteColors& colors,
    FixedVec3& point
) {
    const auto type = static_cast<uint16_t>(order.parameter);
    if (type == 0)
        return;
    const auto* def = type_def(context, type);
    if (def == nullptr)
        return;
    auto frames = order_age(context, order);
    if (frames > kSiteAnimationTicks)
        frames = kSiteAnimationTicks;
    const auto [outer, inner] = colors;
    SiteSide sides[4]{};
    if (context.view.project != nullptr) {
        projected_site_sides(context, *def, order.position, frames, sides);
        draw_site_sides(context, sides, outer, inner);
        point = order.position;
        return;
    }
    BuildSiteBounds bounds{};
    build_site_overlay_bounds(context.view, *def, order.position, bounds);
    const auto top = bounds.top;
    const auto bottom = bounds.bottom;
    const auto left = bounds.left;
    const auto right = bounds.right;
    const auto inset_x = static_cast<int32_t>((right - left) * frames) / 10;
    const auto inset_y = static_cast<int32_t>((bottom - top) * frames) / 10;
    const auto l = static_cast<int32_t>(left);
    const auto r = static_cast<int32_t>(right);
    const auto t = static_cast<int32_t>(top);
    const auto b = static_cast<int32_t>(bottom);
    sides[0] = {
        {l + inset_x, t},
        {l + inset_x, b},
        {l + inset_x - 1, t - 1},
        {l + inset_x - 1, b + 1},
        -1.0F,
        0.0F
    };
    sides[1] = {
        {r - inset_x, t},
        {r - inset_x, b},
        {r - inset_x + 1, t - 1},
        {r - inset_x + 1, b + 1},
        1.0F,
        0.0F
    };
    sides[2] = {
        {l, t + inset_y},
        {r, t + inset_y},
        {l - 1, t + inset_y - 1},
        {r + 1, t + inset_y - 1},
        0.0F,
        -1.0F
    };
    sides[3] = {
        {l, b - inset_y},
        {r, b - inset_y},
        {l - 1, b - inset_y + 1},
        {r + 1, b - inset_y + 1},
        0.0F,
        1.0F
    };
    draw_site_sides(context, sides, outer, inner);
    point = order.position;
}

} // namespace

void draw_build_site_overlay(
    const OverlayContext& context, const OrderOverlay& order, FixedVec3& point
) {
    const bool selected = order.unit != nullptr && (order.unit->flags & OA_UNIT_FLAG_SELECTED) != 0;
    const SiteColors colors{
        ui_color(context, selected ? kUiColorSiteOuterSelected : kUiColorSiteOuter),
        ui_color(context, selected ? kUiColorSiteInnerSelected : kUiColorSiteInner)
    };
    draw_site_outline(context, order, colors, point);
}

void draw_range_circle(
    const OverlayContext& context,
    const FixedVec3& center,
    uint32_t radius,
    uint8_t color,
    const char* label,
    int32_t label_slot,
    bool dashed
) {
    if (radius == 0)
        return;
    const auto segments = marks::circle_segments(static_cast<int32_t>(radius));
    int32_t label_x = 0;
    int32_t label_y = 0;
    int32_t end_x = static_cast<int32_t>(radius);
    int32_t end_y = static_cast<int32_t>(radius);
    if (segments == 0 && !context.segmentless_circle_label)
        return;
    if (segments > 0) {
        const int32_t step = kOneUnit / segments;
        const auto magnitude = static_cast<int32_t>(radius << 16);
        const auto on_terrain = [&](int32_t angle) {
            const auto ground = [&](const marks::Point& at) {
                const FixedVec3 p{at.x, at.y, at.z};
                return context.sink.ground_height != nullptr
                           ? context.sink.ground_height(context.sink.user, p)
                           : 0;
            };
            const auto p = marks::circle_point(
                {center.x, center.y, center.z}, static_cast<uint16_t>(angle), magnitude, ground
            );
            return overlay_project(context.view, {p.x, p.y, p.z});
        };
        int32_t angle = 0;
        for (int32_t index = 0; index <= segments; ++index) {
            const auto from = on_terrain(angle);
            angle += step;
            const auto to = on_terrain(angle);
            end_x = to.x;
            end_y = to.y;
            if (!dashed || (index % 2) == 0)
                line(context, from.x, from.y, to.x, to.y, color);
            if (index == label_slot * 3) {
                label_x = end_x;
                label_y = end_y;
            }
        }
    }
    if (label != nullptr) {
        if (label_x == 0 && label_y == 0) {
            label_x = end_x;
            label_y = end_y;
        }
        if (context.sink.label != nullptr)
            context.sink.label(context.sink.user, label, label_x, label_y + 4);
    }
}

void draw_unit_ranges(const OverlayContext& context, const OrderOverlay& order) {
    const Unit* unit = order.unit;
    if (unit == nullptr)
        return;
    const auto* def = world_unit_def_of(context.world, unit);
    if (def == nullptr)
        return;
    namespace rings = oa::ui::range_rings;
    const auto field = [](size_t offset, rings::Width width) -> rings::Field {
        return {static_cast<uint16_t>(offset), width};
    };
    rings::Layout layout;
    layout.slot_origin = static_cast<uint16_t>(offsetof(Unit, weapons));
    layout.slot_stride = static_cast<uint16_t>(sizeof(UnitWeapon));
    layout.slot_count = 3;
    layout.slot_reference = static_cast<uint16_t>(offsetof(UnitWeapon, def));
    layout.slot_flags = static_cast<uint16_t>(offsetof(UnitWeapon, flags));
    layout.enabled_mask = OA_UNIT_WEAPON_ENABLED;
    layout.weapon_range = field(offsetof(WeaponDef, range), rings::Width::signed_32);
    layout.weapon_area = field(offsetof(WeaponDef, area_of_effect), rings::Width::unsigned_16);
    layout.min_cloak = field(offsetof(UnitDef, min_cloak_distance), rings::Width::signed_16);
    layout.sight = field(offsetof(UnitDef, sight_distance), rings::Width::signed_16);
    layout.kamikaze = field(offsetof(UnitDef, kamikaze_distance), rings::Width::unsigned_16);
    layout.definition_flags = field(offsetof(UnitDef, flags), rings::Width::unsigned_32);
    layout.kamikaze_mask = OA_UNIT_DEF_FLAG_KAMIKAZE;
    layout.explode_as = field(offsetof(UnitDef, explode_as), rings::Width::unsigned_32);
    layout.state_flags = field(offsetof(Unit, state_flags), rings::Width::byte);
    layout.cloaked_mask = kUnitStateCloaked;
    layout.movement = field(offsetof(Unit, movement), rings::Width::unsigned_32);
    layout.palette_range = kUiColorRange;
    layout.palette_cloak = kUiColorCloakRange;
    layout.pulse_period = kPulseTicks;
    layout.pulse_minimum = kPulseMinimum;

    const FixedVec3 place = shown_place(context, *unit);
    const rings::Center center{place.x, place.y, place.z};
    const auto& colors = context.world->game.ui_colors;
    const uint32_t tick = context.world->game.tick;
    auto resolve = [&](uint32_t reference) { return world_weapon_def(context.world, reference); };
    auto emit = [&](const rings::Circle& circle) {
        draw_range_circle(
            context,
            FixedVec3{circle.x, circle.y, circle.z},
            circle.radius,
            static_cast<uint8_t>(circle.color),
            circle.label,
            circle.label_place,
            circle.dashed
        );
    };
    if (!context.show_ranges) {
        rings::draw_in_play(
            unit,
            def,
            layout,
            resolve,
            center,
            tick,
            colors,
            static_cast<uint32_t>(sizeof colors),
            emit
        );
        return;
    }
    // Weapon rings blink between colours 12 and 4. With cues in effect a
    // ring this function already draws, for a unit that is not the local
    // player's and not an ally's, is dashed. Cues add no ring of their own.
    const bool dashed = range_is_dashed(context, *unit);
    const int8_t third_gate =
        context.third_ring_own_weapon ? static_cast<int8_t>(-1) : static_cast<int8_t>(0);
    const auto distance = [&](const char* label, size_t offset, rings::Width width, bool counted) {
        rings::Ring ring;
        ring.label = label;
        ring.distance = field(offset, width);
        ring.color_kind = rings::ColorKind::palette;
        ring.color = kUiColorDebugRange;
        ring.counted = counted;
        return ring;
    };
    const auto weapon = [&](const char* label, uint8_t slot, int8_t gate) {
        rings::Ring ring;
        ring.label = label;
        ring.from_weapon = true;
        ring.weapon_slot = slot;
        ring.require_enabled = true;
        ring.enable_slot = gate;
        ring.color_kind = rings::ColorKind::palette_by_tick;
        ring.color = kUiColorRange;
        ring.alternate = kUiColorRangeBlink;
        ring.label_index = static_cast<int8_t>(slot);
        ring.dashed = dashed;
        return ring;
    };
    const rings::Ring list[] = {
        distance("mincloak", offsetof(UnitDef, min_cloak_distance), rings::Width::signed_16, true),
        distance("sight", offsetof(UnitDef, sight_distance), rings::Width::signed_16, true),
        distance("radar", offsetof(UnitDef, radar_distance), rings::Width::signed_16, true),
        distance("sonar", offsetof(UnitDef, sonar_distance), rings::Width::signed_16, true),
        distance("radarjam", offsetof(UnitDef, radar_distance_jam), rings::Width::signed_16, true),
        distance("sonarjam", offsetof(UnitDef, sonar_distance_jam), rings::Width::signed_16, true),
        distance(
            "build distance", offsetof(UnitDef, build_distance), rings::Width::unsigned_16, true
        ),
        distance(
            "maneuver", offsetof(UnitDef, maneuver_leash_length), rings::Width::unsigned_16, true
        ),
        distance(
            "kamikazedistance",
            offsetof(UnitDef, kamikaze_distance),
            rings::Width::unsigned_16,
            false
        ),
        weapon("weapon1 range", 0, static_cast<int8_t>(-1)),
        weapon("weapon2 range", 1, static_cast<int8_t>(-1)),
        weapon("weapon3 range", 2, third_gate),
    };
    rings::draw(
        unit,
        def,
        layout,
        list,
        resolve,
        center,
        tick,
        colors,
        static_cast<uint32_t>(sizeof colors),
        emit
    );
}

void draw_order_target(const OverlayContext& context, OrderOverlay& order, FixedVec3& point) {
    const Unit* unit = order.unit;
    FixedVec3 target = order.position;
    if (order.target != nullptr) {
        const Unit& victim = *order.target;
        const Player* viewer = unit != nullptr ? world_unit_owner(context.world, unit) : nullptr;
        const bool visible = context.sink.can_see != nullptr &&
                             context.sink.can_see(context.sink.user, viewer, victim);
        marks::SeenTarget seen{(order.flags & kOrderTargetSeen) != 0, order.seen_x, order.seen_z};
        const FixedVec3 shown = shown_place(context, victim);
        const auto& place = victim.position;
        const auto at = marks::target_point(
            {shown.x, shown.y, shown.z}, {place.x, place.y, place.z}, visible, seen
        );
        target = {at.x, at.y, at.z};
        if (seen.latched)
            order.flags |= kOrderTargetSeen;
        order.seen_x = seen.x;
        order.seen_z = seen.z;
    }
    const auto indicator = mission_of(context, order).indicator;
    if (indicator != 0) {
        const auto& game = context.world->game;
        if (context.show_ranges && unit != nullptr && (indicator == 1 || indicator == 2)) {
            const auto color =
                ui_color(context, (game.tick & 1u) == 0 ? kUiColorRange : kUiColorRangeBlink);
            std::array<marks::TargetWeapon, 3> slots{};
            for (std::size_t index = 0; index < slots.size(); ++index) {
                const auto* weapon =
                    weapon_enabled(*unit, index) ? weapon_of(context, *unit, index) : nullptr;
                if (weapon == nullptr)
                    continue;
                slots[index] = {
                    true,
                    static_cast<uint32_t>(weapon->area_of_effect),
                    static_cast<uint16_t>(weapon->area_of_effect),
                    static_cast<uint32_t>(weapon->coverage)
                };
            }
            const auto* def = world_unit_def_of(context.world, unit);
            const uint32_t attack =
                def != nullptr ? static_cast<uint16_t>(def->attack_run_length) : 0u;
            marks::target_circles(
                slots, attack, [&](uint32_t radius, const char* label, int32_t place) {
                    draw_range_circle(context, target, radius, color, label, place);
                }
            );
        }
        if (context.indicators != nullptr && context.sink.sprite != nullptr) {
            const auto& sequence = context.indicators[indicator];
            const uint32_t period = static_cast<uint32_t>(sequence.rate) * 2u;
            if (period != 0 && sequence.frame_count != 0) {
                const auto frame =
                    marks::target_frame(game.tick, {sequence.frame_count, sequence.rate});
                const auto at = overlay_project(context.view, target);
                context.sink.sprite(
                    context.sink.user, OverlaySprite::indicator, indicator, frame, at.x, at.y
                );
            }
        }
    }
    point = target;
}

void draw_order_path(
    const OverlayContext& context, OrderOverlay& order, FixedVec3& point, bool animate
) {
    const FixedVec3 from = point;
    draw_order_target(context, order, point);
    if (!animate)
        return;
    const auto age = static_cast<int32_t>(order_age(context, order));
    const auto& pips = context.path_pips;
    if (context.sink.sprite == nullptr)
        return;
    // Every pip is drawn, so each advances the frame.
    marks::walk_path_pips(
        {from.x, from.y, from.z},
        {point.x, point.y, point.z},
        age,
        {pips.frame_count, pips.rate},
        marks::SumOrder::x_first,
        [&](const marks::Point& at, int32_t frame) {
            const auto screen = overlay_project(context.view, {at.x, at.y, at.z});
            context.sink.sprite(
                context.sink.user,
                OverlaySprite::path_pip,
                0,
                static_cast<uint16_t>(frame),
                screen.x,
                screen.y
            );
            return true;
        }
    );
}

void draw_target_ring(const OverlayContext& context, const OrderOverlay& order, FixedVec3& point) {
    FixedVec3 center = order.position;
    int32_t radius = kRingDefaultRadius;
    if (order.target != nullptr) {
        const auto* def = world_unit_def_of(context.world, order.target);
        radius = def != nullptr ? high_word(def->size_x) : 0;
        center = shown_place(context, *order.target);
    }
    const bool dashed = order.target != nullptr && range_is_dashed(context, *order.target);
    if (context.view.project != nullptr) {
        draw_range_circle(
            context,
            center,
            static_cast<uint32_t>(radius),
            ui_color(context, kUiColorRange),
            nullptr,
            0,
            dashed
        );
        point = center;
        return;
    }
    const auto origin = overlay_project(context.view, center);
    const auto color = ui_color(context, kUiColorRange);
    const auto points = marks::target_ring({origin.x, origin.y}, radius);
    for (std::size_t segment = 0; segment + 1 < points.size(); ++segment) {
        const auto& from = points[segment];
        const auto& to = points[segment + 1];
        if (!dashed || (segment % 2) == 0)
            line(context, from.x, from.y, to.x, to.y, color);
    }
    point = center;
}

void draw_unit_order_overlays(
    const OverlayContext& context, const Unit& unit, uint32_t mask, bool animate
) {
    if (context.sink.orders == nullptr)
        return;
    bool ranges_drawn = false;
    FixedVec3 previous = shown_place(context, unit);
    FixedVec3 point = previous;
    for (OrderOverlay* node = context.sink.orders(context.sink.user, unit, false); node != nullptr;
         node = node->next) {
        auto& order = *node;
        const auto kinds = mission_of(context, order).mask & mask;
        if ((kinds & kOverlayBuildSite) != 0) {
            point = previous;
            draw_build_site_overlay(context, order, point);
        }
        if ((kinds & kOverlayPath) != 0) {
            point = previous;
            draw_order_path(context, order, point, animate);
        }
        if ((kinds & kOverlayTargetRing) != 0) {
            point = previous;
            draw_target_ring(context, order, point);
        }
        if ((kinds & kOverlayTarget) != 0) {
            point = previous;
            draw_order_target(context, order, point);
        }
        if ((kinds & kOverlayRanges) != 0 && !ranges_drawn) {
            draw_unit_ranges(context, order);
            ranges_drawn = true;
        }
        previous = point;
    }
}

int32_t stockpile_percent(const OverlayContext& context, const Unit& unit) {
    if (context.sink.orders == nullptr)
        return 0;
    for (const OrderOverlay* order = context.sink.orders(context.sink.user, unit, true);
         order != nullptr;
         order = order->next) {
        if ((order->state & kOrderStockpileBuild) == 0)
            continue;
        if (order->parameter >= OA_UNIT_WEAPON_COUNT)
            return 0;
        const auto* weapon = weapon_of(context, unit, order->parameter);
        const int32_t reload = weapon != nullptr ? static_cast<uint16_t>(weapon->reload_time) : 0;
        return reload != 0 ? order->progress * 100 / reload : 0;
    }
    return 0;
}

namespace {

/// Outlines the queued buildings of the local player's mutual allies in play.
///
/// @param context world, view and drawing services
/// @param local the local player
void draw_allied_sites(const OverlayContext& context, const Player& local) {
    if (context.sink.orders == nullptr)
        return;
    World* world = context.world;
    constexpr SiteColors colors{kAlliedSiteOuter, kAlliedSiteInner};
    for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        const Player& ally = world->game.players[slot];
        if (slot == local.index || ally.in_use == 0 || local.index >= sizeof ally.alliance ||
            ally.alliance[local.index] == 0 || local.alliance[slot] == 0)
            continue;
        uint32_t count = 0;
        const Unit* first = world_player_units(world, &ally, &count);
        for (uint32_t index = 0; index < count; ++index) {
            const Unit& unit = first[index];
            if (unit.type_index == 0 || !unit_is_live_target(unit.flags))
                continue;
            for (OrderOverlay* node = context.sink.orders(context.sink.user, unit, false);
                 node != nullptr;
                 node = node->next) {
                if ((mission_of(context, *node).mask & kOverlayBuildSite) == 0)
                    continue;
                FixedVec3 point{};
                draw_site_outline(context, *node, colors, point);
            }
        }
    }
    for (const auto& site : context.shared_sites) {
        const Player* ally = world_player(world, site.owner);
        if (ally == nullptr || ally->in_use == 0 || site.owner == local.index ||
            local.index >= sizeof ally->alliance || ally->alliance[local.index] == 0 ||
            local.alliance[site.owner] == 0)
            continue;
        OrderOverlay node{};
        node.position = site.position;
        node.parameter = site.type_index;
        // The other machine does not say when it was queued: its sides stand still.
        node.issue_tick = world->game.tick - kSiteAnimationTicks;
        FixedVec3 point{};
        draw_site_outline(context, node, colors, point);
    }
}

} // namespace

void draw_selection_overlays(const OverlayContext& context) {
    World* world = context.world;
    const auto& game = world->game;
    const Player* local = world_player(world, game.local_player_index);
    if (local == nullptr)
        return;
    const Unit* focus = context.view.focus_unit;
    const Unit* panel = unit_by_id(context, game.panel_unit_id);
    const Unit* cursor = unit_by_id(context, game.cursor_unit_id);
    const bool builder_in_view = builds_units(context, focus) || builds_units(context, panel) ||
                                 builds_units(context, cursor);
    const bool allied_sites = context.allied_sites && builder_in_view;
    const bool allied_builder =
        builds_units(context, cursor) && cursor->owner_index != local->index;
    if (allied_sites && !allied_builder)
        draw_allied_sites(context, *local);
    uint32_t count = 0;
    const Unit* first = world_player_units(world, local, &count);
    for (uint32_t index = 0; index < count; ++index) {
        const Unit& unit = first[index];
        if (!unit_is_live_target(unit.flags))
            continue;
        bool animate = true;
        uint32_t mask = kOverlayAll;
        if (&unit == focus || unit.id == game.panel_unit_id || unit.id == game.cursor_unit_id) {
        } else if ((unit.flags & OA_UNIT_FLAG_SELECTED) != 0) {
            animate = false;
        } else if (builder_in_view) {
            mask = kOverlayBuildSite;
        } else {
            continue;
        }
        draw_unit_order_overlays(context, unit, mask, animate);
    }
    if (allied_sites && allied_builder)
        draw_allied_sites(context, *local);
}

} // namespace oa::ui::hud
