// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The renderers' selection: each renderer's needs against what is offered,
// the fallback chains, the renderer chosen for each renderer asked at each
// tier, with and without the turned view on the card, the shortfall of the
// renderer passed over, which renderers build on which, the renderer a
// level of hardware acceleration names beside a kept renderer, what keeps
// Full 3D's turned view off the card, and the name of the picture that
// draws, including the one drawn when the machine refuses the one asked for.

#include "oa/app/shell/renderer_picture.hpp"
#include "oa/app/shell/renderer_registry.hpp"

#include "oa/present/renderer.hpp"
#include "oa/test/check.hpp"

#include <string>
#include <vector>

namespace {

namespace registry = oa::app::renderer_registry;
using oa::app::bind_engine_path;
using oa::app::bind_picture;
using oa::app::clear_engine_live_picture;
using oa::app::engine_picture_name;
using oa::app::picture_path;
using oa::app::picture_resources;
using oa::app::picture_resize;
using oa::app::picture_teardown;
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

namespace renderer = oa::present::renderer;

/// Counts one registration's resources and the picture it drew.
struct Probe {
    char mark{'?'};
    int creates{};
    int teardowns{};
    int draws{};
    std::string* picture{};
};

renderer::Capabilities probe_capabilities(void*) {
    return {};
}

bool probe_create(void* context, renderer::View) {
    ++static_cast<Probe*>(context)->creates;
    return true;
}

void probe_teardown(void* context) {
    ++static_cast<Probe*>(context)->teardowns;
}

void probe_draw(void* context, const renderer::Scene&) {
    auto* probe = static_cast<Probe*>(context);
    ++probe->draws;
    if (probe->picture != nullptr)
        probe->picture->push_back(probe->mark);
}

renderer::Hooks probe_hooks(Probe& probe) {
    renderer::Hooks hooks;
    hooks.context = &probe;
    hooks.capabilities = probe_capabilities;
    hooks.create_resources = probe_create;
    hooks.draw = probe_draw;
    hooks.teardown = probe_teardown;
    return hooks;
}

/// Each built-in renderer enters the path its picture uses, and the seam
/// reports that renderer's row of renderer_table.
void each_picture_enters_its_row() {
    struct Expect {
        Renderer renderer;
        renderer::Path path;
    };

    const Expect rows[] = {
        {Renderer::software, renderer::Path::classic},
        {Renderer::hardware_2d, renderer::Path::classic},
        {Renderer::legacy_3d, renderer::Path::live},
        {Renderer::full_3d, renderer::Path::live},
    };
    for (const Expect& row : rows) {
        renderer::Session session;
        OA_CHECK(picture_path(row.renderer) == row.path);
        bind_picture(session, row.renderer, {});
        if (row.path == renderer::Path::classic) {
            OA_CHECK(session.open(renderer::View{2, 2}));
        } else {
            session.add(renderer::Path::classic, {});
            OA_CHECK(session.open(renderer::View{2, 2}));
            OA_CHECK(session.admit(row.path, renderer::Setting::none));
        }
        OA_CHECK(session.drawing() == row.path);
        OA_CHECK(session.capabilities() == renderer_info(row.renderer).can);
        OA_CHECK(session.claims(row.path) == renderer_info(row.renderer).can);
    }
    const auto& legacy = renderer_info(Renderer::legacy_3d).can;
    const auto& full = renderer_info(Renderer::full_3d).can;
    OA_CHECK(legacy.turned_view && full.turned_view);
    OA_CHECK(!legacy.turned_on_card && full.turned_on_card);
    OA_CHECK(legacy.depth_buffers && full.depth_buffers);
    OA_CHECK(legacy.heat_distortion && full.heat_distortion);
    OA_CHECK(!legacy.programmable_materials && !full.programmable_materials);
    OA_CHECK(!renderer_info(Renderer::software).can.depth_buffers);
    OA_CHECK(!renderer_info(Renderer::hardware_2d).can.heat_distortion);
}

/// Software and Hardware 2D refuse the turned view and the classic picture
/// draws. Legacy 3D and Full 3D admit it.
void the_turned_view_follows_the_registered_renderer() {
    const auto refuse = [](Renderer renderer, char mark) {
        renderer::Session session;
        Probe classic;
        classic.mark = mark;
        std::string picture;
        classic.picture = &picture;
        bind_picture(session, renderer, probe_hooks(classic));
        OA_CHECK(session.open(renderer::View{4, 4}));
        OA_CHECK(!session.admit(renderer::Path::live, renderer::Setting::turned_view));
        OA_CHECK(session.drawing() == renderer::Path::classic);
        OA_CHECK(session.refusal().refused);
        OA_CHECK(session.refusal().setting == renderer::Setting::turned_view);
        renderer::Scene scene;
        session.draw(scene);
        OA_CHECK(picture == std::string(1, mark));
        OA_CHECK(classic.draws == 1);
    };
    refuse(Renderer::software, 'S');
    refuse(Renderer::hardware_2d, 'H');

    const auto admit = [](Renderer renderer) {
        renderer::Session session;
        Probe classic;
        Probe live;
        bind_picture(session, Renderer::software, probe_hooks(classic));
        bind_picture(session, renderer, probe_hooks(live));
        OA_CHECK(session.open(renderer::View{4, 4}));
        OA_CHECK(session.admit(renderer::Path::live, renderer::Setting::turned_view));
        OA_CHECK(session.drawing() == renderer::Path::live);
        OA_CHECK(session.capabilities() == renderer_info(renderer).can);
        OA_CHECK(!session.refusal().refused);
    };
    admit(Renderer::legacy_3d);
    admit(Renderer::full_3d);
}

/// A switch from Software to Full 3D and back counts one create and one
/// teardown on each registration.
void a_switch_counts_create_and_teardown() {
    renderer::Session session;
    Probe software;
    Probe full;
    bind_picture(session, Renderer::software, probe_hooks(software));
    OA_CHECK(session.open(renderer::View{8, 8}));
    OA_CHECK(software.creates == 1);
    OA_CHECK(software.teardowns == 0);
    OA_CHECK(full.creates == 0);
    bind_picture(session, Renderer::full_3d, probe_hooks(full));
    OA_CHECK(session.admit(renderer::Path::live, renderer::Setting::turned_view));
    OA_CHECK(full.creates == 1);
    OA_CHECK(software.teardowns == 1);
    OA_CHECK(session.drawing() == renderer::Path::live);
    OA_CHECK(session.admit(renderer::Path::classic, renderer::Setting::none));
    OA_CHECK(full.teardowns == 1);
    OA_CHECK(software.creates == 2);
    OA_CHECK(session.drawing() == renderer::Path::classic);
}

/// Each picture answers with its own name. A picture the machine refuses
/// answers with the name of the picture that draws in its place.
void each_picture_is_named_and_a_refusal_names_what_drew() {
    const registry::Offer everything{
        .card_presents = true, .card_draws = true, .turned_on_card = true
    };
    OA_CHECK(registry::picture_drawn(Renderer::software, everything) == "Software");
    OA_CHECK(registry::picture_drawn(Renderer::hardware_2d, everything) == "Hardware 2D");
    OA_CHECK(registry::picture_drawn(Renderer::legacy_3d, everything) == "Legacy 3D");
    OA_CHECK(registry::picture_drawn(Renderer::full_3d, everything) == "Full 3D");

    const registry::Offer no_turn{.card_presents = true, .card_draws = true};
    OA_CHECK(registry::picture_drawn(Renderer::full_3d, no_turn) == "Legacy 3D");
    const registry::Offer presents{.card_presents = true};
    OA_CHECK(registry::picture_drawn(Renderer::legacy_3d, presents) == "Hardware 2D");
    OA_CHECK(registry::picture_drawn(Renderer::full_3d, presents) == "Hardware 2D");
    const registry::Offer nothing{};
    OA_CHECK(registry::picture_drawn(Renderer::hardware_2d, nothing) == "Software");
    OA_CHECK(registry::picture_drawn(Renderer::legacy_3d, nothing) == "Software");
    OA_CHECK(registry::picture_drawn(Renderer::full_3d, nothing) == "Software");
}

renderer::Hooks resource_hooks() {
    renderer::Hooks hooks;
    hooks.create_resources = picture_resources;
    hooks.resize = picture_resize;
    hooks.teardown = picture_teardown;
    return hooks;
}

/// The seam's own record names the picture that is drawing. Asking a live
/// picture for a setting it does not claim leaves the classic picture, and
/// a live renderer registered on the classic path is named classic.
void the_seam_names_the_picture_that_is_drawing() {
    auto& session = renderer::engine_session();
    session.remove(renderer::Path::live);
    session.remove(renderer::Path::classic);
    clear_engine_live_picture();

    bind_engine_path(renderer::Path::classic, Renderer::software, resource_hooks());
    OA_CHECK(session.open(renderer::View{2, 2}));
    OA_CHECK(engine_picture_name() == "Software");

    bind_engine_path(renderer::Path::classic, Renderer::hardware_2d, resource_hooks());
    OA_CHECK(session.admit(renderer::Path::classic, renderer::Setting::none));
    OA_CHECK(engine_picture_name() == "Hardware 2D");

    bind_engine_path(renderer::Path::live, Renderer::legacy_3d, resource_hooks());
    OA_CHECK(session.admit(renderer::Path::live, renderer::Setting::turned_view));
    OA_CHECK(engine_picture_name() == "Legacy 3D");

    bind_engine_path(renderer::Path::live, Renderer::full_3d, resource_hooks());
    OA_CHECK(session.admit(renderer::Path::live, renderer::Setting::turned_on_card));
    OA_CHECK(engine_picture_name() == "Full 3D");

    bind_engine_path(renderer::Path::classic, Renderer::software, resource_hooks());
    bind_engine_path(renderer::Path::live, Renderer::legacy_3d, resource_hooks());
    OA_CHECK(session.admit(renderer::Path::classic, renderer::Setting::none));
    OA_CHECK(!session.admit(renderer::Path::live, renderer::Setting::turned_on_card));
    OA_CHECK(session.drawing() == renderer::Path::classic);
    OA_CHECK(engine_picture_name() == "Software");

    bind_engine_path(renderer::Path::classic, Renderer::legacy_3d, resource_hooks());
    OA_CHECK(session.admit(renderer::Path::classic, renderer::Setting::none));
    OA_CHECK(session.drawing() == renderer::Path::classic);
    OA_CHECK(engine_picture_name() == "classic");

    session.remove(renderer::Path::live);
    session.remove(renderer::Path::classic);
    clear_engine_live_picture();
}

} // namespace

int main() {
    each_renderer_needs_what_it_uses();
    the_chains_end_with_software();
    the_first_that_can_draw_is_chosen();
    the_level_decides_where_it_moved_alone();
    what_keeps_the_turned_view_off_the_card();
    each_picture_enters_its_row();
    the_turned_view_follows_the_registered_renderer();
    a_switch_counts_create_and_teardown();
    each_picture_is_named_and_a_refusal_names_what_drew();
    the_seam_names_the_picture_that_is_drawing();
    return oa::test::check_exit_status();
}
