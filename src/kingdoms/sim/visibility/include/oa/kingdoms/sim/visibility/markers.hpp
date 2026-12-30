// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Markers and effects drawn only where the periodic seat can see them.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/combat/world_effects.hpp"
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

using SpritePart = KingdomsFeatureCursor;
using EffectNode = KingdomsWorldEffect;
using EffectOwner = KingdomsWorldEffectList;

#pragma pack(pop)

/// Calls made while drawing effects. An unset call ends the program and names it.
///
/// Any nonzero on_screen result counts as on screen.
struct EffectHooks {
    void* context{};

    /// Called once for the effect owner, before either pass.
    void (*prepare)(void* context, EffectOwner& owner){};

    /// Resolves a nonzero list reference. A null result ends the program.
    const EffectNode* (*resolve)(void* context, oa_ref32 reference){};

    /// Nonzero when the point is on screen.
    int (*on_screen)(void* context, const MapPoint& point){};

    /// Looks up a sprite from the start of a node or either sprite part of a shot.
    int (*sprite)(void* context, std::span<const std::byte, 12> sprite){};

    /// Draws a sprite at its projected hotspot. Elevation in map pixels
    /// keeps the body above the terrain when the camera turns.
    void (*draw_sprite)(
        void* context,
        int sprite,
        int32_t x,
        int32_t y,
        int32_t shadow,
        int32_t fade,
        int32_t alpha,
        int32_t elevation
    ){};

    /// Draws one animated frame. kind is sprite_frame_kind. Elevation is the
    /// effect's height in map pixels, for a camera that turns.
    void (*draw_frame)(
        void* context,
        int32_t x,
        int32_t y,
        int32_t half_value,
        int32_t half_scaled,
        int32_t kind,
        int32_t elevation
    ){};

    /// Draws the effect's model. Called when the effect's linked value is not
    /// 0.
    void (*linked_draw)(
        void* context,
        const MapPoint& point,
        uint32_t linked,
        std::span<const std::byte, 8> part,
        uint32_t extra_value
    ){};
};

/// Draws the effects on an owner, in two passes, where the seat can see them.
///
/// prepare is called first. Pass one draws an animated frame for a node that is
/// on screen, visible, and marked animated. The frame is the elapsed tick
/// divided by the triple's first value, multiplied by the gap between the third
/// and the second, then added to the second. Each of those steps is rounded to
/// double precision. Conversion truncates toward zero to 64 bits and keeps the
/// low 32. An animated frame index of 3 or more ends the program naming the
/// effect frame table when that frame is drawn. Half of that value, and half of
/// the value times sprite_frame_scale, are passed with sprite_frame_kind. Pass
/// two draws the node's sprite when it is on screen, visible, and sprite.ready
/// is not 0. The three components of that draw are 0.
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
/// the high half of a copy of the position and that copy is tested for the screen and
/// for sight. A visible one is drawn with components 1, 0, 0, using a second height
/// call. The original position is then tested. When it is on screen and visible, a
/// nonzero linked value draws the link, and a ground picture draws a sprite with
/// components 0, 0, 0.
///
/// @param effect position, sprite parts and the linked value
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
