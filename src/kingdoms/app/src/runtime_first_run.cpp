// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The welcome tour at a player's first Kingdoms main menu. The steps are
// Total Annihilation's, in oa/ui/first_run, over this game's menu and its OA
// buttons. This file decides when the tour shows, says where the menu is,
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
           runtime.overlay.screen().kingdoms_main_menu && !runtime.overlay.dialog_open() &&
           runtime.destination == menu::Destination::none && !runtime.showing_battle &&
           !runtime.in_setup && !runtime.in_multiplayer && !runtime.opponents && !runtime.story &&
           !runtime.match && !runtime.chooser && !runtime.options_dialog;
}

/// Says where the menu shows, as the overlay lays its dialogs out.
///
/// @param runtime the runtime
/// @return the menu's place in the window, or in the frame of a run without one
settings::TourPlace tour_place(const Runtime& runtime) {
    settings::TourPlace place;
    place.size = {runtime.screen.width, runtime.screen.height};
    if (runtime.window) {
        place.menu = runtime.window->frame_place();
        place.windowed = !runtime.window->full_screen();
    } else {
        place.menu = frame_in(runtime.overlay.viewport(), place.size);
    }
    return place;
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
    const auto step = runtime.overlay.tour_step();
    if (step && step != runtime.tour.told)
        runtime.pending.push_back(
            "first-run: showing step " + std::string(first_run::step_token(*step))
        );
    runtime.tour.told = step;
}

/// Stores the online features choice where it changes what is stored, and
/// gives the running game's Settings the same.
///
/// @param runtime the runtime
/// @param on Turn on online features was chosen
void apply_online(const Runtime& runtime, bool on) {
    namespace content = oa::app::content;
    namespace update = oa::app::update;
    namespace engine_settings = oa::ui::engine_settings;
    if (content::online_features_on(stored_values(runtime)) == on)
        return;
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
    auto& overlay = runtime.overlay;
    const uint32_t elapsed = runtime.now - runtime.tour.ticked;
    runtime.tour.ticked = runtime.now;
    if (overlay.tour_step()) {
        const bool moved = overlay.place_tour(tour_place(runtime));
        overlay.tick_tour(elapsed);
        // Without a window the pulse is part of the frame.
        return moved || !runtime.window;
    }
    if (!menu_settled(runtime) || !tour_wanted(runtime))
        return false;
    // Closed without an answer, as when the game ends, it shows at the next start.
    runtime.tour.hold = first_run::Hold::done;
    overlay.open_tour(
        tour_place(runtime), oa::app::content::online_features_on(stored_values(runtime))
    );
    runtime.pending.push_back("OA screen " + std::string(overlay.screen().id));
    note_step(runtime);
    return true;
}

void take_tour_answer(Runtime& runtime) {
    const auto answer = runtime.overlay.take_tour_answer();
    if (answer.online)
        apply_online(runtime, *answer.online);
    if (answer.finished)
        store_values(runtime, [](prefs::Values& values) {
            values[std::string(first_run::kingdoms_preference_key)] = first_run::preference_done;
        });
    if (runtime.overlay.take_tour_request()) {
        store_values(runtime, [](prefs::Values& values) {
            values.erase(std::string(first_run::kingdoms_preference_key));
        });
        runtime.tour.hold = first_run::Hold::show;
    }
    note_step(runtime);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
