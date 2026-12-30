// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The renderers' selection: which of the built-in renderers draws, as pure
// functions of what the machine and the run offer. The player asks for one
// (the renderer setting or --renderer); the game uses the first along its
// fallback order (RendererInfo::fallback: Full 3D, Hardware 2D, Software)
// whose needs the run can meet. The tier decision
// (render_policy::decide_render_tier) says whether the graphics card can
// present the frames and draw the battlefield. Full 3D's own facts never
// take it off that order: they say how it draws its turned view, placed on
// the card, placed by the processor, or not at all (turned_view). Nothing
// here calls SDL or reads a file. The hooks each renderer acts through, and
// the runtime's part of the selection, are renderer_hooks.hpp's.
#pragma once

#include "oa/app/shell/render_policy.hpp"
#include "oa/app/shell/renderer_records.hpp"
#include "oa/ui/engine_settings.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::app::renderer_registry {

using oa::ui::engine_settings::HardwareAcceleration;
using oa::ui::engine_settings::Renderer;
using oa::ui::engine_settings::RendererCapabilities;
using oa::ui::engine_settings::RendererInfo;

/// What the machine and the run offer the renderers now: the capabilities a
/// renderer needs (RendererCapabilities::uses_card and draws_on_card), each
/// true where it can be had.
struct Offer {
    /// The graphics card can present the frames: the tier is Basic or Full.
    bool card_presents{};
    /// The graphics card can draw the battlefield: the tier is Full.
    bool card_draws{};
};

/// Why a renderer cannot draw with what is offered: the first of its needs,
/// in this order, that the offer lacks.
enum class Shortfall : uint8_t {
    none,          ///< it can draw
    card_presents, ///< the graphics card cannot present the frames
    card_draws,    ///< the graphics card cannot draw the battlefield
};

/// Returns what keeps a renderer from drawing with what is offered.
///
/// @param info the renderer's entry
/// @param offer what the machine and the run offer
/// @return Shortfall::none where every capability it needs is offered
[[nodiscard]] Shortfall shortfall(const RendererInfo& info, const Offer& offer) noexcept;

/// Tells whether a renderer can draw with what is offered: its availability
/// probe.
///
/// @param info the renderer's entry
/// @param offer what the machine and the run offer
/// @return true where shortfall is Shortfall::none
[[nodiscard]] bool available(const RendererInfo& info, const Offer& offer) noexcept;

/// Lists a renderer and every renderer it falls back to, in order.
///
/// @param from the renderer
/// @return from, its fallback, that one's fallback and so on: Software last
[[nodiscard]] std::vector<Renderer> fallback_chain(Renderer from);

/// Tells whether a renderer lies on another's fallback chain, as a layer of
/// it: each renderer builds on the one it falls back to.
///
/// @param layer the renderer looked for
/// @param top the renderer whose chain is walked
/// @return true where layer is top or one of its fallbacks
[[nodiscard]] bool builds_on(Renderer top, Renderer layer) noexcept;

/// The renderer that draws, and why it is not the one asked for.
struct Selection {
    Renderer asked{Renderer::software};  ///< the renderer the run asks for
    Renderer chosen{Renderer::software}; ///< the first along asked's chain that can draw
    /// What kept the renderer above chosen on the chain from drawing;
    /// Shortfall::none where chosen is asked.
    Shortfall shortfall{Shortfall::none};
};

/// Chooses the renderer that draws: the asked one where it can, else the
/// first along its fallback chain that can. Software always can.
///
/// @param asked the renderer the run asks for
/// @param offer what the machine and the run offer
/// @return the selection
[[nodiscard]] Selection select_renderer(Renderer asked, const Offer& offer) noexcept;

/// The picture's name, as the Graphics page shows it.
///
/// @param renderer the built-in renderer
/// @return its caption, such as "Full 3D"
[[nodiscard]] std::string_view picture_name(Renderer renderer) noexcept;

/// The name of the picture that draws when `asked` is requested of what the
/// machine offers. The asked picture's own name when it can draw. When the
/// machine refuses it, the name of the picture that draws in its place.
///
/// @param asked the renderer the run asks for
/// @param offer what the machine and the run offer
/// @return the caption of the renderer select_renderer chooses
[[nodiscard]] std::string_view picture_drawn(Renderer asked, const Offer& offer) noexcept;

/// Returns what the tier decided for a frame offers the renderers.
///
/// @param tier the tier decided (render_policy::decide_render_tier) for the
///     renderer asked; its own fallbacks along the chain need no more than it
/// @return the offer
[[nodiscard]] Offer offer_for(render_policy::RenderTier tier) noexcept;

/// Returns the renderer a kept renderer and a level of hardware
/// acceleration name together. The level follows the renderer
/// (EngineSettings::set_renderer); where code that sets the level alone has
/// moved it, the level decides, as renderer_for reads it.
///
/// @param kept the renderer kept beside the level
/// @param level the level
/// @return kept where it presents with level, else renderer_for(level)
[[nodiscard]] Renderer renderer_of(Renderer kept, HardwareAcceleration level) noexcept;

// ---------------------------------------------------------------------------
// Full 3D's turned view on the graphics card

/// What the self-check of Full 3D found on a device.
enum class SelfCheck : uint8_t {
    not_run, ///< not run on this device yet
    passed,  ///< the card placed the test scene exactly as the processor did
    failed,  ///< it placed it otherwise, or could not place it
};

/// What decides whether the turned view can be placed on the graphics card.
struct TurnedCardFacts {
    /// What the full-3d-unusable record of the turned view's 3D device says
    /// failed (renderer_records.hpp): RecordedFailure::check for the
    /// self-check, RecordedFailure::card for a device that could not be
    /// made, RecordedFailure::none without a record.
    renderer_state::RecordedFailure record{renderer_state::RecordedFailure::none};
    /// --renderer=full-3d (or --hardware-acceleration=full) was given, which
    /// ignores that record, as the Full flag ignores full-unusable.
    bool forced{};
    /// SDL made no graphics device for the turned view.
    bool device_refused{};
    /// The self-check's result on the device, this run or cached.
    SelfCheck check{SelfCheck::not_run};
};

/// Why the turned view is placed on the card or not.
enum class TurnedCardReason : uint8_t {
    on_card,         ///< nothing keeps it off the card
    check_recorded,  ///< a full-3d-unusable record of a failed self-check, without the flag
    device_recorded, ///< a full-3d-unusable record of a device not made, without the flag
    device_refused,  ///< no graphics device
    check_failed,    ///< the self-check failed
};

/// Decides whether the turned view can be placed on the graphics card. A
/// self-check not yet run does not keep it off: it runs before the first
/// turned frame placed on the card, and what it finds decides from then.
/// What this run found on the device is named before a record: no device,
/// then a failed self-check, which only this run can find (a cached result
/// is a pass), so that the failure that writes the record is not named as
/// one from before.
///
/// @param facts the facts
/// @return the first reason, in that order and then a full-3d-unusable
///     record without the flag, that keeps it off, else
///     TurnedCardReason::on_card
[[nodiscard]] TurnedCardReason decide_turned_on_card(const TurnedCardFacts& facts) noexcept;

/// How Full 3D draws its turned view. Nothing here takes Full 3D off the
/// graphics card: its default view is the card's whatever this says.
enum class TurnedView : uint8_t {
    on_card,      ///< drawn, its models placed on the graphics card
    by_processor, ///< drawn, its models placed by the processor
    refused,      ///< not drawn: a turn is refused, and the default view stays
};

/// Returns how Full 3D draws its turned view for a reason. A self-check that
/// failed, now or as recorded, leaves the processor to place the models,
/// since the card draws everything else of the view as it should. Without a
/// graphics device, now or as recorded, nothing can draw the view.
///
/// @param reason why the turned view is placed on the card or not
/// @return TurnedView::on_card for TurnedCardReason::on_card, by_processor
///     for a failed self-check, refused for a device not made
[[nodiscard]] TurnedView turned_view(TurnedCardReason reason) noexcept;

/// What a player is told, in English, where a turn of the view is asked and
/// refused (TurnedView::refused). The interface words translate it.
inline constexpr std::string_view turn_refused_notice =
    "Turning the view needs graphics support this machine does not have.";

/// Returns a one-line description of a reason for the log.
///
/// @param reason the reason
/// @return its words, such as "the self-check failed"
[[nodiscard]] std::string_view describe(TurnedCardReason reason) noexcept;

/// Returns a one-line description of a shortfall for the log.
///
/// @param missing the shortfall
/// @return its words, such as "the graphics card cannot draw the battlefield"
[[nodiscard]] std::string_view describe(Shortfall missing) noexcept;

} // namespace oa::app::renderer_registry
