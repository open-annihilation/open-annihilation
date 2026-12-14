// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Markers and effects drawn only where the periodic seat can see them.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::visibility {

/// Second argument of an animated effect frame.
inline constexpr int32_t sprite_frame_kind = 0xc4;

/// Scale applied to an animated frame before it is halved.
inline constexpr double sprite_frame_scale = 0.75;

#pragma pack(push, 1)

/// A marker has two possible second keys for its sprite lookup.
struct SeenMarker {
    uint32_t key{};
    MapPoint point{};
    uint8_t block_after_point[4]{};
    uint32_t near_key{};
    uint8_t block_after_near_key[0x14]{};
    uint32_t wide_key{};
};

OA_ASSERT_SIZE(SeenMarker, 0x30);
OA_ASSERT_OFFSET(SeenMarker, key, 0);
OA_ASSERT_OFFSET(SeenMarker, point, 4);
OA_ASSERT_OFFSET(SeenMarker, near_key, 0x14);
OA_ASSERT_OFFSET(SeenMarker, wide_key, 0x2c);

/// Point and drawing value of a visible span.
struct SeenSpan {
    MapPoint point{};
    uint8_t block_after_point[0x1c]{};
    uint32_t extra{};
};

OA_ASSERT_SIZE(SeenSpan, 0x2c);
OA_ASSERT_OFFSET(SeenSpan, point, 0);
OA_ASSERT_OFFSET(SeenSpan, extra, 0x28);

/// A wide span carries a leading word pair before its point.
struct SeenSpanWide {
    uint8_t block_before_point[4]{};
    MapPoint point{};
    uint8_t block_after_point[0x20]{};
    uint32_t extra{};
};

OA_ASSERT_SIZE(SeenSpanWide, 0x34);
OA_ASSERT_OFFSET(SeenSpanWide, point, 4);
OA_ASSERT_OFFSET(SeenSpanWide, extra, 0x30);

/// Opposite corners of the one-pixel rectangle copied by the span draw.
struct SpanRect {
    int32_t x{};
    int32_t y{};
    int32_t x1{};
    int32_t y1{};
};

OA_ASSERT_SIZE(SpanRect, 16);
OA_ASSERT_OFFSET(SpanRect, x, 0);
OA_ASSERT_OFFSET(SpanRect, y, 4);
OA_ASSERT_OFFSET(SpanRect, x1, 8);
OA_ASSERT_OFFSET(SpanRect, y1, 12);

/// The sprite lookup takes this whole part. A list node tests ready first.
struct SpritePart {
    uint8_t block_before_ready[8]{};
    uint32_t ready{};
};

OA_ASSERT_SIZE(SpritePart, 12);
OA_ASSERT_OFFSET(SpritePart, ready, 8);

/// An animated node draws a frame on the first pass and a ready sprite on the second.
struct EffectNode {
    SpritePart sprite{};
    MapPoint point{};
    uint32_t started{};
    uint32_t frame_index{};
    uint8_t animated{};
    oa_ref32 next{};
};

OA_ASSERT_SIZE(EffectNode, 0x25);
OA_ASSERT_OFFSET(EffectNode, sprite, 0);
OA_ASSERT_OFFSET(EffectNode, point, 0xc);
OA_ASSERT_OFFSET(EffectNode, started, 0x18);
OA_ASSERT_OFFSET(EffectNode, frame_index, 0x1c);
OA_ASSERT_OFFSET(EffectNode, animated, 0x20);
OA_ASSERT_OFFSET(EffectNode, next, 0x21);

/// Each pass starts at the owner's current head.
struct EffectOwner {
    uint8_t block_before_head[0x2b5c]{};
    oa_ref32 head{};
};

OA_ASSERT_SIZE(EffectOwner, 0x2b60);
OA_ASSERT_OFFSET(EffectOwner, head, 0x2b5c);

#pragma pack(pop)

/// Calls made while drawing a seen marker or span. An unset call ends the program.
struct MarkerHooks {
    void* context{};

    /// Looks up a marker. The whole result is passed to draw_marker.
    uint32_t (*lookup)(void* context, uint32_t key, uint32_t second){};

    /// Draws a marker at a screen position.
    void (*draw_marker)(
        void* context, uint32_t draw_context, uint32_t lookup, int32_t x, int32_t y
    ){};

    /// Copies the four coordinates and draws with the span's extra dword.
    void (*draw_span)(void* context, uint32_t draw_context, const SpanRect& rect, uint32_t extra){};
};

/// Calls made while drawing effects. An unset call ends the program and names it.
///
/// on_screen's whole result is tested. sprite returns the whole sprite identifier.
struct EffectHooks {
    void* context{};

    /// Called once before either pass, on the effect owner, with no arguments.
    void (*prepare)(void* context, EffectOwner& owner){};

    /// Resolves a nonzero list reference. A null result ends the program.
    const EffectNode* (*resolve)(void* context, oa_ref32 reference){};

    /// Nonzero when the point is on screen.
    int (*on_screen)(void* context, const MapPoint& point){};

    /// Looks up a sprite from the start of a node or either sprite part of a shot.
    int (*sprite)(void* context, std::span<const std::byte, 12> sprite){};

    /// Draws a sprite. The last three arguments are the components the caller passes.
    void (*draw_sprite)(
        void* context, int sprite, int32_t x, int32_t y, int32_t a, int32_t b, int32_t c
    ){};

    /// Draws one animated frame. kind is sprite_frame_kind.
    void (*draw_frame)(
        void* context, int32_t x, int32_t y, int32_t half_value, int32_t half_scaled, int32_t kind
    ){};

    /// Linked draw. Called when the effect's linked dword is not 0.
    void (*linked_draw)(
        void* context,
        const MapPoint& point,
        uint32_t linked,
        std::span<const std::byte, 8> part,
        uint32_t extra_value
    ){};
};

/// Draws a marker when the periodic seat can see its cell.
///
/// The lookup receives the marker key and wide_key. The screen position is
/// the world short minus the origin, with the whole of the vertical sum
/// truncated to a signed short.
///
/// @param marker position and keys
/// @param draw_context passed through to the draw
/// @param origin_x horizontal screen origin
/// @param origin_y vertical screen origin
/// @param game periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks lookup and draw
void draw_seen_marker(
    const SeenMarker& marker,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
);

/// Same drawing as draw_seen_marker, including the wide key.
void draw_seen_marker_wide(
    const SeenMarker& marker,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
);

/// Draws a marker the same way, looking up key and near_key.
void draw_seen_marker_near(
    const SeenMarker& marker,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
);

/// Draws a span quad when the cell is visible.
///
/// The vertical screen position truncates the world z minus the origin to a
/// signed short, then subtracts half the height. The quad is that point and
/// the point one pixel down and to the right.
///
/// @param span position and the extra dword
/// @param draw_context passed through to the draw
/// @param origin_x horizontal screen origin
/// @param origin_y vertical screen origin
/// @param game periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks span draw
void draw_seen_span(
    const SeenSpan& span,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
);

/// Draws a span quad when the cell is visible.
///
/// The screen position and rectangle match draw_seen_span.
void draw_seen_span_wide(
    const SeenSpanWide& span,
    uint32_t draw_context,
    int16_t origin_x,
    int16_t origin_y,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const MarkerHooks& hooks
);

/// Draws the effects on an owner, in two passes, where the seat can see them.
///
/// prepare is called first. Pass one draws an animated frame for a node that
/// is on screen, visible, and marked animated. The frame is the elapsed tick
/// divided by the triple's first dword, multiplied by the gap between the
/// third and the second, then added to the second. Each of those steps is
/// rounded to double precision. Conversion truncates toward zero to 64 bits
/// and keeps the low 32. An animated frame index of 3 or more ends the
/// program naming the effect frame table when that frame is drawn. Half of that
/// value, and half of the value times sprite_frame_scale, are passed with
/// sprite_frame_kind. Pass two draws the node's sprite when it is on screen,
/// visible, and sprite.ready is not 0. The three components of that draw are 0.
///
/// @param owner list owner; a zero head draws nothing after prepare
/// @param game view and the periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks prepare, on screen, sprite and the two draws
void draw_visible_effects(
    EffectOwner& owner,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

/// Forwards to draw_visible_effects, including its frame table bounds check.
void draw_los_culled_effects(
    EffectOwner& owner,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

/// Draws a timed effect where the seat can see it.
///
/// Height is asked first, even without a raised picture. When set, its result goes into
/// the high half of a copy of the position and that copy is tested for the
/// screen and for sight. A visible one is drawn with components 1, 0, 0,
/// using a second height call. The original position is then tested. When it
/// is on screen and visible, a nonzero linked dword draws the link, and a
/// ground picture draws a sprite with components 0, 0, 0.
///
/// @param effect position, sprite parts and the linked dword
/// @param def resolved weapon with art and shadow references
/// @param plots terrain used to place the shadow
/// @param game view and the periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks on screen, sprite and the draws
void draw_timed_effect(
    const KingdomsShot& effect,
    const KingdomsWeapon& def,
    std::span<const map::MapPlot> plots,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

/// Draws an effect once its tick has arrived, where the seat can see it.
///
/// Returns at once while ready_tick is above the simulation tick, compared as
/// unsigned. Otherwise one on-screen test and one sight test gate every draw.
/// The raised picture uses a height call. The linked draw and the ground
/// picture follow, as in draw_timed_effect.
///
/// @param effect positions and the due tick
/// @param def resolved weapon with art and shadow references
/// @param plots terrain used to place the shadow
/// @param game view, tick and the periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks on screen, sprite and the draws
void draw_due_effect(
    const KingdomsShot& effect,
    const KingdomsWeapon& def,
    std::span<const map::MapPlot> plots,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

} // namespace oa::kingdoms::sim::visibility
