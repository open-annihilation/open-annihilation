// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud/order_marks.hpp"

#include "oa/kingdoms/core/game.hpp"
#include "oa/base/geometry.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/ui/order_marks.hpp"
#include "oa/ui/range_rings.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <vector>

namespace oa::kingdoms::ui::hud {
namespace {

using sim::map::CellPoint;

constexpr int fractional_bits = 16;
constexpr uint32_t line_list = 2;

using present::core::require_hook;

/// The two values' sum, wrapped, halved towards zero.
int32_t average(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b)) / 2;
}

using present::core::PicturePoint;
using present::view::project_order_point;

namespace marks = oa::ui::order_marks;

constexpr uint32_t line_strip = 3;
constexpr uint32_t red = 0xffff0000;
constexpr uint32_t dark_red = 0xff800000;
constexpr uint32_t ring_mode = 1;
constexpr int32_t picture_state = 8;
constexpr uint8_t picture_blend = 1;
constexpr int32_t default_ring_radius = 32;
constexpr uint32_t middle_target = 0x20;
constexpr uint32_t target_seen = 0x100000;
constexpr uint8_t attack_cursor = 1;
constexpr uint8_t airstrike_cursor = 2;
constexpr int32_t label_font = -1;
constexpr int32_t label_bytes = 0x200;

/// The cursor pictures in the match's order, from the attack cursor to the path pip.
constexpr oa_ref32 KingdomsGame::* cursors[] = {
    nullptr,
    &KingdomsGame::cursor_attack,
    &KingdomsGame::cursor_airstrike,
    &KingdomsGame::cursor_toofar,
    &KingdomsGame::cursor_capture,
    &KingdomsGame::cursor_defend,
    &KingdomsGame::cursor_repair,
    &KingdomsGame::cursor_patrol,
    &KingdomsGame::cursor_pickup,
    &KingdomsGame::cursor_teleport,
    &KingdomsGame::cursor_revive,
    &KingdomsGame::cursor_reclaim,
    &KingdomsGame::cursor_load,
    &KingdomsGame::cursor_unload,
    &KingdomsGame::cursor_move,
    &KingdomsGame::cursor_select,
    &KingdomsGame::cursor_findsite,
    &KingdomsGame::cursor_red,
    &KingdomsGame::cursor_grn,
    &KingdomsGame::cursor_normal,
    &KingdomsGame::cursor_hourglass,
    &KingdomsGame::cursor_path,
};

/// Asks the view whether a fixed point is in sight of the camera.
bool in_view(const MarkView& view, const CellPoint& point) {
    const auto& hooks = view.hooks;
    return require_hook(hooks.visible, "console_test_point_in_view", not_implemented)(
               hooks.context, point
           ) != 0;
}

/// Resolves a cursor picture with at least one frame.
const formats::gaf::Sequence& picture_of(const MarkView& view, oa_ref32 ref) {
    const auto& sprites = view.hooks.sprites;
    const auto& sequence =
        require_hook(sprites.sequence, "cursor picture", not_implemented)(sprites.context, ref);
    if (sequence.frames.empty())
        not_implemented("cursor picture frames");
    return sequence;
}

/// Frame count and first frame's duration of a picture.
marks::Sequence timing_of(const formats::gaf::Sequence& sequence) {
    return {static_cast<uint16_t>(sequence.frames.size()), sequence.frames.front().duration};
}

/// Draws a cursor picture's frame at a map point.
void blit(
    const MarkView& view,
    const OrderFrame& frame,
    const formats::gaf::Sequence& sequence,
    int32_t index,
    const CellPoint& point
) {
    const auto& sprites = view.hooks.sprites;
    const auto at = project_order_point(point, frame);
    if (sprites.place)
        sprites.place(sprites.context, point);
    require_hook(sprites.draw, "ui_hud_draw_scene_node", not_implemented)(
        sprites.context, formats::gaf::frame_at(&sequence, index), at.x, at.y, picture_blend, 0, 0
    );
}

/// Borrows the holder, gives its backend to `paint`, then releases the holder.
template <class Paint>
void locked(const MarkView& view, Paint paint) {
    const auto& draw = view.hooks.draw;
    const present::core::DrawingLock lock(draw, not_implemented);
    const auto backend = lock.device;
    paint(backend);
}

/// An untextured vertex at a pixel.
present::core::HandlerVertex vertex(int32_t x, int32_t y, uint32_t colour) {
    return {static_cast<float>(x), static_cast<float>(y), 0.0f, 1.0f, colour, 0, 0.0f, 0.0f};
}

CellPoint cell(const marks::Point& point) {
    return {point.x, point.y, point.z};
}

marks::Point mark(const CellPoint& point) {
    return {point.x, point.y, point.z};
}

/// Keeps a mid-span target for a kind with bit 0x20, otherwise the order's point.
CellPoint order_point(const MarkView& view, const sim::orders::KingdomsOrder& order) {
    const auto flags = require_hook(view.hooks.kind_flags, "sim_named_record_at", not_implemented)(
        view.hooks.context, order.kind
    );
    if ((flags & middle_target) == 0)
        return {order.pos_x, order.pos_y, order.pos_z};
    return {
        average(order.span_d, order.span_a),
        average(order.span_e, order.span_b),
        average(order.span_f, order.span_c)
    };
}

} // namespace

/// Shape cues dash a ring that is neither the viewer's nor an ally's.
bool other_players_cues(const KingdomsGame& game, const KingdomsUnit& unit) {
    if (!oa::present::colour_vision::shape_cues_active())
        return false;
    if (unit.seat_byte == game.local_seat || unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    if (game.local_seat >= OA_KINGDOMS_PLAYER_COUNT)
        return true;
    return !seat_counts_ally(game.players[unit.seat_byte], game.local_seat);
}

void render_draw_range_ring(
    const MarkView& view,
    const OrderFrame& frame,
    const CellPoint& centre,
    int32_t radius,
    uint32_t colour,
    const char* label,
    int32_t place,
    bool dashed
) {
    const int32_t count = marks::circle_segments(radius);
    if (count <= 0)
        return;
    constexpr int32_t whole_turn = 0x10000;
    const int32_t step = whole_turn / count;
    const auto magnitude = static_cast<int32_t>(static_cast<uint32_t>(radius) << fractional_bits);
    const auto ground = [&](const marks::Point& at) {
        return int32_t{sim::map::map_ground_height(view.game, view.plots, cell(at))};
    };
    const auto inside = [&](PicturePoint at) {
        return oa::base::geometry::rect_contains_point(&view.clip, at.x, at.y);
    };
    std::vector<present::core::HandlerVertex> vertices;
    vertices.reserve(static_cast<size_t>(count) * 2);
    std::vector<CellPoint> places;
    int32_t angle = 0;
    for (int32_t i = 0; i < count; ++i) {
        const auto first = cell(
            marks::circle_point(mark(centre), static_cast<uint16_t>(angle), magnitude, ground)
        );
        const auto from = project_order_point(first, frame);
        angle += step;
        const auto last = cell(
            marks::circle_point(mark(centre), static_cast<uint16_t>(angle), magnitude, ground)
        );
        const auto to = project_order_point(last, frame);
        if (dashed && (i % 2) != 0)
            continue;
        if (!inside(from) && !inside(to))
            continue;
        vertices.push_back(vertex(from.x, from.y, colour));
        vertices.push_back(vertex(to.x, to.y, colour));
        places.push_back(first);
        places.push_back(last);
    }
    if (!vertices.empty()) {
        locked(view, [&](oa_ref32 backend) {
            require_hook(view.hooks.state, "state", not_implemented)(
                view.hooks.context, backend, ring_mode, 0
            );
            if (view.hooks.draw.places)
                view.hooks.draw.places(view.hooks.draw.context, places);
            require_hook(view.hooks.submit, "submit", not_implemented)(
                view.hooks.context, backend, line_list, vertices
            );
        });
    }
    if (!label || vertices.empty())
        return;
    const auto half = static_cast<int32_t>(vertices.size()) / 2;
    const auto chosen = static_cast<size_t>(std::min(half, place * 3));
    const auto& at = vertices[chosen];
    PicturePoint pen{static_cast<int32_t>(at.x), static_cast<int32_t>(at.y)};
    if (view.hooks.screen ? !view.hooks.screen(view.hooks.context, places[chosen], pen)
                          : !inside(pen))
        return;
    require_hook(view.hooks.label, "text_draw_glyphs", not_implemented)(
        view.hooks.context, pen.x, pen.y, label, label_font, label_bytes
    );
}

void render_draw_weapon_overlay(
    const MarkView& view,
    const OrderFrame& frame,
    sim::orders::KingdomsOrder& order,
    CellPoint& point
) {
    const auto& hooks = view.hooks;
    const auto unit_of = require_hook(hooks.unit, "unit", not_implemented);
    const auto& unit = unit_of(hooks.context, order.bound);
    CellPoint target{};
    if (!order.target) {
        target = order_point(view, order);
    } else {
        const auto& victim = unit_of(hooks.context, order.target);
        const bool sees = require_hook(hooks.in_sight, "unit in sight", not_implemented)(
                              hooks.context, unit.seat, victim
                          ) != 0;
        const auto pair = order.carried_pair;
        marks::SeenTarget seen{
            (order.marks & target_seen) != 0,
            static_cast<int16_t>(pair & 0xffffu),
            static_cast<int16_t>(pair >> 16)
        };
        const CellPoint place{victim.pos_x, victim.pos_y, victim.pos_z};
        target = cell(marks::target_point(mark(place), mark(place), sees, seen));
        if (seen.latched)
            order.marks = order.marks | target_seen;
        order.carried_pair = static_cast<uint32_t>(static_cast<uint16_t>(seen.x)) |
                             (static_cast<uint32_t>(static_cast<uint16_t>(seen.z)) << 16);
    }
    const auto cursor = require_hook(hooks.kind_cursor, "sim_named_record_at", not_implemented)(
        hooks.context, order.kind
    );
    if (cursor == 0 || !in_view(view, target)) {
        point = target;
        return;
    }
    const auto& game = view.game;
    if (view.show_ranges && (cursor == attack_cursor || cursor == airstrike_cursor)) {
        const uint32_t colour = (game.sim_tick & 1) ? dark_red : red;
        std::array<marks::TargetWeapon, 3> slots{};
        for (size_t i = 0; i < slots.size(); ++i) {
            const auto ref = unit.weapons[i].weapon;
            if (!ref)
                continue;
            const auto& weapon =
                require_hook(hooks.weapon, "weapon", not_implemented)(hooks.context, ref);
            const uint16_t area = weapon.area_of_effect;
            slots[i] = {
                true, area, static_cast<uint32_t>(area >> 1), static_cast<uint32_t>(weapon.coverage)
            };
        }
        const auto& type =
            require_hook(hooks.definition, "definition", not_implemented)(hooks.context, unit.def);
        // The attack length is read as an unsigned word.
        const uint32_t length = type.attack_run_length;
        const bool dashed = other_players_cues(view.game, unit);
        marks::target_circles(slots, length, [&](uint32_t radius, const char* text, int32_t at) {
            render_draw_range_ring(
                view, frame, target, static_cast<int32_t>(radius), colour, text, at, dashed
            );
        });
    }
    if (cursor >= std::size(cursors))
        not_implemented("order cursor");
    const auto& picture = picture_of(view, game.*cursors[cursor]);
    const auto index = marks::target_frame(game.sim_tick, timing_of(picture));
    locked(view, [&](oa_ref32 backend) {
        require_hook(hooks.draw.set_state, "set_state", not_implemented)(
            hooks.draw.context, backend, picture_state
        );
        blit(view, frame, picture, index, target);
        point = target;
    });
}

void render_draw_cursor_path(
    const MarkView& view,
    const OrderFrame& frame,
    sim::orders::KingdomsOrder& order,
    CellPoint& point,
    uint32_t animate
) {
    const auto start = point;
    render_draw_weapon_overlay(view, frame, order, point);
    if (!animate)
        return;
    const auto& game = view.game;
    const auto age = static_cast<int32_t>(game.sim_tick - order.opened_tick);
    const marks::Point delta{
        static_cast<int32_t>(static_cast<uint32_t>(point.x) - static_cast<uint32_t>(start.x)),
        static_cast<int32_t>(static_cast<uint32_t>(point.y) - static_cast<uint32_t>(start.y)),
        static_cast<int32_t>(static_cast<uint32_t>(point.z) - static_cast<uint32_t>(start.z)),
    };
    constexpr int32_t one_pixel = 0x10000;
    if (marks::path_length(delta, marks::SumOrder::z_first) < one_pixel)
        return;
    const auto& pips = picture_of(view, game.cursor_path);
    marks::walk_path_pips(
        mark(start),
        mark(point),
        age,
        timing_of(pips),
        marks::SumOrder::z_first,
        [&](const marks::Point& at, int32_t index) {
            if (!in_view(view, cell(at)))
                return false;
            blit(view, frame, pips, index, cell(at));
            return true;
        }
    );
}

void render_draw_target_ring(
    const MarkView& view,
    const OrderFrame& frame,
    const sim::orders::KingdomsOrder& order,
    CellPoint& point
) {
    const auto& hooks = view.hooks;
    CellPoint centre{order.pos_x, order.pos_y, order.pos_z};
    int32_t radius = default_ring_radius;
    if (order.target) {
        const auto& target =
            require_hook(hooks.unit, "unit", not_implemented)(hooks.context, order.target);
        centre = {target.pos_x, target.pos_y, target.pos_z};
        const auto& type = require_hook(hooks.definition, "definition", not_implemented)(
            hooks.context, target.def
        );
        radius = static_cast<int16_t>(static_cast<uint32_t>(type.extent_width_x) >> 16);
    }
    if (!in_view(view, centre)) {
        point = centre;
        return;
    }
    const auto origin = project_order_point(centre, frame);
    std::array<present::core::HandlerVertex, marks::ring_points> vertices{};
    const auto points = marks::target_ring({origin.x, origin.y}, radius);
    for (size_t i = 0; i < points.size(); ++i)
        vertices[i] = vertex(points[i].x, points[i].y, red);
    std::array<CellPoint, marks::ring_points> places{};
    for (size_t i = 0; i < points.size(); ++i)
        places[i] =
            present::view::unproject_point({points[i].x, points[i].y}, centre.y, frame.x, frame.z);
    locked(view, [&](oa_ref32 backend) {
        require_hook(hooks.state, "state", not_implemented)(hooks.context, backend, ring_mode, 0);
        if (hooks.draw.places)
            hooks.draw.places(hooks.draw.context, places);
        require_hook(hooks.submit, "submit", not_implemented)(
            hooks.context, backend, line_strip, vertices
        );
        point = centre;
    });
}

namespace {
namespace rings = oa::ui::range_rings;

constexpr uint32_t cloak_white = 0xffffffff;
constexpr uint32_t blast_red = 0xffff0000;
constexpr uint32_t range_yellow = 0xffffff00;
constexpr uint32_t armor_purple = 0xff800080;
constexpr uint32_t attack_magenta = 0xffff00ff;
constexpr uint32_t joy_red = 0xffff0000;
constexpr uint32_t weapon_red = 0xffff0000;
constexpr uint32_t weapon_dark_red = 0xff800000;
/// The activity bit of a cloaked unit.
constexpr uint8_t cloaked_activity = 4;

rings::Field field(size_t offset, rings::Width width) {
    return {static_cast<uint16_t>(offset), width};
}

/// The weapon slots and the fields both range drawings read.
rings::Layout ring_layout() {
    using W = rings::Width;
    rings::Layout layout{};
    layout.slot_origin = static_cast<uint16_t>(offsetof(KingdomsUnit, weapons));
    layout.slot_stride = static_cast<uint16_t>(sizeof(KingdomsWeaponSlot));
    layout.slot_count = 3;
    layout.slot_reference = static_cast<uint16_t>(offsetof(KingdomsWeaponSlot, weapon));
    layout.weapon_range = field(offsetof(KingdomsWeapon, range), W::signed_32);
    layout.weapon_area = field(offsetof(KingdomsWeapon, area_of_effect), W::unsigned_16);
    layout.min_cloak = field(offsetof(KingdomsUnitDef, min_cloak_distance), W::signed_16);
    layout.sight = field(offsetof(KingdomsUnitDef, sight_distance), W::signed_16);
    layout.kamikaze = field(offsetof(KingdomsUnitDef, kamikaze_distance), W::unsigned_16);
    layout.definition_flags = field(offsetof(KingdomsUnitDef, trait_flags), W::unsigned_32);
    layout.kamikaze_mask = OA_KINGDOMS_TRAIT_KAMIKAZE;
    layout.explode_as = field(offsetof(KingdomsUnitDef, explode_as), W::unsigned_32);
    layout.state_flags = field(offsetof(KingdomsUnit, activity), W::byte);
    layout.cloaked_mask = cloaked_activity;
    layout.movement = field(offsetof(KingdomsUnit, motion), W::unsigned_32);
    layout.direct_in_play = true;
    layout.direct_range = blast_red;
    layout.direct_cloak = cloak_white;
    return layout;
}

/// Draws each chosen circle with the view's circle drawing.
struct RingPass {
    const MarkView& view;
    const OrderFrame& frame;
    bool dashed{};

    void operator()(const rings::Circle& circle) const {
        render_draw_range_ring(
            view,
            frame,
            {circle.x, circle.y, circle.z},
            static_cast<int32_t>(circle.radius),
            circle.color,
            circle.label,
            circle.label_place,
            dashed
        );
    }
};

/// The unit's definition and a resolver for its weapons.
template <class Draw>
void with_records(const MarkView& view, const KingdomsUnit& unit, Draw draw) {
    const auto& hooks = view.hooks;
    const auto& type =
        require_hook(hooks.definition, "definition", not_implemented)(hooks.context, unit.def);
    const auto weapon = [&](uint32_t ref) {
        return &require_hook(hooks.weapon, "weapon", not_implemented)(hooks.context, ref);
    };
    draw(type, weapon);
}
} // namespace

void render_draw_range_rings(
    const MarkView& view, const OrderFrame& frame, const sim::orders::KingdomsOrder& order
) {
    const auto& hooks = view.hooks;
    const auto& unit =
        require_hook(hooks.unit, "unit", not_implemented)(hooks.context, order.bound);
    with_records(view, unit, [&](const KingdomsUnitDef& type, auto weapon) {
        rings::draw_in_play(
            &unit,
            &type,
            ring_layout(),
            weapon,
            {unit.pos_x, unit.pos_y, unit.pos_z},
            view.game.sim_tick,
            nullptr,
            0,
            RingPass{view, frame, other_players_cues(view.game, unit)}
        );
    });
}

void sim_load_unit_ranges(const MarkView& view, const OrderFrame& frame, const KingdomsUnit& unit) {
    using W = rings::Width;
    const auto distance = [](const char* label, size_t offset, W width, uint32_t colour) {
        rings::Ring ring{};
        ring.label = label;
        ring.distance = field(offset, width);
        ring.color = colour;
        return ring;
    };
    const auto weapon = [](const char* label, uint8_t slot) {
        rings::Ring ring{};
        ring.label = label;
        ring.from_weapon = true;
        ring.weapon_slot = slot;
        ring.color_kind = rings::ColorKind::direct_by_tick;
        ring.color = weapon_red;
        ring.alternate = weapon_dark_red;
        ring.counted = false;
        ring.label_index = static_cast<int8_t>(slot);
        return ring;
    };
    using Def = KingdomsUnitDef;
    const rings::Ring list[] = {
        distance("mincloak", offsetof(Def, min_cloak_distance), W::signed_16, range_yellow),
        distance("sight", offsetof(Def, sight_distance), W::signed_16, range_yellow),
        distance("radar", offsetof(Def, radar_distance), W::signed_16, range_yellow),
        distance("build distance", offsetof(Def, build_distance), W::unsigned_16, range_yellow),
        distance(
            "transport distance", offsetof(Def, transport_distance), W::unsigned_16, range_yellow
        ),
        distance("maneuver", offsetof(Def, maneuver_leash), W::unsigned_16, range_yellow),
        distance(
            "kamikazedistance", offsetof(Def, kamikaze_distance), W::unsigned_16, range_yellow
        ),
        distance(
            "armor adjustment",
            offsetof(Def, adjust_armor) + offsetof(KingdomsAdjust, radius),
            W::signed_32,
            armor_purple
        ),
        distance(
            "attack adjustment",
            offsetof(Def, adjust_attack) + offsetof(KingdomsAdjust, radius),
            W::signed_32,
            attack_magenta
        ),
        distance(
            "joy adjustment",
            offsetof(Def, adjust_joy) + offsetof(KingdomsAdjust, radius),
            W::signed_32,
            joy_red
        ),
        weapon("weapon1 range", 0),
        weapon("weapon2 range", 1),
        weapon("weapon3 range", 2),
    };
    with_records(view, unit, [&](const KingdomsUnitDef& type, auto resolve) {
        rings::draw(
            &unit,
            &type,
            ring_layout(),
            list,
            resolve,
            {unit.pos_x, unit.pos_y, unit.pos_z},
            view.game.sim_tick,
            nullptr,
            0,
            RingPass{view, frame, other_players_cues(view.game, unit)}
        );
    });
}

} // namespace oa::kingdoms::ui::hud
