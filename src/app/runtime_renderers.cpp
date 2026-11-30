// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The built-in renderers (renderer_hooks.hpp) and the runtime's part of
// choosing between them: the renderer asked for, what keeps Full 3D's turned
// view off the graphics card, the switch from one renderer to another
// through their hooks, each renderer's part of a frame, and Full 3D's
// self-check with the step down to Legacy 3D it can lead to.
#include "oa/app/runtime.hpp"

#include "engine_settings_state.hpp"
#include "full_3d_check.hpp"
#include "full_presentation.hpp"
#include "graphics_report.hpp"
#include "render_host.hpp"
#include "render_run.hpp"
#include "renderer_hooks.hpp"

#include "oa/app/renderer_records.hpp"
#include "oa/app/renderer_state.hpp"

#include <array>
#include <iostream>
#include <string>
#include <string_view>
#include <tuple>

namespace oa::app {

namespace registry = renderer_registry;
namespace settings = oa::ui::engine_settings;
using settings::Renderer;
using settings::renderer_info;

/// The built-in renderers' way into the presentation the runtime keeps.
struct RendererAccess {
    // Software: the processor draws and scales every frame; nothing to make.

    static bool software_up(const Runtime&) noexcept { return true; }

    static void software_attach(Runtime&) {}

    static void software_detach(Runtime&) {}

    // Hardware 2D: the accelerated presentation, with its watch.

    static bool card_up(const Runtime& runtime) noexcept { return runtime.accelerated_.on; }

    static void card_attach(Runtime& runtime) {
        runtime.begin_accelerated_watch();
        // Legacy 3D sets the rung's Full when it attaches over this.
        render_policy::LadderState rung = runtime.render_tier_rung();
        rung.full = false;
        runtime.switch_accelerated_presentation(true, rung);
        if (runtime.render_run_ && runtime.render_run_->host != nullptr)
            runtime.render_run_->host->note_first_accelerated_frame();
    }

    static void card_frame(Runtime& runtime) { runtime.watch_accelerated_memory(); }

    static void card_detach(Runtime& runtime) {
        runtime.switch_accelerated_presentation(false, runtime.accelerated_.rung);
        // A path whose first frames stood under its own sentinel stops with
        // the tier, as when it is dropped.
        if (runtime.render_run_ && runtime.render_run_->host != nullptr)
            runtime.render_run_->host->end_path_stage();
    }

    // Legacy 3D: the Full tier's presentation, the battlefield drawn on the
    // card; its turned view is placed by the processor.

    static bool battlefield_up(const Runtime& runtime) noexcept {
        return runtime.full_ && runtime.full_->on;
    }

    static void battlefield_attach(Runtime& runtime) { runtime.set_full_presentation(true); }

    static void battlefield_detach(Runtime& runtime) { runtime.set_full_presentation(false); }

    // Full 3D: the turned view placed on the card.

    static bool turned_up(const Runtime& runtime) noexcept {
        return !runtime.live_renderer_legacy_;
    }

    static void turned_attach(Runtime& runtime) { runtime.use_turned_module(true); }

    static void turned_frame(Runtime& runtime) { runtime.run_full_3d_check_if_due(); }

    static void turned_detach(Runtime& runtime) { runtime.use_turned_module(false); }
};

namespace {

/// The availability probe every built-in renderer shares: what it can do
/// (RendererInfo::can) against what is offered.
template <Renderer renderer>
bool can_draw(const registry::Offer& offer) noexcept {
    return registry::available(renderer_info(renderer), offer);
}

/// The built-in renderers, in the order of renderer_table.
const std::array<RendererHooks, 4> kBuiltIn{{
    {&renderer_info(Renderer::software),
     &can_draw<Renderer::software>,
     &RendererAccess::software_up,
     &RendererAccess::software_attach,
     nullptr,
     &RendererAccess::software_detach},
    {&renderer_info(Renderer::hardware_2d),
     &can_draw<Renderer::hardware_2d>,
     &RendererAccess::card_up,
     &RendererAccess::card_attach,
     &RendererAccess::card_frame,
     &RendererAccess::card_detach},
    {&renderer_info(Renderer::legacy_3d),
     &can_draw<Renderer::legacy_3d>,
     &RendererAccess::battlefield_up,
     &RendererAccess::battlefield_attach,
     nullptr,
     &RendererAccess::battlefield_detach},
    {&renderer_info(Renderer::full_3d),
     &can_draw<Renderer::full_3d>,
     &RendererAccess::turned_up,
     &RendererAccess::turned_attach,
     &RendererAccess::turned_frame,
     &RendererAccess::turned_detach},
}};

/// The records of a run with the game's renderer, and the driver they are
/// kept against; null without one.
struct RunRecords {
    renderer_state::RendererState* state{};
    std::string_view driver;
};

} // namespace

std::span<const RendererHooks> built_in_renderers() noexcept {
    return kBuiltIn;
}

const RendererHooks& renderer_hooks(Renderer renderer) noexcept {
    return kBuiltIn[static_cast<std::size_t>(renderer)];
}

Renderer Runtime::active_renderer() const noexcept {
    if (!accelerated_presentation())
        return Renderer::software;
    if (!full_presentation())
        return Renderer::hardware_2d;
    return live_renderer_legacy_ ? Renderer::legacy_3d : Renderer::full_3d;
}

Renderer Runtime::asked_renderer() const noexcept {
    // The level is the one the tier is decided from; code that sets it alone
    // leaves the renderer beside it behind, and the level then decides.
    Renderer asked = Renderer::software;
    if (options_.hardware_acceleration)
        asked = registry::renderer_of(
            options_.renderer.value_or(settings::renderer_for(*options_.hardware_acceleration)),
            *options_.hardware_acceleration
        );
    else if (engine_settings_)
        asked = registry::renderer_of(
            engine_settings_->current.renderer, engine_settings_->current.hardware_acceleration
        );
    // --legacy-3d, the checks' older form of --renderer=legacy-3d, asks for
    // Legacy 3D wherever Full 3D would draw, the tier left as it is.
    if (options_.legacy_3d && asked == Renderer::full_3d)
        return Renderer::legacy_3d;
    return asked;
}

registry::TurnedCardReason Runtime::turned_card_reason() const noexcept {
    registry::TurnedCardFacts facts = renderer_choice_.turned;
    // A flag that names Full 3D ignores the record, as the Full flag ignores
    // full-unusable.
    facts.forced = options_.hardware_acceleration && asked_renderer() == Renderer::full_3d;
    if (render_run_ && render_run_->host != nullptr) {
        const auto& records = render_run_->host->records().records();
        const std::string_view driver = render_run_->host->facts().renderer;
        facts.record = !renderer_state::full_3d_allowed(records, driver, false);
        if (facts.check == registry::SelfCheck::not_run &&
            renderer_state::full_3d_checked(records, driver))
            facts.check = registry::SelfCheck::passed;
    }
    return registry::decide_turned_on_card(facts);
}

bool Runtime::off_screen_turned_on_card() const noexcept {
    const Renderer asked = asked_renderer();
    Renderer turned = renderer_info(asked).can.turned_view ? asked : Renderer::full_3d;
    if (options_.legacy_3d)
        turned = Renderer::legacy_3d;
    return renderer_info(turned).can.turned_on_card &&
           turned_card_reason() == registry::TurnedCardReason::on_card;
}

void Runtime::switch_renderer(const registry::Selection& selection) {
    const Renderer chosen = selection.chosen;
    // A turned view drawn off screen, by a headless check or a director,
    // draws whatever the tier, so the module that places it follows the
    // renderer asked for, not the tier.
    const bool off_screen = options_.headless_check || director_ != nullptr;
    const auto managed = [&](const RendererHooks& hooks) {
        return !(off_screen && hooks.info->can.turned_on_card);
    };
    // Down from the top: what chosen does not build on goes.
    for (auto entry = kBuiltIn.rbegin(); entry != kBuiltIn.rend(); ++entry)
        if (managed(*entry) && !registry::builds_on(chosen, entry->info->renderer) &&
            entry->up(*this))
            entry->detach(*this);
    // Up from the bottom: what it builds on comes.
    for (const RendererHooks& entry : kBuiltIn)
        if (managed(entry) && registry::builds_on(chosen, entry.info->renderer) && !entry.up(*this))
            entry.attach(*this);
    if (off_screen && live_renderer_legacy_ == off_screen_turned_on_card())
        use_turned_module(live_renderer_legacy_);
    renderer_choice_.chosen = chosen;
    // Each change of renderer, and of what keeps Full 3D's turned view off
    // the card, is logged once.
    const registry::TurnedCardReason reason = turned_card_reason();
    if (renderer_choice_.logged == chosen && renderer_choice_.logged_reason == reason)
        return;
    renderer_choice_.logged = chosen;
    renderer_choice_.logged_reason = reason;
    std::cout << graphics_log_prefix << "renderer " << renderer_info(chosen).caption;
    if (selection.asked != chosen)
        std::cout << " in place of " << renderer_info(selection.asked).caption << ": "
                  << (selection.shortfall == registry::Shortfall::turned_on_card
                          ? registry::describe(reason)
                          : registry::describe(selection.shortfall));
    std::cout << '\n' << std::flush;
}

void Runtime::run_renderer_frames() {
    // A turned view drawn off screen draws whatever the tier, by the module
    // switch_renderer left it to.
    const bool off_screen = options_.headless_check || director_ != nullptr;
    for (const RendererHooks& entry : kBuiltIn)
        if (entry.frame != nullptr &&
            (registry::builds_on(renderer_choice_.chosen, entry.info->renderer) ||
             (off_screen && entry.info->can.turned_on_card && entry.up(*this))))
            entry.frame(*this);
}

void Runtime::run_full_3d_check_if_due() {
    auto& turned = renderer_choice_.turned;
    if (turned.check != registry::SelfCheck::not_run || turned.device_refused ||
        turned.placement_refused)
        return;
    if (turned_card_reason() != registry::TurnedCardReason::on_card)
        return;
    // The game's own window on a graphics card: a headless check, a director
    // and a video driver that draws no window keep Full 3D unchecked, so
    // that what their machine lacks records nothing, unless
    // --fail-full-3d-check asks for the step down.
    if (!render_run_ || render_run_->host == nullptr ||
        (render_run_->host->tier_inputs().virtual_video_driver && !options_.fail_full_3d_check))
        return;
    // Cached for the driver under this adapter and build.
    if (render_run_ && render_run_->host != nullptr &&
        renderer_state::full_3d_checked(
            render_run_->host->records().records(), render_run_->host->facts().renderer
        )) {
        turned.check = registry::SelfCheck::passed;
        return;
    }
    // A match that can turn its view: the check runs at its first frame,
    // before any turn, so that a step down never cuts a turned view short,
    // and never at the game's first frame.
    if (screen_ != Screen::match || !match_ ||
        (engine_settings_ && !engine_settings_->current.allow_full_3d && !director_draws_on_card()))
        return;
    SDL_GPUDevice* const device = open_turned_view_device();
    if (device == nullptr) {
        turned.device_refused = true;
        step_down_from_full_3d(
            registry::TurnedCardReason::device_refused, "no graphics device could be made"
        );
        return;
    }
    const Full3dCheck result = run_full_3d_check(device, options_.fail_full_3d_check);
    std::cout << graphics_log_prefix << "Full 3D self-check: " << result.vertices
              << " vertices placed in " << static_cast<int>(result.milliseconds + 0.5) << " ms, "
              << (result.passed ? std::string("as the processor places them") : result.failure)
              << '\n'
              << std::flush;
    turned.check = result.passed ? registry::SelfCheck::passed : registry::SelfCheck::failed;
    if (render_run_ && render_run_->host != nullptr) {
        auto& records = render_run_->host->records();
        const renderer_state::Change change = renderer_state::note_full_3d_check(
            records.records(), render_run_->host->facts().renderer, result.passed
        );
        if (change.changed)
            std::ignore = records.write_records();
    }
    if (!result.passed)
        step_down_from_full_3d(registry::TurnedCardReason::check_failed, result.failure);
}

void Runtime::step_down_from_full_3d(registry::TurnedCardReason reason, std::string_view what) {
    std::cout << graphics_log_prefix << "Full 3D stops (" << registry::describe(reason) << ": "
              << what << "); the game uses Legacy 3D\n"
              << std::flush;
    // A check that failed has recorded itself; a device or a placement that
    // could not be made records full-3d-unusable here.
    if (reason != registry::TurnedCardReason::check_failed && render_run_ &&
        render_run_->host != nullptr) {
        auto& records = render_run_->host->records();
        if (renderer_state::note_full_3d_unusable(
                records.records(), render_run_->host->facts().renderer
            )
                .changed)
            std::ignore = records.write_records();
    }
    // The frame about to be composed already draws as Legacy 3D.
    if (renderer_choice_.chosen == Renderer::full_3d) {
        renderer_hooks(Renderer::full_3d).detach(*this);
        renderer_choice_.chosen = Renderer::legacy_3d;
    } else if (!live_renderer_legacy_) {
        use_turned_module(false);
    }
}

} // namespace oa::app
