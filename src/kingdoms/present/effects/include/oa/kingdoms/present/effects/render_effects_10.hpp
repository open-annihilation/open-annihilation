// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lightning along a shot and around a unit.
#pragma once

#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::effects {

#pragma pack(push, 1)

/// The three bands of a bolt, from the centre outwards.
struct LightningStyle {
    int32_t bolt_count{};
    int32_t jagginess{};
    uint32_t inner_color{};
    uint32_t middle_color{};
    uint32_t outer_color{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(LightningStyle, 20);
OA_ASSERT_OFFSET(LightningStyle, bolt_count, 0);
OA_ASSERT_OFFSET(LightningStyle, jagginess, 4);
OA_ASSERT_OFFSET(LightningStyle, inner_color, 8);
OA_ASSERT_OFFSET(LightningStyle, middle_color, 12);
OA_ASSERT_OFFSET(LightningStyle, outer_color, 16);

/// Operations on a lightning path or a shot's texture. Null ends play on use.
struct LightningHooks {
    void* context{};
    /// Replaces the interior points between the two inclusive indices in place.
    /// Uses the match stream once per midpoint. Amplitude is in pixels.
    void (*subdivide)(
        void*,
        std::span<core::PicturePoint>,
        int32_t low,
        int32_t high,
        int32_t amplitude,
        uint32_t& random_state
    ){};
    /// Resolves a nonzero shot effect slot to its picture and surface.
    const KingdomsEffect& (*effect)(void*, oa_ref32){};
};

/// Per-draw bindings. The caller supplies the current viewport and match stores.
struct LightningDraw {
    const sim::combat::ShotEnv& match;
    Rect32 clip{}; ///< inclusive playfield in screen pixels
    int32_t width{};
    int32_t height{};
    /// One point per pixel of reach plus the end. Signed whole coordinates
    /// span at most 65535 columns and 98302 rows after subtracting half height,
    /// so 98302 + (65535 / 4) + 1 points suffice for every pair.
    std::span<core::PicturePoint> points{};
    /// Indices and packed surface addressed by the effect's picture offsets.
    std::span<uint8_t> picture_memory{};
    view::OutlineHooks lines{};
    view::SpriteHooks sprites{};
    LightningHooks hooks{};
    sim::script::calls::PieceTable pieces{};
    sim::script::calls::ScriptCallHooks scripts{};
    sim::combat::BeamHooks area{};
    const KingdomsMatchSettings* settings{};
    const uint16_t* sight_grid{};
    const uint8_t* seat_sight{};
};

/// Draws successive jagged bolts between two world positions.
/// @param from first end in 16.16 world units
/// @param to second end in 16.16 world units
/// @param style pass count, displacement and three packed colours
/// @param[in,out] draw camera, point store, match stream and drawing operations
/// @quirk A segment is visible only if at least one end lies in the clip.
void render_draw_lightning(
    sim::map::CellPoint from,
    sim::map::CellPoint to,
    const LightningStyle& style,
    LightningDraw& draw
);

/// Moves the near end of a line-of-sight bolt to its caster's weapon piece.
///
/// Every picture does this before it draws the bolt, whether or not either end
/// is in view. A bolt that still waits for its ready tick is left alone.
/// @param[in,out] shot bolt whose near end follows the caster
/// @param draw match, and the caster's pieces and script calls
/// @return whether the bolt is ready to be drawn
bool start_beam_at_muzzle(KingdomsShot& shot, const LightningDraw& draw);

/// Draws a visible shot's optional picture and its beam or lightning bolts.
/// @param weapon line-of-sight lightning behaviour
/// @param[in,out] shot live position and refreshed weapon position
/// @param[in,out] draw match, sight maps, picture and drawing operations
/// @quirk Clipping divides to a whole number before moving the other coordinate.
void render_draw_textured_beam(
    const KingdomsLightningWeapon& weapon, KingdomsShot& shot, LightningDraw& draw
);

/// Draws a mind-control bolt from the muzzle to a nearby unit or a saved point.
/// @param weapon area effect visibility and bolt style
/// @param[in,out] shot target index and saved world position
/// @param[in,out] draw match, area walk, scratch stores and drawing operations
/// @quirk A valid index survives a change of units in the area.
void render_draw_mind_control_lightning(
    const KingdomsRemoteBolt& weapon, KingdomsShot& shot, LightningDraw& draw
);

/// Draws a freezing bolt from the muzzle to a nearby unit or a saved point.
/// @param weapon area effect visibility and bolt style
/// @param[in,out] shot target index and saved world position
/// @param[in,out] draw match, area walk, scratch stores and drawing operations
/// @quirk A saved random point stays fixed while the area remains empty.
void render_draw_freeze_lightning(
    const KingdomsRemoteBolt& weapon, KingdomsShot& shot, LightningDraw& draw
);

/// Names this unit's routines that have no body yet.
///
/// @return an empty span
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_10() noexcept;

} // namespace oa::kingdoms::present::effects
