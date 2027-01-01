// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The run's life in the shell's game hooks: creating the game, the report
// and pending lines it writes, and shutting it down.

#include "runtime_calls.hpp"
#include "recording_keyframes.hpp"
#include "runtime_camera.hpp"
#include "runtime_replay_index.hpp"

#include "oa/kingdoms/app/hook_call.hpp"
#include "oa/app/shell/render_policy.hpp"
#include "oa/ui/library/text.hpp"

#ifndef OA_ENGINE_VERSION
#error "OA_ENGINE_VERSION names this build's version, which the main menu shows beside the game's"
#endif
#ifndef OA_ENGINE_VERSION_LABEL
#error "OA_ENGINE_VERSION_LABEL names this build's version label, empty for a release"
#endif

#include <ctime>
#include <iostream>
#include <string>

namespace oa::kingdoms::app {

namespace runtime_calls {

std::string open_recorded_match(
    Runtime& runtime, std::string& report, LiveBattle* battle, std::optional<std::size_t> ticks
) {
    if (!battle)
        play_latest_profile(runtime);
    return check_terrain(
        runtime.keyboard,
        *runtime.store,
        runtime.terrain_map,
        !runtime.snapshot.empty(),
        ticks,
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        runtime.give_orders,
        &runtime.ground,
        battle,
        runtime.script.sides ? &*runtime.script.sides : nullptr,
        nullptr,
        runtime.sound.get(),
        &runtime.skirmish_rules,
        runtime.options.language(),
        nullptr,
        runtime.played_profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        runtime.launch != nullptr ? std::string_view{runtime.launch->brain_match}
                                  : std::string_view{},
        runtime.user_folder,
        runtime.terrain_map,
        runtime.launch != nullptr ? std::string_view{runtime.launch->brain_levels}
                                  : std::string_view{},
        runtime.watch.get(),
        options::battle_visuals(runtime.options),
        nullptr,
        packages_folder(runtime)
    );
}

void play_logo(Runtime& runtime) {
    auto& cinema = runtime.cinema;
    auto movies = cinema.screens(*runtime.store);
    (void)movies.video_play_bink(ui::screens_movies::logo_movie);
    if (cinema.failure)
        std::rethrow_exception(cinema.failure);
    runtime.intro_played = !cinema.film.empty();
    if (runtime.intro_played)
        runtime.pending.push_back(cinema.film + " finished. MainMenu1.gui");
}

bool create_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    // The keys folder is a root even before Keys.tdf exists, so the first save
    // is what the next battle in this session reads.
    const bool custom = !runtime.custom_keys.empty();
    if (runtime.mod_folder.empty() && !custom)
        runtime.store = std::make_unique<oa::AssetStore>(runtime.folder);
    else {
        std::vector<std::filesystem::path> roots;
        if (custom)
            roots.push_back(runtime.custom_keys.parent_path());
        if (!runtime.mod_folder.empty())
            roots.push_back(runtime.mod_folder);
        roots.push_back(runtime.folder);
        runtime.store = std::make_unique<oa::AssetStore>(std::move(roots));
    }
    auto plan = oa::kingdoms_discovery_plan();
    const auto& game = oa::platform::kingdoms();
    if (runtime.demo) {
        runtime.title = game.demo_name;
        runtime.version = "v2.0 Demo";
        plan.hpi_pattern = game.demo_archive.file_name;
        plan.ufo_pattern.clear();
        plan.signature_key = "demo.key";
    } else {
        // The game's own version stays. Beside it, the same words the other
        // game's main menu uses for this build: its name, "v", the version,
        // and the label when a build has one.
        runtime.version_line = std::string(version_text);
        runtime.version_line.append("  Open Annihilation v");
        runtime.version_line.append(OA_ENGINE_VERSION);
        constexpr std::string_view label = OA_ENGINE_VERSION_LABEL;
        if (!label.empty()) {
            runtime.version_line.push_back('-');
            runtime.version_line.append(label);
        }
        runtime.version = runtime.version_line;
    }
    // The full game leaves a neighbouring demo archive out of *.HPI. A profile's
    // installation archives are mounted in their slot. A missing one stops the start.
    oa::kingdoms::data::mods::KingdomsArchiveMount mount{
        .demo = runtime.demo,
        .demo_archive = game.demo_archive.file_name,
        .profile = runtime.profile.get(),
        .profile_file = runtime.profile_file,
        .mod_folder = runtime.mod_folder,
        .store = runtime.store.get(),
        .archives_mounted = &runtime.archives_mounted,
        .reject = [](void* context,
                     const std::string& text) { fail(*static_cast<Runtime*>(context), text); },
        .reject_context = &runtime,
    };
    if (!oa::kingdoms::data::mods::take_kingdoms_archives(plan, mount))
        return false;
    if (runtime.demo && runtime.archives_mounted == 0) {
        fail(runtime, "This folder does not hold a Kingdoms installation.");
        return false;
    }
    if (!runtime.play_demo.empty() && !std::filesystem::is_regular_file(runtime.play_demo)) {
        fail(
            runtime,
            "The recording " + oa::platform::path_to_utf8(runtime.play_demo) + " could not be read."
        );
        return false;
    }
    if (!runtime.play_demo.empty()) {
        const auto read = oa::kingdoms::session::recording::read_file(runtime.play_demo);
        const auto choice = oa::kingdoms::session::recording::play_choice(read);
        auto problem =
            choice.stop ? choice.problem : ready_watch(runtime, runtime.play_demo, runtime.watch);
        if (!problem.empty()) {
            const auto& past = read.past_limit;
            fail(runtime, oa::ui::library::refusal_text(problem, past.size, past.limit));
            return false;
        }
        // A run counted in ticks plays that far and stops. Any other run
        // opens the battle over the main menu once the window is ready.
        if (runtime.match_ticks)
            runtime.terrain_map = runtime.watch->map;
        else
            runtime.terrain_map.clear();
    }
    runtime.sound = std::make_unique<GameSound>();
    runtime.cinema.sound_device = runtime.sound.get();
    const bool play_sound =
        !runtime.cinema.muted &&
        (!runtime.headless || oa::platform::environment_value("SDL_AUDIO_DRIVER") == "dummy");
    if (const auto* profile = runtime.services.request.profile)
        runtime.preferences_file = *profile;
    if (runtime.preferences_file || !runtime.headless || play_sound) {
        auto file = runtime.preferences_file.value_or(prefs::default_file());
        if (runtime.demo && !runtime.preferences_file)
            file = file.parent_path() / game.demo_bundle_id / file.filename();
        if (!runtime.headless)
            runtime.preferences_file = file;
        runtime.options.restore(prefs::load(file));
    }
    show_interface_language(runtime);
    // A capture opens the sound device first, in the format it takes the mix
    // in, so the game's sound then waits for the window.
    const std::filesystem::path capture = runtime.launch != nullptr && !runtime.headless
                                              ? runtime.launch->capture_video
                                              : std::filesystem::path{};
    if (play_sound && capture.empty())
        runtime.sound->open(runtime.setup_battle->game, *runtime.store, runtime.options);
    if (runtime.check_map_side)
        return run_map_side_check(runtime);
    // Before any battle is loaded: a map's light is read with its ground.
    const auto chosen =
        read_camera_choices(runtime.preferences_file, keys_folder(runtime)).settings;
    apply_pack_choices(chosen);
    // A headless match has no live battle to read the player's rows, so the
    // picture it draws takes them from the same preferences.
    runtime.ground.preferences = runtime.preferences_file;
    if (!runtime.terrain_map.empty()) {
        // The skirmish screen applies FavoriteUnitsPerPlayer from its own options
        // section (menu_panels.cpp). A --terrain start is not that screen, so the
        // ordinary path keeps the standard pool, or the mod profile's. The
        // castle budget check is the one caller that asks for the heavy pool, through its
        // preferences file.
        const auto castle = oa::platform::environment_value("OA_CASTLE_CHECK");
        if (castle && *castle == "1") {
            const int32_t units = favorite_units(
                runtime.services, runtime.profile.get(), runtime.options, "GameOptions"
            );
            runtime.skirmish_rules.unit_modulus = units;
            runtime.skirmish_rules.favorite_units = units;
        }
        if (runtime.script.random_start_locations)
            runtime.skirmish_rules.random_start_locations = *runtime.script.random_start_locations;
        if (!seat_brain_sides(runtime))
            return false;
        // A --terrain battle never opens a menu. The shell's settings object
        // can still hold the defaults, so the file is read on its own.
        runtime.oa_screens->apply_access_file();
        runtime.ground.sun_shadows = chosen.sun_shadows;
        runtime.ground.smooth_motion = chosen.smooth_motion;
        runtime.ground.water_ripples = chosen.water_ripples;
        runtime.ground.coastal_waves = chosen.coastal_waves;
        runtime.ground.underwater_shimmer = chosen.underwater_shimmer;
        runtime.ground.naval_reflections = chosen.naval_reflections;
        runtime.ground.supersample =
            oa::app::render_policy::supersample_factor(chosen.anti_aliasing);
        // The menu's battle reads the order button from the same preference.
        runtime.ground.left_click_orders =
            runtime.options.flag("InterfaceOptions", "UseLeftClickIface", true);
        if (runtime.launch != nullptr && !runtime.launch->replay_output.empty() && runtime.watch)
            arm_replay_index(runtime);
        if (runtime.play_demo.empty() || runtime.recording_seeks.empty())
            runtime.problem =
                open_recorded_match(runtime, runtime.terrain_report, nullptr, runtime.match_ticks);
        else
            runtime.problem = play_demo_jumps(runtime);
        if (!runtime.problem.empty()) {
            if (runtime.launch != nullptr && !runtime.launch->replay_index.empty()) {
                std::string flat = runtime.problem;
                for (char& letter : flat)
                    if (letter == '\n' || letter == '\r')
                        letter = ' ';
                std::cerr << "open-annihilation: replay index: " << flat << '\n';
            }
            return false;
        }
        if (runtime.launch != nullptr && !runtime.launch->replay_output.empty()) {
            const std::string failed = write_replay_index(runtime);
            if (!failed.empty()) {
                std::cerr << "open-annihilation: replay index: " << failed << '\n';
                fail(runtime, failed);
                return false;
            }
            // The file is written, including when the recording was cut short.
            runtime.match_completed = true;
        }
        // F2 arrives later, through the same menu event a player's key takes.
        if (!runtime.play_demo.empty())
            runtime.showing_battle = true;
        return true;
    }
    if (!open_main_menu(runtime, runtime.script.earlier_menu))
        return false;
    if (runtime.finish)
        begin_finish(runtime, *runtime.finish);
    else if (runtime.script.skirmish)
        resume_finish(runtime, *runtime.script.skirmish);
    else if (
        !runtime.script.setup.empty() && (!open_setup(runtime, runtime.script.setup) ||
                                          !compose_menu(runtime) || !draw_pointer(runtime))
    )
        return false;
    if (!runtime.headless) {
        runtime.window = std::make_unique<Window>();
        runtime.window->sound = runtime.sound.get();
        runtime.window->switches_full_screen = [&runtime](const auto& chord) {
            return runtime.oa_screens->switches_full_screen(chord);
        };
        // The computers have other names each time the game starts. A scripted run keeps the first
        // ones, so that its pictures repeat.
        if (runtime.script.steps.empty() && runtime.snapshot.empty())
            runtime.setup_battle->seed = static_cast<uint32_t>(std::time(nullptr));
        const auto choice = oa::app::shell::window_choice(runtime.services);
        runtime.window->open(
            runtime.title.data(),
            runtime.screen.width,
            runtime.screen.height,
            window_display(runtime),
            {.preferences = runtime.preferences_file.value_or(std::filesystem::path{}),
             .resolution = {choice.resolution.x, choice.resolution.y},
             .stored = choice.stored,
             .remember = choice.remember,
             .battle_renderer = runtime.ground.choice,
             .records = runtime.renderer_records,
             .density = choice.density,
             .acceleration = choice.acceleration,
             .reader = runtime.oa_screens->reader(),
             .policy = kingdoms_frame_policy({runtime.screen.width, runtime.screen.height}, {}),
             .capture = capture}
        );
        if (play_sound && !capture.empty()) {
            runtime.sound->open(runtime.setup_battle->game, *runtime.store, runtime.options);
            // The menu was made before there was a score to give its music.
            runtime.sound->prepare_menu();
        }
        runtime.ground.card = runtime.window->card();
        runtime.ground.present_loading = [&runtime](const Frame& frame) {
            runtime.pace.sample();
            runtime.window->present(frame, true, nullptr);
        };
        // A battle can start before the first events are read.
        follow_window(runtime);
        // A notice composed before the window opened is in the menu's picture:
        // it is the window's to draw from now on.
        runtime.oa_screens->bind_window();
        const bool dialog = runtime.oa_screens->over_frame();
        if (dialog && !compose_menu(runtime))
            return false;
        if ((dialog || runtime.hardware_cursor) && !draw_pointer(runtime))
            return false;
    }
    auto& cinema = runtime.cinema;
    cinema.window = runtime.window.get();
    cinema.open_menu = [&runtime](const char* name) {
        if (!same_name(name, "MainMenu1.gui"))
            throw std::runtime_error("Unknown movie destination.");
        if (!open_main_menu(runtime, false))
            throw std::runtime_error(runtime.problem);
        runtime.sound->menu();
    };
    if (runtime.window)
        open_endpoint(runtime);
    if (!runtime.match && !runtime.skip_intro && !runtime.demo && !runtime.script.earlier_menu) {
        if (opening_waits(runtime))
            runtime.intro_after_pages = true;
        else
            play_logo(runtime);
    }
    // After the logo's film, which takes the events that arrive while it plays.
    if (runtime.window)
        runtime.window->tell_pointer();
    if (!cinema.quit)
        runtime.sound->menu();
    if (runtime.sound->playback.sound_failed) {
        runtime.oa_screens->notice(
            "oa_box_sound", runtime.sound->error_title, runtime.sound->error_message
        );
        if (!compose_menu(runtime) || !draw_pointer(runtime))
            return false;
    }
    if (!runtime.script.dialog.empty()) {
        const auto& script = runtime.script;
        return show_message(runtime, {script.dialog, script.message, script.language}) &&
               draw_pointer(runtime);
    }
    if (const auto* choice = runtime.ground.choice;
        choice != nullptr && choice->bench && !choice->bench->map.empty()) {
        if (auto problem = start_live_bench(runtime); !problem.empty())
            return (fail(runtime, std::move(problem)), false);
        return true;
    }
    resume_switched_save(runtime);
    if (runtime.campaign_walk && !walk_campaigns(runtime))
        return false;
    if (runtime.watch) {
        if (auto problem = start_watch(runtime, std::move(runtime.watch)); !problem.empty())
            return (fail(runtime, std::move(problem)), false);
    }
    return true;
}

void write_report(const Runtime& runtime) {
    if (!runtime.map_side_report.empty()) {
        std::cout << runtime.map_side_report << '\n' << std::flush;
        return;
    }
    std::cout << runtime.title << '\n' << "Archives mounted: " << runtime.archives_mounted << '\n';
    if (!runtime.terrain_map.empty()) {
        std::cout << runtime.terrain_report << std::flush;
        return;
    }
    if (runtime.match)
        return;
    oa::kingdoms::ui::shell::write_menu(std::cout, runtime.screen);
    std::cout << "Background: " << runtime.background << ", " << runtime.frame->width() << 'x'
              << runtime.frame->height() << '\n';
    for (const std::string& line : runtime.controls)
        std::cout << line << '\n';
    if (main_buttons_visible(runtime) && !runtime.oa_screens->modal())
        for (const auto& button : runtime.oa_screens->marks.buttons().controls)
            std::cout << "OA button oa." << button.name << " " << button.label << " "
                      << button.rect.x << "," << button.rect.y << " " << button.rect.width << "x"
                      << button.rect.height << '\n';
    if (!runtime.intro_played && !runtime.intro_after_pages)
        std::cout << "The intro is not played.\n";
    if (runtime.demo)
        std::cout << "The demo plays one skirmish map and four missions. The full game adds more "
                     "maps, missions, units and multiplayer.\n";
    else
        std::cout << "The main menu shows its background picture, its controls and the pointer. "
                     "Options and Exit show themselves pressed while held, the help line names the "
                     "control under the pointer, and Exit ends the game. Play the Machine opens "
                     "skirmish setup. Credits plays over the menu.\n";
    if (runtime.window)
        std::cout << "The frame is presented in the window.\n";
    else
        std::cout << "The frame is not presented: this run has no window.\n";
    std::cout << "The main menu is ready.\n" << std::flush;
}

void write_pending(Runtime& runtime) {
    for (const std::string& line : runtime.pending)
        std::cout << line << '\n';
    std::cout << std::flush;
    runtime.pending.clear();
}

void note_pack_help(Runtime& runtime) {
    const bool changed = runtime.note_help && !runtime.showing_battle;
    if (!runtime.menu || (!ui::language::pack_active() && !changed))
        return;
    const std::string& help = runtime.menu->help_text();
    if (help.empty() || help == runtime.reported_help)
        return;
    runtime.reported_help = help;
    std::cout << "Help line: " << help << '\n' << std::flush;
}

void shutdown_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    // The press on the main menu's Exit is heard as the game closes.
    if (runtime.sound && runtime.menu && runtime.menu->quit())
        runtime.sound->play_out();
    // A battle still playing borrows its room's records, which the snapshot
    // below may draw. The battle and its room go after it then.
    if (!runtime.battle)
        leave_online(runtime);
    // Exit clicked before the first frame still reports the menu it reached.
    if (!runtime.reported && runtime.menu && finished(runtime)) {
        write_report(runtime);
        runtime.reported = true;
    }
    if (runtime.reported)
        write_pending(runtime);
    if (runtime.panels) {
        runtime.panels->finish_movie();
    }
    if (runtime.window) {
        runtime.window->finish_capture();
        runtime.window->close();
    } else if (runtime.ground.choice && runtime.ground.choice->live.release)
        runtime.ground.choice->live.release(runtime.ground.choice->live.context);
    // A window's snapshot is taken on the last of the frames asked for; a
    // run that ended before it writes none, and says so.
    if (runtime.window && runtime.reported && !runtime.snapshot.empty() && runtime.frame_limit &&
        runtime.frames_drawn < *runtime.frame_limit)
        std::cout << "The run ended after " << runtime.frames_drawn << " of "
                  << *runtime.frame_limit << " frames: no snapshot is written.\n"
                  << std::flush;
    // A run without a window writes the frame it ends on in the window's
    // colours.
    if (runtime.headless && runtime.reported && !runtime.snapshot.empty()) {
        const auto& frame = !runtime.showing_battle && setup_visible(runtime) && runtime.composed
                                ? *runtime.composed
                                : whole_battle(runtime);
        const auto& pixels = runtime.ground.pixels;
        // The battle's picture is 32-bit words already; any other frame is
        // written in the window's colours.
        const bool written = (pixels.empty() || runtime.paused ||
                              (runtime.battle && battle_menu_open(*runtime.battle)))
                                 ? output::write_snapshot(runtime.snapshot, frame)
                                 : output::write_picture(
                                       runtime.snapshot,
                                       frame.width(),
                                       frame.height(),
                                       reinterpret_cast<const uint8_t*>(pixels.data()),
                                       static_cast<std::size_t>(frame.width()) * sizeof(uint32_t)
                                   );
        if (!written) {
            fail(
                runtime,
                "The snapshot could not be written to " +
                    oa::platform::path_to_utf8(runtime.snapshot) + "."
            );
            runtime.failed = true;
        }
    }
    if (runtime.battle) {
        // The other players hear at once that this one is gone. The battle goes
        // first: taking it down queues the end of every unit this player still
        // has, and the session sends those before it closes. Leaving the War Room
        // takes away the route that a battle from there is played over, so the
        // session closes before that.
        end_recording(runtime);
        if (runtime.lan) {
            drop_battle(runtime);
            runtime.lan->leave();
        }
        if (runtime.in_war_room)
            call_hook_or_raise<&WarRoomHooks::leave>(runtime.war_room);
    }
    if (runtime.lan) {
        runtime.lan->leave();
        keep_lost_recording(runtime, runtime.lan->recording_problem());
    }
    // No screen is left to tell it on.
    if (!runtime.earlier_recording.empty())
        write_problem("The recording could not be finished: " + runtime.earlier_recording);
    call_hook_or_raise<&oa::app::ShellExtension::shutdown>(runtime.shell, &runtime.shell_session);
}

void write_problem(const std::string& problem) {
    std::cerr << problem;
    if (problem.empty() || problem.back() != '\n')
        std::cerr << '\n';
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
