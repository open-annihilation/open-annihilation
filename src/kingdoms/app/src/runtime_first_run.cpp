// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The welcome tour at a player's first Kingdoms main menu. The steps are
// Total Annihilation's, in oa/ui/first_run, and the OA layer shows them over
// this game's menu (oa/ui/oa_layer/first_run_screen.hpp). This file decides when the tour shows
// and stores what the player chose.

#include "runtime_calls.hpp"

#include "oa/app/content/settings.hpp"
#include "oa/app/shell/unattended.hpp"
#include "oa/app/update/check.hpp"

#include <exception>

namespace oa::kingdoms::app {

namespace first_run = oa::ui::first_run;

namespace {

/// Main-menu frames drawn before the tour opens over them.
constexpr std::size_t kMenuFrames = 2;

/// Reads the profile's preferences.
///
/// @param runtime the runtime
/// @return the values; none without a profile
prefs::Values stored_values(const Runtime& runtime) {
    return runtime.preferences_file ? prefs::load(*runtime.preferences_file) : prefs::Values{};
}

/// Changes the profile's preferences, and says so when they cannot be written.
///
/// @param runtime the runtime
/// @param change edits the values
template <typename Change>
void store_values(const Runtime& runtime, Change change) {
    if (!runtime.preferences_file)
        return;
    try {
        auto values = prefs::load(*runtime.preferences_file);
        change(values);
        prefs::save(*runtime.preferences_file, values);
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: the welcome tour was not recorded: " << failure.what()
                  << '\n';
    }
}

/// Tells whether the main menu is on screen with nothing over it or about to
/// replace it.
///
/// @param runtime the runtime
/// @return true when the tour can open
bool menu_settled(const Runtime& runtime) {
    return runtime.frames_drawn >= kMenuFrames && main_buttons_visible(runtime) &&
           runtime.oa_screens->marks.menu().kingdoms_main_menu && !runtime.oa_screens->modal() &&
           runtime.destination == menu::Destination::none && !runtime.showing_battle &&
           !runtime.in_setup && !runtime.in_multiplayer && !runtime.opponents && !runtime.story &&
           !runtime.match && !runtime.chooser && !runtime.options_dialog;
}

/// Decides once whether the tour shows, and logs a tour that is done.
///
/// @param runtime the runtime
/// @return true when it is to be shown
bool tour_wanted(Runtime& runtime) {
    auto& tour = runtime.tour;
    if (!tour.facts)
        return false;
    if (!tour.hold) {
        auto facts = *tour.facts;
        const auto values = stored_values(runtime);
        const auto mark = values.find(std::string(first_run::kingdoms_preference_key));
        facts.done = mark != values.end() && mark->second == first_run::preference_done;
        tour.hold = first_run::decide(facts);
        if (*tour.hold == first_run::Hold::done)
            runtime.pending.push_back(
                "first-run: not showing: " + std::string(first_run::hold_reason(*tour.hold))
            );
    }
    return *tour.hold == first_run::Hold::show;
}

/// Logs the tour's step when it is another.
///
/// @param runtime the runtime
void note_step(Runtime& runtime) {
    const auto step = runtime.oa_screens->tour_step();
    if (step && step != runtime.tour.told)
        runtime.pending.push_back(
            "first-run: showing step " + std::string(first_run::step_token(*step))
        );
    runtime.tour.told = step;
}

/// Stores the online features choice, as Total Annihilation's welcome does,
/// and gives the running game's Settings the same.
///
/// @param runtime the runtime
/// @param on Turn on online features was chosen
void apply_online(const Runtime& runtime, bool on) {
    namespace content = oa::app::content;
    namespace update = oa::app::update;
    namespace engine_settings = oa::ui::engine_settings;
    const auto& hooks = game_switch::switch_hooks();
    if (hooks.accept_settings) {
        auto chosen = settings::active_settings(hooks, hooks.request.profile);
        chosen.content_check = on ? engine_settings::ContentCheck::automatically
                                  : engine_settings::ContentCheck::never;
        chosen.update_check =
            on ? engine_settings::UpdateCheck::automatically : engine_settings::UpdateCheck::never;
        hooks.accept_settings(hooks.context, chosen, false);
    }
    store_values(runtime, [on](prefs::Values& values) {
        content::choose_online_features(values, on);
        update::write_check_mode(
            values, on ? update::CheckMode::automatically : update::CheckMode::never
        );
    });
    runtime.oa_screens->follow_online(stored_values(runtime));
}

/// Shows the game in a language and stores it, as Settings' OK does.
///
/// @param runtime the runtime
/// @param tag the language's tag
void apply_language(Runtime& runtime, const std::string& tag) {
    runtime_calls::set_language_choice(&runtime, tag);
    const auto& hooks = game_switch::switch_hooks();
    if (hooks.accept_settings) {
        auto chosen = settings::active_settings(hooks, hooks.request.profile);
        chosen.language = tag;
        hooks.accept_settings(hooks.context, chosen, false);
        runtime_calls::show_command_language(runtime);
    }
    runtime.oa_screens->marks.relabel();
    runtime.oa_screens->read_settings();
}

} // namespace

namespace runtime_calls {

first_run::GateFacts tour_facts(const Launch& launch) {
    first_run::GateFacts facts;
    facts.force = launch.first_run;
    facts.headless_check = launch.headless;
    facts.preferences_file = launch.preferences_file.has_value();
    // A run that ends by itself or presses its own buttons has no player.
    facts.unattended = launch.frame_limit || !launch.input_events.empty() ||
                       oa::app::unattended_environment(
                           oa::platform::environment_value("CI").value_or(""),
                           oa::platform::environment_value("SDL_VIDEO_DRIVER").value_or("")
                       );
    return facts;
}

bool step_tour(Runtime& runtime) {
    auto& screens = *runtime.oa_screens;
    if (screens.tour_step() || !menu_settled(runtime) || !tour_wanted(runtime))
        return false;
    // Closed without an answer, as when the game ends, it shows at the next start.
    runtime.tour.hold = first_run::Hold::done;
    screens.open_tour(stored_values(runtime));
    // A build without the OA layer has no screen to show it on.
    if (!screens.tour_step())
        return false;
    runtime.pending.push_back("OA screen " + screens.screen_id());
    note_step(runtime);
    return true;
}

void take_tour_answer(Runtime& runtime) {
    const auto answer = runtime.oa_screens->take_tour_answer();
    if (answer.language)
        apply_language(runtime, *answer.language);
    if (answer.online) {
        apply_online(runtime, *answer.online);
        runtime.oa_screens->read_settings();
    }
    if (answer.finished)
        store_values(runtime, [](prefs::Values& values) {
            values[std::string(first_run::kingdoms_preference_key)] = first_run::preference_done;
        });
    if (answer.again) {
        store_values(runtime, [](prefs::Values& values) {
            values.erase(std::string(first_run::kingdoms_preference_key));
        });
        runtime.tour.hold = first_run::Hold::show;
    }
    note_step(runtime);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
