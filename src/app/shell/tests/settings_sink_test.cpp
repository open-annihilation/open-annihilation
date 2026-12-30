// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The settings' apply step (settings_sink.hpp) over an engine and a game made
// up here, which write down what they are told in the order they are told
// it: each shared row with the value chosen, a row that did not move left
// alone, the rows that apply every time, a frame rate the command line gave,
// the rules before the language, an exception of the rules passed through,
// and the game told once, last. Total Annihilation's own rows are
// native-engine-settings'.
#include "oa/app/shell/settings_sink.hpp"

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/data/mod_profile/overrides.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace settings = oa::ui::engine_settings;

/// An engine and a game that write down every call of the apply step.
struct Recorder {
    std::vector<std::string> calls{}; ///< each call and its values, in order
    bool rate_given{};                ///< the command line gave the frame rate
    bool rules_refuse{};              ///< the rules cannot be played with the choice

    /// Writes a call down.
    ///
    /// @param context the recorder
    /// @param call the call and its values
    static void note(void* context, std::string call) {
        static_cast<Recorder*>(context)->calls.push_back(std::move(call));
    }

    /// Returns "on" or "off".
    ///
    /// @param on the switch
    /// @return its word
    [[nodiscard]] static std::string word(bool on) { return on ? "on" : "off"; }

    /// Returns the engine's setters, every one filled.
    ///
    /// @return the record
    [[nodiscard]] EngineServices engine() {
        EngineServices made;
        made.context = this;
        made.apply_battle_camera = [](void* context, const settings::EngineSettings& chosen) {
            note(context, "camera wheel-zoom " + word(chosen.wheel_zoom));
        };
        made.apply_live_camera = [](void* context, bool full_3d_allowed, bool unlocked) {
            note(context, "live-camera " + word(full_3d_allowed) + " " + word(unlocked));
        };
        made.apply_sticky_modifiers = [](void* context, bool on) {
            note(context, "sticky " + word(on));
        };
        made.apply_pointer_keys = [](void* context, bool on) {
            note(context, "pointer-keys " + word(on));
        };
        made.cancel_hold_confirm = [](void* context) { note(context, "cancel-hold"); };
        made.cancel_order_wheel = [](void* context) { note(context, "cancel-wheel"); };
        made.note_graphics_card_change = [](void* context, settings::GraphicsCard card) {
            note(context, "card " + std::string(settings::graphics_card_text(card)));
        };
        made.max_frame_rate_given = [](void* context) {
            note(context, "rate-given?");
            return static_cast<Recorder*>(context)->rate_given;
        };
        made.set_max_frame_rate = [](void* context, uint32_t frames_per_second) {
            note(context, "frame-rate " + std::to_string(frames_per_second));
        };
        made.set_unit_supersampling = [](void* context, uint32_t factor) {
            note(context, "supersampling " + std::to_string(factor));
        };
        made.show_frame_stats = [](void* context, bool shown) {
            note(context, "stats " + word(shown));
        };
        made.set_frame_graph_seconds = [](void* context, uint32_t seconds) {
            note(context, "graph " + std::to_string(seconds));
        };
        made.apply_render_tier = [](void* context,
                                    settings::Renderer renderer,
                                    settings::HardwareAcceleration acceleration) {
            note(
                context,
                "tier " + std::string(settings::renderer_text(renderer)) + " " +
                    std::to_string(static_cast<int>(acceleration))
            );
        };
        made.apply_vertical_sync = [](void* context) { note(context, "vsync"); };
        made.apply_output_mode = [](void* context,
                                    settings::MenuScaling menu,
                                    bool hud_scaled,
                                    bool menu_moved,
                                    bool hud_moved) {
            note(
                context,
                "output menu " + std::to_string(static_cast<int>(menu)) + " " + word(menu_moved) +
                    " hud " + word(hud_scaled) + " " + word(hud_moved)
            );
        };
        made.apply_hack_overrides = [](void* context) {
            note(context, "rules");
            if (static_cast<Recorder*>(context)->rules_refuse)
                throw std::runtime_error("the rules cannot be played");
        };
        made.set_language_choice = [](void* context, std::string_view choice) {
            note(context, "language " + std::string(choice));
        };
        made.apply_game_files_backups = [](void* context, bool backed_up) {
            note(context, "backups " + word(backed_up));
        };
        made.apply_graphics_packs =
            [](void* context, std::span<const std::string> off, bool shader_packages) {
                std::string call = shader_packages ? "packs-off" : "no-shader-packages packs-off";
                for (const std::string& id : off)
                    call += " " + id;
                note(context, std::move(call));
            };
        made.apply_key_timings = [](void* context) { note(context, "key-timings"); };
        return made;
    }

    /// Returns the game, which writes down the unit limits it is given and
    /// the step.
    ///
    /// @return the record
    [[nodiscard]] GameSurface game() {
        GameSurface made;
        made.context = this;
        made.apply_game_rows = [](void* context,
                                  const settings::EngineSettings& before,
                                  const settings::EngineSettings& chosen,
                                  SettingsStep step) {
            note(
                context,
                "game " + std::to_string(before.unit_limit) + " " +
                    std::to_string(chosen.unit_limit) + " " + std::to_string(static_cast<int>(step))
            );
        };
        return made;
    }

    /// Applies a change and returns what was called for it.
    ///
    /// @param before the settings that were in effect
    /// @param chosen the settings to put in effect
    /// @param step the step
    /// @return the calls, in order
    [[nodiscard]] std::vector<std::string> apply(
        const settings::EngineSettings& before,
        const settings::EngineSettings& chosen,
        SettingsStep step = SettingsStep::changed
    ) {
        calls.clear();
        apply_settings(engine(), game(), before, chosen, step);
        return calls;
    }
};

using Calls = std::vector<std::string>;

/// Returns settings whose rows that apply every time have values of this
/// test's own.
///
/// @return the settings
settings::EngineSettings settled() {
    settings::EngineSettings made;
    made.wheel_zoom = true;
    made.max_frame_rate = 75;
    made.anti_aliasing = settings::AntiAliasing::x4;
    made.frame_graph = settings::FrameGraphSpan::seconds_10;
    made.language = "de";
    made.graphics_packs_off = {"stone-keep"};
    made.unit_limit = 250;
    return made;
}

/// What a change that moves no row calls: the rows that apply every time,
/// then the game.
///
/// @param game the game's line
/// @return the calls
Calls unmoved(std::string game = "game 250 250 1") {
    return {
        "camera wheel-zoom on",
        "rate-given?",
        "frame-rate 75",
        "supersampling 4",
        "graph 10",
        "vsync",
        "language de",
        "packs-off stone-keep",
        "key-timings",
        std::move(game)
    };
}

/// Returns the calls with one more at a place.
///
/// @param calls the calls
/// @param at the index the call goes to
/// @param call the call
/// @return the longer list
Calls with(Calls calls, std::size_t at, std::string call) {
    calls.insert(calls.begin() + static_cast<std::ptrdiff_t>(at), std::move(call));
    return calls;
}

void check_every_row() {
    Recorder recorder;
    const settings::EngineSettings before = settled();
    settings::EngineSettings chosen = before;
    chosen.wheel_zoom = false;
    chosen.allow_full_3d = false;
    chosen.unlocked_camera = true;
    chosen.sticky_modifiers = true;
    chosen.pointer_keys = true;
    chosen.order_wheel = settings::OrderWheel::hold_middle;
    chosen.graphics_card = settings::GraphicsCard::high_performance;
    chosen.max_frame_rate = 40;
    chosen.anti_aliasing = settings::AntiAliasing::x16;
    chosen.frame_stats = true;
    chosen.frame_graph = settings::FrameGraphSpan::seconds_30;
    chosen.renderer = settings::Renderer::full_3d;
    chosen.hardware_acceleration = settings::HardwareAcceleration::basic;
    chosen.menu_scaling = settings::MenuScaling::whole_steps;
    chosen.hud_scaling = false;
    chosen.enhanced_mode = true;
    chosen.language = "fr";
    chosen.game_files_backed_up = true;
    chosen.graphics_packs_off = {"ice-keep", "stone-keep"};
    chosen.shader_packages = false;
    chosen.unit_limit = 1500;
    // Every shared row in the order the engine lists them, each with the
    // value chosen, and the game after them.
    const Calls expected{
        "camera wheel-zoom off",
        "live-camera off on",
        "sticky on",
        "pointer-keys on",
        "cancel-wheel",
        "card high-performance",
        "rate-given?",
        "frame-rate 40",
        "supersampling 16",
        "stats on",
        "graph 30",
        "tier full-3d 1",
        "vsync",
        "output menu 1 on hud off on",
        "rules",
        "language fr",
        "backups on",
        "no-shader-packages packs-off ice-keep stone-keep",
        "key-timings",
        "game 250 1500 1"
    };
    OA_CHECK(recorder.apply(before, chosen) == expected);
}

void check_rows_that_did_not_move() {
    Recorder recorder;
    const settings::EngineSettings before = settled();
    // Nothing moved: only the rows that apply every time, and the game.
    OA_CHECK(recorder.apply(before, before) == unmoved());

    // Each row that applies when it moved, alone.
    settings::EngineSettings chosen = before;
    chosen.allow_full_3d = false;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 1, "live-camera off off"));
    chosen = before;
    chosen.unlocked_camera = true;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 1, "live-camera on on"));
    chosen = before;
    chosen.sticky_modifiers = true;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 1, "sticky on"));
    OA_CHECK(recorder.apply(chosen, before) == with(unmoved(), 1, "sticky off"));
    chosen = before;
    chosen.pointer_keys = true;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 1, "pointer-keys on"));
    OA_CHECK(recorder.apply(chosen, before) == with(unmoved(), 1, "pointer-keys off"));
    chosen = before;
    chosen.order_wheel = settings::OrderWheel::hold_right;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 1, "cancel-wheel"));
    OA_CHECK(recorder.apply(chosen, before) == with(unmoved(), 1, "cancel-wheel"));
    chosen = before;
    chosen.graphics_card = settings::GraphicsCard::power_saving;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 1, "card power-saving"));
    chosen = before;
    chosen.frame_stats = true;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 4, "stats on"));
    OA_CHECK(recorder.apply(chosen, before) == with(unmoved(), 4, "stats off"));
    chosen = before;
    chosen.renderer = settings::Renderer::hardware_2d;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 5, "tier hardware-2d 0"));
    chosen = before;
    chosen.hardware_acceleration = settings::HardwareAcceleration::basic;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 5, "tier software 1"));
    chosen = before;
    chosen.game_files_backed_up = true;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 7, "backups on"));
    OA_CHECK(recorder.apply(chosen, before) == with(unmoved(), 7, "backups off"));
}

void check_hold_to_confirm() {
    Recorder recorder;
    const settings::EngineSettings off = settled();
    settings::EngineSettings on = off;
    on.hold_to_confirm = true;
    // Only turning it off drops a hold.
    OA_CHECK(recorder.apply(off, on) == unmoved());
    OA_CHECK(recorder.apply(on, on) == unmoved());
    OA_CHECK(recorder.apply(on, off) == with(unmoved(), 1, "cancel-hold"));
}

void check_scaling() {
    Recorder recorder;
    const settings::EngineSettings before = settled();
    // The engine is told which of the two rows moved.
    settings::EngineSettings chosen = before;
    chosen.menu_scaling = settings::MenuScaling::whole_steps;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 6, "output menu 1 on hud on off"));
    chosen = before;
    chosen.hud_scaling = false;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 6, "output menu 0 off hud off on"));
}

void check_frame_rate_from_command_line() {
    Recorder recorder;
    const settings::EngineSettings before = settled();
    settings::EngineSettings chosen = before;
    chosen.max_frame_rate = 40;
    // A rate the command line gave holds, whatever is chosen.
    recorder.rate_given = true;
    Calls held = unmoved();
    held.erase(held.begin() + 2);
    OA_CHECK(recorder.apply(before, chosen) == held);
    // The same settings again once it no longer holds: the row is asked at
    // every change, and applies.
    recorder.rate_given = false;
    Calls let_go = unmoved();
    let_go[2] = "frame-rate 40";
    OA_CHECK(recorder.apply(chosen, chosen) == let_go);
}

void check_rules() {
    Recorder recorder;
    const settings::EngineSettings before = settled();
    // Each of the three rows resolves the rules again, before the language.
    settings::EngineSettings chosen = before;
    chosen.enhanced_mode = true;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 6, "rules"));
    chosen = before;
    chosen.developer_mode = true;
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 6, "rules"));
    chosen = before;
    oa::data::mod_profile::HackOverride wave;
    wave.hack = "ai.attack-wave-size";
    wave.on = true;
    chosen.hack_overrides.push_back(wave);
    OA_CHECK(recorder.apply(before, chosen) == with(unmoved(), 6, "rules"));

    // Rules that cannot be played stop the step there: the caller hears of
    // it, and neither the language nor the game is told.
    recorder.rules_refuse = true;
    bool heard = false;
    try {
        std::ignore = recorder.apply(before, chosen);
    } catch (const std::runtime_error& error) {
        heard = std::string_view(error.what()) == "the rules cannot be played";
    }
    OA_CHECK(heard);
    const Calls stopped{
        "camera wheel-zoom on",
        "rate-given?",
        "frame-rate 75",
        "supersampling 4",
        "graph 10",
        "vsync",
        "rules"
    };
    OA_CHECK(recorder.calls == stopped);
}

void check_game_told() {
    Recorder recorder;
    const settings::EngineSettings before = settled();
    settings::EngineSettings chosen = before;
    chosen.unit_limit = 500;
    // Once, last, with both settings, at a change and at OK.
    OA_CHECK(recorder.apply(before, chosen, SettingsStep::changed) == unmoved("game 250 500 1"));
    OA_CHECK(recorder.apply(before, chosen, SettingsStep::kept) == unmoved("game 250 500 3"));
}

void check_members_left_out() {
    Recorder recorder;
    const settings::EngineSettings before = settled();
    settings::EngineSettings chosen = before;
    chosen.frame_stats = true;
    chosen.enhanced_mode = true;
    // An engine without setters and a game without rows: nothing is called.
    apply_settings(EngineServices{}, GameSurface{}, before, chosen, SettingsStep::kept);
    OA_CHECK(recorder.calls.empty());
    // A game without rows of its own takes the shared ones.
    apply_settings(recorder.engine(), GameSurface{}, before, before, SettingsStep::changed);
    Calls shared = unmoved();
    shared.pop_back();
    OA_CHECK(recorder.calls == shared);
    // An engine that cannot say whether the command line gave a frame rate
    // takes the setting's.
    recorder.calls.clear();
    EngineServices engine = recorder.engine();
    engine.max_frame_rate_given = nullptr;
    apply_settings(engine, recorder.game(), before, before, SettingsStep::changed);
    Calls unasked = unmoved();
    unasked.erase(unasked.begin() + 1);
    OA_CHECK(recorder.calls == unasked);
    // A game alone is still told.
    recorder.calls.clear();
    apply_settings(EngineServices{}, recorder.game(), before, chosen, SettingsStep::changed);
    OA_CHECK(recorder.calls == Calls{"game 250 250 1"});
}

} // namespace
} // namespace oa::app

int main() {
    oa::app::check_every_row();
    oa::app::check_rows_that_did_not_move();
    oa::app::check_hold_to_confirm();
    oa::app::check_scaling();
    oa::app::check_frame_rate_from_command_line();
    oa::app::check_rules();
    oa::app::check_game_told();
    oa::app::check_members_left_out();
    return oa::test::check_exit_status();
}
