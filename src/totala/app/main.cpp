// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// oa-game entry point: display setup, the Game files screen where the game
// folder is missing and the platform brings game files in, intro playback
// and runtime launch.
#include "oa/app/runtime.hpp"
#include "oa/app/game_switch.hpp"
#include "ta_shell.hpp"
#include "library_demo_download.hpp"
#include "device_events.hpp"
#include "setup_script.hpp"
#include "shell_updates.hpp"
#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/ui/settings/profile.hpp"
#include "oa/ui/settings/settings.hpp"
#include "folder_chooser_screen.hpp"
#include "game_content_rows.hpp"
#include "game_files_check.hpp"
#include "graphics_card.hpp"
#include "oa/app/shell/graphics_report.hpp"
#include "game_files_paint.hpp"
#include "game_files_screen.hpp"
#include "game_locate.hpp"
#include "oa/app/kingdoms_start.hpp"
#include "oa/app/kingdoms_check.hpp"
#include "mod_install_watch.hpp"
#include "window_handover.hpp"
#include "pad_state.hpp"
#include "oa/app/shell/render_host.hpp"
#include "window_pixels.hpp"
#if OA_SELF_CHECKS
#include "renderer_proof.hpp"
#endif
#include "screen_size.hpp"
#include "live_battle.hpp"
#include "sun_shadow_check.hpp"
#include "oa/app/shell/battle_renderer.hpp"
#include "oa/formats/graphics_pack/names.hpp"
#include "oa/app/extension_list.hpp"
#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/kept_window.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/shell/game_files_hooks.hpp"
#include "oa/app/shell/game_starts.hpp"
#include "oa/app/shell/game_picker.hpp"
#include "oa/app/shell/tone_for_game.hpp"
#include "oa/app/content/library.hpp"
#include "oa/app/content/package_changes.hpp"
#include "oa/app/content_copy.hpp"
#include "oa/app/long_work.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/app/setup_before_game.hpp"
#include "oa/app/disk_image_source.hpp"
#include "oa/app/game_files_import.hpp"
#include "oa/app/shell/input_hints.hpp"
#include "oa/app/benchmark_suite.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/package_install/handoff.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/mod_profile_loader.hpp"
#include "oa/app/mod_summary.hpp"
#include "oa/app/netgame/launch_file.hpp"
#include "map_packs.hpp"
#include "net_options.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/base/text.hpp"
#include "oa/data/campaign/campaign_assets.hpp"
#include "oa/data/campaign/map_catalog.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/pipeline.hpp"
#include "oa/formats/json.hpp"
#include "oa/formats/ota.hpp"
#include "oa/app/shell/platform_hooks.hpp"
#include "oa/app/shell/settings_folder.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/shell/video_capture.hpp"
#include "oa/app/shell/window_icon.hpp"
#include "oa/app/shell/window_surface.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/base/threads.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/platform/allocator.hpp"
#include "oa/platform/dataless.hpp"
#include "oa/platform/machine.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/platform/file_types.hpp"
#include "oa/platform/locale.hpp"
#include "oa/platform/log_files.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/kit/first_run.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/screen.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <thread>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <SDL3/SDL_main.h>

#include "oa_engine_build.hpp"
#include "oa/app/version_line.hpp"

#ifndef OA_ENGINE_VERSION
#error                                                                                             \
    "OA_ENGINE_VERSION names the engine's version, which the native-density record is written under"
#endif
#ifndef OA_NATIVE_DENSITY_WINDOWS
#error "OA_NATIVE_DENSITY_WINDOWS (0 or 1) says whether the window opens at native density"
#endif
#ifndef OA_TOUCH_FIRST
#error "OA_TOUCH_FIRST (0 or 1) says whether the touch controls are on from the start"
#endif

// The status stream's entry points (automation/status.hpp, which says what
// each does).
namespace oa::app::automation {
bool status_stdout_wanted() noexcept;
bool status_following() noexcept;
void capture_status_stdout();
void begin_status_lines(std::string_view version);
void finish_status_lines(int played);
void finish_refused_status_lines(int code);
int status_exit_code(int played) noexcept;
void write_started_output(std::string_view line);
} // namespace oa::app::automation

// MCP on standard input and output (mcp/stdio.hpp).
namespace oa::app::mcp {
bool stdio_wanted() noexcept;
void capture_stdio();
} // namespace oa::app::mcp

namespace oa::app {
namespace {

// The platform the game is built for opens its windows at the display's own
// pixel density, where it would otherwise scale a lower-density window
// softly (the OA_NATIVE_DENSITY_WINDOWS build option; off on the desktop).
constexpr bool kNativeDensityWindows = OA_NATIVE_DENSITY_WINDOWS != 0;
// The touch controls are on from the start (the OA_TOUCH_FIRST build option;
// off on the desktop, where the first finger or --touch-controls switches
// them on and the runtime sets their input hints then).
constexpr bool kTouchFirst = OA_TOUCH_FIRST != 0;

// Process exit status after an out-of-memory report.
constexpr int kOutOfMemoryExitStatus = 3;
// Process exit status of a launch the game cannot use.
constexpr int kLaunchRefusedStatus = 2;

// The folder ErrorLog.txt goes in, found once at start-up so that the
// out-of-memory report does not have to look for it.
std::string error_log_folder;

/// Reports running out of memory and ends the process.
///
/// Appends 3.1c's out-of-memory line to ErrorLog.txt (error_log_folder),
/// then tells the player what happened: the heap's state, where the log is,
/// and that closing other programs may help. The handler cannot know the
/// size that was asked for. The box is built on the stack. The process then
/// exits at once with status 3 (kOutOfMemoryExitStatus). A second entry,
/// from the report itself running out of memory, exits without reporting again.
[[noreturn]] void handle_out_of_memory() {
    static std::atomic_flag entered;
    if (entered.test_and_set(std::memory_order_relaxed))
        std::_Exit(kOutOfMemoryExitStatus);
    // The process ends whatever happens: a log that cannot be written still
    // leaves the box, and a box that cannot be shown the log.
    std::ignore = oa::platform::append_error_log(
        error_log_folder.c_str(), oa::platform::out_of_memory_message
    );
    const oa::platform::HeapStats heap = oa::platform::heap_stats();
    char box[768];
    const bool known_folder = !error_log_folder.empty();
    std::snprintf(
        box,
        sizeof box,
        "Open Annihilation ran out of memory while allocating memory for the game.\n"
        "The heap holds %" PRIu64 " live blocks, %" PRIu64 " live bytes, and peaked at %" PRIu64
        " bytes.\n"
        "ErrorLog.txt is %s%s.\n"
        "Closing other programs may help.\n",
        heap.live_blocks,
        heap.live_bytes,
        heap.peak_bytes,
        known_folder ? "in " : "",
        known_folder ? error_log_folder.c_str() : "beside the program"
    );
    std::ignore = oa::platform::append_error_log(error_log_folder.c_str(), box);
    // The box needs the pointer, which full screen keeps on the window.
    release_pointer(SDL_GetGrabbedWindow());
    std::ignore = SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Open Annihilation", box, nullptr);
    std::_Exit(kOutOfMemoryExitStatus);
}

/// Logs that the floating-point settings had changed and have been put back.
///
/// The settings decide how the simulation's arithmetic rounds, so the game
/// puts back any that changed while it ran (a graphics driver may change
/// them); this reports the first such change of the run.
///
/// @param found the settings found
/// @param saved the settings the game started with, now set again
void report_float_control_change(
    void*,
    const oa::base::float_precision::FloatControl& found,
    const oa::base::float_precision::FloatControl& saved
) {
    std::fprintf(
        stderr,
        "open-annihilation: the floating-point settings had changed and have been put back "
        "(found %" PRIx32 " %" PRIx32 " %" PRIx64 ", started with %" PRIx32 " %" PRIx32 " %" PRIx64
        ")\n",
        found.older_unit,
        found.vector_unit,
        found.arm_unit,
        saved.older_unit,
        saved.vector_unit,
        saved.arm_unit
    );
}

/// Refuses every render driver but SDL's software renderer, for
/// --render-fault create.
///
/// @param driver SDL's name for the render driver
/// @return true for every driver but software
bool refuse_all_but_software(void*, std::string_view driver) {
    return driver != oa::platform::render_probe::software_renderer;
}

/// Returns what --check-renderer-ladder forces of the renderer from the
/// start: with --render-fault create, every render driver but SDL's
/// software renderer refuses; otherwise nothing.
///
/// @param options the parsed command line
/// @return the faults; empty in a player's run
RenderFaultHooks start_faults(const Options& options) {
    RenderFaultHooks faults;
    if (options.check_renderer_ladder && options.render_fault &&
        options.render_fault->point == RenderFaultPoint::create)
        faults.refuse_driver = refuse_all_but_software;
    return faults;
}

/// Fills what the shell asks of the renderer of a game with a battle of its
/// own, and takes the command line's words for it out of those the game
/// checks. A run that draws no battle keeps the words, for the game to refuse.
///
/// @param[in,out] options the parsed command line
/// @param[out] choice the renderer asked for and the checks of it
/// @return true when the run draws with `choice`
bool battle_renderer_choice(Options& options, BattleRendererChoice& choice) {
    // The game reads the map's sun as the match starts, so the check's pack
    // is there first.
    std::string checked_map;
    if (sun_shadow_check_on() && options.user_folder &&
        oa::formats::graphics_pack::canonical_archive_name(options.terrain_map, checked_map))
        sun_shadow_write_pack(sun_shadow_pack_folder(*options.user_folder), checked_map);
    const bool chapter = options.match_ticks && !options.input_events.empty();
    const bool playing =
        !options.match_ticks && !options.check_live_renderer && !options.check_renderer_ladder;
    if ((!chapter && !playing && options.terrain_map.empty()) ||
        (options.match_ticks && options.snapshot.empty()))
        return false;
    const auto names_renderer = [](std::string_view word) {
        return word.starts_with("--renderer=") || word.starts_with("--hardware-acceleration=") ||
               word == "--hardware-acceleration" || word == "--no-hardware-acceleration";
    };
    choice.renderer = options.renderer;
    choice.named = std::ranges::any_of(options.command_words, names_renderer);
    choice.check_ladder = options.check_renderer_ladder;
    choice.fail_card = options.fail_full_3d_check;
    choice.force_capable = options.force_capable;
    choice.check_turned = options.check_live_renderer;
    std::erase_if(options.command_words, [&](std::string_view word) {
        return names_renderer(word) || word == "--check-renderer-ladder" ||
               word == "--fail-full-3d-check" || word == "--force-capable" ||
               word == "--check-live-renderer";
    });
    return true;
}

/// Returns where the start keeps the renderer records: beside the player's
/// own preferences file, or in memory for the run with a named
/// --preferences-file, or where the player's folder cannot be found.
///
/// @param options the parsed command line
/// @return the place
RecordsPlace records_place(const Options& options) {
    RecordsPlace place;
    place.engine_build = OA_ENGINE_BUILD;
    if (options.preferences_file)
        return place;
    try {
        place.folder = preference_file(std::nullopt).parent_path();
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: the renderer records are kept in memory for this run: "
                  << error.what() << '\n';
    }
    return place;
}

namespace {

/// The quiet frame drawn as soon as the renderer exists, until the setup or
/// the menu takes the window.
struct LaunchFrame {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    bool shown = false;
    bool released = false;
    GameWindow* game = nullptr;
};

LaunchFrame& launch_frame() {
    static LaunchFrame frame;
    return frame;
}

/// Clears the window to the quiet launch colour. The window's first frame is
/// recorded when the present succeeds. A long moment after this shows the
/// progress dialog instead of a bar on this frame. A window the part before
/// left open keeps its picture, the wait's or that part's last.
void draw_launch_frame() {
    LaunchFrame& shown = launch_frame();
    if (shown.renderer == nullptr || shown.released)
        return;
    if (shown.game != nullptr && shown.game->took_over()) {
        note_launch_frame();
        return;
    }
    if (!SDL_SetRenderDrawColor(shown.renderer, 0x1b, 0x1e, 0x19, 255) ||
        !SDL_RenderClear(shown.renderer))
        return;
    if (!SDL_RenderPresent(shown.renderer))
        return;
    note_launch_frame();
}

} // namespace

struct HostDisplay {
    GameWindow game;
    SDL_Window* window = nullptr;
    // The window's renderer, made by walking SDL's render drivers, and what
    // the probe found of it.
    RendererHost renderer_host{};
    bool active = false;
    /// start_video has run: SDL's video and sound are up, with or without
    /// the window.
    bool video_started = false;
    /// initialize has run: the window opens once, early for the Game files
    /// screen or where the game opens it.
    bool initialized = false;
    // The mode Alt+Enter last asked for while the intro movies play.
    FullScreenSwitch full_screen{};

    /// The open game window to borrow, or null when this display has none.
    [[nodiscard]] GameWindow* borrowed() noexcept { return game.is_open() ? &game : nullptr; }

    /// Starts SDL's video and sound without opening the window.
    ///
    /// Sets the hints SDL reads as its video starts, takes the game's sound
    /// for a capture first, starts the gamepads and the watch on files the
    /// system opens the game with. A launch file the system opens the game
    /// with arrives once the video has started, before any window opens. A
    /// build whose touch controls are on from the start sets their input
    /// hints before SDL starts (set_input_hints).
    ///
    /// Throws std::runtime_error when SDL's video fails. It runs at most once
    /// (video_started).
    ///
    /// @param options the parsed command line
    void start_video(const Options& options) {
        if (video_started)
            return;
        video_started = true;
        if (!SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1"))
            throw std::runtime_error("SDL mouse focus click-through hint was rejected");
        // Closing the window reaches the game as a close request, which a
        // running match answers with its surrender confirmation, rather than
        // as a quit SDL adds on its own.
        if (!SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0"))
            throw std::runtime_error("SDL last-window quit hint was rejected");
#ifdef SDL_PLATFORM_MACOS
        // In full screen the menu bar and the Dock stay hidden at the
        // screen's edges, whether Alt+Enter or the title bar's full-screen
        // button switched the window; an environment variable of the hint's
        // name keeps them reachable instead.
        std::ignore = SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_MENU_VISIBILITY, "0");
#endif
        // A capture takes the game's sound for itself before SDL starts it.
        if (!options.capture_video.empty())
            prepare_capture_audio(options.capture_video);
        // Touch controls on from the start read fingers and the pen with
        // their own hints from the first event; a desktop build keeps SDL's.
        if constexpr (kTouchFirst)
            set_input_hints();
        if (!SDL_Init(SDL_INIT_VIDEO))
            throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
        // Sound starts on its own: a system with no sound driver SDL can use,
        // such as a Windows 95 that lacks the sound library SDL loads, plays
        // silently rather than not at all.
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
            std::cerr << "warning: sound is not available: " << SDL_GetError() << '\n';
        active = true;
        // Gamepads reach the folder chooser and the Game files screen too.
        start_gamepad_subsystem();
        // A .oamod file opened in the game, now or later, reaches the inbox
        // whatever polls SDL's events at that moment.
        watch_opened_files();
    }

    /// Starts SDL's video and sound (start_video) when they are not up yet,
    /// and opens the window, at the size
    /// --resolution gives when it is given, else at the Screen size setting's
    /// (start_settings, FramePolicy::window_start), else at the default, held to
    /// the desktop in Steam's Game Mode (default_window_size), and logs the
    /// size it opened at (report_window_size); at the display's own pixel
    /// density only where decide_window_density allows it, with the
    /// renderer records read first (records_place,
    /// RendererHost::open_records), and its renderer
    /// (RendererHost::create), which it describes and logs with the tier its
    /// first frame is drawn in, from the flags and the Hardware acceleration
    /// setting read before the window opens (RendererHost::decide_start_tier).
    /// A window of a set screen size takes the display's mode of that size
    /// in full screen where full screen switches modes and the display has
    /// one, and is otherwise drawn at the size and scaled to the screen
    /// there (take_screen_size, FullScreenSwitch::screen_width); a set size
    /// the display does not offer opens as Desktop for this run
    /// (shown_screen_size). A place remembered from the last run
    /// (open-annihilation.window-place) opens directly: full screen on that
    /// display, or the window at its size and place, fitted onto the main
    /// display when the old one is gone. A first start is unchanged. -d and
    /// --resolution win for this run and are not remembered. The
    /// platform's window_ready hook, when there is one, is told once the
    /// window and its renderer are made.
    ///
    /// Throws std::runtime_error when SDL, the window or the renderer fails.
    /// It runs at most once (initialized).
    ///
    /// @param options the parsed command line
    void initialize(const Options& options) {
        const uint32_t probe_began = oa::platform::tick_ms();
        initialized = true;
        start_video(options);
        // The settings the window and its renderer start with, read before
        // either exists.
        const auto desktop = desktop_size(options);
        const auto start = start_settings(options, desktop);
        // The graphics card the window's renderer and the graphics devices
        // ask for, which a change applies to from the next start.
        ask_for_graphics_card(start.graphics_card, !options.preferences_file.has_value());
        // With no size named, Steam's Game Mode holds the window to the
        // desktop, the most of it gamescope's pointer reaches.
        const bool steam_game_mode = oa::platform::running_in_steam_game_mode();
        // How the window opens, by the frame policy both games share: a
        // stored size the display does not offer shows the desktop's for
        // this run, and --resolution names the size of its run alone.
        FrameStartInputs frame_start;
        try {
            frame_start.preferences = preference_file(options.preferences_file);
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: the window's place is not kept: " << error.what()
                      << '\n';
        }
        frame_start.stored = start.screen_size;
        frame_start.fallback = default_window_size(desktop, steam_game_mode);
        if (options.window_resolution)
            frame_start.resolution = {options.match_width, options.match_height};
        // -df is full screen for this run, and -d a window; neither is remembered.
        frame_start.command_line = options.launch.display_option == 0 ? PlaceOverride::none
                                   : options.start_full_screen        ? PlaceOverride::full_screen
                                                                      : PlaceOverride::window;
        frame_start.start_full_screen = options.start_full_screen;
        WindowStartRequest request_window;
        const WindowStart opening = totala_frame_policy.window_start(
            frame_start, display_report(options, SDL_GetPrimaryDisplay()), request_window
        );
        // The renderer records, read before the window opens so that their
        // native-density key reaches the window's density, and kept for the
        // walk of the render drivers.
        const RecordsPlace place = records_place(options);
        renderer_host.open_records(place);
        // The window's pixel density is fixed once it opens: the display's
        // own only where the rule allows it (decide_window_density).
        DensityRequest density;
        density.flag = options.hardware_acceleration;
        density.platform_native = options.native_density_windows;
        density.asked = options.native_density;
        density.chosen = start.native_density;
        density.setting = start.hardware_acceleration;
        density.unattended = options.unattended;
        density.capture = !options.capture_video.empty();
        // The driver the native-density record names under this engine's
        // version, which holds from one build of it to the next. The game
        // writes no scale-level key, so no rung is remembered for it.
        if (const auto driver = renderer_state::native_density_driver(
                renderer_host.records().records(), OA_ENGINE_VERSION
            ))
            density.record_driver = std::string(*driver);
        const bool native_density = decide_window_density(density).native;
        oa::platform::screen_reader::Preference reader_mode =
            oa::platform::screen_reader::Preference::automatic;
        try {
            const auto stored =
                oa::platform::preferences::load(preference_file(options.preferences_file));
            static const std::string reader_key{oa::platform::screen_reader::preference_key};
            const auto reader = stored.find(reader_key);
            if (reader != stored.end())
                reader_mode = oa::platform::screen_reader::preference_of(reader->second);
        } catch (const std::exception&) {
            // An unreadable file reads as automatic, as an absent key does.
        }
        const bool hide_until_attached = screen_reader_hides_window(reader_mode);
        const bool command_line = options.launch.display_option != 0 || options.window_resolution;
        OpenRequest open;
        open.flags = screen_reader_window_flags(
            game_window_flags(opening.full_screen, native_density), hide_until_attached
        );
        open.reader = reader_mode;
        open.set_icon = true;
        PlaceBinding binding;
        binding.preferences = request_window.preferences;
        binding.remember = !options.unattended && !command_line;
        binding.first = FirstPlace::saved;
        binding.request = request_window;
        binding.full_screen = &full_screen;
        binding.desktop = desktop;
        binding.steam_game_mode = steam_game_mode;
        open.place = binding;
        open.host = &renderer_host;
        open.host_faults = start_faults(options);
        game.open("Open Annihilation", opening, open);
        window = game.window();
        TierRequest request;
        request.flag = options.hardware_acceleration;
        request.force_capable = options.force_capable;
        request.players_own_profile = !options.preferences_file.has_value();
        request.setting = start.hardware_acceleration;
        request.renderer = oa::app::renderer_asked(options, start.renderer);
        renderer_host.decide_start_tier(request);
        // Where the drivers were asked for a card, a window drawn on another
        // is said once, with the start's other graphics lines.
        log_window_card(stats_adapter_name(renderer_host.facts()));
        // The platform finishes the window once it shows the renderer's
        // view; the desktop has no such hook.
        if (const PlatformHooks& hooks = platform_hooks(); hooks.window_ready != nullptr)
            hooks.window_ready(hooks.context, window);
        // Something is on screen as soon as the renderer exists. The setup or
        // the menu replaces this frame; start-up work after here can run
        // with the window already up.
        launch_frame() = {window, renderer_host.renderer(), false, false, &game};
        draw_launch_frame();
        oa::platform::log_files::note_timing_span("display and renderer probe", probe_began);
    }

    /// Ends the run's renderer records cleanly, deleting the sentinel, and
    /// closes the window and SDL. It runs at every exit through main, the
    /// fatal error's among them, as the error unwinds.
    ~HostDisplay() {
        launch_frame() = {};
        // The window is there even when its renderer could not be made.
        remember_open_window(game.window());
        set_window_place_watcher(nullptr);
        release_pointer(game.window());
        game.show_next_wait();
        renderer_host.finish_records();
        renderer_host.close();
        // Drop the screen-reader adapter before the window goes, so a
        // subclassed window is not destroyed underneath it.
        game.detach_reader();
        game.close();
        window = nullptr;
        // A sound stopped as the game ends fades out and closes its device
        // before SDL shuts down, including in a headless run with dummy audio.
        oa::audio::settle_sound_output();
        if (active) {
            stop_watching_opened_files();
            quit_sdl();
        }
    }
};

/// Plays the movies the game starts with, the logo then the intro, unless a
/// switch skips them.
///
/// @param options the parsed command line, with the mod profile played
/// @param host the window the movies show in; null for a headless run
void play_intro(const Options& options, HostDisplay* host) {
    const uint32_t intro_began = oa::platform::tick_ms();
    if (host == nullptr) {
        play_intro_movies(options, nullptr, nullptr, nullptr, nullptr);
        oa::platform::log_files::note_timing_span("intro", intro_began);
        return;
    }
    // Alt+Enter switches full screen during the movies as it does in the game.
    play_intro_movies(
        options,
        host->window,
        host->renderer_host.renderer(),
        &host->renderer_host,
        &host->full_screen
    );
    oa::platform::log_files::note_timing_span("intro", intro_began);
}

/// Writes each game file and listing a run looks up to a file, one a line,
/// and, for a path a mutator serves or hides, which mutator, from whichever
/// thread looks it up (--trace-lookups).
class LookupLog {
  public:

    /// Opens the log.
    ///
    /// @param file the log file, replaced
    explicit LookupLog(const fs::path& file) : out_(file, std::ios::binary | std::ios::trunc) {
        if (!out_)
            throw std::runtime_error("cannot write the lookup log " + path_to_utf8(file));
    }

    /// The observer that writes to this log.
    ///
    /// @return the observer
    oa::LookupObserver observer() {
        oa::LookupObserver watch{this, nullptr, nullptr};
        watch.looked_up = [](void* context, std::string_view name) {
            auto& self = *static_cast<LookupLog*>(context);
            const oa::base::threads::LockGuard guard(self.lock_);
            self.out_ << name << '\n';
        };
        watch.mutator_layer_used =
            [](void* context, std::string_view path, std::string_view owner, bool hidden) {
                auto& self = *static_cast<LookupLog*>(context);
                const oa::base::threads::LockGuard guard(self.lock_);
                self.out_ << path << '\t';
                if (hidden)
                    self.out_ << "hidden by mutator ";
                else
                    self.out_ << "mutator ";
                self.out_ << owner << '\n';
            };
        return watch;
    }

  private:

    oa::base::threads::Mutex lock_;
    std::ofstream out_;
};

/// What the start needs where the platform brings game files in: the
/// import's folders, the backups setting, what the start's recovery found
/// and whether the Game files screen may open.
struct GameFilesStart {
    /// The platform's hooks are installed, and the game folder and the data
    /// folder are known: what an import left is taken up at the start and
    /// the backups setting is applied after resolution.
    bool installed{};
    /// The screen may be offered as well: the player did not ask for the
    /// notice instead (--no-game-files-screen).
    bool offered{};
    game_files::ImportPaths paths{};            ///< the game folder, staging and state
    oa::platform::preferences::Values values{}; ///< the preferences, for the backups and the mod
    bool backed_up{};                           ///< the game files are kept in device backups
    game_files::RecoveryResult recovery{};      ///< what the start's recovery found
};

/// Prepares the start where the platform brings game files in: the
/// import's folders, the backups setting from the preferences, and the
/// recovery of an import a stop or a change for this start left (renames
/// only), with or without the screen (--no-game-files-screen). Without the
/// hooks nothing is done.
///
/// @param options the parsed command line
/// @return what the start needs; nothing installed without the hooks
GameFilesStart start_game_files(const Options& options) {
    GameFilesStart start;
    const GameFilesHooks& hooks = game_files_hooks();
    if (!game_files_import_offered(hooks))
        return start;
    std::string game_folder;
    if (!hooks.game_folder(hooks.context, &game_folder) || game_folder.empty())
        return start;
    fs::path data_folder;
    if (options.data_dir) {
        data_folder = *options.data_dir;
    } else {
        try {
            data_folder = oa::platform::preferences::data_directory();
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: the game files cannot be brought in: " << error.what()
                      << '\n';
            return start;
        }
    }
    start.installed = true;
    start.offered = !options.no_game_files_screen;
    start.paths = game_files::import_paths(path_from_utf8(game_folder), data_folder);
    // An unattended run reads only a preferences file it was given.
    if (!options.unattended || options.preferences_file)
        start.values = oa::platform::preferences::load(preference_file(options.preferences_file));
    start.backed_up =
        oa::ui::engine_settings::read_settings(start.values, {}, false).game_files_backed_up;
    start.recovery = game_files::recover_import(hooks, start.paths, start.backed_up);
    return start;
}

/// The game's display and command line, as the folder chooser's hooks reach them.
struct ChooserDisplay {
    HostDisplay* display{};   ///< the game's display, opened on first use
    const Options* options{}; ///< the parsed command line the display opens with
};

/// Returns the folder chooser's hooks over the game's display: the window opens on first use
/// (HostDisplay::initialize), and one that cannot open is reported and gives no window.
///
/// @param chooser the display and command line; outlives the hooks
/// @return the hooks
FolderChooserDisplayHooks display_hooks(ChooserDisplay& chooser) {
    FolderChooserDisplayHooks hooks;
    hooks.context = &chooser;
    hooks.window = [](void* context) -> SDL_Window* {
        auto& place = *static_cast<ChooserDisplay*>(context);
        if (!place.display->initialized) {
            try {
                place.display->initialize(*place.options);
            } catch (const std::exception& error) {
                std::cerr << "open-annihilation: the window cannot open: " << error.what() << '\n';
                return nullptr;
            }
        }
        return place.display->window;
    };
    hooks.renderer = [](void* context) -> SDL_Renderer* {
        return static_cast<ChooserDisplay*>(context)->display->renderer_host.renderer();
    };
    hooks.host = [](void* context) -> RendererHost* {
        return &static_cast<ChooserDisplay*>(context)->display->renderer_host;
    };
    return hooks;
}

[[nodiscard]] std::optional<GameDirectory> compose_from_options(const Options& options);

/// The player's folder, or empty when it cannot be resolved.
///
/// @param options the parsed command line
/// @return the folder
[[nodiscard]] fs::path resolved_user_folder(const Options& options) {
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code error;
        const oa::platform::preferences::Values values =
            fs::exists(preferences, error) ? oa::platform::preferences::load(preferences)
                                           : oa::platform::preferences::Values{};
        std::string note;
        return own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
    } catch (const std::exception&) {
        return {};
    }
}

/// Frames drawn while the iCloud check holds an archive read.
std::atomic<int>& icloud_wait_draws() {
    static std::atomic<int> draws{0};
    return draws;
}

/// Marks the check's archive as not on this computer. Every other file is
/// asked of the system.
bool icloud_wait_residence(const fs::path& path, oa::platform::FileResidence& residence, void*) {
    std::error_code error;
    if (!fs::is_regular_file(path, error) || error)
        return false;
    residence.dataless = path_to_utf8(path.filename()) == oa::platform::game_in_play().marker_file;
    return true;
}

/// Holds the archive read until the window has drawn twice more, and fails
/// when those frames never come. A read on the drawing thread cannot draw.
void hold_icloud_archive_read(const fs::path&, void*) {
    const int began = icloud_wait_draws().load(std::memory_order_acquire);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (icloud_wait_draws().load(std::memory_order_acquire) < began + 2) {
        if (std::chrono::steady_clock::now() > deadline)
            throw std::runtime_error("icloud wait: the window froze while an archive was read");
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

/// Asks macOS to fetch the player's folders, including Games and Expansions,
/// without waiting. The music folder is asked for when music starts.
void start_player_evicted_fetch(const Options& options) {
    const fs::path user = resolved_user_folder(options);
    if (user.empty())
        return;
    std::vector<fs::path> roots;
    for (const std::string_view name :
         {std::string_view{"Mods"},
          std::string_view{"Maps"},
          std::string_view{"Languages"},
          std::string_view{"Mutators"},
          oa::app::managed_games_folder,
          std::string_view{"Expansions"}})
        roots.push_back(user / std::string(name));
    oa::platform::start_startup_evicted_fetch(std::move(roots));
}

/// Plants one evicted archive and holds its read for the iCloud check.
void arm_icloud_wait(const Options& options) {
    plant_icloud_wait_copy(resolved_user_folder(options));
    icloud_wait_draws().store(0, std::memory_order_release);
    set_archive_residence_probe(icloud_wait_residence, nullptr);
    set_evicted_archive_hold(hold_icloud_archive_read, nullptr);
}

/// Runs the Game files screen until the game folder resolves: the window
/// opens first, once, and stays for the game. Each PLAY resolves the folder
/// again; a refused folder opens the screen again with the reason.
///
/// @param options the parsed command line
/// @param display the game's display, initialised here when it is not yet
/// @param start the import's folders, the preferences and the recovery
/// @param[in,out] needed why there is no folder; resolution fills it again
/// @param[out] game_directory the folder, once it resolves
/// @return true to go on with the start; false when the screen was closed
bool run_game_files_until_resolved(
    const Options& options,
    HostDisplay& display,
    GameFilesStart& start,
    GameFilesNeeded& needed,
    std::optional<GameDirectory>& game_directory
) {
    while (!game_directory && needed.needed && !needed.chooser) {
        if (!display.initialized)
            display.initialize(options);
        GameFilesScreenRequest request;
        request.window = display.window;
        request.renderer = display.renderer_host.renderer();
        request.host = &display.renderer_host;
        request.entry = GameFilesEntry::first_run;
        request.paths = start.paths;
        request.recovery = start.recovery;
        request.needed = needed;
        request.mod.folder = chosen_mod_directory(options.mod_dir, options.base_game, start.values);
        request.mod.profile_file = options.mod_file;
        request.mod.accept_unimplemented_hacks = options.accept_unimplemented_hacks;
        request.mod.preferences = &start.values;
        request.version = std::string("v") + OA_ENGINE_VERSION;
        request.preferences_file = options.preferences_file;
        request.user_folder = options.user_folder;
        request.players_own_profile = !options.preferences_file.has_value();
        if constexpr (self_checks_built)
            if (options.check_game_files)
                request.check = game_files_check_hooks(options);
        if (run_game_files_screen(request) == GameFilesEnd::quit)
            return false;
        // The continue banner shows once.
        start.recovery = {};
        // An import that finished wrote the managed folders and removed the
        // staged game, so the start plays that copy. The check keeps the
        // staged folder and resolves it as before.
        if (!options.check_game_files) {
            const fs::path user = resolved_user_folder(options);
            if (!user.empty() && managed_base_present(user, oa::data::content_bundles::bundles())) {
                if (std::optional<GameDirectory> managed = compose_from_options(options)) {
                    game_directory = std::move(*managed);
                    needed = {};
                }
            }
        }
        if (!game_directory)
            game_directory = find_game_directory(options, &needed);
        if (!game_directory && !options.check_game_files) {
            const fs::path user = resolved_user_folder(options);
            if (!user.empty() && managed_base_present(user, oa::data::content_bundles::bundles())) {
                needed.needed = false;
                std::cerr << "open-annihilation: the managed copy could not be mounted\n";
            }
        }
    }
    return true;
}

/// The status run_once returns when SWITCH on the settings' Switch Mod
/// question ended the run: main() starts the game afresh for the mod stored.
constexpr int kSoftRestartStatus = -1;

/// What a run a switch of the mod in the Library ended leaves for the next.
struct RestartCarry {
    /// The Library it showed, to open again; null for none.
    std::shared_ptr<const Runtime::LibraryReturn> library{};
    /// What the progress dialog says while the switch applies; empty for none.
    std::string line{};
};

/// The switches --check-mod-switch makes: four rounds of the mods it takes
/// turns with.
constexpr uint32_t kModSwitches = 13;

/// The mods --check-mod-switch takes turns with: No Mod and two test profiles.
constexpr std::size_t kModSwitchTurns = 3;

/// The growth of the host heap's bytes in use --check-mod-switch allows
/// between two runs that play the same mod, in bytes. Runs that play the
/// same mod hold the same blocks, to within the length of a few strings
/// and what the allocator's own bookkeeping varies by from one machine to
/// the next (up to 100 KiB on the regression Mac), so a leak of 22 KiB or
/// more a switch exceeds it over at least six switches between the runs
/// compared.
constexpr uint64_t kModSwitchHeapNoise = uint64_t{128} * 1024;

/// What the host heap holds as each run of --check-mod-switch starts on the
/// main menu, and the verdict on them.
class ModSwitchMemory {
  public:

    /// Paints the progress dialog off the screen before the first run is
    /// sampled. Its canvas and font stack are released when this returns;
    /// its decoded app icon stays in memory. Painting ahead keeps that first
    /// decode out of later rounds if a slow start first shows the dialog
    /// then. The change in the heap's use is logged.
    ///
    /// @param window the game's window
    /// @param renderer its renderer
    void warm_progress_dialog(SDL_Window* window, SDL_Renderer* renderer) {
        oa::platform::HostHeapUse before{};
        const bool known = oa::platform::sample_host_heap_use(&before);
        if (!oa::app::warm_progress_dialog(window, renderer)) {
            std::cout << "mod switch check: the progress dialog could not be painted ahead\n";
            return;
        }
        oa::platform::HostHeapUse after{};
        if (known && oa::platform::sample_host_heap_use(&after) && after.bytes >= before.bytes)
            std::cout << "mod switch check: the progress dialog, painted before the first run, "
                         "keeps "
                      << (after.bytes - before.bytes) / 1024 << " KiB\n";
        else
            std::cout << "mod switch check: the progress dialog was painted before the first run\n";
    }

    /// Notes the host heap's use after the runtime has built its main menu,
    /// before its event loop and mod-switch check, with the working set beside it.
    ///
    /// @param run the soft restarts before it
    void sample(uint32_t run) {
        oa::platform::HostHeapUse heap{};
        if (!oa::platform::sample_host_heap_use(&heap))
            heap_known_ = false;
        oa::platform::MemorySample sample{};
        if (!oa::platform::sample_process_memory(nullptr, &sample))
            sample.working_set = 0;
        if (samples_.size() <= run)
            samples_.resize(std::size_t{run} + 1);
        samples_[run] = heap.bytes;
        std::cout << "mod switch check: run " << run << ", heap in use " << heap.bytes / 1024
                  << " KiB in " << heap.blocks << " blocks, working set "
                  << sample.working_set / 1024 << " KiB\n";
    }

    /// Compares each run of the last round of switches with the run of the
    /// second round that played the same mod, six or nine switches earlier.
    /// None may hold more than kModSwitchHeapNoise more on the host heap, as a run
    /// would that kept what an earlier run allocated. The first start is
    /// left out: it holds blocks of its own, which the first switch frees.
    /// So is the first round after it: on some machines the allocator is
    /// still warming up there, and a run of that round holds up to 100 KiB
    /// less than every later run of the same mod. The working set is not
    /// compared, since it counts the free memory the allocator keeps, which
    /// grows over the switches by an amount that changes from one start of
    /// the check to the next.
    ///
    /// @return 0 when the heap's use stayed level, or the system does not
    ///     report it; 1 when it grew, or not every switch was made
    [[nodiscard]] int verdict() const {
        if (samples_.size() != std::size_t{kModSwitches} + 1) {
            std::cout << "mod switch check: FAILED, " << samples_.size() << " runs instead of "
                      << kModSwitches + 1 << '\n';
            return 1;
        }
        if (!heap_known_) {
            std::cout << "mod switch check: the system reports no heap in use\n";
            return 0;
        }
        uint64_t worst = 0;
        for (std::size_t run = samples_.size() - kModSwitchTurns; run < samples_.size(); ++run) {
            const uint64_t settled = samples_[1 + kModSwitchTurns + (run - 1) % kModSwitchTurns];
            worst = std::max(worst, samples_[run] > settled ? samples_[run] - settled : 0);
        }
        std::cout << "mod switch check: " << kModSwitches
                  << " switches; the last round holds at most " << worst / 1024
                  << " KiB more on the heap than the second round after the first start\n";
        if (worst > kModSwitchHeapNoise) {
            std::cout << "mod switch check: FAILED, the heap's use grows with the switches\n";
            return 1;
        }
        std::cout << "mod switch check: passed\n";
        return 0;
    }

  private:

    std::vector<uint64_t> samples_; ///< heap bytes in use, one for each run, from the first
    bool heap_known_{true};         ///< every run's sample reported the heap's use
};

/// Returns a run's exit status: under --check-game-files, the Game files
/// check's verdict on it.
///
/// @param options the parsed command line
/// @param status the run's status so far
/// @return the status the process ends with
int game_files_status([[maybe_unused]] const Options& options, int status) {
    if constexpr (self_checks_built)
        if (options.check_game_files)
            return finish_files_check(options, status, finish_game_files_check);
    return status;
}

void publish_managed_copy(
    const Options& options, const fs::path& installation, bool game_dir_named
);

/// Whether a question on this display would have nobody to answer it.
bool unattended_display() {
    const char* ci = SDL_getenv("CI");
    const char* video = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    return unattended_environment(
        ci == nullptr ? std::string_view{} : std::string_view{ci},
        video == nullptr ? std::string_view{} : std::string_view{video}
    );
}

/// Reports whether this start mounts the player's copy.
///
/// `--game-dir` and `--archive` keep today's folder. A scripted run that
/// names neither `--user-folder` nor `--preferences-file` does too, so it
/// never plays the copy in the player's own folder. Every other start does.
///
/// @param options the parsed command line
/// @return true when the copy is mounted
[[nodiscard]] bool mount_managed_copy(const Options& options) {
    if (!options.game_dir.empty() || !options.archives.empty())
        return false;
    if (options.user_folder || options.preferences_file)
        return true;
    const bool scripted = options.unattended || options.headless_check || unattended_display();
    return !scripted;
}

/// Mounts the player's copy of the chosen base game and expansions.
///
/// The preferences are read again on every call, so the soft restart a mod
/// switch uses picks up a choice saved since the previous start. A problem
/// finding the player's folder leaves the start to the game folder, unless
/// `--content` named the bundles.
///
/// @param options the parsed command line
/// @return the composed folders, or nullopt when no copy is recorded
[[nodiscard]] std::optional<GameDirectory> compose_from_options(const Options& options) {
    oa::platform::preferences::Values values;
    fs::path user;
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code failure;
        if (fs::exists(preferences, failure) && !failure)
            values = oa::platform::preferences::load(preferences);
        std::string note;
        user = own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
    } catch (const std::exception&) {
        if (!options.content.empty())
            throw;
        return std::nullopt;
    }
    ManagedMount request{};
    request.user_folder = std::move(user);
    request.content = options.content;
    request.mod_dir = options.mod_dir;
    request.base_game = options.base_game;
    request.mod_file = options.mod_file;
    request.accept_unimplemented_hacks = options.accept_unimplemented_hacks;
    return compose_managed_content(request, values);
}

/// Stops a start that has no game to play once the setup is done, and says why.
///
/// Such a start plays the player's copy, so the message says what is wrong
/// with it (managed_copy_problem), or that the player's folder could not be
/// found. main() writes it to the log and shows it. --check-game-files ends
/// with its own verdict instead.
///
/// @param options the parsed command line
/// @return the status --check-game-files ends with
/// @throws std::runtime_error with the message, for every other start
int stop_without_copy(const Options& options) {
    if constexpr (self_checks_built)
        if (options.check_game_files)
            return finish_game_files_check(options, 1);
    oa::platform::preferences::Values values;
    fs::path user;
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code failure;
        if (fs::exists(preferences, failure) && !failure)
            values = oa::platform::preferences::load(preferences);
        std::string note;
        user = own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
    } catch (const std::exception& failure) {
        throw std::runtime_error(
            std::string(
                "Open Annihilation could not find its own folder, where it keeps its "
                "copy of the game: "
            ) +
            failure.what()
        );
    }
    ManagedMount request{};
    request.user_folder = std::move(user);
    request.content = options.content;
    throw std::runtime_error(managed_copy_problem(request, values));
}

/// Compares two names without regard to ASCII case.
///
/// @param left one name
/// @param right the other
/// @return true when every letter matches
bool same_ascii(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t at = 0; at < left.size(); ++at) {
        const auto fold = [](unsigned char character) noexcept {
            return character >= 'A' && character <= 'Z'
                       ? static_cast<unsigned char>(character - 'A' + 'a')
                       : character;
        };
        if (fold(static_cast<unsigned char>(left[at])) !=
            fold(static_cast<unsigned char>(right[at])))
            return false;
    }
    return true;
}

/// Returns the largest whole number written in a player-count list.
///
/// @param text the OTA numplayers text, such as "2, 4"
/// @return the largest number, or 0 when there is none
int32_t largest_count(std::string_view text) noexcept {
    int32_t best = 0;
    int32_t current = 0;
    bool digits = false;
    for (const char character : text) {
        if (character >= '0' && character <= '9') {
            digits = true;
            const int32_t digit = character - '0';
            if (current > (std::numeric_limits<int32_t>::max() - digit) / 10)
                current = std::numeric_limits<int32_t>::max();
            else
                current = current * 10 + digit;
        } else if (digits) {
            if (current > best)
                best = current;
            current = 0;
            digits = false;
        }
    }
    if (digits && current > best)
        best = current;
    return best;
}

/// Returns how many players a parsed map is for.
///
/// The permitted counts win. Without them, the largest Network schema's
/// start positions do.
///
/// @param metadata the map's OTA
/// @return the count, or 0 when the file names none
int32_t map_players(const oa::formats::ota::MapMetadata& metadata) noexcept {
    const int32_t listed = largest_count(metadata.permitted_player_counts);
    if (listed > 0)
        return listed;
    int32_t best = 0;
    for (const oa::formats::ota::Schema& schema : metadata.schemas) {
        bool network = false;
        for (const std::string_view type : oa::formats::ota::multiplayer_schema_types)
            if (same_ascii(schema.type, type))
                network = true;
        if (!network)
            continue;
        const auto count = static_cast<int32_t>(schema.start_positions.size());
        if (count > best)
            best = count;
    }
    return best;
}

/// One map a launch or the content list can name.
struct CatalogueMap {
    std::string key{};
    std::string shown{};
    std::string stem{};
    int32_t players = 0;
    std::string size{};
};

/// One mod or expansion the content list names.
struct CatalogueNamed {
    std::string id{};
    std::string name{};
    /// A mod's folder, absolute, in UTF-8; empty for an expansion.
    std::string folder{};
};

/// Returns a folder as the content list names it: absolute, in UTF-8.
///
/// @param folder the folder
/// @return its path; as given when it cannot be made absolute
std::string listed_folder(const fs::path& folder) {
    std::error_code error;
    const fs::path absolute = fs::absolute(folder, error);
    return path_to_utf8((error ? folder : absolute).lexically_normal());
}

/// Returns the player's own folder, or nothing when it cannot be chosen.
///
/// @param options the run
/// @return the folder
std::optional<fs::path> launch_user_folder(const Options& options) {
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code failure;
        oa::platform::preferences::Values values;
        if (fs::exists(preferences, failure) && !failure)
            values = oa::platform::preferences::load(preferences);
        std::string note;
        return own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

/// Turns "has not copied <id>" into a launch refusal that names the field.
///
/// @param message the message the managed copy reported
/// @return the refusal line
std::string missing_copy_line(std::string_view message) {
    const auto& net = netgame_context().options;
    constexpr std::string_view marker = "Open Annihilation has not copied ";
    const auto at = message.find(marker);
    std::string id;
    if (at != std::string_view::npos) {
        auto rest = message.substr(at + marker.size());
        if (!rest.empty() && rest.back() == '.')
            rest.remove_suffix(1);
        id = std::string(rest);
    }
    const std::string prefix = net.launch_source + ": ";
    if (!id.empty() && id == net.launch_content.base_game)
        return prefix + "content.base-game: \"" + id + "\" is not an installed base game";
    if (!id.empty())
        return prefix + "content.expansions: \"" + id + "\" is not an installed expansion";
    return prefix + "content.base-game: " + std::string(message);
}

/// Mounts the managed copy, and names a missing bundle as a launch refusal.
///
/// @param options the run
/// @return the composed folders, or nullopt when no copy is recorded
std::optional<GameDirectory> compose_for_run(const Options& options) {
    try {
        return compose_from_options(options);
    } catch (const netgame::LaunchRefusal&) {
        throw;
    } catch (const std::runtime_error& error) {
        if (netgame_context().options.launch_content_applied)
            throw netgame::LaunchRefusal(missing_copy_line(error.what()));
        throw;
    }
}

/// Resolves content.mod to a folder or a profile file before the game mounts.
///
/// A path that is already there is used as it is. An id is matched to a mod
/// in the player's Mods folder, and, when --game-dir was named, to one in
/// that game folder. A missing mod is refused before a window opens.
///
/// @param[in,out] options the run; mod_file or mod_dir is set when one matches
void resolve_launch_mod(Options& options) {
    auto& net = netgame_context().options;
    if (!net.launch_mod_pending)
        return;
    const std::string named = net.launch_content.mod;
    const fs::path as_path = path_from_utf8(named);
    std::error_code failure;
    if (fs::exists(as_path, failure) && !failure) {
        if (fs::is_regular_file(as_path, failure) && !failure)
            options.mod_file = as_path;
        else if (fs::is_directory(as_path, failure) && !failure)
            options.mod_dir = as_path;
        else
            throw netgame::LaunchRefusal(
                net.launch_source + ": content.mod: \"" + named + "\" is not an installed mod"
            );
        net.launch_mod_pending = false;
        return;
    }
    std::vector<fs::path> folders;
    if (const std::optional<fs::path> user = launch_user_folder(options)) {
        try {
            const std::vector<fs::path> mods =
                list_mods_in(*user / std::string(user_mods_folder_name));
            folders.insert(folders.end(), mods.begin(), mods.end());
        } catch (const std::exception&) {
        }
    }
    if (options.game_dir_named) {
        try {
            const std::vector<fs::path> mods = list_mod_folders(options.game_dir);
            folders.insert(folders.end(), mods.begin(), mods.end());
        } catch (const std::exception&) {
        }
    }
    std::optional<fs::path> by_id;
    std::optional<fs::path> by_filename;
    for (const fs::path& folder : folders) {
        const ModSummary summary = read_mod_summary(folder);
        const std::string filename = path_to_utf8(folder.filename());
        if (!summary.id.empty() && summary.id == named && !by_id)
            by_id = folder;
        if (filename == named && !by_filename)
            by_filename = folder;
    }
    const std::optional<fs::path> found = by_id ? by_id : by_filename;
    if (!found)
        throw netgame::LaunchRefusal(
            net.launch_source + ": content.mod: \"" + named + "\" is not an installed mod"
        );
    options.mod_dir = *found;
    net.launch_mod_pending = false;
}

/// Refuses a --game-dir launch whose named bundles are not in that folder.
///
/// A start without --game-dir is checked when the managed copy is mounted.
///
/// @param options the run, with game_dir filled
void require_installed_copies(const Options& options) {
    const auto& net = netgame_context().options;
    if (!net.launch_content_applied || !options.game_dir_named)
        return;
    const std::vector<std::string> copied = copied_content_bundles(options.game_dir);
    const auto missing = [&copied](const std::string& id) {
        return std::find(copied.begin(), copied.end(), id) == copied.end();
    };
    const std::string prefix = net.launch_source + ": ";
    if (!net.launch_content.base_game.empty() && missing(net.launch_content.base_game))
        throw netgame::LaunchRefusal(
            prefix + "content.base-game: \"" + net.launch_content.base_game +
            "\" is not an installed base game"
        );
    for (const std::string& id : net.launch_content.expansions)
        if (missing(id))
            throw netgame::LaunchRefusal(
                prefix + "content.expansions: \"" + id + "\" is not an installed expansion"
            );
}

/// Reads the installed maps, mods and expansions.
///
/// @param options the run
/// @param directory the game folder
/// @param[out] maps the maps, sorted by key
/// @param[out] mods the mods, sorted by id
/// @param[out] expansions the installed expansions, sorted by id
void read_installed_content(
    const Options& options,
    const GameDirectory& directory,
    std::vector<CatalogueMap>& maps,
    std::vector<CatalogueNamed>& mods,
    std::vector<CatalogueNamed>& expansions
) {
    std::vector<fs::path> archives = options.archives;
    if (archives.empty())
        archives = directory.archives;
    if (!archives.empty()) {
        oa::AssetStore assets(options.game_folders);
        for (const fs::path& candidate : archives) {
            const fs::path archive =
                candidate.is_absolute() ? candidate : options.game_dir / candidate;
            assets.mount(archive);
        }

        struct ListedNames {
            oa::data::campaign::MapList list{};
            char* names = nullptr;

            ~ListedNames() {
                std::free(names);
                oa::data::campaign::map_clear_list_cache(list, nullptr);
            }
        } listed;

        auto files = oa::data::campaign::campaign_asset_files(assets);
        files.translate = nullptr;
        const int32_t count = oa::data::campaign::map_build_multiplayer_list(
            listed.list, files, {}, &listed.names, false, false
        );
        const char* name = listed.names;
        for (int32_t index = 0; name != nullptr && index < count;
             ++index, name += std::strlen(name) + 1) {
            CatalogueMap row;
            row.key = name;
            row.stem = name;
            row.shown = name;
            try {
                const auto bytes = assets.read(std::string("maps/") + row.key + ".ota").bytes;
                const auto parsed = oa::formats::ota::parse(
                    std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
                );
                if (parsed.ok() && parsed.metadata) {
                    if (!parsed.metadata->mission_name.empty())
                        row.shown = parsed.metadata->mission_name;
                    row.size = parsed.metadata->map_size;
                    row.players = map_players(*parsed.metadata);
                }
            } catch (const std::exception&) {
            }
            maps.push_back(std::move(row));
        }
    }
    if (const std::optional<fs::path> user = launch_user_folder(options)) {
        try {
            MapPacks packs(*user / "Maps");
            for (const PackMap& map : packs.maps()) {
                CatalogueMap row;
                row.key = map.name;
                row.stem = map.stem;
                row.shown = map.title.empty() ? map.name : map.title;
                row.players = map.players;
                row.size = map.size;
                maps.push_back(std::move(row));
            }
        } catch (const std::exception&) {
        }
        try {
            const std::vector<fs::path> folders =
                list_mods_in(*user / std::string(user_mods_folder_name));
            for (const fs::path& folder : folders) {
                const ModSummary summary = read_mod_summary(folder);
                CatalogueNamed row;
                row.id = summary.id.empty() ? path_to_utf8(folder.filename()) : summary.id;
                row.name = summary.title.empty() ? row.id : summary.title;
                row.folder = listed_folder(folder);
                mods.push_back(std::move(row));
            }
        } catch (const std::exception&) {
        }
    }
    try {
        const std::vector<fs::path> folders = list_mod_folders(options.game_dir);
        for (const fs::path& folder : folders) {
            const ModSummary summary = read_mod_summary(folder);
            CatalogueNamed row;
            row.id = summary.id.empty() ? path_to_utf8(folder.filename()) : summary.id;
            row.name = summary.title.empty() ? row.id : summary.title;
            row.folder = listed_folder(folder);
            const bool seen =
                std::any_of(mods.begin(), mods.end(), [&row](const CatalogueNamed& have) {
                    return have.id == row.id;
                });
            if (!seen)
                mods.push_back(std::move(row));
        }
    } catch (const std::exception&) {
    }
    if (!options.game_dir.empty()) {
        for (const std::string& id : copied_content_bundles(options.game_dir)) {
            const oa::data::content_bundles::Bundle* bundle =
                oa::data::content_bundles::find_bundle(id);
            if (bundle == nullptr || bundle->kind != oa::data::content_bundles::Kind::expansion ||
                !oa::data::content_bundles::bundle_of_game(
                    *bundle, oa::platform::total_annihilation().id, false
                ))
                continue;
            CatalogueNamed row;
            row.id = id;
            row.name = bundle->english_name.empty() ? id : std::string(bundle->english_name);
            expansions.push_back(std::move(row));
        }
    }
    std::sort(maps.begin(), maps.end(), [](const CatalogueMap& left, const CatalogueMap& right) {
        return left.key < right.key;
    });
    std::sort(
        mods.begin(), mods.end(), [](const CatalogueNamed& left, const CatalogueNamed& right) {
            return left.id < right.id;
        }
    );
    std::sort(
        expansions.begin(),
        expansions.end(),
        [](const CatalogueNamed& left, const CatalogueNamed& right) { return left.id < right.id; }
    );
}

/// Finds the one map a launch names, by key and then by the name players see.
///
/// @param asked the file's map
/// @param maps the installed maps
/// @param[out] why why none was chosen, when the return is null
/// @return the map, or null
const CatalogueMap* resolve_catalogue_map(
    std::string_view asked, const std::vector<CatalogueMap>& maps, std::string& why
) {
    std::vector<const CatalogueMap*> exact;
    for (const CatalogueMap& map : maps)
        if (map.key == asked)
            exact.push_back(&map);
    if (exact.size() == 1)
        return exact[0];
    if (exact.size() > 1) {
        why = "matches more than one map";
        return nullptr;
    }
    const bool keyed = asked.find('@') != std::string_view::npos;
    std::vector<const CatalogueMap*> keys;
    for (const CatalogueMap& map : maps)
        if (same_ascii(map.key, asked))
            keys.push_back(&map);
    if (keys.size() == 1)
        return keys[0];
    if (keys.size() > 1 || keyed) {
        why = keys.empty() ? "is not an installed map" : "matches more than one map";
        return nullptr;
    }
    std::vector<const CatalogueMap*> shown;
    for (const CatalogueMap& map : maps)
        if (same_ascii(map.shown, asked) || same_ascii(map.stem, asked))
            shown.push_back(&map);
    if (shown.size() == 1)
        return shown[0];
    why = shown.empty() ? "is not an installed map" : "matches more than one map";
    return nullptr;
}

/// Prints the installed content, or checks a host's launch map, before a window.
///
/// @param options the run
/// @param directory the game folder
/// @return 0 when the content list was printed; nullopt to keep starting
std::optional<int>
publish_launch_catalogue(const Options& options, const GameDirectory& directory) {
    auto& net = netgame_context().options;
    auto& block = netgame_context().launch.block;
    const bool named_map = net.launch_planned && block.hosting != 0 && block.mission[0] != '\0';
    if (!net.list_content && !named_map)
        return std::nullopt;
    if (!net.list_content)
        require_installed_copies(options);
    std::vector<CatalogueMap> maps;
    std::vector<CatalogueNamed> mods;
    std::vector<CatalogueNamed> expansions;
    read_installed_content(options, directory, maps, mods, expansions);
    if (net.list_content) {
        oa::formats::json::JsonWriter writer;
        writer.begin_object();
        writer.key("maps");
        writer.begin_array();
        for (const CatalogueMap& map : maps) {
            writer.begin_object();
            writer.key("shown-name");
            writer.string(map.shown);
            writer.key("key");
            writer.string(map.key);
            writer.key("players");
            writer.integer(map.players);
            writer.key("size");
            writer.string(map.size);
            writer.end_object();
        }
        writer.end_array();
        writer.key("mods");
        writer.begin_array();
        for (const CatalogueNamed& mod : mods) {
            writer.begin_object();
            writer.key("id");
            writer.string(mod.id);
            writer.key("name");
            writer.string(mod.name);
            writer.key("folder");
            writer.string(mod.folder);
            writer.end_object();
        }
        writer.end_array();
        writer.key("expansions");
        writer.begin_array();
        for (const CatalogueNamed& expansion : expansions) {
            writer.begin_object();
            writer.key("id");
            writer.string(expansion.id);
            writer.key("name");
            writer.string(expansion.name);
            writer.end_object();
        }
        writer.end_array();
        // The player's own folder, as this game found it, so that a
        // launcher reads its Mods where they are rather than where a
        // Documents folder usually is: Windows and OneDrive may move that
        // folder, and the player may have moved this one.
        writer.key("user-folder");
        if (const std::optional<fs::path> user = launch_user_folder(options))
            writer.string(listed_folder(*user));
        else
            writer.null();
        writer.end_object();
        // The standard output the process was started with, even where the
        // log took the streams.
        automation::write_started_output(writer.text());
        return 0;
    }
    std::string asked;
    for (const char character : block.mission) {
        if (character == '\0')
            break;
        asked.push_back(character);
    }
    std::string why;
    const CatalogueMap* chosen = resolve_catalogue_map(asked, maps, why);
    if (chosen == nullptr)
        throw netgame::LaunchRefusal(launch_place("map") + ": \"" + asked + "\" " + why);
    if (chosen->key.size() >= sizeof block.mission)
        throw netgame::LaunchRefusal(launch_place("map") + ": is longer than 63 characters");
    oa::base::text::copy_terminated(block.mission, chosen->key);
    return std::nullopt;
}

/// Makes a launch file the system opened the game with this start's launch, as -c FILE does.
///
/// macOS hands the game the file it was started for once SDL's video has
/// started, as a drop of the file, which the watch on SDL's events reads into
/// network play's waiting launches (mod_install_watch.cpp); the events the
/// system holds are pumped first, so that it arrives now. The launch's
/// content then chooses the game's folders, the map check runs before the
/// runtime starts, and the intro is skipped. A start that names a launch of
/// its own leaves the file waiting, and the running game refuses it. A file
/// that arrives later is the running game's (follow_opened_launches).
/// --check-opened-launch start opens its file in the game here, as the
/// system opens one.
///
/// Throws netgame::LaunchRefusal, naming the file and the field, when the
/// launch cannot be used.
///
/// @param[in,out] options the run, its content and intro among them
void take_launch_opened_at_start(Options& options) {
    const auto& net = netgame_context().options;
    if (net.opened_launch_check == OpenedLaunchCheck::start) {
        // SDL keeps the pointer: the text lives as long as the process.
        static std::string dropped;
        dropped = net.opened_launch_check_file;
        SDL_Event drop{};
        drop.type = SDL_EVENT_DROP_FILE;
        drop.drop.data = dropped.c_str();
        if (!SDL_PushEvent(&drop))
            std::cerr << "open-annihilation: opened-launch check: the file could not be opened: "
                      << SDL_GetError() << '\n';
    }
    SDL_PumpEvents();
    if (net.launch_planned || !netgame::opened_launch_waiting())
        return;
    const std::optional<netgame::OpenedLaunch> opened = netgame::take_opened_launch();
    if (!opened)
        return;
    std::cerr << "open-annihilation: a launch file opened with the game is this start's launch: "
              << opened->source << '\n';
    put_launch_in_place(netgame_context(), netgame::read_opened_launch_plan(*opened));
    adopt_launch_run(options);
    resolve_launch_mod(options);
    options.skip_intro = true;
}

/// Tells whether the window waits for the launch's checks.
///
/// --list-content opens no window at all. A launch, named on the command
/// line, piped in or opened with the game, opens it once the launch's
/// content and map are found installed (publish_launch_catalogue), so that a
/// launch the game cannot use is refused before any window opens.
///
/// @return true for a listing or a launch
[[nodiscard]] bool window_waits_for_launch() {
    const auto& net = netgame_context().options;
    return net.list_content || net.launch_planned;
}

/// Refuses a --mutator value the game cannot apply, before a window opens.
///
/// A malformed value was already refused while the command line was read.
/// An id that is not installed, an option the manifest does not have, a
/// value outside its choices, and a list the manifests refuse (one id
/// twice, a prerequisite that is not above it, or two that conflict) end
/// the run with status 2. With no player folder, an id is refused the
/// same way and is not looked up. `--no-mutators` returns without reading
/// any mutator, so a list that is not installed does not stop the run.
///
/// @param options the parsed command line
void refuse_unusable_mutators(const Options& options) {
    if (options.mutators.empty() || options.no_mutators)
        return;
    const std::optional<fs::path> player = launch_user_folder(options);
    oa::data::mutator_library::Listing listing;
    if (player) {
        listing = oa::data::mutator_library::list_installed(
            *player / std::string(oa::data::mutator_library::mutators_folder_name)
        );
    }
    const std::string launch_source = netgame_context().options.launch_source;
    const auto run =
        oa::data::mutators::resolve_run_list(options.mutators, options.mutator_versions, listing);
    if (!run.error.empty()) {
        const std::size_t index = run.chosen.size();
        const bool from_file =
            index < options.mutator_fields.size() && !options.mutator_fields[index].empty();
        const std::string prefix = from_file
                                       ? launch_source + ": " + options.mutator_fields[index] + ": "
                                       : std::string("--mutator: ");
        const auto choice = oa::data::mutators::parse_choice(options.mutators[index]);
        if (!choice && !from_file)
            throw std::runtime_error(prefix + run.error);
        if (choice && !choice->by_path && !player) {
            throw netgame::LaunchRefusal(
                prefix + "no player folder can be worked out for \"" + choice->target + "\""
            );
        }
        throw netgame::LaunchRefusal(prefix + run.error);
    }
    const std::string refusal = run.refusal();
    if (!refusal.empty()) {
        const bool from_file =
            !options.mutator_fields.empty() && !options.mutator_fields.front().empty();
        throw netgame::LaunchRefusal(
            (from_file ? launch_source + ": content.mutators: " : std::string("--mutator: ")) +
            refusal
        );
    }
}

/// Refuses a launch brain the game cannot seat, before a window opens.
///
/// An id that is not kebab-case was already refused while the launch was
/// read. One that is not installed, or whose manifest does not read, ends
/// the run with status 2 and names the id. An empty id is the built-in
/// player and is not looked up. With no player folder, a named id is
/// refused the same way.
///
/// @param options the parsed command line
void refuse_unusable_brains(const Options& options) {
    namespace launch = oa::ui::frontend_multiplayer::launch;
    const auto& net = netgame_context().options;
    if (!net.launch_planned)
        return;
    const launch::LaunchBlock& block = netgame_context().launch.block;
    const int32_t count = std::min(block.computer_count, launch::kLaunchComputerLimit);
    bool named = false;
    for (int32_t index = 0; index < count; ++index) {
        if (block.computers[index].brain[0] != '\0')
            named = true;
    }
    if (!named)
        return;
    bool from_option = false;
    for (const auto& replaced : net.launch_replaced) {
        if (replaced.first == "computer-players" && replaced.second.starts_with("--"))
            from_option = true;
    }
    oa::data::brain_library::Listing listing;
    if (const std::optional<fs::path> player = launch_user_folder(options)) {
        listing = oa::data::brain_library::list_installed(
            *player / std::string(oa::data::brain_library::brains_folder_name)
        );
    }
    for (int32_t index = 0; index < count; ++index) {
        const char* id = block.computers[index].brain;
        if (id[0] == '\0')
            continue;
        if (oa::data::brain_library::find(listing, id) != nullptr)
            continue;
        const std::string field = "computer-players[" + std::to_string(index + 1) + "].brain";
        const std::string place =
            from_option ? std::string("--computer-player brain") : launch_place(field);
        throw netgame::LaunchRefusal(place + ": " + id + " is not installed");
    }
}

/// What --check-mod-switch samples once the runtime has taken its pieces.
struct ModSwitchSample {
    ModSwitchMemory* memory{}; ///< the check's samples
    SDL_Window* window{};      ///< the window the progress dialog borrows
    SDL_Renderer* renderer{};  ///< the renderer of `window`
    uint32_t restarts = 0;     ///< how many soft restarts this process has done
    bool sample = false;       ///< the check is running
};

/// Warms and samples --check-mod-switch after the runtime has taken what a
/// player's start takes, so the sample sees the same set.
///
/// @param context a ModSwitchSample
void sample_mod_switch(void* context) {
    auto* sample = static_cast<ModSwitchSample*>(context);
    if (sample == nullptr || !sample->sample)
        return;
    if (sample->restarts == 0)
        sample->memory->warm_progress_dialog(sample->window, sample->renderer);
    sample->memory->sample(sample->restarts);
}

namespace library = oa::ui::library;
using Slot = library::GameSlot;

/// Finds a demo only when its complete archive matches the release.
fs::path installed_demo(const fs::path& player, const DemoRelease& release) {
    const auto folder = demo_bundle_directory(player, release);
    if (!folder.empty() && archive_matches(folder / std::string(release.archive_name), release))
        return folder;
    return {};
}

/// Moves the settings earlier versions kept for Kingdoms alone into the keys
/// both games read. A later start finds nothing left to move.
///
/// @param file the player's preferences
void move_old_settings(const fs::path& file) {
    namespace prefs = oa::platform::preferences;
    try {
        auto values = prefs::load(file);
        if (oa::ui::settings::move_old_kingdoms_settings(values))
            prefs::save(file, values);
    } catch (const std::exception&) {
        // The regular start reports a damaged preferences file.
    }
}

/// Checks Kingdoms' files at the start and on the way into the War Room. A worker reads
/// the archives so the game goes on and Cancel works.
struct KingdomsFileCheck {
    std::atomic<bool> stop{false};
    std::atomic<bool> finished{false};
    ContentCheck result{};
    std::exception_ptr failure{}; ///< raised again on the game's thread
    std::thread worker{};

    KingdomsFileCheck() = default;
    KingdomsFileCheck(const KingdomsFileCheck&) = delete;
    KingdomsFileCheck& operator=(const KingdomsFileCheck&) = delete;

    ~KingdomsFileCheck() { leave(); }

    /// Asks the check to end, without waiting for a read that is under way.
    void cancel() { stop.store(true); }

    /// Ends the check and waits for its thread.
    void leave() {
        cancel();
        if (worker.joinable())
            worker.join();
    }

    /// Starts a check, once one that was cancelled has left.
    ///
    /// @param check reads the files, and ends early once its flag is set
    void start(std::function<ContentCheck(const std::atomic<bool>& stop)> check) {
        leave();
        stop.store(false);
        finished.store(false);
        result = {};
        failure = nullptr;
        const auto read = [this, check = std::move(check)] {
            try {
                result = check(stop);
            } catch (...) {
                failure = std::current_exception();
            }
            finished.store(true);
        };
        try {
            worker = std::thread(read);
        } catch (const std::system_error&) {
            // A machine without a spare thread must still check the files.
            read();
        }
    }

    /// Returns the check once, when it has finished.
    std::optional<ContentCheck> take() {
        if (!finished.exchange(false))
            return std::nullopt;
        if (worker.joinable())
            worker.join();
        if (failure)
            std::rethrow_exception(failure);
        return std::move(result);
    }
};

/// Kingdoms' files as its start finds them.
struct KingdomsStartFiles {
    KingdomsFileCheck check{};
    ContentCheck found{};
    bool followed{}; ///< the start has been seen
    bool at_menu{};  ///< the main menu is up
    bool closed{};   ///< the player has closed the notice
};

/// Holds the four destinations across teardown and startup, including a switch
/// from one edition to another of the same game.
struct GameLibrary {
    GameFolders folders{};
    Slot playing{};
    std::optional<Slot> requested{};
    LibraryDemoDownload& download;
    const Options& launch;
    bool attended{};                  ///< someone is there to use the setup's window
    const SetupScript* setup_input{}; ///< a script's presses for the setup; null without them
    KingdomsFileCheck entry_check{};  ///< Kingdoms' files, on the way into the War Room

    std::optional<KingdomsStartFiles> start_files{}; ///< made anew for each start of Kingdoms

    std::optional<library::LibraryPlace> library_return{};
    fs::path pending_load{};

    /// Has the outer loop start `slot` once the game that runs has closed, in
    /// the same window.
    void ask_for(Slot slot) {
        requested = slot;
        keep_window_for_game(game_of(slot));
    }

    /// Returns the game's own window: the focused one, else the one that draws.
    static SDL_Window* running_window() {
        if (SDL_Window* focused = SDL_GetKeyboardFocus())
            return focused;
        if (SDL_Window* under = SDL_GetMouseFocus())
            return under;
        int count = 0;
        const std::unique_ptr<SDL_Window*, decltype(&SDL_free)> windows(
            SDL_GetWindows(&count), SDL_free
        );
        for (int at = 0; windows && at < count; ++at)
            if (SDL_GetRenderer(windows.get()[at]) != nullptr)
                return windows.get()[at];
        return nullptr;
    }

    /// Returns where a full game's folder is kept.
    fs::path& full_folder(GameId game) { return folders[game_row(game).full]; }

    /// Checks a new installation before updating the Library. Changing the
    /// mounted game asks the outer loop to start it again with those files.
    static std::string
    choose_folder(void* context, oa::ui::game_switch::GameShown shown, std::string& problem) {
        auto& self = *static_cast<GameLibrary*>(context);
        const GameId game =
            shown == oa::ui::game_switch::GameShown::kingdoms ? GameId::kingdoms : GameId::totala;
        auto& current = self.full_folder(game);
        const Located found = locate_game(
            game,
            LocateFor::play,
            {.options = &self.launch,
             .window = running_window(),
             .player = launch_user_folder(self.launch).value_or(fs::path{}),
             .current = current}
        );
        problem = found.problem;
        if (found.folder.empty())
            return {};
        remember_located(game, self.launch, found.folder, false);
        current = found.folder;
        self.folders.found(game).managed = false;
        if (const GameRow& row = game_row(game); row.restarts_on_folder)
            self.ask_for(row.full);
        return path_to_utf8(current);
    }

    /// Walks the setup's game step and copying for a full game the Library
    /// lacks, in the window of the game that is running. A cancel leaves that
    /// game as it was.
    ///
    /// @param slot the full game's row
    /// @param window the running game's window
    /// @return true when the game is there to play
    bool install(Slot slot, SDL_Window* window);

    fs::path settings_file{};
    oa::ui::settings::ProfileSettings stored{};
    Options* active_options{};
    BattleRendererChoice* battle_renderer{}; ///< the game being played's, if it has one
    oa::ui::settings::GameOptions game_options{};
    /// The Kingdoms mod this process is playing. It is not written as the
    /// Total Annihilation mod folder.
    fs::path played_mod{};

    static void bind_options(void* context, oa::ui::settings::GameOptions options) {
        auto& self = *static_cast<GameLibrary*>(context);
        if (!self.settings_file.empty()) {
            const auto profile = oa::platform::preferences::load(self.settings_file);
            options.read(profile, self.stored.current);
            // The game knows which profile it plays only once it has started.
            const auto kingdoms = oa::ui::settings::read_kingdoms_settings(
                profile, {.profile_id = options.profile_id}
            );
            self.stored.current.hack_overrides = kingdoms.current.hack_overrides;
        }
        self.game_options = std::move(options);
    }

    /// Reads the settings both games share and the few Kingdoms keeps for
    /// itself. Command-line rendering takes precedence over the profile.
    ///
    /// @param[in,out] options the start's options, whose renderer is filled
    /// @param use_profile the start reads the player's preferences
    void open_settings(Options& options, bool use_profile) {
        namespace prefs = oa::platform::preferences;
        namespace graphics = oa::ui::engine_settings;
        active_options = &options;
        settings_file = use_profile ? preference_file(options.preferences_file) : fs::path{};
        auto inputs = start_inputs(options, graphics::desktop_screen_size);
        if (const auto* game = find_game_start(registered_game_starts(), "kingdoms"))
            inputs.units_per_player = game->units_per_player;
        const prefs::Values profile = use_profile ? prefs::load(settings_file) : prefs::Values{};
        // A renderer's word the game has no more reads as the renderer that
        // draws in its place, and the next save of the settings writes that
        // renderer's word (write_kingdoms_settings).
        if (const auto word = profile.find(std::string(graphics::key::renderer));
            word != profile.end())
            if (const auto* retired = graphics::retired_renderer(word->second))
                std::cout << graphics_log_prefix << "the renderer " << retired->word << " is now "
                          << graphics::renderer_text(retired->now)
                          << "; the preferences take it at the next save\n"
                          << std::flush;
        stored = oa::ui::settings::read_kingdoms_settings(profile, inputs);
        if (!options.renderer)
            options.renderer = oa::ui::settings::starting_renderer(
                stored, use_profile && attended && !options.preferences_file
            );
    }

    /// Saves what Settings accepted and puts it in effect in the shell.
    static void accept_settings(
        void* context, const oa::ui::engine_settings::EngineSettings& chosen, bool restored
    ) {
        auto& self = *static_cast<GameLibrary*>(context);
        const bool another_language = chosen.language != self.stored.current.language;
        if (oa::ui::settings::accept_kingdoms_settings(
                self.settings_file, self.stored, chosen, restored, self.game_options
            )) {
            self.active_options->renderer = chosen.renderer;
            // The battle under the settings draws with it from its next frame.
            if (self.battle_renderer != nullptr) {
                self.battle_renderer->renderer = chosen.renderer;
                self.battle_renderer->named = false;
            }
        }
        // The words keep the language they are in otherwise, which the
        // command line may have named for this run.
        if (another_language)
            apply_stored_interface_language(*self.active_options);
    }

    /// Returns what Game Content lists while Kingdoms runs.
    static ManagedContent kingdoms_content(void* context) {
        const auto& self = *static_cast<GameLibrary*>(context);
        return managed_content_of(
            GameId::kingdoms, launch_user_folder(self.launch).value_or(fs::path{}), self.launch
        );
    }

    /// Tells whether a folder is Open Annihilation's own copy of Kingdoms.
    static bool managed_kingdoms(const fs::path& user, const fs::path& folder) {
        const auto copy = game_files::kingdoms_copy_folder(user);
        std::error_code error;
        return !user.empty() && (folder == copy || fs::equivalent(folder, copy, error));
    }

    /// Returns what a check of Kingdoms' files found against online play.
    static oa::ui::game_switch::GameFileProblem
    entry_problem(void* context, const fs::path& folder, const ContentCheck& checked) {
        const auto user = kingdoms_content(context).folder;
        const bool managed = managed_kingdoms(user, folder);
        const auto refusal = stock_files_refusal(checked, user, {}, managed ? fs::path{} : folder);
        return {refusal.file, refusal.folder, refusal.stray, !managed, refusal.sentence};
    }

    /// Returns Game Content's functions for Kingdoms' Settings.
    oa::ui::game_switch::GameContentHooks kingdoms_content_hooks() {
        namespace engine = oa::ui::engine_settings;
        start_files.emplace();
        return {
            .context = this,
            .fill = [](
                        void* context, engine::Dialog& dialog
                    ) { fill_game_content(dialog, kingdoms_content(context)); },
            .refresh =
                [](void*, engine::Dialog& dialog) {
                    // The shell keeps no answer of its own for this game.
                    std::optional<ContentCheck> checked;
                    return refresh_game_content_rows(dialog, checked);
                },
            .take =
                [](void* context, engine::Dialog& dialog, engine::DialogAction action) {
                    take_game_content_request(
                        dialog, action, running_window(), kingdoms_content(context)
                    );
                },
            .ask_stray = [](
                             void*, const engine::GameContentStray& stray
                         ) { return stray_removal_question(stray); },
            .remove_stray =
                [](void* context, engine::Dialog* dialog, const engine::GameContentStray& stray) {
                    remove_game_content_stray(dialog, stray, kingdoms_content(context));
                },
            .finish = [](void*) { finish_game_content(); },
            .entry_files = [](void* context,
                              const fs::path& folder,
                              bool quiet) -> oa::ui::game_switch::GameFileProblem {
                if (quiet && !managed_kingdoms(kingdoms_content(context).folder, folder))
                    return {};
                // Launch, Ready and reports need the verdict before they can go on.
                // Leave input alone on a warm check. A first read or a changed
                // archive uses the shell's moving progress dialog.
                if (auto cached = game_files::cached_kingdoms_check(folder))
                    return entry_problem(context, folder, *cached);
                SDL_Window* window = running_window();
                ContentCheck checked;
                bool started = false;
                const auto read = [&](LongWork& work) {
                    started = true;
                    checked = game_files::check_kingdoms_folder(
                        folder, nullptr, nullptr, &work.stop, true
                    );
                };
                try {
                    std::ignore = run_long_work(
                        window,
                        window ? SDL_GetRenderer(window) : nullptr,
                        nullptr,
                        "Open Annihilation",
                        "Checking Kingdoms' files…",
                        [](oa::ui::paint::Canvas& canvas) {
                            fill_progress_behind(canvas, nullptr);
                        },
                        read
                    );
                } catch (const std::system_error&) {
                    // Only retry a worker that could not start, never a failed read.
                    if (started)
                        throw;
                    LongWork work;
                    read(work);
                }
                return entry_problem(context, folder, checked);
            },
            .follow_entry_files =
                [](void* context, const fs::path& folder, oa::ui::game_switch::EntryAction action)
                -> std::optional<oa::ui::game_switch::GameFileProblem> {
                using oa::ui::game_switch::EntryAction;
                auto& check = static_cast<GameLibrary*>(context)->entry_check;
                if (action == EntryAction::cancel) {
                    check.cancel();
                    return std::nullopt;
                }
                if (action == EntryAction::check)
                    check.start([folder](const std::atomic<bool>& stop) {
                        return game_files::check_kingdoms_folder(
                            folder, nullptr, nullptr, &stop, true
                        );
                    });
                const auto checked = check.take();
                if (!checked)
                    return std::nullopt;
                return entry_problem(context, folder, *checked);
            },
            .follow_start =
                [](void* context,
                   const fs::path& folder,
                   const oa::ui::game_switch::UpdateScene& scene) {
                    static_cast<GameLibrary*>(context)->follow_kingdoms_start(folder, scene);
                }
        };
    }

    /// Removes what a copy that never finished left in the player's folder. A run nobody
    /// watches does so only in a folder it was given.
    void drop_unfinished_copy() const {
        if (!attended && !launch.user_folder && !launch.preferences_file)
            return;
        if (const auto user = launch_user_folder(launch))
            game_files::drop_unfinished_kingdoms_copy(*user);
    }

    /// Puts the files a repair left waiting into the games, while neither has its archives
    /// open. A run nobody watches does so only in a folder it was given.
    void place_waiting_files() {
        if (!attended && !launch.user_folder && !launch.preferences_file)
            return;
        // A check that still reads holds its archive open.
        entry_check.leave();
        if (start_files)
            start_files->check.leave();
        if (const auto user = launch_user_folder(launch))
            game_files::place_waiting_files(*user);
    }

    /// Checks Open Annihilation's own copy of Kingdoms once its start is up, and tells the
    /// player over the main menu when files differ. A folder the player keeps or named is
    /// theirs to change.
    void
    follow_kingdoms_start(const fs::path& folder, const oa::ui::game_switch::UpdateScene& scene) {
        KingdomsStartFiles& start = *start_files;
        start.at_menu = scene.at_menu;
        if (!std::exchange(start.followed, true)) {
            drop_unfinished_copy();
            if (attended && !active_options->game_dir_named &&
                managed_kingdoms(kingdoms_content(this).folder, folder))
                start.check.start([folder](const std::atomic<bool>& stop) {
                    return game_files::check_kingdoms_at_start(folder, &stop);
                });
        }
        try {
            if (auto checked = start.check.take())
                start.found = std::move(*checked);
        } catch (const std::exception& failure) {
            std::cerr << "open-annihilation: Kingdoms' files could not be checked: "
                      << failure.what() << '\n';
        }
        if (start.closed || !scene.settled || scene.layer == nullptr ||
            !content_notice_due(start.found) || scene.layer->waiting(content_notice_word))
            return;
        // The next start tells of them again, while they differ.
        show_content_notice_over(
            *scene.layer,
            oa::ui::oa_layer::GameScreen{scene.main_menu},
            start.found,
            [&start] { start.closed = true; },
            [&start] { return !start.at_menu; }
        );
    }

    /// Returns the row's installation. A missing full game enters Game files.
    const fs::path& folder(Slot slot) const {
        const auto& added = download.installed(slot);
        return added.empty() ? folders[slot] : added;
    }

    /// Use the files actually mounted, including after setup or a change in Active.
    void mounted(const GameDirectory& directory) {
        const bool demo =
            directory.demo.outcome == DemoOutcome::ready ||
            (directory.archives.size() == 1 &&
             game_files::same_game_file_name(
                 path_to_utf8(directory.archives.front().filename()), demo_1997.archive_name
             ));
        playing = demo ? Slot::totala_demo : Slot::totala;
        if (demo)
            folders[Slot::totala_demo] = directory.installation;
        else if (!directory.installation.empty()) {
            folders[Slot::totala] = directory.installation;
            folders.found(GameId::totala).managed =
                directory.source == GameDirectorySource::managed;
        }
        drop_unfinished_copy();
    }

    /// Gives the two menu hosts the same statuses.
    static library::Games read(void* context) {
        auto& self = *static_cast<GameLibrary*>(context);
        library::Games games;
        for (const GameId game : all_games) {
            const auto& install = game_row(game);
            for (const auto slot : {install.full, install.demo}) {
                auto& row = games.rows[static_cast<size_t>(slot)];
                row.playing = slot == self.playing;
                row.installed = row.playing || !self.folder(slot).empty();
                if (row.installed)
                    row.version = slot == install.full ? install.version : install.demo_version;
            }
        }
        self.download.update(games);
        return games;
    }

    /// Resolves Play and Locate in the outer run loop, after the old game stops.
    /// A full game that is missing is set up first, while this one waits.
    static bool press(void* context, Slot slot) {
        auto& self = *static_cast<GameLibrary*>(context);
        if (slot == game_row(game_of(slot)).demo && self.folder(slot).empty()) {
            self.download.press(slot);
            return false;
        }
        if (self.folder(slot).empty() && (self.attended || self.setup_input != nullptr))
            return self.install(slot, running_window());
        self.ask_for(slot);
        return true;
    }

    /// Play now, Switch off and Uninstall for the Library the menu opened.
    static oa::ui::game_switch::PackageActionResult act_on_package(
        void* context,
        library::Action action,
        const library::Library& model,
        const library::EntryId& entry
    ) {
        auto& self = *static_cast<GameLibrary*>(context);
        if (self.active_options == nullptr)
            return {};
        const bool remembers = action == library::Action::play_now ||
                               action == library::Action::switch_off ||
                               action == library::Action::uninstall;
        content::LibraryActionResult done;
        if (!remembers || self.settings_file.empty()) {
            done = content::act_on_library_package(
                resolved_user_folder(*self.active_options),
                self.played_mod,
                action,
                model,
                entry,
                nullptr,
                &self.removal
            );
        } else {
            namespace prefs = oa::platform::preferences;
            auto values = prefs::load(self.settings_file);
            auto chosen = self.played_mod;
            done = content::act_on_library_package(
                resolved_user_folder(*self.active_options),
                chosen,
                action,
                model,
                entry,
                &values,
                &self.removal
            );
            if (done.reload) {
                prefs::save(self.settings_file, values);
                self.played_mod = std::move(chosen);
            }
        }
        return told(done);
    }

    /// Says what an Uninstall that waited for its files did.
    static oa::ui::game_switch::PackageActionResult end_package_action(void* context) {
        return told(static_cast<GameLibrary*>(context)->end_removal());
    }

    /// Takes in an Uninstall that has ended, and stores that the package's choice is gone.
    content::LibraryActionResult end_removal() {
        if (removal.worker.busy() && !removal.worker.ended())
            return {.waiting = true};
        if (settings_file.empty())
            return content::end_library_removal(removal, played_mod, nullptr);
        namespace prefs = oa::platform::preferences;
        auto values = prefs::load(settings_file);
        auto done = content::end_library_removal(removal, played_mod, &values);
        if (done.reload)
            prefs::save(settings_file, values);
        return done;
    }

    /// Gives up an Uninstall that still waits, as the game closes, so that
    /// nothing changes the folders the next start settles.
    void leave_removal() {
        removal.worker.stop();
        try {
            std::ignore = end_removal();
        } catch (const std::exception& failure) {
            std::cerr << "open-annihilation: library: " << failure.what() << '\n';
        }
    }

    /// Puts what an action did in the menu's words.
    static oa::ui::game_switch::PackageActionResult told(const content::LibraryActionResult& done) {
        oa::ui::game_switch::PackageActionResult result;
        result.reload = done.reload;
        result.waiting = done.waiting;
        if (done.removal) {
            result.problem = done.removal->problem;
            result.blocked = done.removal->blocked;
        }
        return result;
    }

    content::PackageRemoval removal{}; ///< the Uninstall under way
};

/// Runs the game once: finds the game folders and their profile, with the
/// Game files screen where the platform brings game files in and none is
/// usable, opens the window the first time, plays the intro movies the
/// first time, mounts the archives and runs a runtime on them until it ends.
///
/// Throws std::runtime_error when the game folder cannot be played.
///
/// @param games the editions shown by the Library
/// @param options the parsed command line, with restarts set
/// @param extension the extensions' combined Total Annihilation hooks
/// @param display the window and its renderer, opened once
/// @param game_files the import's folders, the preferences and the recovery,
///     where the platform brings game files in
/// @param lookup_log --trace-lookups' log; null without it
/// @param switch_memory --check-mod-switch's heap samples
/// @param[in,out] carried what the run before left for this run: the Library
///     to open again; what this run leaves for the next
/// @param shell the shell hooks, which outlive this run
/// @param extensions the list the combined hooks come from; a switch deactivates
///     Total Annihilation while Kingdoms runs and activates it again after
/// @return the run's exit status, or kSoftRestartStatus when SWITCH ended it
int run_once(
    GameLibrary& games,
    Options options,
    const Extension& extension,
    HostDisplay& display,
    GameFilesStart& game_files,
    LookupLog* lookup_log,
    ModSwitchMemory& switch_memory,
    RestartCarry& carried,
    const ShellExtension& shell,
    ExtensionList& extensions
) {
    // This start draws in the game's tone set. The game picker passes no
    // game and draws in the neutral set.
    select_tone_set(&oa::platform::game_in_play());
    options.game_dir_named = !options.game_dir.empty();
    start_player_evicted_fetch(options);
    resolve_launch_mod(options);
    refuse_unusable_mutators(options);
    refuse_unusable_brains(options);
    // Captured before game_dir is filled with the folder this start plays:
    // the second compose, after a copy made on this start, still runs.
    const bool mount_copy = mount_managed_copy(options);
    // A player's folder the system will not show is not a first start: the
    // setup would ask for the game again and copy it beside the one that is
    // there. The start says so and stops instead.
    if (mount_copy) {
        const fs::path user = resolved_user_folder(options);
        if (!user.empty() && user_folder_access(user) == UserFolderAccess::refused)
            throw std::runtime_error(refused_user_folder_message(user));
    }
    // A soft restart reads the settings the switch saved: the mod the Game
    // files screen would play and the backups setting.
    if (options.restarts > 0 && game_files.installed &&
        (!options.unattended || options.preferences_file)) {
        game_files.values =
            oa::platform::preferences::load(preference_file(options.preferences_file));
        game_files.backed_up = oa::ui::engine_settings::read_settings(game_files.values, {}, false)
                                   .game_files_backed_up;
    }
    // The game folder's profile, --mod's or the mod folder's or its own,
    // is resolved while the folder is inspected, before any archive is
    // mounted, so that one the engine cannot use stops the run with its
    // errors.
    if (options.check_folder_chooser) {
        ChooserDisplay chooser{&display, &options};
        const bool passed = run_folder_chooser_key_check(
            options,
            display_hooks(chooser),
            options.snapshot,
            copy_place_ask(GameId::totala, options.user_folder.value_or(fs::path{}))
        );
        return passed ? 0 : 1;
    }
    // A start that does not name --game-dir mounts the player's copy. The
    // choice is read from the preferences on every start, including the soft
    // restart a mod switch uses, so a change of choice is what the next start
    // mounts. --game-dir keeps the scan of the named folder.
    // A listing starts no video. Any other start brings SDL's video up
    // first, which hands over a launch file the system opened the game with:
    // that file's launch is this start's, taken before the folder is
    // resolved, which the launch's content chooses.
    const bool listing = netgame_context().options.list_content;
    if (!options.headless_check && !listing)
        display.start_video(options);
    if (options.restarts == 0 && display.video_started)
        take_launch_opened_at_start(options);
    // The window is up before the folder is resolved, so a slow look at the
    // copy does not leave the screen blank. A run nobody watches can ask no
    // dialog, so that look leaves this thread and the window keeps drawing.
    // A listing, and a launch until its content and map are checked, keep
    // the window closed.
    if (!options.headless_check && !display.initialized && !window_waits_for_launch())
        display.initialize(options);
    if (options.check_window_place) {
        if (!display.initialized)
            display.initialize(options);
        const bool command_line = options.launch.display_option != 0 || options.window_resolution;
        return check_saved_window_place(
            display.window, preference_file(options.preferences_file), command_line
        );
    }
    std::optional<GameDirectory> game_directory;
    // Language, the game and the copy are the first thing a new player sees.
    // While they will, the system's folder dialog, the in-engine locator and
    // the Game files screen stay closed: those were what showed before the
    // language step. The look itself still runs on the side thread when a
    // run nobody watches has the window up. A listing shows none of them,
    // and no setup either: it asks nothing.
    const bool setup_now = !listing && setup_before_game_due(options, mount_copy);
    const bool dialogs_closed = setup_now || listing;
    GameFilesNeeded needed;
    const uint32_t folder_began = oa::platform::tick_ms();
    const auto resolve_folder = [&] {
        if (mount_copy)
            game_directory = compose_for_run(options);
        if (!game_directory)
            game_directory = find_game_directory(
                options,
                dialogs_closed
                    ? nullptr
                    : ((game_files.offered || folder_chooser_offered(options)) ? &needed : nullptr),
                dialogs_closed
            );
    };
    const bool folder_aside = display.initialized && (options.unattended || options.headless_check);
    // An interactive start composes the managed copy aside. That compose
    // reads the archives, which is what iCloud holds. A folder dialog stays
    // on this thread, inside find_game_directory.
    const bool compose_aside = display.initialized && !folder_aside && mount_copy;
    if (options.check_icloud_wait && !compose_aside)
        throw std::runtime_error("--check-icloud-wait draws in a window");
    if (compose_aside)
        apply_stored_interface_language(options);
    if (options.check_icloud_wait)
        arm_icloud_wait(options);
    if (compose_aside) {
        bool saw_icloud = false;
        std::string published_line;
        // A close while iCloud holds a read ends the game: the read cannot be
        // stopped, and waiting for it is what made players force quit.
        const LongWorkResult waited = run_long_work(
            display.window,
            display.renderer_host.renderer(),
            &display.renderer_host,
            "Open Annihilation",
            "Loading the game's archives",
            [&](oa::ui::paint::Canvas& canvas) {
                if (options.check_icloud_wait) {
                    icloud_wait_draws().fetch_add(1, std::memory_order_release);
                    if (archive_wait_line() == icloud_download_line)
                        saw_icloud = true;
                }
                fill_progress_behind(canvas, nullptr);
            },
            [&](LongWork& work) {
                const ArchiveWait progress{
                    [](void* context, std::string_view key) {
                        static_cast<LongWork*>(context)->use_line(key);
                    },
                    [](void* context, int32_t done, int32_t whole) {
                        auto& job = *static_cast<LongWork*>(context);
                        job.whole.store(whole, std::memory_order_release);
                        job.done.store(done, std::memory_order_release);
                    },
                    [](void* context) {
                        return static_cast<LongWork*>(context)->stop.load(
                            std::memory_order_acquire
                        );
                    },
                    &work,
                };
                set_archive_wait(&progress);
                struct Clear {
                    ~Clear() { set_archive_wait(nullptr); }
                } clear;
                game_directory = compose_for_run(options);
                published_line = work.line_key({});
            },
            long_work_show_after_ms,
            LongWorkClose::ends_game
        );
        if (options.check_icloud_wait)
            require_icloud_download_lines();
        // Only macOS keeps a file's bytes in iCloud. Elsewhere the archive
        // the check marks is read at once, and the line never names iCloud.
        if (options.check_icloud_wait && !oa::platform::host_reports_dataless_files()) {
            if (!published_line.empty())
                throw std::runtime_error(
                    "icloud wait: the line changed to \"" + published_line +
                    "\" on a system that keeps no file in iCloud"
                );
            std::cout << "icloud wait: this system keeps no file in iCloud; the line stays\n";
        } else if (options.check_icloud_wait) {
            const int draws = icloud_wait_draws().load(std::memory_order_acquire);
            if (!waited.shown || !waited.bar || draws < 2 || !saw_icloud)
                throw std::runtime_error(
                    "icloud wait: the window did not keep drawing the iCloud line (" +
                    std::to_string(draws) + " frames)"
                );
            const std::string shown(oa::data::languages::interface_text(icloud_download_line));
            std::cout << "icloud wait: " << shown << '\n';
            if (shown == icloud_download_line &&
                oa::data::languages::interface_language().tag != "en" &&
                oa::data::languages::interface_language().tag != "system")
                throw std::runtime_error("icloud wait: the line was not in the player's language");
        }
    }
    if (folder_aside) {
        // A folder dialog stays on this thread. A run nobody watches can look
        // aside, and the progress dialog covers a look that lasts.
        const std::string_view folder_line =
            options.restarts == 0          ? std::string_view("Loading the game's archives")
            : options.restart_line.empty() ? std::string_view("Applying your changes")
                                           : std::string_view(options.restart_line);
        std::ignore = run_long_work(
            display.window,
            display.renderer_host.renderer(),
            &display.renderer_host,
            "Open Annihilation",
            folder_line,
            [](oa::ui::paint::Canvas& canvas) { fill_progress_behind(canvas, nullptr); },
            [&](LongWork&) { resolve_folder(); }
        );
    } else if (!compose_aside) {
        resolve_folder();
    } else if (!game_directory) {
        // The copy did not mount. A folder dialog, when one is due, stays
        // on this thread.
        resolve_folder();
    }
    oa::platform::log_files::note_timing_span("game folder", folder_began);
    if (options.check_icloud_wait) {
        if (!game_directory || game_directory->archives.empty())
            throw std::runtime_error("icloud wait: the folder step did not continue");
        std::cout << "icloud wait: continued\n";
        return 0;
    }
    if (listing && !game_directory)
        throw std::runtime_error(
            "--list-content: no Total Annihilation folder is known; name it with --game-dir PATH"
        );
    if (!setup_now) {
        // Without a usable folder where the in-engine chooser is asked for, it picks one.
        if (!game_directory && needed.needed && needed.chooser) {
            ChooserDisplay chooser{&display, &options};
            const FolderChooserDisplayHooks hooks = display_hooks(chooser);
            if (!run_folder_chooser_until_resolved(options, hooks, needed, game_directory))
                return 0;
        }
        // Without a usable folder, the Game files screen brings one in.
        if (!run_game_files_until_resolved(options, display, game_files, needed, game_directory))
            return game_files_status(options, 0);
        if (!game_directory)
            return game_files_status(options, 1);
    }
    // The game files are kept out of device backups unless the player put
    // them back in, with or without the screen.
    if (game_files.installed)
        game_files::apply_backup_setting(
            game_files_hooks(), game_files.paths, game_files.backed_up
        );
    // A folder that held the demo's installer is played from the folder
    // its archive was unpacked to, and remembered as chosen. A folder found
    // on this machine is remembered too, and the main menu says where it was
    // found.
    const auto adopt_folder = [&] {
        options.game_dir = game_directory->installation;
        if (game_directory->source == GameDirectorySource::chosen ||
            game_directory->source == GameDirectorySource::found)
            options.remember_game_dir = game_directory->path;
        if (game_directory->source == GameDirectorySource::found && game_directory->found_from) {
            namespace installs = oa::platform::game_installs;
            const FoundInstall& from = *game_directory->found_from;
            options.found_install_notice = installs::found_install_notice(
                oa::platform::total_annihilation(),
                installs::source_words(from.source, from.removable),
                from.folder
            );
        }
        if (!fs::is_directory(options.game_dir))
            throw std::runtime_error(
                "game directory does not exist: " + path_to_utf8(options.game_dir) +
                " (name it with --game-dir PATH)"
            );
    };
    if (game_directory)
        adopt_folder();
#if OA_SELF_CHECKS
    if (options.check_renderer_proof)
        return renderer_proof::run(options.game_dir, options.snapshot);
#endif
    // Quit leaves before the silent copy. Skip with no folder leaves too,
    // without opening a dialog. A copy that finished here is the one the
    // start plays, so the silent copy does not run again.
    bool copied_on_setup = false;
    if (setup_now) {
        if (!display.initialized)
            display.initialize(options);
        fs::path found_install;
        if (game_directory && game_directory->source != GameDirectorySource::managed)
            found_install = game_directory->installation;
        SetupDisplay shown{
            display.window, display.renderer_host.renderer(), &display.renderer_host
        };
        shown.demos = &games.download;
        const SetupBefore setup = run_setup_before_game(options, shown, mount_copy, found_install);
        if (setup == SetupBefore::quit)
            return game_files_status(options, 0);
        copied_on_setup = setup == SetupBefore::copied;
        if (setup == SetupBefore::located) {
            // The folder the player located is the one this start plays.
            options.game_dir.clear();
            game_directory = find_game_directory(options, nullptr, true);
            if (game_directory)
                adopt_folder();
        }
        if (setup == SetupBefore::skipped && !game_directory)
            return game_files_status(options, 0);
    }
    // The setup shows while the copy is missing or not finished. A start
    // here with no folder has a copy it cannot mount, or no player's folder,
    // and says why rather than ending without a word.
    if (!game_directory && !copied_on_setup)
        return stop_without_copy(options);
    if (!copied_on_setup)
        publish_managed_copy(options, options.game_dir, options.game_dir_named);
    // A copy made on this start is what the start plays. --game-dir is left
    // on the folder it named.
    if (mount_copy) {
        if (std::optional<GameDirectory> copied = compose_for_run(options))
            game_directory = std::move(copied);
        if (!game_directory)
            return stop_without_copy(options);
        options.game_dir = game_directory->installation;
    }
    if (!game_directory)
        return game_files_status(options, 1);
    games.mounted(*game_directory);
    options.managed_content = game_directory->source == GameDirectorySource::managed;
    options.game_folders = game_directory->folders;
    if (options.game_folders.empty())
        options.game_folders = {options.game_dir};
    options.layered_mod_folder.clear();
    if (!game_directory->mod_folder.empty()) {
        std::error_code absolute_error;
        const fs::path absolute = fs::absolute(game_directory->mod_folder, absolute_error);
        options.layered_mod_folder =
            (absolute_error ? game_directory->mod_folder : absolute).lexically_normal();
    }
    options.mod_profile = game_directory->profile;
    // --archive names the archives and skips the inspection; a --mod
    // profile still sets the layout the data is read by.
    if (!options.archives.empty() && !options.mod_file.empty()) {
        auto resolved = resolve_folder_profile(
            options.game_folders,
            {{}, options.mod_file, options.accept_unimplemented_hacks, nullptr}
        );
        if (!resolved.errors.empty()) {
            std::string message = "the mod profile cannot be used:";
            for (const auto& error : resolved.errors)
                message += "\n  " + error;
            throw std::runtime_error(message);
        }
        options.mod_profile = std::move(resolved.profile);
        game_directory->profile_warnings = std::move(resolved.warnings);
    }
    if (options.mod_profile) {
        // Its limits size the game's tables from the start, and its
        // rules reach every match.
        report_mod_profile(*options.mod_profile, game_directory->profile_warnings, std::cout);
    } else if (!options.layered_mod_folder.empty()) {
        // Expansion bundles add folders and are not a mod. Only the mod
        // folder is reported when it has no profile.
        std::cout << "open-annihilation: the mod folder "
                  << path_to_utf8(options.layered_mod_folder)
                  << " holds no oamod.yaml; its files are layered over the game folder, "
                     "which plays by 3.1c's own rules\n";
    }
    // Every later read of game data uses the profile's layout.
    oa::data::defs::use_data_layout(data_layout_of(options.mod_profile.get()));
    if (const std::optional<int> listed = publish_launch_catalogue(options, *game_directory))
        return *listed;
    if (!options.headless_check && !display.initialized)
        display.initialize(options);
    // The Game files check's management route runs its pass over the
    // installed folder before the game starts.
    if constexpr (self_checks_built)
        if (options.check_game_files && options.game_files_route == GameFilesRoute::manage &&
            !run_game_files_manage_check(options, display.window, display.renderer_host.renderer()))
            return finish_game_files_check(options, 1);
    // While the setup will still show, the movies wait until its last step,
    // and the main menu's hum waits for them (Runtime::play_menu_voice). A
    // start that does not show it plays them here, before the archives are
    // mounted and the runtime opens the main menu, which starts the hum.
    if (options.restarts == 0 && setup_shows_over_menu(options))
        options.intro_after_setup = true;
    else if (options.restarts == 0)
        play_intro(options, options.headless_check ? nullptr : &display);
    oa::base::float_precision::restore_program_float_control();
    oa::AssetStore assets(options.game_folders);
    if (lookup_log != nullptr)
        assets.observe_lookups(lookup_log->observer());
    auto archives = options.archives;
    if (archives.empty())
        archives = std::move(game_directory->archives);
    if (archives.empty())
        throw std::runtime_error("no game archives were selected");
    const uint32_t mount_began = oa::platform::tick_ms();
    const bool mount_shown = display.window != nullptr && !options.headless_check;
    const std::string_view mount_line =
        options.restarts == 0          ? std::string_view("Loading the game's archives")
        : options.restart_line.empty() ? std::string_view("Applying your changes")
                                       : std::string_view(options.restart_line);
    std::ignore = run_long_work(
        mount_shown ? display.window : nullptr,
        mount_shown ? display.renderer_host.renderer() : nullptr,
        mount_shown ? &display.renderer_host : nullptr,
        "Open Annihilation",
        mount_line,
        [](oa::ui::paint::Canvas& canvas) { fill_progress_behind(canvas, nullptr); },
        [&](LongWork& work) {
            const std::size_t count = archives.size();
            const int32_t whole =
                count > static_cast<std::size_t>(std::numeric_limits<int32_t>::max())
                    ? std::numeric_limits<int32_t>::max()
                    : static_cast<int32_t>(count);
            work.whole.store(whole > 0 ? whole : 1, std::memory_order_release);
            work.done.store(0, std::memory_order_release);
            int32_t mounted = 0;
            for (const auto& candidate : archives) {
                work.done.store(mounted, std::memory_order_release);
                const auto archive =
                    candidate.is_absolute() ? candidate : options.game_dir / candidate;
                assets.mount(archive);
                if (mounted < whole)
                    ++mounted;
            }
            work.done.store(whole > 0 ? whole : 1, std::memory_order_release);
        }
    );
    oa::platform::log_files::note_timing_span("mounting", mount_began);
    if (game_directory->demo.outcome == DemoOutcome::ready)
        std::cout << "open-annihilation: " << describe_ready(game_directory->demo) << '\n';
    // A capture starts before the runtime, which starts the menu's
    // sound, so that its own sound device opens first and sets the mix.
    std::unique_ptr<VideoCapture> capture;
    if (!options.capture_video.empty() && options.restarts == 0) {
        int width = 0;
        int height = 0;
        if (!SDL_GetWindowSizeInPixels(display.window, &width, &height))
            throw std::runtime_error(std::string("SDL window size: ") + SDL_GetError());
        capture = std::make_unique<VideoCapture>(options.capture_video, width, height);
    }
    // The Game files check reads its options again for its verdict, and
    // --check-mod-switch its own, once the runtime, which takes them, has run.
    std::optional<Options> checked_options;
    if (options.check_game_files)
        checked_options = options;
    const bool check_mod_switch = options.check_mod_switch;
    const uint32_t restarts = options.restarts;
    const bool window_shown = display.window != nullptr && !options.headless_check;
    if (options.check_game_restart || options.check_game_switch) {
        return run_game_restart_check(
            options,
            assets,
            extension,
            display.borrowed(),
            display.full_screen,
            !kTouchFirst,
            shell,
            extensions
        );
    }
    // The runtime holds hundreds of kilobytes of game state, so it lives
    // on the heap: the main thread's stack is 1 MiB on Windows.
    ModSwitchSample switch_sample{
        &switch_memory, display.window, display.renderer_host.renderer(), restarts, check_mod_switch
    };
    const auto finish = [&](Runtime& runtime, int status) {
        if (!runtime.soft_restart_requested()) {
            if (status == 0 && runtime.hand_off_requested())
                runtime.hand_off_update();
            else if (status == 0 && runtime.roll_back_requested())
                runtime.hand_off_roll_back();
            const int reported =
                runtime.report_update_handoff() && runtime.report_roll_back_handoff() ? status : 1;
            if (checked_options)
                return game_files_status(*checked_options, reported);
            return check_mod_switch && reported == 0 ? switch_memory.verdict() : reported;
        }
        // The next runtime takes over the window as Alt+Enter left it, and the
        // renderer without this runtime's textures; this runtime and its
        // archives go before the next are made.
        display.full_screen = runtime.full_screen_switch();
        carried.library = runtime.library_return();
        carried.line = runtime.restart_line();
        // The switch's dialog shows at once, and stays while the game reloads.
        if (!carried.line.empty() && window_shown)
            show_work_frame(
                display.window,
                display.renderer_host.renderer(),
                &display.renderer_host,
                oa::data::languages::interface_text("Open Annihilation"),
                carried.line
            );
        return kSoftRestartStatus;
    };
    return play_runtime(
        std::move(options),
        assets,
        extension,
        display.borrowed(),
        std::move(capture),
        display.full_screen,
        std::move(carried.library),
        !kTouchFirst,
        sample_mod_switch,
        &switch_sample,
        shell,
        finish
    );
}

// Sends the game's standard output and standard error to a log in `folder`.
// When the log cannot be opened they stay where they were, and standard error
// says why.
void start_log_in(const fs::path& folder) {
    if (!oa::platform::log_files::begin(folder) && !oa::platform::log_files::lines_held_for_log())
        std::cerr << "open-annihilation: cannot open a log in " << path_to_utf8(folder)
                  << "; the output stays here\n";
}

// Sends the game's standard output and standard error to the logs folder in
// the per-user folder. Without a per-user folder they stay where they were.
void start_log() {
    try {
        start_log_in(oa::platform::preferences::data_directory() / "logs");
    } catch (const std::exception& error) {
        if (!oa::platform::log_files::lines_held_for_log())
            std::cerr << "open-annihilation: no log: " << error.what() << '\n';
    }
}

/// Tells whether this start keeps its log in the logs folder when no
/// --log-dir names one (log_files::log_in_folder): a start someone plays
/// does, from a launcher's pipe too, which the launcher may never read.
///
/// @param options the parsed command line
/// @return true when the log goes to the logs folder
bool keeps_log_in_folder(const Options& options) {
    namespace log_files = oa::platform::log_files;
    log_files::Start start;
    start.scripted = options.headless_check || options.unattended;
    start.own_preferences = options.preferences_file.has_value();
    start.listing = netgame_context().options.list_content;
    const auto driver = oa::platform::environment_value("SDL_VIDEO_DRIVER");
    start.stand_in_video = driver && (*driver == "dummy" || *driver == "offscreen");
    return log_files::log_in_folder(start, log_files::standard_output());
}

/// The longest a second start waits for the running copy to take the mod
/// packages it handed over, in milliseconds.
constexpr uint32_t kHandoffWaitMs = 3000;
/// How often it looks whether they were taken, in milliseconds.
constexpr uint32_t kHandoffPollMs = 50;
/// The slices a wait between renames pumps SDL's events in, in milliseconds.
constexpr uint32_t kWaitSliceMs = 50;

/// Waits between tries of a rename while the window shows, keeping it
/// answering: SDL's events are pumped every slice.
///
/// @param milliseconds how long
void wait_pumping(void*, uint32_t milliseconds) {
    while (milliseconds > 0) {
        const uint32_t slice = std::min(milliseconds, kWaitSliceMs);
        SDL_PumpEvents();
        oa::base::threads::sleep_ms(slice);
        milliseconds -= slice;
    }
}

/// Settles what a stopped install left in each kind's folder of the player's
/// own folder, before each run resolves the mod folder: a stop mid-change
/// may have moved the folder the settings play. The discard folders it found
/// are kept for the runtime to delete.
///
/// @param options the parsed command line
void recover_package_installs(const Options& options) {
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code error;
        const oa::platform::preferences::Values values =
            fs::exists(preferences, error) ? oa::platform::preferences::load(preferences)
                                           : oa::platform::preferences::Values{};
        std::string note;
        const fs::path folder = own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
        for (const package_install::PackageKind& kind : package_install::package_kinds()) {
            const auto recovery =
                package_install::recover_changes(kind, folder / std::string(kind.root_folder));
            package_install::keep_discards(recovery.discards);
        }
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: package install: nothing settled: " << error.what()
                  << '\n';
    }
}

/// Writes what a file-type registration did, one log line each.
///
/// @param done what the registration or withdrawal did
void log_file_types(const oa::platform::file_types::Registration& done) {
    for (const auto& line : done.lines)
        std::cerr << "open-annihilation: file types: " << line << '\n';
    if (!done.error.empty())
        std::cerr << "open-annihilation: file types: " << done.error << '\n';
}

/// Tells whether a registration did not take, so a withdrawal must not run
/// over whatever another copy or another program left.
///
/// @param done what the registration did
/// @return true when this system does not register, the registration failed,
///     or it skipped
bool file_types_not_applied(const oa::platform::file_types::Registration& done) {
    if (!done.supported || !done.error.empty())
        return true;
    for (const auto& line : done.lines)
        if (line.rfind("skipped:", 0) == 0)
            return true;
    return false;
}

/// The file types whose preference is not the word off. A missing file, a
/// missing key, or a failure to read the preferences leaves all eight on.
///
/// @return the types to register
oa::platform::file_types::TypeSet enabled_file_types() {
    namespace file_types = oa::platform::file_types;
    file_types::TypeSet enabled;
    try {
        const fs::path preferences = preference_file(std::nullopt);
        std::error_code error;
        if (!fs::exists(preferences, error) || error)
            return enabled;
        const oa::platform::preferences::Values values =
            oa::platform::preferences::load(preferences);
        const auto off = [&values](std::string_view key) {
            const auto found = values.find(std::string{key});
            return found != values.end() && found->second == "off";
        };
        namespace key = oa::ui::engine_settings::key;
        if (off(key::file_type_oamod))
            enabled.mod = false;
        if (off(key::file_type_oalang))
            enabled.language = false;
        if (off(key::file_type_oamap))
            enabled.map = false;
        if (off(key::file_type_oareg))
            enabled.registry = false;
        if (off(key::file_type_oamut))
            enabled.mutator = false;
        if (off(key::file_type_oabrain))
            enabled.brain = false;
        if (off(key::file_type_oakeys))
            enabled.keys = false;
        if (off(key::file_type_oalaunch))
            enabled.launch = false;
    } catch (const std::exception&) {
        return {};
    }
    return enabled;
}

/// Whether Open replay files is not the word off. A missing file, a missing
/// key, or a failure to read the preferences leaves it on.
///
/// @return true when this copy should open replay files
bool replay_files_open() {
    try {
        const fs::path preferences = preference_file(std::nullopt);
        std::error_code error;
        if (!fs::exists(preferences, error) || error)
            return true;
        const oa::platform::preferences::Values values =
            oa::platform::preferences::load(preferences);
        const auto found =
            values.find(std::string{oa::ui::engine_settings::key::replays_open_files});
        return found == values.end() || found->second != "off";
    } catch (const std::exception&) {
        return true;
    }
}

/// Registers or withdraws replay files for the user who runs the game. The
/// eight types are not touched. macOS chooses the opener from Settings, not
/// at a start.
void apply_replay_files() {
    namespace file_types = oa::platform::file_types;
    const auto executable = file_types::running_executable();
    if (!executable)
        return;
    if (replay_files_open())
        log_file_types(file_types::register_replay_files(*executable, window_icon_png(), {}));
    else
        log_file_types(file_types::withdraw_replay_files());
}

/// Registers the types in `enabled` and, where that took, withdraws the rest.
///
/// @param enabled the types the player left on
void apply_file_type_set(oa::platform::file_types::TypeSet enabled) {
    namespace file_types = oa::platform::file_types;
    const auto executable = file_types::running_executable();
    if (!executable)
        return;
    const auto done = file_types::register_file_types(*executable, window_icon_png(), {}, enabled);
    log_file_types(done);
    if (file_types_not_applied(done))
        return;
    log_file_types(file_types::withdraw_file_types(enabled.complement()));
}

/// Makes this copy of the game the opener of the file types the player left
/// on, where the system takes it at run time; only a start someone plays
/// does: no check, test or unattended run, and none that names its own
/// preferences, player's or data folder, or draws no window. A type left
/// off is withdrawn then, not at the next start after this one.
///
/// @param options the parsed command line
void register_file_types_for_player(const Options& options) {
    if (options.headless_check || options.unattended || options.preferences_file ||
        options.user_folder || options.data_dir)
        return;
    if (const auto driver = oa::platform::environment_value("SDL_VIDEO_DRIVER");
        driver && (*driver == "dummy" || *driver == "offscreen"))
        return;
    apply_file_type_set(enabled_file_types());
    apply_replay_files();
}

/// Hands the files a start carries to the copy of the game already running,
/// when one holds the instance lock, or takes the lock for this copy's life
/// and its hand-off folder. Only a start someone plays does.
///
/// @param options the parsed command line
/// @param[out] lock the instance lock, when this copy takes it
/// @return true when the packages were handed over and this start ends
bool hand_over_or_lock(const Options& options, std::unique_ptr<package_install::FileLock>& lock) {
    if (options.headless_check || options.unattended || options.preferences_file)
        return false;
    const auto data = data_folder_of(options);
    if (!data)
        return false;
    const fs::path handoff = *data / std::string(package_install::handoff_folder_name);
    lock = package_install::take_instance_lock(
        *data / std::string(package_install::instance_lock_name)
    );
    if (lock) {
        package_install::set_handoff_folder(handoff);
        return false;
    }
    // Another copy runs: a start that carries files hands them to it.
    if (options.open_files.empty())
        return false;
    const auto written = package_install::hand_files_over(handoff, options.open_files);
    if (written.empty())
        return false;
#ifdef _WIN32
    // The running copy may bring its window forward.
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    for (uint32_t waited = 0; waited < kHandoffWaitMs; waited += kHandoffPollMs) {
        std::error_code error;
        if (std::none_of(written.begin(), written.end(), [&error](const fs::path& request) {
                return fs::exists(request, error);
            }))
            break;
        oa::base::threads::sleep_ms(kHandoffPollMs);
    }
    if (!oa::platform::log_files::lines_held_for_log() ||
        !oa::platform::log_files::current_file().empty())
        std::cerr << "open-annihilation: the files went to the copy already running\n";
    return true;
}

// A fatal error goes to the log, and to the terminal the game was started
// from; a game started from the desktop has no terminal, so it shows in an
// error box instead.
void report_fatal(const std::string& message) {
    const auto line = "open-annihilation: " + message + "\n";
    if (!oa::platform::log_files::current_file().empty())
        std::fputs(line.c_str(), stderr);
    // Status lines own standard output. With no log yet, the message would
    // land on that stream, so it is kept off it.
    if (oa::platform::log_files::lines_held_for_log() &&
        oa::platform::log_files::current_file().empty())
        return;
    // With neither a terminal nor a box, the log holds the message.
    if (!oa::platform::log_files::write_to_terminal(line))
        std::ignore = SDL_ShowSimpleMessageBox(
            SDL_MESSAGEBOX_ERROR, "Open Annihilation", message.c_str(), nullptr
        );
}

/// Copies known game files into the player's folder when this start should.
///
/// --check-game-files drives the screen's own copy and is left to it. A
/// named --game-dir is used as it is. A run nobody is watching uses a copy
/// already there, or stops with a message. The installation is only read.
///
/// @param options the parsed command line
/// @param installation the folder the game will play from
/// @param game_dir_named true when the command line named --game-dir
void publish_managed_copy(
    const Options& options, const fs::path& installation, bool game_dir_named
) {
    if (options.check_game_files)
        return;
    ManagedCopyRequest request;
    request.installation = installation;
    request.game_dir_named = game_dir_named;
    request.unattended = options.unattended || options.headless_check;
    request.news = &std::cerr;
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code error;
        const oa::platform::preferences::Values values =
            fs::exists(preferences, error) ? oa::platform::preferences::load(preferences)
                                           : oa::platform::preferences::Values{};
        std::string note;
        request.user_folder = own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
        request.user_folder_known = true;
    } catch (const std::exception&) {
        request.user_folder_known = false;
    }
    ensure_managed_copy(request);
}

GameFolders
installed_games(const Options& options, const oa::platform::preferences::Values& values) {
    GameFolders result;
    const auto player = launch_user_folder(options).value_or(fs::path{});
    for (const GameId game : all_games) {
        const auto& row = game_row(game);
        result[row.demo] = installed_demo(player, *row.demo_files);
        row.find_installed(row, options, values, player, result);
    }
    if (!every_game_installed(result)) {
        for (const auto& found : game_files::locate_game_folders_here()) {
            for (const GameId game : all_games) {
                const auto& row = game_row(game);
                if (found.game_id == row.token && result[row.full].empty() &&
                    row.present(found.folder)) {
                    result[row.full] = found.folder;
                    result.found(game).discovered = true;
                    result.found(game).from = found.where;
                }
            }
        }
    }
    return result;
}

bool GameLibrary::install(Slot slot, SDL_Window* window) {
    namespace prefs = oa::platform::preferences;
    if (window == nullptr)
        return false;
    const GameId game = game_of(slot);
    const fs::path player = resolved_user_folder(launch);
    // A folder the system will not show may already hold the game.
    if (!player.empty() && user_folder_access(player) == UserFolderAccess::refused) {
        SDL_ShowSimpleMessageBox(
            SDL_MESSAGEBOX_WARNING,
            "Open Annihilation",
            refused_user_folder_message(player).c_str(),
            window
        );
        return false;
    }

    // The menu draws its own pointer; the setup uses the system's.
    struct Cursor {
        bool restore{!SDL_CursorVisible() && SDL_ShowCursor()};

        ~Cursor() {
            if (restore)
                (void)SDL_HideCursor();
        }
    } cursor;

    SetupDisplay display{window, SDL_GetRenderer(window)};
    display.entry = SetupEntry::install;
    display.games = {game};
    display.demos = &download;
    display.script = setup_input;
    const SetupBefore end = run_setup_before_game(launch, display, true, {});
    if (end != SetupBefore::copied && end != SetupBefore::located)
        return false;
    // The game that runs keeps its own folder; only the new one is read again.
    // A folder named on the command line is the running game's.
    Options discovery = launch;
    discovery.game_dir.clear();
    const GameFolders found =
        installed_games(discovery, prefs::load(preference_file(launch.preferences_file)));
    const GameRow& row = game_row(game);
    folders[row.full] = found[row.full];
    folders[row.demo] = found[row.demo];
    folders.found(game).managed = found.found(game).managed;
    const Slot ready = folder(row.full).empty() ? row.demo : row.full;
    if (folder(ready).empty())
        return false;
    ask_for(ready);
    return true;
}

namespace menus = oa::ui::settings;
namespace game_switch = oa::ui::game_switch;
namespace picker = oa::ui::game_picker;

/// Routes live and scripted presses through the same picker controls.
picker::Action picker_input(
    picker::Screen& screen,
    const SDL_Event& event,
    const WindowSurface& surface,
    const oa::ui::kit::Frame& frame
) {
    const auto across = [&](float x, int sdl_span) {
        return picker_layout_point(
            x, sdl_span, surface.pixel_width, frame.scale_percent, frame.area.x
        );
    };
    const auto down = [&](float y, int sdl_span) {
        return picker_layout_point(
            y, sdl_span, surface.pixel_height, frame.scale_percent, frame.area.y
        );
    };
    switch (event.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return picker::Action::cancel;
    case SDL_EVENT_KEY_DOWN:
        switch (event.key.scancode) {
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE:
            return picker::press_key(screen, picker::Key::enter);
        case SDL_SCANCODE_ESCAPE:
            return picker::press_key(screen, picker::Key::escape);
        case SDL_SCANCODE_TAB:
            return picker::press_key(
                screen, (event.key.mod & SDL_KMOD_SHIFT) ? picker::Key::back_tab : picker::Key::tab
            );
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_RIGHT:
            return picker::press_key(screen, picker::Key::right);
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_LEFT:
            return picker::press_key(screen, picker::Key::left);
        default:
            break;
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        switch (event.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        case SDL_GAMEPAD_BUTTON_DPAD_UP:
            return picker::press_pad(screen, picker::PadButton::left);
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
            return picker::press_pad(screen, picker::PadButton::right);
        case SDL_GAMEPAD_BUTTON_SOUTH:
            return picker::press_pad(screen, picker::PadButton::accept);
        case SDL_GAMEPAD_BUTTON_EAST:
            return picker::press_pad(screen, picker::PadButton::cancel);
        default:
            break;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (event.motion.which != SDL_TOUCH_MOUSEID)
            static_cast<void>(picker::hover_pointer(
                screen,
                across(event.motion.x, surface.sdl_width),
                down(event.motion.y, surface.sdl_height)
            ));
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.which != SDL_TOUCH_MOUSEID && event.button.button == SDL_BUTTON_LEFT)
            return picker::press_pointer(
                screen,
                across(event.button.x, surface.sdl_width),
                down(event.button.y, surface.sdl_height)
            );
        break;
    case SDL_EVENT_FINGER_UP:
        return picker::press_touch(screen, across(event.tfinger.x, 1), down(event.tfinger.y, 1));
    default:
        break;
    }
    return picker::Action::none;
}

/// Opens Choose a game before either game has a runtime, in the setup's frame
/// and at its scale, drawn at the window's real pixels through the OA UI kit.
///
/// @param options the parsed command line
/// @param folders the installed games
/// @param events a script's presses; empty waits for the player's
/// @param after_setup the setup came just before, so the header shows its step
/// @return the choice; none when the player quits
std::optional<ChosenStart> pick_game(
    const Options& options,
    const GameFolders& folders,
    const std::vector<automation::InputEvent>& events,
    bool after_setup
) {
    apply_stored_interface_language(options);
    Options picker_options = options;
    picker_options.native_density_windows = kNativeDensityWindows;
    HostDisplay display;
    display.initialize(picker_options);
    auto* renderer = display.renderer_host.renderer();
    RenderState render_state(renderer);
    render_state.use_window_pixels();
    WindowFrame window_frame(renderer, "the game picker");

    WindowSurface surface = window_surface(display.window, renderer);
    if (surface.pixel_width <= 0 || surface.pixel_height <= 0) {
        surface.points_width = picker::default_width;
        surface.points_height = picker::default_height;
        surface.pixel_width = picker::default_width;
        surface.pixel_height = picker::default_height;
        surface.sdl_width = picker::default_width;
        surface.sdl_height = picker::default_height;
        surface.density = 1.0F;
    }
    const int32_t interface_percent = setup_interface_percent(options.preferences_file);
    // The safe room at the setup's scale, so the two look alike.
    const auto room_of = [&] {
        oa::ui::game_files::Viewport viewport;
        viewport.width = surface.pixel_width;
        viewport.height = surface.pixel_height;
        viewport.px_per_point = surface.density;
        std::ignore = read_window_viewport(display.window, renderer, viewport);
        absorb_render_safe(renderer, viewport);
        return setup_window_frame(viewport, interface_percent);
    };
    oa::ui::kit::Frame frame = room_of();

    std::array<PickerInstall, game_count> found;
    for (const GameId game : all_games) {
        const GameRow& row = game_row(game);
        found[static_cast<std::size_t>(game)] = {folders[row.full], !folders[row.demo].empty()};
    }
    const PickerPlaces places{
        oa::platform::game_installs::home_folder(), oa::platform::preferences::documents_directory()
    };
    const picker::Installs installs = installs_present(found, places, kTouchFirst);
    auto screen = open_game_picker(installs, frame.area.width, frame.area.height);
    if (after_setup) {
        namespace first_run = oa::ui::first_run;
        const auto place = first_run::step_place(first_run::Step::game, first_run::Walk::setup);
        screen.step.name = oa::data::languages::interface_text("THE GAMES");
        screen.step.pattern = oa::data::languages::interface_text(oa::ui::kit::step_line_pattern);
        screen.step.index = place.index;
        screen.step.count = place.count;
    }

    namespace text = oa::platform::text_font;
    auto fonts = text::FontStack::open(text::bundled_font_directory());
    oa::ui::kit::Fonts type;
    type.modern = fonts.get();
    type.size_class = screen.size_class;

    auto pixels = oa::ui::paint::make_canvas(surface.pixel_width, surface.pixel_height);

    const automation::WindowPlacement placement{
        display.window, renderer, SDL_GetWindowID(display.window), surface.density
    };
    automation::StepMaker script(placement, {}, 0, 0);
    for (const auto& event : events)
        if (!script.make(event, 1, false))
            throw std::runtime_error("Cannot place a game choice event");
    note_the_picker( // before the window waits for a choice
        std::cout,
        screen,
        events.empty());
    std::size_t next = 0;
    for (;;) {
        if (pixels.width != surface.pixel_width || pixels.height != surface.pixel_height)
            pixels = oa::ui::paint::make_canvas(surface.pixel_width, surface.pixel_height);
        type.size_class = screen.size_class;
        // The window's own title bar names the program; full screen has none.
        screen.windowed = (SDL_GetWindowFlags(display.window) & SDL_WINDOW_FULLSCREEN) == 0;
        oa::ui::paint::Painter painter(pixels);
        const oa::ui::kit::Colour ground = oa::ui::kit::colour::panel;
        painter.fill_rect({0, 0, pixels.width, pixels.height}, {ground.r, ground.g, ground.b, 255});
        oa::ui::kit::Canvas canvas;
        canvas.fonts = &type;
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = fonts.get();
        canvas.smooth.scale_percent = frame.scale_percent;
        canvas.smooth.origin = {frame.area.x, frame.area.y};
        show_the_picker( // each frame, before it is presented
            screen,
            canvas);
        if (!window_frame.show(pixels, render_state, &display.renderer_host))
            throw std::runtime_error(SDL_GetError());
        SDL_Event event;
        if (!events.empty()) {
            if (next == script.steps().size())
                throw std::runtime_error("No game chosen by the input events");
            event = script.steps()[next++].event;
        } else {
            InputEvent input;
            if (!display.game.poll(event, input, -1))
                throw std::runtime_error(SDL_GetError());
        }
        if (event.type == SDL_EVENT_GAMEPAD_ADDED)
            display.game.open_pad(event.gdevice.which);
        if (event.type == SDL_EVENT_WINDOW_RESIZED ||
            event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
            event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
            event.type == SDL_EVENT_RENDER_DEVICE_RESET ||
            event.type == SDL_EVENT_RENDER_TARGETS_RESET) {
            if (event.type == SDL_EVENT_RENDER_DEVICE_RESET)
                window_frame.drop_texture();
            const WindowSurface updated = window_surface(display.window, renderer);
            if (updated.pixel_width > 0 && updated.pixel_height > 0 && updated.points_width > 0 &&
                updated.points_height > 0) {
                surface = updated;
                frame = room_of();
                picker::layout(screen, frame.area.width, frame.area.height);
            }
            continue;
        }
        const auto choice = choice_from(launch_for(picker_input(screen, event, surface, frame)));
        if (choice.stays())
            continue;
        if (choice.leaves()) {
            if (!options.snapshot.empty()) {
                std::string error;
                if (!write_game_files_png(options.snapshot, pixels, &error))
                    throw std::runtime_error(error);
            }
            return std::nullopt;
        }
        if (choice.start.files || choice.start.installer)
            keep_window_for_next_screen();
        else
            keep_window_for_game(choice.start.game);
        return choice.start;
    }
}

/// Reads one member of an --input-events file.
///
/// @param path the file; empty for none
/// @param name the member
/// @return the member, or nothing when the file or the member is not there
std::optional<oa::formats::json::Json> events_member(const fs::path& path, std::string_view name) {
    if (path.empty())
        return std::nullopt;
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return std::nullopt;
    constexpr std::size_t limit = 4 * 1024 * 1024;
    std::string bytes(limit, '\0');
    input.read(bytes.data(), limit);
    bytes.resize(static_cast<std::size_t>(input.gcount()));
    automation::JsonError error;
    const auto root = automation::parse_json(bytes, error);
    const oa::formats::json::Json* member = root ? root->find(name) : nullptr;
    if (member == nullptr)
        return std::nullopt;
    return *member;
}

/// Decodes a script's events, and refuses a list that cannot be read.
///
/// @param events the list; null for none
/// @return the events
std::vector<automation::InputEvent> scripted_events(const oa::formats::json::Json* events) {
    automation::InputError problem;
    const auto decoded = automation::decode_input_events(events, problem);
    if (!decoded)
        throw std::runtime_error(problem.message);
    return *decoded;
}

/// The optional choice preceding the game's own list of scripted steps.
std::vector<automation::InputEvent> choice_events(const fs::path& path) {
    const auto choice = events_member(path, "choose");
    return choice ? scripted_events(&*choice) : std::vector<automation::InputEvent>{};
}

/// The presses a script gives the setup's window, what each Locate finds and
/// where the last step's picture goes.
///
/// @param path the --input-events file; empty for none
/// @return the script, with no events when the file has none for the setup
SetupScript setup_script(const fs::path& path) {
    SetupScript script;
    const auto setup = events_member(path, "setup");
    if (!setup)
        return script;
    script.events = scripted_events(setup->find("events"));
    if (const oa::formats::json::Json* copying = setup->find("copying"))
        script.copying = scripted_events(copying);
    if (const oa::formats::json::Json* places = setup->find("locate"))
        for (const oa::formats::json::Json& place : places->elements())
            if (const std::string* folder = place.string())
                script.locate.push_back(path_from_utf8(*folder));
    if (const oa::formats::json::Json* snapshot = setup->find("snapshot"))
        if (const std::string* file = snapshot->string())
            script.snapshot = path_from_utf8(*file);
    return script;
}

/// Runs the program's first start in a window of its own: language, the games
/// and copying, before either game has a runtime.
///
/// @param host opens the window, which the caller closes once it knows what
///     comes next
/// @param options the parsed command line
/// @param download brings a demo in
/// @param script a script's presses; null without them
/// @return how it ended
SetupBefore first_start(
    HostDisplay& host,
    const Options& options,
    LibraryDemoDownload& download,
    const SetupScript* script
) {
    const fs::path player = resolved_user_folder(options);
    // A folder the system will not show may already hold the games.
    if (!player.empty() && user_folder_access(player) == UserFolderAccess::refused)
        throw std::runtime_error(refused_user_folder_message(player));
    Options window_options = options;
    window_options.native_density_windows = kNativeDensityWindows;
    host.initialize(window_options);
    SetupDisplay display{host.window, host.renderer_host.renderer(), &host.renderer_host};
    display.entry = SetupEntry::first_start;
    display.games.assign(all_games.begin(), all_games.end());
    display.demos = &download;
    display.script = script;
    return run_setup_before_game(options, display, true, {});
}

/// Tells whether the command line leaves a start that finds no game to the
/// setup. A named folder, archives, a stage or a check say what to play.
///
/// @param options the parsed command line
/// @return true when the setup may ask
bool first_start_allowed(const Options& options) {
    return options.game_dir.empty() && options.archives.empty() && options.stage_file.empty() &&
           !options.benchmark_frames && !options.check_first_run && !options.check_setup_window &&
           !options.check_library && !options.check_game_files && !options.no_game_files_screen &&
           !netgame_context().options.list_content;
}

/// Per-process start-up state kept across game switches: the instance lock
/// stays held until the process exits, and the one-shot update guard, log,
/// file hand-off, file-type registration and import recovery run at most once.
struct ProcessStartup {
    bool begun{};
    std::unique_ptr<package_install::FileLock> instance_lock{};
    GameFilesStart game_files{};
    bool files_started{};

    /// Takes the desktop's files once, even if the player later switches games.
    ///
    /// @param options the command line
    /// @return true if another process took the files
    bool open_files(const Options& options) {
        if (files_started)
            return false;
        files_started = true;
        if (hand_over_or_lock(options, instance_lock))
            return true;
        // A connected player can answer on a display without a window manager.
        refuse_files_nobody_answers(
            options,
            unattended_display() &&
                !(options.game == game_row(GameId::kingdoms).token && options.remote_controlled)
        );
        for (const auto& file : options.open_files)
            package_install::post_opened_file(file);
        register_file_types_for_player(options);
        return false;
    }
};

/// Runs the TA frontend, including any mod restarts, until the player quits or switches.
int run_totala(
    GameLibrary& games,
    ProcessStartup& startup,
    int argc,
    char** argv,
    Options parsed,
    ExtensionList& extensions,
    uint32_t process_started_ms
) {
    const Extension& extension = extensions.combined();
    const ShellExtension& shell = extensions.shell();
    // The restart after an update may name the player's own preferences
    // file; that start is the player's own, from the guard below on.
    forget_own_preferences_file(parsed);
    if (!startup.begun) {
        // macOS and Windows count an unconfirmed start before a mod, the
        // game's files or SDL's video are touched. A helper that was started
        // puts the kept version back, and this process leaves.
        if (guard_unconfirmed_start(argc, argv, parsed) == 0)
            return 0;
        // The Game files screen's check installs its scripted platform
        // before anything reads the hooks.
        if constexpr (self_checks_built)
            if (parsed.check_game_files)
                install_game_files_check(parsed);
        // --print-profile prints the resolved mod profile and stops.
        if (parsed.print_profile) {
            const int status = print_mod_profile(
                parsed.mod_file,
                parsed.mod_dir.empty() ? parsed.game_dir : parsed.mod_dir,
                parsed.accept_unimplemented_hacks,
                std::cout,
                std::cerr
            );
            // The version follows the profile, so a reader of the profile's
            // JSON still finds it at the start of the output.
            std::cout << running_engine_version_line() << '\n';
            return status;
        }
        // --benchmark-suite plays each run in a child process of this
        // program, with its own preferences, data and log folders; this
        // process opens no window and touches no game files of its own.
        if (!parsed.benchmark_suite.empty()) {
            namespace suite = oa::app::benchmark_suite;
            suite::Request request;
            std::string refusal;
            if (!suite::choose_scenes(
                    parsed.benchmark_suite, parsed.benchmark_runs, request.choice, refusal
                ))
                throw std::runtime_error(refusal);
            if (!parsed.benchmark_resolution.empty())
                request.choice.resolution = parsed.benchmark_resolution;
            request.choice.shots = parsed.benchmark_shots;
            request.out = parsed.benchmark_out;
            request.check = parsed.benchmark_check;
            request.program = oa::platform::program_executable();
            request.game_dir = parsed.game_dir;
            request.mod_dir = parsed.mod_dir;
#ifdef OA_ENGINE_VERSION
            request.engine_version = OA_ENGINE_VERSION;
#endif
            request.engine_build = OA_ENGINE_BUILD;
            request.version_line = running_engine_version_line();
            return suite::run(request, std::cout);
        }
        if (!parsed.check_content_copy.empty())
            return run_content_copy_check(parsed.check_content_copy);
        if (!parsed.check_installer.empty())
            return run_installer_check(parsed.check_installer);
        // --status-stdout keeps the standard output the process was started
        // with, then the log takes both streams, so the status lines are the
        // only text on that output. --mcp keeps both standard streams the
        // same way, so the protocol is the only text on that output and the
        // game's log does not take the pipe a client is reading. --log-dir
        // names the folder for any run. A game started for play logs to the
        // logs folder: from a terminal or the desktop, and from a launcher
        // that hands it pipes it may never read (keeps_log_in_folder).
        // Checks, benchmarks and other scripted runs keep their output where
        // it goes, and so does a run whose output goes to a file or to a
        // test's pipe. --list-content keeps that standard output too, for
        // its listing, whatever takes the log.
        const bool mcp_stdio = oa::app::mcp::stdio_wanted();
        if (automation::status_stdout_wanted() || mcp_stdio) {
            if (automation::status_stdout_wanted())
                automation::capture_status_stdout();
            if (mcp_stdio)
                oa::app::mcp::capture_stdio();
            oa::platform::log_files::hold_lines_for_log();
        } else if (netgame_context().options.list_content) {
            automation::capture_status_stdout();
        }
        if (parsed.log_dir)
            start_log_in(*parsed.log_dir);
        else if (automation::status_stdout_wanted() || mcp_stdio || keeps_log_in_folder(parsed))
            start_log();
        oa::platform::log_files::note_timing_at("process start", process_started_ms);
        if (automation::status_following())
            automation::begin_status_lines(running_engine_version_line());
        if (startup.open_files(parsed)) {
            const int code = automation::status_exit_code(0);
            automation::finish_status_lines(code);
            return code;
        }
        // Where the platform brings game files in, what a stopped import or
        // a change waiting for this start left is taken up before the
        // folder is looked for.
        startup.game_files = start_game_files(parsed);
        startup.begun = true;
    } else if (startup.game_files.installed) {
        startup.game_files.recovery = {};
        if (!parsed.unattended || parsed.preferences_file) {
            startup.game_files.values =
                oa::platform::preferences::load(preference_file(parsed.preferences_file));
            startup.game_files.backed_up =
                oa::ui::engine_settings::read_settings(startup.game_files.values, {}, false)
                    .game_files_backed_up;
        }
    }
    GameFilesStart& game_files = startup.game_files;
    // The content check plays the player's copy, so Core Contingency's
    // maps can leave the skirmish list. --game-dir is only the source of
    // that copy: an unattended start would refuse to make it.
    if (parsed.check_library_content && !parsed.game_dir.empty()) {
        Options seeding = parsed;
        seeding.unattended = false;
        seeding.headless_check = false;
        publish_managed_copy(seeding, parsed.game_dir, false);
        parsed.game_dir.clear();
    }
    // The window, its renderer and the lookup log last the whole
    // process: the window opens where the game opens it, or early for
    // the Game files screen, and only once, and a switch of the mod from
    // the settings finds the game folders, mounts the archives and
    // builds the runtime afresh on them (a soft restart).
    HostDisplay display;
    std::unique_ptr<LookupLog> lookup_log;
    if (!parsed.trace_lookups.empty())
        lookup_log = std::make_unique<LookupLog>(parsed.trace_lookups);
    ModSwitchMemory switch_memory;
    // What a switch of the mod in the Library left, for the next run.
    RestartCarry carried;
    for (uint32_t restarts = 0;; ++restarts) {
        // What a stop, or the change between runs, left in the player's
        // Mods folder is settled before the mod folder is looked for.
        recover_package_installs(parsed);
        games.place_waiting_files();
        auto options = parsed;
        options.restarts = restarts;
        options.restart_line = std::exchange(carried.line, {});
        options.native_density_windows = kNativeDensityWindows;
        // A soft restart returns to the main menu without the movies.
        if (restarts > 0)
            options.skip_intro = true;
        // run_once destroys the runtime before it returns, so
        // release_runtime runs while the extensions are still active.
        // The guard then frees a Total Annihilation extension's state
        // and stops calling it, including when run_once throws.
        int status = 0;
        {
            struct StopTotala {
                ExtensionList& list;

                ~StopTotala() { list.deactivate(ExtensionGame::totala); }
            } stop_totala{extensions};

            status = run_once(
                games,
                std::move(options),
                extension,
                display,
                game_files,
                lookup_log.get(),
                switch_memory,
                carried,
                shell,
                extensions
            );
        }
        // A change to the mod played is made now, with the runtime and
        // its archives gone: before the next run reads the folder, or,
        // when the player quits, before the game ends, so that an update
        // held until they left the mod is not lost.
        package_install::ChangeOptions change{};
        change.hooks.wait = wait_pumping;
        if (status != kSoftRestartStatus) {
            package_install::finish_pending_change(change);
            games.place_waiting_files();
            const int code = automation::status_exit_code(status);
            if (!games.requested)
                automation::finish_status_lines(code);
            return code;
        }
        package_install::finish_pending_change(change);
        // The next run of Total Annihilation sees its extensions again.
        // One whose release function ran is filled anew; the others keep
        // the table they filled the first time.
        extensions.activate(ExtensionGame::totala);
    }
}

/// What every turn of the run loop shares: the launch, and what outlives a game.
struct RunLoop {
    GameLibrary& games;
    Options& parsed;                   ///< the command line; each turn plays a copy
    std::span<const GameStart> starts; ///< the games this build can start
    ExtensionList& extensions;
    ProcessStartup& startup;
    GameFilesOverlay overlay{}; ///< the Game files query the launch began with
    int argc{};
    char** argv{};
    uint32_t process_started_ms{};
    bool forced{};          ///< the command line named the game
    bool profile{};         ///< the launch reads and writes the player's preferences
    bool attended{};        ///< someone is there to answer
    bool ask{};             ///< the picker was shown
    bool demo{};            ///< the launch plays a demo
    bool scripted_choice{}; ///< a script answered the picker
};

/// One turn of the run loop: a game, started and played until it closes.
struct GameTurn {
    const RunLoop& loop;
    Options options;                        ///< this start's copy of the command line
    bool switched{};                        ///< the player came here from another game
    bool taken_over{};                      ///< it plays in place of the game the turn began with
    game_switch::OpenRequest menu{};        ///< what its menus are opened with
    game_switch::SwitchHooks hooks{};       ///< what the shell supplies while it plays
    fs::path menu_profile{};                ///< the profile `menu` names
    std::optional<fs::path> player_files{}; ///< the player's folder `menu` names
    std::optional<ShellUpdates>
        updates{}; ///< a new release, for a game that leaves it to the shell
};

/// How a game's start ended.
struct TurnEnd {
    /// What the loop does next.
    enum class Kind : uint8_t {
        played, ///< the game ran and closed with `status`
        other,  ///< its own screen chose `other`, which plays in its place
        left,   ///< nothing more runs, and the program ends with `status`
    };
    Kind kind{Kind::played};
    int status{};
    GameId other{};
};

/// One game, as the run loop sees it. What differs between the games' turns
/// is data and functions here, so the loop asks no game which it is.
struct RunRow {
    game_switch::GameShown shown{}; ///< what its menus and the Playing badge call it
    /// Gives its menus what the shell keeps for them: the profile, the
    /// player's folder, the other game's folder, Settings and what the
    /// Library's buttons do to a package. Null for a game whose own shell supplies them.
    void (*bind_menu)(GameTurn& turn){};
    /// Settles the folder and the words its start is given.
    void (*place)(GameTurn& turn){};
    /// Starts it, and returns when it closes or gives the turn up.
    TurnEnd (*start)(GameTurn& turn){};
};

/// Kingdoms' menus are drawn over the shell's own Settings and Library.
void bind_kingdoms_menu(GameTurn& turn) {
    const RunLoop& loop = turn.loop;
    if (loop.profile)
        turn.menu_profile = preference_file(loop.parsed.preferences_file);
    turn.player_files = launch_user_folder(loop.parsed);
    turn.menu.profile = turn.menu_profile.empty() ? nullptr : &turn.menu_profile;
    turn.menu.files = turn.player_files ? &*turn.player_files : nullptr;
    turn.menu.ta_folder = &loop.games.folders[Slot::totala];
    if (loop.profile && loop.attended)
        turn.hooks.choose_folder = GameLibrary::choose_folder;
    // Before the settings are read: going back to a kept version puts its own back.
    turn.hooks.updates = turn.updates.emplace(turn.options, turn.menu_profile).hooks();
    loop.games.open_settings(turn.options, loop.profile);
    turn.hooks.settings = &loop.games.stored;
    turn.hooks.bind_options = GameLibrary::bind_options;
    turn.hooks.system_language =
        &oa::data::languages::preferred_language(oa::platform::locale::preferred_locales());
    turn.hooks.language_asked = [] {
        return setup_menu_step() != oa::ui::first_run::Step::language;
    };
    turn.hooks.accept_settings = GameLibrary::accept_settings;
    turn.hooks.show_language = [](void*, std::string_view choice) {
        apply_interface_language(choice);
    };
    turn.hooks.show_pack_words = [](void*, std::span<const fs::path> folders) {
        show_pack_words(folders);
    };
    turn.hooks.setup_continues = [] { return setup_continues_in(GameId::kingdoms); };
    turn.hooks.setup_by_keys = [] { return setup_menu_by_keys(); };
    turn.hooks.game_content = loop.games.kingdoms_content_hooks();
    turn.hooks.restart = [](void* context, const fs::path& folder) {
        auto& games = *static_cast<GameLibrary*>(context);
        games.folders[games.playing] = folder;
        games.ask_for(games.playing);
    };
    turn.hooks.library_return = &loop.games.library_return;
    turn.hooks.pending_load = &loop.games.pending_load;
    turn.hooks.act_on_package = GameLibrary::act_on_package;
    turn.hooks.end_package_action = GameLibrary::end_package_action;
}

/// Kingdoms plays the Library's folder unless the command line named the
/// game, and is told of a skipped intro in its own words.
void place_kingdoms(GameTurn& turn) {
    const GameLibrary& games = turn.loop.games;
    if (turn.switched)
        turn.options.command_words.emplace_back("--skip-intro");
    if (!turn.loop.forced)
        turn.options.game_dir = games.folder(games.playing);
    else
        turn.options.game_dir_named = !turn.options.game_dir.empty();
}

/// Leaves the folder to the start, which mounts the managed copy with the
/// expansions the player has on, as a start from the desktop does. A folder or
/// a `--content` named here would play the base game without them.
///
/// The player asked for the full game, so a stored choice of its demo gives
/// way to it. The full game's own expansions stay as they were stored.
///
/// @param[in,out] options the start's options
/// @param use_profile the start reads and writes the player's preferences
void play_managed_totala(Options& options, bool use_profile) {
    namespace bundles = oa::data::content_bundles;
    const std::string_view full = game_row(GameId::totala).token;
    options.game_dir.clear();
    options.choose_game_dir = false;
    if (!options.content.empty() &&
        bundles::parse_content_argument(options.content).base_game != full)
        options.content.clear();
    if (!use_profile || !options.content.empty())
        return;
    const fs::path file = preference_file(options.preferences_file);
    auto values = oa::platform::preferences::load(file);
    if (keep_stored_base_game(values, full))
        oa::platform::preferences::save(file, values);
}

/// Total Annihilation plays the folder the command line or the picker gave,
/// asks for one a switch finds missing, and plays its managed copy with the
/// player's own choice of expansions.
void place_totala(GameTurn& turn) {
    const RunLoop& loop = turn.loop;
    const GameLibrary& games = loop.games;
    const GameRow& row = game_row(GameId::totala);
    Options& options = turn.options;
    if (turn.switched && options.game_dir.empty())
        options.choose_game_dir = true;
    if (use_playing_folder(false, turn.switched, loop.ask, loop.demo, options.game_dir.empty()))
        options.game_dir = games.folder(games.playing);
    if (games.playing == row.full && games.folders.found(row.game).managed &&
        (turn.switched || loop.ask))
        play_managed_totala(options, loop.profile);
    if (games.playing == row.demo) {
        options.mod_dir.clear();
        options.base_game = true;
    }
}

/// SDL's video for a headless check of the turned view (--check-live-renderer),
/// which opens no window: only through a display SDL_VIDEO_DRIVER names can it
/// reach a graphics card. Without a name the processor draws the view.
class CheckedVideo {
  public:

    explicit CheckedVideo(const Options& options)
        : started_(
              options.headless_check && options.check_live_renderer &&
              oa::platform::environment_value("SDL_VIDEO_DRIVER") &&
              SDL_InitSubSystem(SDL_INIT_VIDEO)
          ) {}

    ~CheckedVideo() {
        if (started_)
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    CheckedVideo(const CheckedVideo&) = delete;
    CheckedVideo& operator=(const CheckedVideo&) = delete;

  private:

    bool started_{};
};

/// Returns what the machine and the command line ask of the turned view.
///
/// @param options the start's options
/// @return the facts its pictures are made with
LiveMachine live_machine(const Options& options) {
    LiveMachine machine;
    machine.fail_check = options.fail_full_3d_check;
    machine.light = start_inputs(options, {}).light_machine;
    machine.draw_threads = options.draw_threads.value_or(
        oa::platform::job_pool::default_threads(oa::platform::processor_count())
    );
    return machine;
}

/// The renderer a start draws its battle with, and what draws the turned
/// view: the same for every game started through the start table.
struct StartedBattle {
    /// Reads the renderer, taking the command line's words for it out of
    /// those the game checks.
    ///
    /// @param[in,out] options the start's options
    explicit StartedBattle(Options& options)
        : own(battle_renderer_choice(options, choice)), video(options),
          live(live_machine(options)) {
        choice.live = live.hooks();
    }

    /// Returns the renderer the start is given, or null for a run that draws
    /// no battle.
    [[nodiscard]] const BattleRendererChoice* given() const noexcept {
        return own ? &choice : nullptr;
    }

    BattleRendererChoice choice{};
    bool own{};         ///< the run draws with `choice`
    CheckedVideo video; ///< closes after `live` has let go of its device
    LiveBattle live;
};

/// Sets Kingdoms up for a start that has no folder for it: in the setup's own
/// window, as Total Annihilation is, or on a device's Game files screen.
///
/// @param options the start's options
/// @param download brings its demo in
/// @param script a script's presses for the setup; null without them
/// @param paths the copy's destination
/// @param[out] selection the game and folder Play starts
/// @return true when the player chose Play
[[nodiscard]] bool choose_kingdoms_files(
    const Options& options,
    LibraryDemoDownload& download,
    const SetupScript* script,
    const game_files::ImportPaths& paths,
    game_files::LocatedInstall& selection
) {
    if (!options.check_game_files && !game_files_import_offered(game_files_hooks())) {
        HostDisplay host;
        host.initialize(options);
        SetupDisplay setup{host.window, host.renderer_host.renderer(), &host.renderer_host};
        setup.entry = SetupEntry::first_start;
        setup.games = {GameId::kingdoms};
        setup.demos = &download;
        setup.script = script;
        const SetupBefore end = run_setup_before_game(options, setup, true, {});
        if (end != SetupBefore::copied && end != SetupBefore::located)
            return false;
        const GameRow& row = game_row(GameId::kingdoms);
        const GameFolders found = installed_games(
            options, oa::platform::preferences::load(preference_file(options.preferences_file))
        );
        selection.folder = found[found[row.full].empty() ? row.demo : row.full];
        selection.game_id = row.token;
        if (selection.folder.empty())
            return false;
        keep_window_for_game(GameId::kingdoms);
        return true;
    }
    GameFilesScreenCheckHooks check;
    if constexpr (self_checks_built) {
        if (options.check_game_files) {
            set_game_files_hooks(
                kingdoms_check().install(path_to_utf8(fs::absolute(options.game_files_source)))
            );
            check = {&kingdoms_check(), KingdomsCheck::pass<GameFilesScreen>};
        }
    }
    select_tone_set(&oa::platform::kingdoms());
    // The screen refuses to add a game while an earlier copy's files are there.
    game_files::drop_unfinished_kingdoms_copy(paths.documents);
    HostDisplay display;
    display.initialize(options);
    const GameFilesScreenRequest request{
        .window = display.window,
        .renderer = display.renderer_host.renderer(),
        .host = &display.renderer_host,
        .paths = game_files::import_paths(
            paths.game_folder, data_folder_of(options).value_or(fs::path{})
        ),
        .version = game_files_version_text(),
        .preferences_file = options.preferences_file,
        .user_folder = paths.documents,
        .selection = &selection,
        .check = check,
    };
    return run_game_files_screen(request) == GameFilesEnd::play;
}

/// Starts Kingdoms through the start table, with the setup first when it has no
/// folder. A device's Game files may choose Total Annihilation in its place.
TurnEnd start_kingdoms(GameTurn& turn) {
    const RunLoop& loop = turn.loop;
    GameLibrary& games = loop.games;
    const GameRow& row = game_row(GameId::kingdoms);
    Options& options = turn.options;
    loop.extensions.deactivate(ExtensionGame::totala);
    set_game_files_overlay(nullptr);
    select_tone_set(&oa::platform::kingdoms());
    options.game = row.token;
    // As Total Annihilation's start does (run_totala): macOS and Windows count
    // an unconfirmed start before any game file is touched.
    if (guard_unconfirmed_start(loop.argc, loop.argv, options) == 0)
        return {.kind = TurnEnd::Kind::left};
    if (loop.startup.open_files(options))
        return {.kind = TurnEnd::Kind::left};
    // The menu keeps its canvas. The shell sizes the window and dialogs.
    if (options.window_resolution)
        std::erase(options.command_words, "--resolution");
    apply_stored_interface_language(options);
    // What a stop left half done in the player's folder, before the mod is
    // looked for. A run nobody watches does so only in a folder it was given.
    if (loop.attended || options.user_folder || options.preferences_file)
        recover_package_installs(options);
    games.place_waiting_files();
    bool cancelled = false;
    StartedBattle battle(options);
    games.battle_renderer = &battle.choice;
    // A native check can answer Settings' folder picker on the dummy display.
    std::optional<GameFilesHooks> saved_hooks;
    if constexpr (self_checks_built) {
        if (options.user_folder && options.preferences_file && !options.input_events.empty()) {
            const auto source = events_member(options.input_events, "copy_from");
            if (source && source->string()) {
                saved_hooks = game_files_hooks();
                set_game_files_hooks(kingdoms_check().install(*source->string()));
            }
        }
    }
    std::optional<int> result = game_files::start_named_game(
        options,
        loop.starts,
        game_files_hooks(),
        loop.forced ? oa::platform::environment_value(row.environment).value_or("") : "",
        [&](const Options& start,
            const game_files::ImportPaths& paths,
            game_files::LocatedInstall& selected) {
            cancelled =
                !choose_kingdoms_files(start, games.download, games.setup_input, paths, selected);
            if (!cancelled && selected.game_id == row.token) {
                const DemoRelease& demo = *row.demo_files;
                games.playing =
                    archive_matches(selected.folder / std::string(demo.archive_name), demo)
                        ? row.demo
                        : row.full;
                games.folders[games.playing] = selected.folder;
            }
            return !cancelled;
        },
        std::cout,
        battle.given(),
        records_place(options)
    );
    if (saved_hooks)
        set_game_files_hooks(*saved_hooks);
    games.battle_renderer = nullptr;
    games.leave_removal();
    // The outgoing game has now closed the archives of the mod being replaced.
    package_install::ChangeOptions change{};
    change.hooks.wait = wait_pumping;
    package_install::finish_pending_change(change);
    games.place_waiting_files();
    if (cancelled) {
        game_switch::set_switch_hooks({});
        automation::finish_status_lines(0);
        return {.kind = TurnEnd::Kind::left};
    }
    if (result)
        result = game_files_status(options, *result);
    if (!options.remote_controlled)
        loop.parsed.input_events.clear();
    if (!result)
        return {.kind = TurnEnd::Kind::other, .other = GameId::totala};
    return {.status = *result};
}

/// Runs Total Annihilation's own shell, with its extensions and its Game
/// files query back in place after another game.
TurnEnd start_totala(GameTurn& turn) {
    const RunLoop& loop = turn.loop;
    Options& options = turn.options;
    if (!options.terrain_map.empty()) {
        game_switch::set_switch_hooks({});
        std::cerr << "--terrain requires --game kingdoms.\n";
        return {.kind = TurnEnd::Kind::left, .status = 2};
    }
    if (!options.input_events.empty() && !loop.scripted_choice && !options.remote_controlled)
        throw std::runtime_error("--input-events is taken only by a game that reads it");
    if (turn.switched || turn.taken_over) {
        loop.extensions.activate(ExtensionGame::totala);
        set_game_files_overlay(loop.overlay);
    }
    options.input_events.clear();
    return {
        .status = run_totala(
            loop.games,
            loop.startup,
            loop.argc,
            loop.argv,
            options,
            loop.extensions,
            loop.process_started_ms
        )
    };
}

/// Returns a game's part of the run loop.
///
/// @param game the game
/// @return its row, in the order of game_row's
const RunRow& run_row(GameId game) noexcept {
    static constexpr std::array<RunRow, game_count> rows{{
        {.shown = game_switch::GameShown::totala, .place = place_totala, .start = start_totala},
        {.shown = game_switch::GameShown::kingdoms,
         .bind_menu = bind_kingdoms_menu,
         .place = place_kingdoms,
         .start = start_kingdoms},
    }};
    return rows[static_cast<std::size_t>(game)];
}

/// Tells whether the run loop has a row for a registered game: this program
/// then looks for its data, offers it and remembers it.
///
/// @param start the registered game
/// @return false for a game only the command line can name
bool run_loop_plays(const GameStart& start) {
    return std::ranges::any_of(all_games, [&](GameId game) {
        return game_row(game).token == start.id;
    });
}

/// Starts a registered game the run loop has no row for, with the facts
/// every start is given. No folder is looked for, no picker or Library offers
/// it, and it is not remembered as the game played last.
///
/// @param options the command line, which names the game
/// @param starts the games this build can start
/// @param extensions the extensions, of which only the shell's stay active
/// @return the program's exit status
int start_unlisted_game(
    Options options, std::span<const GameStart> starts, ExtensionList& extensions
) {
    extensions.deactivate(ExtensionGame::totala);
    set_game_files_overlay(nullptr);
    // The command line chose this game, so the Library offers no other.
    game_switch::SwitchHooks hooks;
    hooks.request.command_line_chose = true;
    game_switch::set_switch_hooks(hooks);
    const StartedBattle battle(options);
    const auto status = game_files::start_named_game(
        options,
        starts,
        game_files_hooks(),
        {},
        [](const Options&, const game_files::ImportPaths&, game_files::LocatedInstall&) {
            return false;
        },
        std::cout,
        battle.given(),
        records_place(options)
    );
    game_switch::set_switch_hooks({});
    if (!status)
        throw std::runtime_error("This build cannot start " + options.game + ".");
    automation::finish_status_lines(*status);
    return *status;
}

/// Tells whether this build can start every game. One that starts a single
/// game looks for no other and shows no picker.
///
/// @param starts the games this build can start
/// @return true when each game's token names a start
bool every_game_starts(std::span<const GameStart> starts) {
    return std::ranges::all_of(all_games, [&](GameId game) {
        return find_game_start(starts, game_row(game).token) != nullptr;
    });
}

/// Returns the game a launch goes straight to because the search of this
/// machine discovered it while the usual game is missing. The picker, a named
/// game or folder and a remembered game come first.
///
/// @param folders the installations found
/// @param facts how the launch was made; its two install facts are filled here
/// @return the discovered game; nothing when the launch starts as usual
std::optional<GameId> discovered_alone(const GameFolders& folders, menus::Discovery facts) {
    facts.has_ta = !folders[game_row(usual_game).full].empty();
    for (const GameId game : all_games) {
        facts.found_kingdoms = game != usual_game && folders.found(game).discovered;
        if (facts.start_kingdoms())
            return game;
    }
    return std::nullopt;
}

} // namespace

void note_launch_frame() {
    LaunchFrame& shown = launch_frame();
    if (shown.shown)
        return;
    shown.shown = true;
    oa::platform::log_files::note_timing("window first frame");
}

void pump_launch_window() {
    LaunchFrame& shown = launch_frame();
    if (!shown.shown || shown.released || shown.renderer == nullptr)
        return;
    SDL_Event event;
    InputEvent input;
    while (shown.game != nullptr && shown.game->poll(event, input, 0)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            std::ignore = SDL_PushEvent(&event);
            break;
        }
        if (event.type == SDL_EVENT_WINDOW_EXPOSED || event.type == SDL_EVENT_WINDOW_RESIZED)
            shown.game->redraw_wait();
    }
    draw_launch_frame();
}

void release_launch_window() {
    launch_frame().released = true;
}

} // namespace oa::app

using namespace oa::app;

int main(int argc, char** argv) {
    const uint32_t process_started_ms = oa::platform::tick_ms();
    // --version prints one line and leaves before the log folder, the
    // preferences, the game data or a window are touched. Other options on
    // the same line are not read.
    if (version_argument_present(argc, argv))
        write_startup_line(running_engine_version_line());
#if defined(SDL_PLATFORM_MACOS) && SDL_VERSION_ATLEAST(3, 4, 0)
    // A held key repeats while text is typed, as on the other systems,
    // rather than opening macOS's accents menu. SDL reads the hint once, as
    // its video first starts, for the folder dialog or the window; an
    // environment variable of the hint's name decides instead.
    std::ignore = SDL_SetHint(SDL_HINT_MAC_PRESS_AND_HOLD, "0");
#endif
    // The folder the program keeps its log beside, asked of the system rather
    // than of SDL: SDL_GetBasePath() answers with nothing where its own path
    // discovery cannot run, and this wants a folder here regardless.
    error_log_folder = oa::platform::error_log_directory(oa::platform::program_directory().c_str());
    std::set_new_handler(handle_out_of_memory);
    oa::base::float_precision::program_float_control().hooks.changed = report_float_control_change;
    namespace automation = oa::app::automation;
    try {
        // A window kept for a part that never came closes with the program.
        struct DropKeptWindow {
            ~DropKeptWindow() { drop_parked_window(); }
        } drop_kept_window;

        // Shell extensions, and Total Annihilation's, fill their tables before
        // the command line is parsed. The runtime gets the table that
        // combines them. The reference stays valid when the list activates
        // that game again: the combined table is updated in place.
        ExtensionList extensions(registered_extensions());
        const ShellExtension& shell = extensions.shell();
        // A launch piped in on standard input is read when no launch file is
        // named (cat host.oalaunch | open-annihilation).
        allow_piped_launch();
        Options parsed = parse_options(argc, argv, shell);
        parsed.engine_build = OA_ENGINE_BUILD;
        if (const auto warning = retired_renderer_warning(parsed); !warning.empty())
            std::cerr << warning << '\n';
        namespace prefs = oa::platform::preferences;
        const auto starts = registered_game_starts();
        // An invitation, a direct battle room and a recording already name
        // their game. Do not redirect one to the last game or wait for a
        // menu choice before the other players can connect.
        const auto& net = netgame_context().options;
        if (parsed.game.empty() &&
            (window_waits_for_launch() || netgame::opened_launch_waiting() ||
             net.direct_game.kind != oa::ui::frontend_multiplayer::DirectGame::Kind::none ||
             !net.opened_launch_check_file.empty() || !net.play_demo.empty() ||
             parsed.print_profile || parsed.choose_game_dir))
            parsed.game = "totala";
        const bool forced = !parsed.game.empty();
        const auto* named = forced ? find_game_start(starts, parsed.game) : nullptr;
        if (forced && !named)
            throw std::runtime_error("--game must be " + game_start_ids(starts));
        if (named && !run_loop_plays(*named))
            return start_unlisted_game(std::move(parsed), starts, extensions);
        const bool attended = !parsed.unattended && !parsed.headless_check &&
                              !parsed.remote_controlled && !unattended_display();
        const auto events =
            forced ? std::vector<automation::InputEvent>{} : choice_events(parsed.input_events);
        const SetupScript setup_input = setup_script(parsed.input_events);
        const SetupScript* const setup_presses =
            setup_input.events.empty() ? nullptr : &setup_input;
        const bool interactive =
            attended || parsed.remote_controlled || !parsed.input_events.empty();
        const bool profile = !parsed.check_game_restart && !parsed.check_game_switch &&
                             !parsed.check_game_files &&
                             (attended || parsed.preferences_file.has_value());
        if (profile)
            move_old_settings(preference_file(parsed.preferences_file));
        prefs::Values values;
        if (profile && !forced) {
            try {
                values = prefs::load(preference_file(parsed.preferences_file));
            } catch (const std::exception&) {
                // The regular start reports a damaged preferences file.
            }
        }
        std::optional<GameId> remembered;
        auto last = prefs::last_game(values);
        if (last)
            remembered = game_last_played(*last);
        const bool every_game = every_game_starts(starts);
        GameFolders folders;
        if ((interactive || remembered || parsed.check_library) &&
            (!parsed.check_game_files || !events.empty()) && every_game) {
            auto discovery = parsed;
            // A folder named beside another game is that game's, and the
            // usual game's search does not take it.
            if (forced && named->id != game_row(usual_game).token)
                discovery.game_dir.clear();
            folders = installed_games(discovery, values);
        }
        LibraryDemoDownload download(parsed);
        bool set_up_two = false;
        if (!forced && profile && (attended || setup_presses != nullptr) && folders.none() &&
            first_start_allowed(parsed) && every_game) {
            HostDisplay host;
            if (first_start(host, parsed, download, setup_presses) == SetupBefore::quit)
                return 0;
            // Two games lead to the picker below; one starts at once.
            const auto file = preference_file(parsed.preferences_file);
            values = prefs::load(file);
            folders = installed_games(parsed, values);
            const auto set_up = [&folders](GameId game) { return playable(folders, game); };
            const auto ready = std::ranges::count_if(all_games, set_up);
            set_up_two = ready > 1;
            if (ready == 1) {
                const GameId only = *std::ranges::find_if(all_games, set_up);
                const auto& row = game_row(only);
                prefs::remember_last_game(
                    values, folders[row.full].empty() ? row.demo_id : row.token
                );
                prefs::save(file, values);
                last = prefs::last_game(values);
                remembered = only;
                keep_window_for_game(only);
            } else
                keep_window_for_next_screen();
        }
        const bool both = every_game_installed(folders);
        const auto choice = choose_start(
            named ? named->id : std::string_view{}, remembered, both, attended || !events.empty()
        );
        // With only one discovered game there is no picker. Announce its
        // folder once, on that first menu, never on a switch from the Library.
        const auto discovered_game = discovered_alone(
            folders,
            {.interactive = attended || (parsed.preferences_file && !parsed.input_events.empty() &&
                                         events.empty()),
             .forced = forced,
             .remembered = remembered.has_value(),
             .explicit_folder = !parsed.game_dir.empty()}
        );
        const bool discovered = discovered_game.has_value();
        GameId game = discovered_game.value_or(game_chosen(choice));
        const auto last_demo = [&last, &folders](GameId played) {
            return demo_last_played(folders, played, last.value_or(std::string{}));
        };
        // Let the player locate a missing game or play the other one.
        const bool missing_last =
            remembered && folders[game_row(*remembered).full].empty() && !last_demo(*remembered);
        const bool ask = choice == StartChoice::ask || set_up_two ||
                         ((missing_last || (!remembered && !events.empty())) &&
                          (attended || !events.empty()) && every_game);
        bool picked_demo = false;
        bool open_files = false;
        bool open_installer = false;
        if (ask) {
            const auto picked = pick_game(parsed, folders, events, set_up_two);
            if (!picked)
                return 0;
            else
                take_the_choice(*picked, game, picked_demo, open_files, open_installer);
        }
        // Locate, and Play the Demo with no demo, open the game files screen.
        // This start does not mount a full install in that screen's place.
        if (open_files || open_installer)
            leave_out_full_install(folders, game, parsed.game_dir);
        if (open_installer)
            parsed.game_files_route = GameFilesRoute::demo;
        const GameRow& starting = game_row(game);
        const bool demo =
            ask ? picked_demo
                : starting.starts_demo(
                      starting,
                      folders,
                      {.folder = parsed.game_dir, .named = forced, .demo_last = last_demo(game)}
                  );
        GameLibrary games{
            std::move(folders),
            demo ? starting.demo : starting.full,
            {},
            download,
            parsed,
            attended,
            setup_presses
        };
        ProcessStartup startup;
        const RunLoop loop{
            .games = games,
            .parsed = parsed,
            .starts = starts,
            .extensions = extensions,
            .startup = startup,
            .overlay = game_files_overlay_query(),
            .argc = argc,
            .argv = argv,
            .process_started_ms = process_started_ms,
            .forced = forced,
            .profile = profile,
            .attended = attended,
            .ask = ask,
            .demo = demo,
            .scripted_choice = !events.empty()
        };
        bool switched = false;
        for (;;) {
            games.requested.reset();
            apply_float_mode(game);
            const RunRow& run = run_row(game);
            GameTurn turn{.loop = loop, .options = parsed, .switched = switched};
            turn.menu = {
                .both_installed = every_game_installed(games.folders),
                .command_line_chose = forced,
                .phone = kTouchFirst,
                .playing = run.shown,
                .found_from = discovered && !ask && !switched
                                  ? std::string_view(games.folders.found(game).from)
                                  : std::string_view{}
            };
            turn.hooks = {
                .context = &games,
                .read = GameLibrary::read,
                .installed = [](
                                 void* context, Slot slot
                             ) { return static_cast<const GameLibrary*>(context)->folder(slot); },
                .press = GameLibrary::press
            };
            if (parsed.window_resolution) {
                // The size of the run's window, whichever game opens it. The
                // other game's menus keep their canvas and are scaled to it.
                turn.hooks.viewport = {parsed.match_width, parsed.match_height};
            }
            // What HostDisplay::initialize reads of the command line for its
            // window's pixel density, for the other game's window.
            turn.hooks.density = {
                .flag = parsed.hardware_acceleration,
                .platform_native = parsed.native_density_windows,
                .asked = parsed.native_density,
                .unattended = parsed.unattended,
                .capture = !parsed.capture_video.empty()
            };
            // As the other game's window does (HostDisplay::initialize).
            turn.hooks.remember_window = !parsed.unattended && !parsed.window_resolution &&
                                         parsed.launch.display_option == 0;
            // The shell reads the result of an update as it binds the menu.
            // Only the first game should apply it.
            if (switched) {
                turn.options.updated_from.reset();
                turn.options.rolled_back_from.reset();
            }
            if (run.bind_menu)
                run.bind_menu(turn);
            turn.hooks.request = turn.menu;
            game_switch::set_switch_hooks(turn.hooks);
            if (switched) {
                turn.options.skip_intro = true;
                turn.options.command_words.clear();
                turn.options.game_dir = games.folder(games.playing);
            }
            run.place(turn);
            TurnEnd end = run.start(turn);
            if (end.kind == TurnEnd::Kind::other) {
                // The game that takes the turn over keeps its own settings
                // and packages; the menu's other hooks stay as they are.
                game = end.other;
                apply_float_mode(game);
                turn.taken_over = true;
                turn.menu.playing = run_row(game).shown;
                games.playing = game_row(game).full;
                turn.hooks.request = turn.menu;
                turn.hooks.settings = nullptr;
                turn.hooks.bind_options = nullptr;
                turn.hooks.accept_settings = nullptr;
                turn.hooks.show_language = nullptr;
                turn.hooks.show_pack_words = nullptr;
                turn.hooks.game_content = {};
                turn.hooks.updates = {};
                turn.hooks.restart = nullptr;
                turn.hooks.act_on_package = nullptr;
                turn.hooks.end_package_action = nullptr;
                game_switch::set_switch_hooks(turn.hooks);
                end = run_row(game).start(turn);
            }
            if (end.kind == TurnEnd::Kind::left)
                return end.status;
            game_switch::set_switch_hooks({});
            if (!float_mode_is_active(game))
                throw std::runtime_error("The game changed its floating-point precision");
            if (end.status != 0) {
                automation::finish_status_lines(end.status);
                return end.status;
            }
            if (profile && !forced &&
                (attended || discovered || switched || games.requested || ask)) {
                const auto file = preference_file(parsed.preferences_file);
                auto saved = prefs::load(file);
                const auto& row = game_row(game);
                prefs::remember_last_game(
                    saved, games.playing == row.demo ? row.demo_id : row.token
                );
                prefs::save(file, saved);
            }
            if (!games.requested) {
                // The game played last is stored, so the helper starts it again.
                const int status = turn.updates && !turn.taken_over ? turn.updates->finish() : 0;
                automation::finish_status_lines(status);
                return status;
            }
            // A capture is of one game: that game made its video as it closed.
            if (!parsed.capture_video.empty()) {
                std::cout << "video capture: it ends with the switch of game; the game that "
                             "starts now is not captured\n";
                parsed.capture_video.clear();
            }
            games.playing = *games.requested;
            game = game_of(games.playing);
            switched = true;
        }
    } catch (const netgame::LaunchRefusal& error) {
        // A launch refused once the status lines began ends them with an
        // exit line, before the refusal is reported.
        automation::finish_refused_status_lines(kLaunchRefusedStatus);
        report_fatal(error.what());
        return kLaunchRefusedStatus;
    } catch (const fs::filesystem_error& error) {
        // A path longer than the system opens is reported with its length,
        // the limit and what to do.
        const auto reason = error.code() == std::errc::filename_too_long
                                ? path_length_problem(error.path1())
                                : std::string();
        automation::finish_status_lines(1);
        report_fatal(
            reason.empty() ? std::string(error.what()) : path_to_utf8(error.path1()) + ": " + reason
        );
        return 1;
    } catch (const std::exception& error) {
        automation::finish_status_lines(1);
        report_fatal(error.what());
        return 1;
    }
}
