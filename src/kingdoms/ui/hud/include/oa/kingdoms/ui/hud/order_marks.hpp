// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The marks of a unit's queued orders, drawn over the battlefield while Shift
// is held: the cursor at each target, the pips along the path, the rings round
// targets and the circles of a unit's ranges.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::hud {

using present::view::OrderFrame;

/// Services the marks of queued orders draw with. An unset call ends the
/// program when it is reached.
struct MarkHooks {
    void* context{};
    /// Nonzero when a fixed point is in the view: console_test_point_in_view.
    int32_t (*visible)(void*, const sim::map::CellPoint&){};
    /// Drawing bits of an order kind; 0x20 marks the middle of the order's span.
    /// The order kinds' table binds this.
    uint32_t (*kind_flags)(void*, uint8_t kind){};
    /// Cursor of an order kind: its place among the match's cursor pictures,
    /// zero for none. The order kinds' table binds this.
    uint8_t (*kind_cursor)(void*, uint8_t kind){};
    /// The unit a reference names: an order's bound unit or its target.
    const KingdomsUnit& (*unit)(void*, oa_ref32){};
    /// The definition a unit's reference names.
    const KingdomsUnitDef& (*definition)(void*, oa_ref32){};
    /// The weapon a slot's nonzero reference names.
    const KingdomsWeapon& (*weapon)(void*, oa_ref32){};
    /// Nonzero when the seat a unit's seat reference names sees `target`.
    /// The sight test binds this.
    int32_t (*in_sight)(void*, oa_ref32 seat, const KingdomsUnit& target){};
    /// Draws text at the pen in a font slot, -1 for the handler's own, up to
    /// `limit` bytes, inside the text handler's lock.
    void (*label)(void*, int32_t x, int32_t y, const char* text, int32_t slot, int32_t limit){};
    /// Optional. Finds the pixel the drawn view shows a 16.16 map point at, for a
    /// view turned to another side; false off the battlefield. Null: the view is
    /// from above.
    bool (*screen)(void*, const sim::map::CellPoint& point, present::core::PicturePoint& at){};
    /// Borrows the drawing holder and its backend, sets the blend rule and
    /// releases the holder.
    present::core::HandlerDrawHooks draw{};
    /// Sets a drawing state on the locked backend.
    void (*state)(void*, oa_ref32 backend, uint32_t mode, uint32_t value){};
    /// Submits one primitive batch while the holder is locked.
    void (*submit)(
        void*,
        oa_ref32 backend,
        uint32_t primitive,
        std::span<const present::core::HandlerVertex> vertices
    ){};
    /// The cursor pictures and their frames.
    present::view::SpriteHooks sprites{};
};

/// The match records and the view the marks of queued orders read.
struct MarkView {
    const KingdomsGame& game;
    std::span<const sim::map::MapPlot> plots{};
    /// Inclusive rectangle of the battlefield on the screen.
    Rect32 clip{};
    /// Nonzero while the range display is on.
    uint32_t show_ranges{};
    MarkHooks hooks{};
};

/// Draws a circle around a point, lifted onto the ground, and its label.
///
/// The circle has one segment for each eight pixels of its circumference; a
/// segment with either end inside the battlefield is drawn, in `colour`. A
/// label goes at drawn point `place * 3`, or at the middle drawn point when
/// fewer are drawn, if that point is inside the battlefield.
///
/// @param view ground, battlefield rectangle and drawing services
/// @param frame pixel origin
/// @param centre circle centre in 16.16 units
/// @param radius radius in pixels; zero or less draws nothing
/// @param colour packed ARGB of the segments
/// @param label text, or null for none
/// @param place which third of the segments the label follows
/// @param dashed true to keep every other segment, for another player's ring
void render_draw_range_ring(
    const MarkView& view,
    const OrderFrame& frame,
    const sim::map::CellPoint& centre,
    int32_t radius,
    uint32_t colour,
    const char* label,
    int32_t place,
    bool dashed = false
);

/// Draws the cursor picture at an order's target and returns the target.
///
/// The target is the target unit, where it was last seen when the bound
/// unit's seat does not see it; without one, the middle of the order's span
/// for a kind with bit 0x20, else the order's point. Nothing is drawn for a
/// kind with no cursor or a target outside the view. With the range display
/// on, a kind showing the attack or air-strike cursor first draws the
/// weapons' areas and coverages and the attack length around the target.
///
/// @param view cursor pictures, the kind table and drawing services
/// @param frame pixel origin
/// @param[in,out] order the order; its last seen place is kept
/// @param[out] point the target in 16.16 units
void render_draw_weapon_overlay(
    const MarkView& view,
    const OrderFrame& frame,
    sim::orders::KingdomsOrder& order,
    sim::map::CellPoint& point
);

/// Draws an order's cursor picture and, when animating, the pips sliding to it.
///
/// The pips start at `point`, lie every 48 pixels towards the target and
/// slide forward over 30 ticks of the order's age; a pip outside the view is
/// skipped and does not advance the frame.
///
/// @param view cursor pictures, the kind table and drawing services
/// @param frame pixel origin
/// @param[in,out] order the order; its last seen place is kept
/// @param[in,out] point in: where the previous order ended; out: the target
/// @param animate nonzero to draw the pips
void render_draw_cursor_path(
    const MarkView& view,
    const OrderFrame& frame,
    sim::orders::KingdomsOrder& order,
    sim::map::CellPoint& point,
    uint32_t animate
);

/// Draws a red ring flattened to 0.89 around an order's target.
///
/// The ring surrounds the target unit, as wide as its type, or the order's
/// point with a radius of 32 pixels. A centre outside the view draws nothing.
///
/// @param view drawing services
/// @param frame pixel origin
/// @param order the order
/// @param[out] point the ring's centre in 16.16 units
void render_draw_target_ring(
    const MarkView& view,
    const OrderFrame& frame,
    const sim::orders::KingdomsOrder& order,
    sim::map::CellPoint& point
);

/// Draws the order's bound unit's cloak circle and its pulsing blast.
///
/// The cloak circle, white, is drawn while the unit is cloaked and its cloak
/// distance is not zero. A kamikaze unit with an explosion weapon gets a red
/// circle pulsing over 60 ticks from 8 pixels up to half the explosion's
/// area, then a red circle of its kamikaze distance when it can move, or of
/// its sight when it cannot.
///
/// @param view the unit, its definition and weapons, and the circle's drawing
/// @param frame pixel origin
/// @param order the order whose bound unit is drawn
void render_draw_range_rings(
    const MarkView& view, const OrderFrame& frame, const sim::orders::KingdomsOrder& order
);

/// Draws the unit's labelled ranges at its place.
///
/// In order, each one not zero: mincloak, sight, radar, build distance,
/// transport distance, maneuver and kamikazedistance in yellow, then the
/// armor, attack and joy adjustments' radii in purple, magenta and red, each
/// taking the next label place. Then each weapon with a range, at label place
/// 0, 1 or 2, red on an even tick and dark red on an odd one.
///
/// @param view the unit's definition and weapons, and the circle's drawing
/// @param frame pixel origin
/// @param unit the unit
void sim_load_unit_ranges(const MarkView& view, const OrderFrame& frame, const KingdomsUnit& unit);

} // namespace oa::kingdoms::ui::hud
