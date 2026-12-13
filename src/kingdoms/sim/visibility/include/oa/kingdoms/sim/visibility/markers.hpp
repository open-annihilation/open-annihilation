// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Markers and effects drawn only where the periodic seat can see them.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::visibility {

/// Second argument of an animated effect frame.
inline constexpr int32_t sprite_frame_kind = 0xc4;

/// Scale applied to an animated frame before it is halved.
inline constexpr double sprite_frame_scale = 0.75;

/// Marker drawn when its cell is visible. The wide and near lookups differ
/// in which second key they pass.
struct SeenMarker {
    uint32_t key{};
    int16_t x{};
    int16_t height{};
    int16_t z{};
    uint32_t wide_key{};
    uint32_t near_key{};
};

/// Span drawn as a small quad when its cell is visible.
struct SeenSpan {
    int16_t x{};
    int16_t height{};
    int16_t z{};
    uint32_t extra{};
};

/// Picture flags of an effect definition.
///
/// These are the two dwords the effect reads from its definition. The
/// definition slot is 32 bits, so the record is passed beside the effect.
struct EffectDef {
    /// When this is not 0, the ground sprite is drawn.
    int32_t ground_picture{};
    /// When this is not 0, the raised sprite is drawn.
    int32_t raised_picture{};
};

/// One effect with 16.16 positions. The world shorts are the high halves.
struct TimedEffect {
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    uint32_t ground_sprite{};
    uint32_t raised_sprite{};
    uint32_t extra_key{};
    uint32_t extra_value{};
    /// When this is not 0, the linked draw is called.
    uint32_t linked{};
    /// draw_due_effect returns until the simulation tick reaches this.
    uint32_t due_tick{};
};

/// One node of an effect list.
struct EffectNode {
    /// Pass two draws a sprite when this is not 0.
    uint32_t sprite_ready{};
    MapPoint point{};
    /// Simulation tick the animation counts from.
    uint32_t started{};
    /// Index into the frame table. The table is not bounds-checked.
    uint32_t frame_index{};
    /// When this is not 0, pass one draws an animated frame.
    uint8_t animated{};
    EffectNode* next{};
};

/// Frame table. Three dwords per index: divisor, start, end.
struct EffectFrames {
    const int32_t* triples{};
};

/// Calls made while drawing a seen marker or span.
///
/// An unset call ends the program and names it. on_screen's whole result is
/// tested: any value other than 0 means the point is on screen.
struct MarkerHooks {
    void* context{};

    /// Looks up a marker. The whole result is passed to draw_marker.
    uint32_t (*lookup)(void* context, uint32_t key, uint32_t second){};

    /// Draws a marker at a screen position.
    void (*draw_marker)(
        void* context, uint32_t draw_context, uint32_t lookup, int32_t x, int32_t y
    ){};

    /// Draws a span quad.
    ///
    /// with_object is true when the span itself is the fifth value, and false
    /// when only the four positions are passed. extra is the span's extra dword.
    void (*draw_span)(
        void* context,
        const SeenSpan* span,
        uint32_t draw_context,
        int32_t x,
        int32_t y,
        int32_t x1,
        int32_t y1,
        uint32_t extra,
        bool with_object
    ){};
};

/// Calls made while drawing effects. An unset call ends the program and names it.
///
/// on_screen's whole result is tested. height's whole result is a height in
/// world units. sprite and sprite_key return the sprite in the whole result.
struct EffectHooks {
    void* context{};

    /// Called once before either pass, on the effect owner, with no arguments.
    void (*prepare)(void* context){};

    /// Nonzero when the point is on screen.
    int (*on_screen)(void* context, const MapPoint& point){};

    /// Height of a point. The whole result is used, and half of it is subtracted
    /// from the screen position.
    int (*height)(void* context, const MapPoint& point){};

    /// Sprite for an effect-list node. The whole result is passed to draw_sprite.
    int (*sprite)(void* context, const EffectNode& node){};

    /// Sprite for a key on a timed effect.
    int (*sprite_key)(void* context, uint32_t key){};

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
        uint32_t extra_key,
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
/// the point one pixel down and to the right, and the span itself is passed.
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
/// The screen position matches draw_seen_span. The quad is four positions
/// only; the span itself is not passed.
void draw_seen_span_wide(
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

/// Draws the effects on an owner, in two passes, where the seat can see them.
///
/// prepare is called first. Pass one draws an animated frame for a node that
/// is on screen, visible, and marked animated. The frame is the elapsed tick
/// divided by the triple's first dword, multiplied by the gap between the
/// third and the second, then added to the second. Each of those steps is
/// rounded to double precision and then truncated toward zero. Half of that
/// value, and half of the value times sprite_frame_scale, are passed with
/// sprite_frame_kind. Pass two draws the node's sprite when it is on screen,
/// visible, and sprite_ready is not 0. The three components of that draw are 0.
///
/// @param head first node; a null head draws nothing after prepare
/// @param frames triples indexed by each animated node's frame_index
/// @param game view and the periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks prepare, on screen, sprite and the two draws
void draw_visible_effects(
    EffectNode* head,
    const EffectFrames& frames,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

/// Forwards to draw_visible_effects.
void draw_los_culled_effects(
    EffectNode* head,
    const EffectFrames& frames,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

/// Draws a timed effect where the seat can see it.
///
/// When the raised picture is set, the height call's result is shifted into
/// the high half of a copy of the position and that copy is tested for the
/// screen and for sight. A visible one is drawn with components 1, 0, 0,
/// using a second height call. The original position is then tested. When it
/// is on screen and visible, a nonzero linked dword draws the link, and a
/// ground picture draws a sprite with components 0, 0, 0.
///
/// @param effect positions, sprite keys and the linked dword
/// @param def picture flags
/// @param game view and the periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks on screen, height, sprite and the draws
void draw_timed_effect(
    const TimedEffect& effect,
    const EffectDef& def,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

/// Draws an effect once its tick has arrived, where the seat can see it.
///
/// Returns at once while due_tick is above the simulation tick, compared as
/// unsigned. Otherwise one on-screen test and one sight test gate every draw.
/// The raised picture uses a height call. The linked draw and the ground
/// picture follow, as in draw_timed_effect.
///
/// @param effect positions and the due tick
/// @param def picture flags
/// @param game view, tick and the periodic seat's bit
/// @param settings los_on selects the byte map
/// @param seat periodic seat
/// @param grid sight words
/// @param los seat bytes
/// @param hooks on screen, height, sprite and the draws
void draw_due_effect(
    const TimedEffect& effect,
    const EffectDef& def,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const EffectHooks& hooks
);

} // namespace oa::kingdoms::sim::visibility
