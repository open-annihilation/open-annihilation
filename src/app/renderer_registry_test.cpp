// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The renderers' selection: each renderer's needs against what is offered,
// the fallback chains, the renderer chosen for each renderer asked at each
// tier, with and without the turned view on the card, the shortfall of the
// renderer passed over, which renderers build on which, the renderer a
// level of hardware acceleration names beside a kept renderer, and what
// keeps Full 3D's turned view off the card.

#include "oa/app/renderer_registry.hpp"

#include "oa/test/check.hpp"

#include <vector>

namespace {

namespace registry = oa::app::renderer_registry;
using oa::app::render_policy::RenderTier;
using oa::ui::engine_settings::HardwareAcceleration;
using oa::ui::engine_settings::Renderer;
using oa::ui::engine_settings::renderer_info;
using registry::Shortfall;
using registry::TurnedCardReason;

void each_renderer_needs_what_it_uses() {
    const registry::Offer nothing{};
    const registry::Offer presents{.card_presents = true};
    const registry::Offer draws{.card_presents = true, .card_draws = true};
    const registry::Offer everything{
        .card_presents = true, .card_draws = true, .turned_on_card = true
    };
    OA_CHECK(registry::available(renderer_info(Renderer::software), nothing));
    OA_CHECK(!registry::available(renderer_info(Renderer::hardware_2d), nothing));
    OA_CHECK(registry::available(renderer_info(Renderer::hardware_2d), presents));
    OA_CHECK(
        registry::shortfall(renderer_info(Renderer::legacy_3d), presents) == Shortfall::card_draws
    );
    OA_CHECK(registry::available(renderer_info(Renderer::legacy_3d), draws));
    OA_CHECK(
        registry::shortfall(renderer_info(Renderer::full_3d), draws) == Shortfall::turned_on_card
    );
    OA_CHECK(
        registry::shortfall(renderer_info(Renderer::full_3d), nothing) == Shortfall::card_presents
    );
    for (const Renderer renderer : oa::ui::engine_settings::renderers)
        OA_CHECK(registry::available(renderer_info(renderer), everything));
}

void the_chains_end_with_software() {
    OA_CHECK(
        registry::fallback_chain(Renderer::full_3d) ==
        (std::vector<Renderer>{
            Renderer::full_3d, Renderer::legacy_3d, Renderer::hardware_2d, Renderer::software
        })
    );
    OA_CHECK(
        registry::fallback_chain(Renderer::hardware_2d) ==
        (std::vector<Renderer>{Renderer::hardware_2d, Renderer::software})
    );
    OA_CHECK(
        registry::fallback_chain(Renderer::software) == std::vector<Renderer>{Renderer::software}
    );
    OA_CHECK(registry::builds_on(Renderer::full_3d, Renderer::hardware_2d));
    OA_CHECK(registry::builds_on(Renderer::legacy_3d, Renderer::legacy_3d));
    OA_CHECK(!registry::builds_on(Renderer::legacy_3d, Renderer::full_3d));
    OA_CHECK(!registry::builds_on(Renderer::software, Renderer::hardware_2d));
}

void the_first_that_can_draw_is_chosen() {
    struct Case {
        Renderer asked;
        RenderTier tier;
        bool turned_on_card;
        Renderer chosen;
        Shortfall shortfall;
    };

    constexpr Case cases[] = {
        {Renderer::full_3d, RenderTier::full, true, Renderer::full_3d, Shortfall::none},
        {Renderer::full_3d,
         RenderTier::full,
         false,
         Renderer::legacy_3d,
         Shortfall::turned_on_card},
        {Renderer::full_3d,
         RenderTier::accelerated,
         true,
         Renderer::hardware_2d,
         Shortfall::card_draws},
        {Renderer::full_3d,
         RenderTier::standard,
         true,
         Renderer::software,
         Shortfall::card_presents},
        {Renderer::legacy_3d, RenderTier::full, true, Renderer::legacy_3d, Shortfall::none},
        {Renderer::legacy_3d, RenderTier::full, false, Renderer::legacy_3d, Shortfall::none},
        {Renderer::legacy_3d,
         RenderTier::accelerated,
         false,
         Renderer::hardware_2d,
         Shortfall::card_draws},
        {Renderer::hardware_2d,
         RenderTier::accelerated,
         true,
         Renderer::hardware_2d,
         Shortfall::none},
        {Renderer::hardware_2d,
         RenderTier::standard,
         true,
         Renderer::software,
         Shortfall::card_presents},
        {Renderer::software, RenderTier::standard, false, Renderer::software, Shortfall::none},
    };
    for (const Case& test : cases) {
        const auto selection = registry::select_renderer(
            test.asked, registry::offer_for(test.tier, test.turned_on_card)
        );
        OA_CHECK(selection.asked == test.asked);
        OA_CHECK(selection.chosen == test.chosen);
        OA_CHECK(selection.shortfall == test.shortfall);
    }
    // The turned view on the card is no offer without the battlefield on it.
    OA_CHECK(!registry::offer_for(RenderTier::accelerated, true).turned_on_card);
}

void the_level_decides_where_it_moved_alone() {
    OA_CHECK(
        registry::renderer_of(Renderer::legacy_3d, HardwareAcceleration::full) ==
        Renderer::legacy_3d
    );
    OA_CHECK(
        registry::renderer_of(Renderer::full_3d, HardwareAcceleration::full) == Renderer::full_3d
    );
    OA_CHECK(
        registry::renderer_of(Renderer::legacy_3d, HardwareAcceleration::basic) ==
        Renderer::hardware_2d
    );
    OA_CHECK(
        registry::renderer_of(Renderer::software, HardwareAcceleration::full) == Renderer::full_3d
    );
    OA_CHECK(
        registry::renderer_of(Renderer::hardware_2d, HardwareAcceleration::off) ==
        Renderer::software
    );
}

void what_keeps_the_turned_view_off_the_card() {
    OA_CHECK(registry::decide_turned_on_card({}) == TurnedCardReason::on_card);
    OA_CHECK(registry::decide_turned_on_card({.record = true}) == TurnedCardReason::record);
    OA_CHECK(
        registry::decide_turned_on_card({.record = true, .forced = true}) ==
        TurnedCardReason::on_card
    );
    OA_CHECK(
        registry::decide_turned_on_card({.forced = true, .device_refused = true}) ==
        TurnedCardReason::device_refused
    );
    OA_CHECK(
        registry::decide_turned_on_card({.placement_refused = true}) ==
        TurnedCardReason::placement_refused
    );
    OA_CHECK(
        registry::decide_turned_on_card({.check = registry::SelfCheck::failed}) ==
        TurnedCardReason::check_failed
    );
    OA_CHECK(
        registry::decide_turned_on_card({.check = registry::SelfCheck::passed}) ==
        TurnedCardReason::on_card
    );
    // What this run found is named before the record its failure writes.
    OA_CHECK(
        registry::decide_turned_on_card({.record = true, .check = registry::SelfCheck::failed}) ==
        TurnedCardReason::check_failed
    );
    OA_CHECK(
        registry::decide_turned_on_card({.record = true, .device_refused = true}) ==
        TurnedCardReason::device_refused
    );
    OA_CHECK(
        registry::decide_turned_on_card({.record = true, .check = registry::SelfCheck::passed}) ==
        TurnedCardReason::record
    );
    // A forced flag does not lift a check that failed.
    OA_CHECK(
        registry::decide_turned_on_card({.forced = true, .check = registry::SelfCheck::failed}) ==
        TurnedCardReason::check_failed
    );
    OA_CHECK(!registry::describe(TurnedCardReason::check_failed).empty());
    OA_CHECK(!registry::describe(Shortfall::turned_on_card).empty());
}

} // namespace

int main() {
    each_renderer_needs_what_it_uses();
    the_chains_end_with_software();
    the_first_that_can_draw_is_chosen();
    the_level_decides_where_it_moved_alone();
    what_keeps_the_turned_view_off_the_card();
    return oa::test::check_exit_status();
}
