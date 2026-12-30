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

#include <algorithm>
#include <exception>
#include <string_view>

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
/// @return true when the tour can open over it
bool menu_free(const Runtime& runtime) {
    return main_buttons_visible(runtime) && runtime.oa_screens->marks.menu().kingdoms_main_menu &&
           !runtime.oa_screens->modal() && runtime.destination == menu::Destination::none &&
           !runtime.showing_battle && !runtime.in_setup && !runtime.in_multiplayer &&
           !runtime.opponents && !runtime.story && !runtime.match && !runtime.chooser &&
           !runtime.options_dialog;
}

/// Tells whether a stored preference says the welcome is done.
///
/// @param word the stored word
/// @return true when it is the done mark
bool preference_is_done(std::string_view word) {
    constexpr std::string_view blank = " \t\r\n";
    word.remove_prefix(std::min(word.find_first_not_of(blank), word.size()));
    if (word.empty())
        return false;
    word = word.substr(0, word.find_last_not_of(blank) + 1);
    return word == first_run::preference_done;
}

/// Tells whether this game's own welcome is already stored.
///
/// @param values the profile
/// @return true when Kingdoms' welcome is done
bool kingdoms_welcome_done(const prefs::Values& values) {
    const auto found = values.find(std::string(oa::platform::kingdoms().first_run_preference));
    return found != values.end() && preference_is_done(found->second);
}

/// Reads whether the tour shows, from the launch and the stored preferences.
///
/// @param runtime the runtime, whose tour has its facts
/// @return the gate's answer
first_run::Hold read_hold(const Runtime& runtime) {
    auto facts = *runtime.tour.facts;
    facts.done = first_run::welcome_done(stored_values(runtime));
    return first_run::decide(facts);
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
        tour.hold = read_hold(runtime);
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
    oa::app::shell::change_setting(runtime.services, [on](engine_settings::EngineSettings& chosen) {
        chosen.content_check = on ? engine_settings::ContentCheck::automatically
                                  : engine_settings::ContentCheck::never;
        chosen.update_check =
            on ? engine_settings::UpdateCheck::automatically : engine_settings::UpdateCheck::never;
    });
    store_values(runtime, [on](prefs::Values& values) {
        content::choose_online_features(values, on);
        update::write_check_mode(
            values, on ? update::CheckMode::automatically : update::CheckMode::never
        );
    });
    runtime.oa_screens->follow_online(stored_values(runtime));
}

} // namespace

void apply_language(Runtime& runtime, const std::string& tag) {
    runtime_calls::set_language_choice(&runtime, tag);
    oa::app::shell::change_setting(runtime.services, [&tag](auto& chosen) {
        chosen.language = tag;
    });
    runtime_calls::show_command_language(runtime);
    runtime.oa_screens->marks.relabel();
    runtime.oa_screens->read_settings();
}

namespace runtime_calls {

bool opening_waits(const Runtime& runtime) {
    if (!runtime.tour.facts)
        return false;
    const prefs::Values values = stored_values(runtime);
    // A welcome this game has already stored plays the film first, including
    // one asked for again. The first welcome, when it will show, waits.
    if (kingdoms_welcome_done(values))
        return false;
    auto facts = *runtime.tour.facts;
    facts.done = first_run::welcome_done(values);
    return first_run::decide(facts) == first_run::Hold::show;
}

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

bool tour_opens_soon(const Runtime& runtime) {
    return runtime.frames_drawn <= kMenuFrames && runtime.tour.facts && !runtime.tour.hold &&
           menu_free(runtime) && read_hold(runtime) == first_run::Hold::show;
}

bool step_tour(Runtime& runtime) {
    auto& screens = *runtime.oa_screens;
    if (screens.tour_step() || runtime.frames_drawn < kMenuFrames || !menu_free(runtime) ||
        !tour_wanted(runtime))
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
            values[std::string(oa::platform::kingdoms().first_run_preference)] =
                first_run::preference_done;
        });
    if (answer.again) {
        store_values(runtime, first_run::forget_welcome);
        runtime.tour.hold = first_run::Hold::show;
    }
    note_step(runtime);
    if (answer.finished && runtime.intro_after_pages) {
        runtime.intro_after_pages = false;
        play_logo(runtime);
    }
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
