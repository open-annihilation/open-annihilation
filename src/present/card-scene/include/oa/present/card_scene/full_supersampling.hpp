// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Full tier's anti-aliasing: how a frame is drawn through the world
// target at a supersample factor and reduced to the window. The Enhanced
// anti-aliasing row chooses the factor (render_policy::supersample_factor)
// and the budget S and the texture limit lower it
// (render_policy::fit_supersample_factor); this header holds the rule that
// follows from the zoom: from zoom 1 up the stages draw at the zoom into a
// target whose texture holds the factor's pixels a window pixel, reduced by
// exact halvings (card::Operation::resolve); below zoom 1 a card that draws
// the battlefield into a zoomed-out target, which already holds two texels
// a display pixel, draws no world target, and a card without one draws
// through the world target there too (ZoomedOut). The plan is pure: no SDL
// and no Runtime. Each game's card draws by it, and holds the target it
// draws through in a WorldTarget, which ensure_world_target makes and
// remakes on the game's executor as the factor and the battlefield change.
#pragma once

#include "oa/present/card.hpp"

#include <cstdint>
#include <string>

namespace oa::present::card {
class Executor;
} // namespace oa::present::card

namespace oa::app::full_supersampling {

namespace card = oa::present::card;

/// The world target's size is a multiple of this, in window pixels.
inline constexpr uint32_t target_grain = 12;

/// What a card draws the battlefield into below zoom 1.
enum class ZoomedOut : uint8_t {
    own_target,   ///< a target of its own, finer than the display: no world target
    world_target, ///< the world target, as from zoom 1 up
};

/// How a Full frame at a zoom is drawn through the world target and
/// reduced to the battlefield.
struct WorldTargetPlan {
    /// The target's supersample factor; 1 means no target: the frame
    /// draws as without anti-aliasing.
    uint32_t factor{1};
    /// The target's size in window pixels, the battlefield rounded up to
    /// target_grain; its texture is the size times the factor.
    uint32_t size_width{};
    uint32_t size_height{};
    /// Size pixels per map pixel the stages draw at into the target: the
    /// zoom, so the texture holds factor times zoom texels a map pixel.
    float draw_scale{1.0F};
    /// The part of the texture the frame fills, in texture pixels from its
    /// corner: the whole texture.
    card::Rect source_part{};
    /// Where the part lands, in window pixels from the battlefield's
    /// corner: the size, which the battlefield's scissor clips.
    card::Rect destination{};
};

/// Returns how a frame at a zoom is drawn through the world target at a
/// factor and reduced to a battlefield. At a factor of 1, and below zoom 1
/// at any factor for a card with a zoomed-out target of its own, the plan
/// makes no target: the battlefield's own size and the zoom.
///
/// @param zoom window pixels per map pixel, above 0
/// @param factor the supersample factor in use, a power of two up to 16
/// @param battlefield_width window pixels across the battlefield, above 0
/// @param battlefield_height window pixels down it, above 0
/// @param zoomed_out what the card draws into below zoom 1
/// @return the plan
[[nodiscard]] WorldTargetPlan plan_world_target(
    float zoom,
    uint32_t factor,
    uint32_t battlefield_width,
    uint32_t battlefield_height,
    ZoomedOut zoomed_out
) noexcept;

/// The world target a card's battlefield is drawn into for anti-aliasing,
/// and what the card or the machine refused of it. A card keeps one for as
/// long as its executor is open.
struct WorldTarget {
    uint32_t supersample_asked{1}; ///< the factor the row asks for
    uint32_t supersample{1};       ///< the factor in use: the target's, or 1 without one
    card::TargetHandle world_target{};
    uint32_t world_target_width{};  ///< the target's size across, in window pixels; 0 for none
    uint32_t world_target_height{}; ///< the target's size down
    uint32_t world_target_factor{}; ///< the factor the target was made at; 0 for none
    uint64_t world_target_bytes{};  ///< texture bytes the target and its half hold
    /// The renderer refused the target of this size at this factor, so the
    /// card draws straight until the size or the factor asked changes.
    uint32_t refused_world_width{};
    uint32_t refused_world_height{};
    uint32_t refused_world_factor{};
};

/// What ensure_world_target asks of the game that owns the card.
struct WorldTargetGuard {
    void* context{};
    /// Tells whether the machine has room for a target of a size at a
    /// factor. Null: always.
    ///
    /// @param context WorldTargetGuard::context
    /// @param width the target's size across, in window pixels
    /// @param height its size down
    /// @param factor the factor it would be made at
    bool (*fits)(void* context, uint32_t width, uint32_t height, uint32_t factor){};
    /// Takes a line for the graphics log, without its prefix or its line
    /// end. Null: nothing is said.
    ///
    /// @param context WorldTargetGuard::context
    /// @param line the line
    void (*say)(void* context, const std::string& line){};
};

/// Makes the world target a battlefield is drawn through at the factor
/// asked, or at the largest halving of it the card and the machine allow:
/// a refusal costs a halving, never the picture. A target of the same size
/// and factor is kept; at a factor of 1 there is none. A factor refused at
/// a size, and every factor above it, is not asked for again at that size.
///
/// @param[in,out] executor the card the target is made on
/// @param[in,out] world the target and what was refused; its factor in use
///     and the factor asked are set
/// @param asked the factor the row asks for, a power of two up to 16
/// @param fitted the largest factor not above `asked` the budget and the
///     card's texture limit allow at this size
/// @param size_width the target's size across: the battlefield's, rounded
///     up to target_grain
/// @param size_height its size down
/// @param guard the machine's memory and the log
void ensure_world_target(
    card::Executor& executor,
    WorldTarget& world,
    uint32_t asked,
    uint32_t fitted,
    uint32_t size_width,
    uint32_t size_height,
    const WorldTargetGuard& guard
);

/// Destroys a world target, with its half, and forgets its size and factor;
/// the factor in use and a refusal remembered are left as they are, for
/// ensure_world_target to decide.
///
/// @param[in,out] executor the card the target was made on
/// @param[in,out] world the target
void destroy_world_target(card::Executor& executor, WorldTarget& world) noexcept;

/// Returns a count rounded up to a multiple of a grain.
///
/// @param pixels the count
/// @param grain the grain, above 0
/// @return the least multiple of the grain not below the count
[[nodiscard]] constexpr uint32_t rounded_up(uint32_t pixels, uint32_t grain) noexcept {
    return (pixels + grain - 1U) / grain * grain;
}

} // namespace oa::app::full_supersampling
