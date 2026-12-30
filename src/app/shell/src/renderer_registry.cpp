// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/renderer_registry.hpp"

namespace oa::app::renderer_registry {

Shortfall shortfall(const RendererInfo& info, const Offer& offer) noexcept {
    if (info.can.uses_card && !offer.card_presents)
        return Shortfall::card_presents;
    if (info.can.draws_on_card && !offer.card_draws)
        return Shortfall::card_draws;
    return Shortfall::none;
}

bool available(const RendererInfo& info, const Offer& offer) noexcept {
    return shortfall(info, offer) == Shortfall::none;
}

std::vector<Renderer> fallback_chain(Renderer from) {
    std::vector<Renderer> chain{from};
    // Each fallback lies lower in the table (engine_settings.hpp checks it),
    // so the walk ends.
    for (auto next = oa::ui::engine_settings::renderer_info(from).fallback; next;
         next = oa::ui::engine_settings::renderer_info(*next).fallback)
        chain.push_back(*next);
    return chain;
}

bool builds_on(Renderer top, Renderer layer) noexcept {
    for (std::optional<Renderer> step = top; step;
         step = oa::ui::engine_settings::renderer_info(*step).fallback)
        if (*step == layer)
            return true;
    return false;
}

Selection select_renderer(Renderer asked, const Offer& offer) noexcept {
    Selection selection{asked, asked, Shortfall::none};
    for (std::optional<Renderer> step = asked; step;
         step = oa::ui::engine_settings::renderer_info(*step).fallback) {
        const Shortfall missing = shortfall(oa::ui::engine_settings::renderer_info(*step), offer);
        if (missing == Shortfall::none) {
            selection.chosen = *step;
            return selection;
        }
        if (selection.shortfall == Shortfall::none)
            selection.shortfall = missing;
    }
    // Software needs nothing, and every chain ends with it.
    selection.chosen = Renderer::software;
    return selection;
}

std::string_view picture_name(Renderer renderer) noexcept {
    return oa::ui::engine_settings::renderer_info(renderer).caption;
}

std::string_view picture_drawn(Renderer asked, const Offer& offer) noexcept {
    return picture_name(select_renderer(asked, offer).chosen);
}

Offer offer_for(render_policy::RenderTier tier) noexcept {
    Offer offer{};
    offer.card_presents = render_policy::card_tier(tier);
    offer.card_draws = tier == render_policy::RenderTier::full;
    return offer;
}

Renderer renderer_of(Renderer kept, HardwareAcceleration level) noexcept {
    if (oa::ui::engine_settings::renderer_info(kept).acceleration == level)
        return kept;
    return oa::ui::engine_settings::renderer_for(level);
}

TurnedCardReason decide_turned_on_card(const TurnedCardFacts& facts) noexcept {
    // What this run found on the device comes first: the record a failure
    // writes would otherwise name it as one from before.
    if (facts.device_refused)
        return TurnedCardReason::device_refused;
    if (facts.check == SelfCheck::failed)
        return TurnedCardReason::check_failed;
    if (facts.record != renderer_state::RecordedFailure::none && !facts.forced)
        return facts.record == renderer_state::RecordedFailure::check
                   ? TurnedCardReason::check_recorded
                   : TurnedCardReason::device_recorded;
    return TurnedCardReason::on_card;
}

TurnedView turned_view(TurnedCardReason reason) noexcept {
    switch (reason) {
    case TurnedCardReason::on_card:
        return TurnedView::on_card;
    case TurnedCardReason::check_recorded:
    case TurnedCardReason::check_failed:
        return TurnedView::by_processor;
    case TurnedCardReason::device_recorded:
    case TurnedCardReason::device_refused:
        return TurnedView::refused;
    }
    return TurnedView::on_card;
}

std::string_view describe(TurnedCardReason reason) noexcept {
    switch (reason) {
    case TurnedCardReason::on_card:
        return "the turned view is placed on the graphics card";
    case TurnedCardReason::check_recorded:
        return "the Full 3D self-check failed on this graphics card before";
    case TurnedCardReason::device_recorded:
        return "no graphics device could be made for the turned view before";
    case TurnedCardReason::device_refused:
        return "no graphics device for the turned view";
    case TurnedCardReason::check_failed:
        return "the Full 3D self-check failed";
    }
    return "";
}

std::string_view describe(Shortfall missing) noexcept {
    switch (missing) {
    case Shortfall::none:
        return "it can draw";
    case Shortfall::card_presents:
        return "the graphics card cannot present the frames";
    case Shortfall::card_draws:
        return "the graphics card cannot draw the battlefield";
    }
    return "";
}

} // namespace oa::app::renderer_registry
