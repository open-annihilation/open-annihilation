// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The built-in renderers (renderer_hooks.hpp) and the runtime's part of
// choosing between them: the renderer asked for, what keeps Full 3D's turned
// view off the graphics card, the switch from one renderer to another
// through their hooks, each renderer's part of a frame, and Full 3D's
// self-check with what it leaves of the turned view where it fails: the
// models placed by the processor, or, without a graphics device, no turn.
#include "oa/app/runtime.hpp"

#include "engine_settings_state.hpp"
#include "full_presentation.hpp"
#include "live_picture.hpp"
#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "render_run.hpp"
#include "renderer_hooks.hpp"
#include "ta_camera_adapter.hpp"

#include "oa/app/shell/renderer_picture.hpp"
#include "oa/app/shell/renderer_records.hpp"
#include "oa/app/shell/renderer_state.hpp"
#include "oa/present/renderer.hpp"
#include "oa/sim/messages.hpp"
#include "oa/ui/hud/chat_panel.hpp"

#include <array>
#include <iostream>
#include <string>
#include <string_view>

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
        // Full 3D sets the rung's Full when it attaches over this.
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

    // Full 3D: the Full tier's presentation, the battlefield drawn on the
    // card, and the turned view, whose self-check runs with its frames.

    static bool battlefield_up(const Runtime& runtime) noexcept {
        return runtime.full_ && runtime.full_->on;
    }

    static void battlefield_attach(Runtime& runtime) { runtime.set_full_presentation(true); }

    static void turned_frame(Runtime& runtime) { runtime.run_full_3d_check_if_due(); }

    static void battlefield_detach(Runtime& runtime) { runtime.set_full_presentation(false); }
};

namespace {

/// The availability probe every built-in renderer shares: what it can do
/// (RendererInfo::can) against what is offered.
template <Renderer renderer>
bool can_draw(const registry::Offer& offer) noexcept {
    return registry::available(renderer_info(renderer), offer);
}

/// The built-in renderers, in the order of renderer_table.
const std::array<RendererHooks, 3> kBuiltIn{{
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
    {&renderer_info(Renderer::full_3d),
     &can_draw<Renderer::full_3d>,
     &RendererAccess::battlefield_up,
     &RendererAccess::battlefield_attach,
     &RendererAccess::turned_frame,
     &RendererAccess::battlefield_detach},
}};

/// The records of a run with the game's renderer, and the driver they are
/// kept against; null without one.
struct RunRecords {
    renderer_state::RendererState* state{};
    std::string_view driver;
};

/// Returns the log's words for how Full 3D draws its turned view.
///
/// @param view how it is drawn
/// @return its words, such as "turning the view is refused"
std::string_view describe_turned_view(registry::TurnedView view) noexcept {
    switch (view) {
    case registry::TurnedView::on_card:
        return "the turned view is placed on the graphics card";
    case registry::TurnedView::by_processor:
        return "the processor places the turned view's models";
    case registry::TurnedView::refused:
        return "turning the view is refused";
    }
    return "";
}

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
    return full_presentation() ? Renderer::full_3d : Renderer::hardware_2d;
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
    return asked;
}

registry::TurnedCardReason Runtime::turned_card_reason() const noexcept {
    registry::TurnedCardFacts facts = renderer_choice_.turned;
    // A flag that names Full 3D ignores the record, as the Full flag ignores
    // full-unusable.
    facts.forced = options_.hardware_acceleration && asked_renderer() == Renderer::full_3d;
    // The record and the cache are the turned view's 3D device's, not the
    // window driver's (RendererHost::full_3d_device).
    if (render_run_ && render_run_->host != nullptr) {
        RendererHost& host = *render_run_->host;
        facts.record = host.full_3d_recorded();
        if (facts.check == registry::SelfCheck::not_run && host.full_3d_checked())
            facts.check = registry::SelfCheck::passed;
    }
    return registry::decide_turned_on_card(facts);
}

registry::TurnedView Runtime::turned_view() const noexcept {
    return registry::turned_view(turned_card_reason());
}

void Runtime::tell_turn_refused(const SDL_Event* press) {
    // Only Full 3D without a graphics device for its turned view refuses a
    // turn the settings allow: the other renderers have no turned view.
    if (turned_view() != registry::TurnedView::refused || active_renderer() != Renderer::full_3d ||
        screen_ != Screen::match || !match_ || !engine_settings().allow_full_3d)
        return;
    if (press != nullptr) {
        SDL_Event converted = *press;
        if (sdl_.renderer && !convert_event_to_frame(sdl_.renderer, converted))
            return;
        ensure_key_bindings(false);
        const auto input = TaCamera::input(*this, converted);
        if (!input || !camera_->asks_orbit(*input, TaCamera::pointer(converted)))
            return;
    }
    std::cout << graphics_log_prefix << "a turn of the view is refused ("
              << registry::describe(turned_card_reason()) << ")\n"
              << std::flush;
    // The notice takes as many lines of the match's log as it needs. The log
    // breaks a line at the battlefield's edge only where the modern fonts
    // draw it (message_log_rows), so what the game's font draws is posted in
    // rows that fit. post_wrapped keeps each within a line's 63 characters.
    const std::string notice{oa::data::languages::interface_text(registry::turn_refused_notice)};
    const auto post = [&](const std::string& row) {
        oa::sim::messages::post_wrapped(
            match_->state(), row.c_str(), oa::sim::messages::kind_status, message_hooks()
        );
    };
    ensure_gui_font();
    // The game's own lines are in the first place, wherever the chat is.
    const auto corner = message_log_places().front().corner;
    if (!message_log_rows(notice, oa::ui::hud::kMessageLogLeft, corner).empty()) {
        post(notice);
        return;
    }
    const int scale = hud_text_scale();
    const auto area = message_log_area();
    const int room = std::min(message_log_rect(1).w, area.x + area.width - corner.x);
    const auto fits = [&](std::string_view row) {
        const int width = gui_font_.sequences.empty() ? match_text_width(message_font(), row, scale)
                                                      : gui_text_width(gui_font_, row) * scale;
        return width <= room;
    };
    for (std::string_view rest = notice; !rest.empty();) {
        const auto row = oa::base::text::first_row(rest, fits);
        post(std::string(rest.substr(0, row.bytes)));
        rest.remove_prefix(row.next);
    }
}

void Runtime::switch_renderer(const registry::Selection& selection) {
    const Renderer chosen = selection.chosen;
    // The picture the renderer enters is registered before the frame asks
    // what it can do. The draw is filled in when that picture is drawn.
    note_engine_picture(chosen);
    // Down from the top: what chosen does not build on goes.
    for (auto entry = kBuiltIn.rbegin(); entry != kBuiltIn.rend(); ++entry)
        if (!registry::builds_on(chosen, entry->info->renderer) && entry->up(*this))
            entry->detach(*this);
    // Up from the bottom: what it builds on comes.
    for (const RendererHooks& entry : kBuiltIn)
        if (registry::builds_on(chosen, entry.info->renderer) && !entry.up(*this))
            entry.attach(*this);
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
                  << registry::describe(selection.shortfall);
    else if (chosen == Renderer::full_3d && reason != registry::TurnedCardReason::on_card)
        std::cout << ": " << describe_turned_view(registry::turned_view(reason)) << " ("
                  << registry::describe(reason) << ')';
    std::cout << '\n' << std::flush;
}

void Runtime::run_renderer_frames() {
    // A turned view drawn off screen, by a headless check or a director,
    // draws whatever the tier, so its renderer's part of the frame runs
    // whatever renderer is chosen.
    const bool off_screen = options_.headless_check || director_ != nullptr;
    for (const RendererHooks& entry : kBuiltIn)
        if (entry.frame != nullptr &&
            (registry::builds_on(renderer_choice_.chosen, entry.info->renderer) ||
             (off_screen && entry.info->can.turned_on_card)))
            entry.frame(*this);
}

void Runtime::run_full_3d_check_if_due() {
    auto& turned = renderer_choice_.turned;
    if (turned.check != registry::SelfCheck::not_run || turned.device_refused)
        return;
    if (turned_card_reason() != registry::TurnedCardReason::on_card)
        return;
    // The game's own window on a graphics card: a headless check, a director
    // and a video driver that draws no window keep Full 3D unchecked, so
    // that what their machine lacks records nothing, unless
    // --fail-full-3d-check asks for the failure.
    if (!render_run_ || render_run_->host == nullptr ||
        (render_run_->host->tier_inputs().virtual_video_driver && !options_.fail_full_3d_check))
        return;
    // A match that can turn its view: the check runs at its first frame,
    // before any turn, so that what it finds never changes a turned view
    // part of the way through, and never at the game's first frame.
    if (screen_ != Screen::match || !match_ ||
        (engine_settings_ && !engine_settings_->current.allow_full_3d && !director_draws_on_card()))
        return;
    RendererHost& host = *render_run_->host;
    SDL_GPUDevice* const device = open_turned_view_device();
    if (device == nullptr) {
        turned.device_refused = true;
        keep_turned_view_off_card(
            registry::TurnedCardReason::device_refused, "no graphics device could be made"
        );
        return;
    }
    const auto result = LivePicture::check_device(host, device, options_.fail_full_3d_check);
    turned.check = result.passed ? registry::SelfCheck::passed : registry::SelfCheck::failed;
    if (!result.passed)
        keep_turned_view_off_card(registry::TurnedCardReason::check_failed, result.failure);
}

void Runtime::keep_turned_view_off_card(registry::TurnedCardReason reason, std::string_view what) {
    // Full 3D keeps drawing: its default view is the card's as before, and
    // the turned view loses only what the reason takes from it.
    std::cout << graphics_log_prefix << "Full 3D stays (" << registry::describe(reason) << ": "
              << what << "); " << describe_turned_view(registry::turned_view(reason)) << '\n'
              << std::flush;
    // A check that failed has recorded itself; a device that could not be
    // made records full-3d-unusable here, against the 3D device SDL would
    // have made.
    if (reason != registry::TurnedCardReason::check_failed && render_run_ &&
        render_run_->host != nullptr)
        render_run_->host->note_full_3d_unusable();
    // The camera hears of a turn it can no longer take before the frame
    // about to be composed.
    tell_camera();
}

} // namespace oa::app
