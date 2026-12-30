// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/host_display.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/input_hints.hpp"
#include "oa/app/shell/kept_window.hpp"
#include "oa/app/shell/platform_hooks.hpp"
#include "oa/app/shell/video_capture.hpp"
#include "oa/app/startup/graphics_card.hpp"
#include "oa/app/startup/launch_window.hpp"
#include "oa/app/startup/mod_install_watch.hpp"
#include "oa/app/startup/start_settings.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/platform/log_files.hpp"
#include "oa/platform/machine.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/platform/system.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

namespace oa::app {

namespace {

/// Whether the build's touch controls are on from the start.
constexpr bool kTouchFirst = OA_TOUCH_FIRST != 0;

/// Refuses every render driver but SDL's software renderer.
///
/// @param driver SDL's name for the render driver
/// @return true for every driver but software
bool refuse_all_but_software(void*, std::string_view driver) {
    return driver != oa::platform::render_probe::software_renderer;
}

} // namespace

RecordsPlace records_place(const StartOptions& options) {
    RecordsPlace place;
    place.engine_build = options.engine_build;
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

void HostDisplay::start_video(const StartOptions& options) {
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

void HostDisplay::initialize(const StartOptions& options) {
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
        std::cerr << "open-annihilation: the window's place is not kept: " << error.what() << '\n';
    }
    frame_start.stored = start.screen_size;
    frame_start.fallback = default_window_size(desktop, steam_game_mode);
    if (options.window_resolution)
        frame_start.resolution = {options.match_width, options.match_height};
    // -df is full screen for this run, and -d a window; neither is remembered.
    frame_start.command_line = !options.window_mode_named  ? PlaceOverride::none
                               : options.start_full_screen ? PlaceOverride::full_screen
                                                           : PlaceOverride::window;
    frame_start.start_full_screen = options.start_full_screen;
    WindowStartRequest request_window;
    const WindowStart opening = frames->window_start(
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
    const bool command_line = options.window_mode_named || options.window_resolution;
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
    if (options.refuse_render_drivers)
        open.host_faults.refuse_driver = refuse_all_but_software;
    game.open("Open Annihilation", opening, open);
    window = game.window();
    TierRequest request;
    request.flag = options.hardware_acceleration;
    request.force_capable = options.force_capable;
    request.players_own_profile = !options.preferences_file.has_value();
    request.setting = start.hardware_acceleration;
    request.renderer = options.renderer.value_or(start.renderer);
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
    draw_launch_frame(renderer_host.renderer(), game);
    oa::platform::log_files::note_timing_span("display and renderer probe", probe_began);
}

HostDisplay::~HostDisplay() {
    forget_launch_frame();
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

} // namespace oa::app
