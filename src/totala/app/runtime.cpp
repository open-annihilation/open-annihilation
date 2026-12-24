// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runtime construction, main loop and screen loading.
#include "oa/app/runtime.hpp"
#include "bench.hpp"
#include "oa_layer.hpp"
#include "photo_state.hpp"
#include "oa/app/netgame/launch_file.hpp"
#include "renderer_effect_events.hpp"
#include "oa/app/view_rules.hpp"
#include "oa/data/defs/layout.hpp"
#include "map_picture_state.hpp"
#include "oa/data/defs/asset_files.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/hook_call.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/script_faults.hpp"
#include "match_clock.hpp"
#include "oa/sim/scenario/outcome.hpp"
#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/render_host.hpp"
#include "render_run.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/data/defs/version.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/media/intro_player.hpp"
#include "oa/platform/app_loop.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/platform/log_files.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/ui/gui_input/gadget_panel.hpp"
#include "oa/ui/gui_input/tab_order.hpp"
#include "oa/ui/kit/text.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <system_error>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

/// Tells whether a queued event moves the pointer on from a move held
/// before it, so that the two are taken as one: a move of the same mouse
/// over the same window with the same buttons held.
///
/// @param held the move held
/// @param next the event queued after it
/// @return true when the event is such a move
bool moves_on_from(const SDL_MouseMotionEvent& held, const SDL_Event& next) noexcept {
    return next.type == SDL_EVENT_MOUSE_MOTION && next.motion.which == held.which &&
           next.motion.windowID == held.windowID && next.motion.state == held.state;
}

/// The window a movie plays in, so Alt+Enter and a lost device are handled.
struct IntroWindow {
    SDL_Window* window{};
    SDL_Renderer* renderer{};
    RendererHost* host{};
    FullScreenSwitch* full_screen{};
};

/// Plays one movie file and writes the intro line.
///
/// @param options the parsed command line
/// @param path the movie file
/// @param snapshot true when the intro movie may write --snapshot
/// @param shown the window; null for a headless run
void play_intro_file(
    const Options& options, const fs::path& path, bool snapshot, IntroWindow* shown
) {
    if (!fs::exists(path)) {
        std::cerr << "intro missing: " << path_to_utf8(path) << '\n';
        return;
    }
    auto opened = oa::media::IntroPlayer::open(path);
    if (!opened) {
        std::cerr << "intro skip " << path_to_utf8(path.filename()) << ": " << opened.error << '\n';
        return;
    }
    oa::media::PlaybackOptions playback;
    playback.headless_check = options.headless_check;
    playback.frame_limit = options.frame_limit.value_or(0);
    playback.play_audio = !options.headless_check && !options.mute;
    if (shown != nullptr && shown->window != nullptr) {
        playback.window = shown->window;
        playback.renderer = shown->host != nullptr ? shown->host->renderer() : shown->renderer;
        playback.hooks.context = shown;
        // The movie player does not hand its events on, so whether Alt+Enter
        // took one does not matter. A lost device is noted for after the movie.
        playback.hooks.window_event = [](void* context, const SDL_Event& event) {
            auto& display = *static_cast<IntroWindow*>(context);
            if (display.host != nullptr && display.host->take_event(event))
                return;
            if (display.full_screen != nullptr)
                std::ignore = take_full_screen_event(display.window, *display.full_screen, event);
        };
    }
    if (snapshot)
        playback.snapshot_path = options.snapshot;
    auto result = opened.player->play(playback);
    if (shown != nullptr && shown->host != nullptr)
        shown->host->service();
    if (!result.ok()) {
        std::cerr << "intro " << path_to_utf8(path.filename()) << ": " << result.error << '\n';
        return;
    }
    std::cout << "intro " << path_to_utf8(path.filename()) << ": decoded " << result.decoded_frames
              << " frame(s)" << (result.skipped ? ", skipped\n" : "\n");
}

} // namespace

void play_intro_movies(
    const Options& options,
    SDL_Window* window,
    SDL_Renderer* renderer,
    RendererHost* host,
    FullScreenSwitch* full_screen
) {
    // The game's -c, -n and -y switches skip the movies too. This path does
    // not read PlayMovie: a start without the setup still plays the movies
    // every time, and 3.1c plays them under those switches while PlayMovie
    // is set. A switch that skips them is what leaves them unplayed.
    if (options.skip_intro || options.launch.skip_intro != 0)
        return;
    // The logo movie, then the intro. The mod profile names each file
    // (media.movies), and an empty name plays none there. A mod folder's
    // movie replaces the game folder's.
    const oa::AssetStore folders(options.game_folders);
    IntroWindow shown{window, renderer, host, full_screen};
    IntroWindow* place = window != nullptr ? &shown : nullptr;
    const auto play = [&](std::string_view name, bool snapshot) {
        if (name.empty())
            return;
        const auto found = folders.loose_file(std::string("Data/") + std::string(name));
        play_intro_file(
            options, found ? *found : options.game_dir / "Data" / std::string(name), snapshot, place
        );
    };
    const oa::data::mod_profile::MediaMovies base_movies{};
    const auto& movies = options.mod_profile ? options.mod_profile->media.movies : base_movies;
    play(movies.logo, false);
    play(movies.intro, true);
    // The movies present on the game's renderer.
    oa::base::float_precision::restore_program_float_control();
}

bool setup_shows_over_menu(const Options& options) {
    namespace first_run = oa::ui::first_run;
    first_run::GateFacts facts;
    facts.force = options.first_run;
    try {
        // An unattended run reads a preferences file only when it was given one.
        if (!options.unattended || options.preferences_file) {
            const fs::path file = preference_file(options.preferences_file);
            std::error_code error;
            if (fs::exists(file, error) && !error) {
                const oa::platform::preferences::Values values =
                    oa::platform::preferences::load(file);
                const auto found = values.find(std::string(first_run::preference_key));
                if (found != values.end()) {
                    facts.done = oa::ui::engine_settings::language_notice_trim(found->second) ==
                                 first_run::preference_done;
                }
            }
        }
    } catch (const std::exception&) {
        facts.done = false;
    }
    facts.headless_check = options.headless_check;
    facts.preferences_file = options.preferences_file.has_value();
    facts.benchmark = options.benchmark_frames.has_value();
    facts.stage = !options.stage_file.empty();
    facts.fark = options.remote_controlled;
    const char* driver = SDL_WasInit(SDL_INIT_VIDEO) != 0 ? SDL_GetCurrentVideoDriver() : nullptr;
    if (driver == nullptr)
        driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    const char* ci = SDL_getenv("CI");
    facts.unattended =
        options.unattended || unattended_environment(
                                  ci == nullptr ? std::string_view{} : std::string_view(ci),
                                  driver == nullptr ? std::string_view{} : std::string_view(driver)
                              );
    return first_run::decide(facts) == first_run::Hold::show;
}

void Runtime::destroy_render_run(RenderRun* run) noexcept {
    delete run;
}

namespace {

/// The longest the idle loop waits for an event while it looks for a second
/// start's mod packages, in milliseconds.
constexpr int32_t kHandoffWaitMs = 1000;

// Names a built-in screen in the headless check's output.
[[nodiscard]] std::string_view screen_label(Screen screen) {
    switch (screen) {
    case Screen::main_menu:
        return "main menu";
    case Screen::single_player:
        return "single player";
    case Screen::skirmish:
        return "skirmish";
    case Screen::map_selection:
        return "map selection";
    case Screen::loading:
        return "loading";
    case Screen::match:
        return "match";
    case Screen::options:
        return "options";
    case Screen::sound:
        return "sound";
    case Screen::visuals:
        return "visuals";
    case Screen::speeds:
        return "speeds";
    case Screen::music:
        return "music";
    case Screen::new_campaign:
        return "new campaign";
    case Screen::any_mission:
        return "any mission";
    case Screen::load_game:
        return "load game";
    case Screen::campaign_end:
        return "campaign end";
    case Screen::briefing:
        return "briefing";
    }
    return "unnamed screen";
}

// The screen change whose first frame has not been presented yet.
struct ScreenChange {
    std::string name;
    uint32_t began_ms = 0;
    bool open = false;
};

ScreenChange& screen_change() {
    static ScreenChange change;
    return change;
}

bool& main_menu_phase_logged() {
    static bool logged = false;
    return logged;
}

// The main menu's screen-change first frame, so a later change that replaced
// the pending name does not drop it and a finished one is not written twice.
bool& menu_screen_framed() {
    static bool framed = false;
    return framed;
}

/// Returns the record of a frontend panel that holds the keyboard focus.
///
/// The panel is loaded as its loader loads it, undrawn, with its records
/// where its GUI file has them: at their root's corner. With `from` -1 the
/// focus is the loader's, passed on to the next record when the panel's
/// setup hid it; otherwise it moves from `from` as focus_nearest() moves it.
///
/// @param source the panel's records as the screen holds them
/// @param from the record holding the focus, or -1 for the loader's
/// @param direction where the focus moves from `from`
/// @return the record, or -1 for none
int32_t frontend_panel_focus(
    const oa::ui::gui_layout::Layout& source,
    int32_t from = -1,
    oa::ui::gui_input::FocusDirection direction = oa::ui::gui_input::FocusDirection::next
) {
    namespace gui = oa::ui::gui_input;
    if (source.gadgets.empty())
        return -1;
    auto layout = source;
    const auto& root = layout.gadgets.front().common;
    for (std::size_t index = 1; index < layout.gadgets.size(); ++index) {
        auto& common = layout.gadgets[index].common;
        if (common.width <= 0 || common.height <= 0)
            continue;
        common.x = static_cast<int16_t>(common.x - root.x);
        common.y = static_cast<int16_t>(common.y - root.y);
    }
    gui::GadgetPanel panel;
    gui::init_gadget_panel(panel);
    auto* owner = gui::load_panel(panel, layout, root.name, gui::panel_flag::no_draw);
    if (owner == nullptr)
        return -1;
    const auto shown = [&source](int32_t index) {
        return index > 0 && static_cast<std::size_t>(index) < source.gadgets.size() &&
               source.gadgets[static_cast<std::size_t>(index)].common.active != 0;
    };
    if (from >= 0) {
        owner->focus = from;
        gui::focus_nearest(panel, direction);
    } else if (owner->focus > 0 && !shown(owner->focus)) {
        gui::focus_nearest(panel, gui::FocusDirection::next);
    }
    return owner->focus > 0 && static_cast<std::size_t>(owner->focus) < source.gadgets.size()
               ? owner->focus
               : -1;
}

/// Holds a panel's root at 0,0 while it lives, and puts it back after.
class PanelAtCorner {
  public:

    /// Moves the root to 0,0.
    ///
    /// @param root the root's record
    explicit PanelAtCorner(oa::ui::gui_layout::CommonFields& root)
        : root_(root), x_(std::exchange(root.x, int16_t{0})),
          y_(std::exchange(root.y, int16_t{0})) {}

    PanelAtCorner(const PanelAtCorner&) = delete;
    PanelAtCorner& operator=(const PanelAtCorner&) = delete;

    /// Puts the root back.
    ~PanelAtCorner() {
        root_.x = x_;
        root_.y = y_;
    }

  private:

    oa::ui::gui_layout::CommonFields& root_; ///< the root's record
    int16_t x_{};                            ///< its column
    int16_t y_{};                            ///< its row
};

} // namespace

void Runtime::begin_screen_change(std::string_view name) {
    ScreenChange& change = screen_change();
    change.name.assign(name.begin(), name.end());
    change.began_ms = oa::platform::tick_ms();
    change.open = true;
    std::string phase = "screen ";
    phase.append(name);
    phase.append(" begin");
    oa::platform::log_files::note_timing(phase);
}

void Runtime::finish_screen_change(std::string_view name) {
    ScreenChange& change = screen_change();
    if (!change.open || change.name != name)
        return;
    std::string phase = "screen ";
    phase.append(name);
    phase.append(" first frame");
    oa::platform::log_files::note_timing_span(phase, change.began_ms);
    change.open = false;
    if (name == "main menu")
        menu_screen_framed() = true;
}

void Runtime::note_shown_frame() {
    note_launch_frame();
    finish_screen_change(screen_label(screen_));
    if (screen_ == Screen::main_menu && !mutator_crash_offered_)
        offer_mutator_crash_question();
    if (screen_ == Screen::main_menu && !main_menu_phase_logged()) {
        main_menu_phase_logged() = true;
        oa::platform::log_files::note_timing("main menu first frame");
        if (!menu_screen_framed()) {
            oa::platform::log_files::note_timing("screen main menu first frame");
            menu_screen_framed() = true;
        }
    }
}

Runtime::Runtime(
    Options options,
    oa::AssetStore& assets,
    const Extension& extension,
    GameWindow* window,
    const ShellExtension& shell
)
    : options_(std::move(options)), assets_(assets), extension_(extension), shell_(shell),
      unit_sound_catalog_(oa::audio::game_audio::UnitSoundCatalog::load(assets)),
      audio_player_(assets), offline_effects_(effect_boundary_, effect_boundary_) {
    // The C library's generator draws the choices made outside the
    // simulation, such as random start positions and the battle room's
    // random picks. Each start of the game seeds it from the clock, so they
    // differ from one start to the next; a run with a fixed clock or a seed
    // keeps the generator's first sequence, so its choices repeat.
    if (!options_.seed && !options_.fixed_clock) {
        const auto counter =
            static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        std::srand(static_cast<unsigned>(counter) ^ static_cast<unsigned>(counter >> 32U));
    }
    // The capacities a mod's profile set, before anything reads them.
    if (options_.mod_profile)
        limits_ = options_.mod_profile->limits;
    if (extension_.frontend_game == nullptr)
        frontend_game_ = std::make_unique<oa::Game>();
    if (const uint32_t draw_threads = options_.draw_threads.value_or(
            oa::platform::job_pool::default_threads(oa::platform::processor_count())
        );
        draw_threads > 1)
        draw_pool_ = std::make_unique<oa::platform::job_pool::Pool>(draw_threads);
    if (window != nullptr && window->is_open()) {
        sdl_.game = window;
        sdl_.window = window->window();
        sdl_.renderer = window->renderer();
        sdl_.borrowed = true;
        if (window->host() != nullptr) {
            render_run_.reset(new RenderRun{window->host()});
            take_renderer_names(
                window->host()->facts().renderer, stats_adapter_name(window->host()->facts())
            );
        }
    }
    start_session_display();
    choose_web_links();
    call_hook_or_raise<&ShellExtension::startup>(shell_, shell_session(*this));
    const uint32_t sounds_began = oa::platform::tick_ms();
    load_all_sounds();
    oa::platform::log_files::note_timing_span("sounds", sounds_began);
    register_screens();
    call_hook_or_raise<&ShellExtension::ready>(shell_, shell_session(*this));
    const auto mark_phase = [](std::string_view phase_name, uint32_t started_ms) {
        oa::platform::log_files::note_timing_span(phase_name, started_ms);
    };
    uint32_t phase_began = oa::platform::tick_ms();
    load_preference_file();
    mark_phase("preferences", phase_began);
    // Beside the preferences file, including one --preferences-file names.
    // A leftover is kept in memory and the file is deleted, so the next
    // start does not ask again.
    open_mutator_sentinel();
    // The player's own folder, and the one-time move of the saved games into
    // it, before the frontend's preferences read the Image Output Directory
    // that defaults to it.
    phase_began = oa::platform::tick_ms();
    start_user_folder();
    mark_phase("user folder", phase_began);
    // --mutator is resolved once the player's folder is known. A value that
    // does not name an installed mutator, or an option it cannot take, ends
    // the run here.
    take_command_line_mutators();
    // Which copied files differ, for the main menu's notice and for the
    // Library and Settings. A named --game-dir still fills it; the notice
    // stays closed then. A bundle this start's setup already copied and
    // checked is answered from that result and is not read again.
    phase_began = oa::platform::tick_ms();
    // A switch of the mod in the Library says what it switches.
    const std::string_view applying = options_.restart_line.empty()
                                          ? std::string_view("Applying your changes")
                                          : std::string_view(options_.restart_line);
    const std::string_view content_line =
        options_.restarts > 0 ? applying : "Checking your copy of Total Annihilation";
    run_progress(content_line, [this](LongWork& work) {
        const auto note = [](uint32_t files_done, uint32_t files_total, void* context) -> bool {
            auto& held = *static_cast<LongWork*>(context);
            if (files_total == 0) {
                held.done.store(-1, std::memory_order_release);
                return true;
            }
            const int32_t whole =
                files_total > static_cast<uint32_t>(std::numeric_limits<int32_t>::max())
                    ? std::numeric_limits<int32_t>::max()
                    : static_cast<int32_t>(files_total);
            int32_t finished_files =
                files_done > static_cast<uint32_t>(std::numeric_limits<int32_t>::max())
                    ? whole
                    : static_cast<int32_t>(files_done);
            if (finished_files > whole)
                finished_files = whole;
            held.whole.store(whole, std::memory_order_release);
            held.done.store(finished_files, std::memory_order_release);
            return true;
        };
        content_check_ = check_managed_content(user_folder_, {}, note, &work);
    });
    mark_phase("content check", phase_began);
    // Stored after the one-time legacy import, which runs only while no
    // preferences file exists. An unwritable preferences file only costs the
    // next start the dialog.
    if (!options_.remember_game_dir.empty()) {
        remember_game_directory(preference_values_, options_.remember_game_dir);
        try {
            oa::platform::preferences::save(preference_path_, preference_values_);
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: the chosen game directory is not remembered: "
                      << error.what() << '\n';
        }
    }
    load_logo_textures();
    discover_first_map();
    // The language the game shows its text in, which loads the translation
    // table and the fonts: 3.1c's command line, else the setting, else the
    // operating system's.
    phase_began = oa::platform::tick_ms();
    run_progress(applying, [this](LongWork&) { start_language(); });
    mark_phase("language", phase_began);
    // SIDEDATA, and the sides' interface art and fonts it names, from the
    // language's folders first.
    load_side_table();
    require_side_files();
    init::reset_player_slots(state_, player_storage_, false);
    init::load_preferences(
        state_,
        skirmish_settings_,
        preferences_,
        *this,
        view_rules::display_mode_setting(ui_rules())
    );
    // A room this machine hosts starts with the player's own rules, and the
    // game it starts keeps the ones it plays with. The Location rule is the
    // skirmish setup's.
    oa::ui::frontend_multiplayer::multiplayer_bind_room_rules(
        {this,
         [](void* context) {
             const auto& preferences = static_cast<const Runtime*>(context)->preferences_;
             return oa::ui::frontend_multiplayer::StartedOptions{
                 preferences.multi.commander_death,
                 preferences.multi.mapping,
                 preferences.multi.line_of_sight,
                 preferences.multi.los_type,
                 preferences.skirmish_location
             };
         },
         [](void* context, const oa::ui::frontend_multiplayer::StartedOptions& rules) {
             auto& runtime = *static_cast<Runtime*>(context);
             runtime.preferences_.multi = {
                 rules.commander, rules.unmapped, rules.los_limited, rules.los_true
             };
             runtime.preferences_.skirmish_location = rules.fixed_locations;
             runtime.save_preferences();
         }}
    );
    // The Open Annihilation settings, after the frontend's preferences hold SwitchAlt.
    load_engine_settings();
    // The colour-vision preference, after the settings, so the logos loaded above are recoloured
    // only once the preference is known. Off writes nothing.
    apply_colour_vision();
    // The settings the profile's display rules let the player change.
    load_view_settings();
    // The layout in use, after those settings, so a stored key is the one
    // the player set. A layout --keys cannot read ends the run.
    load_key_bindings();
    if (!key_bindings_refusal_.empty())
        throw netgame::LaunchRefusal(key_bindings_refusal_);
    // The registries and their catalogues, after the player's folder and
    // Developer mode are known. The registries check writes its own list
    // first.
    if constexpr (self_checks_built) {
        if (options_.check_registries)
            prepare_registries_check();
        if (options_.check_map_browser)
            prepare_map_browser_check();
        if (options_.check_mutator_picker || options_.check_brain_picker ||
            options_.check_brain_seat_buttons || options_.check_brain_campaign ||
            options_.check_mutator_button || options_.check_mutator_room ||
            options_.check_mutator_prompts)
            prepare_mutator_picker_check();
        if (options_.check_map_pack_lists)
            prepare_map_pack_lists_check();
        if (options_.check_first_run)
            prepare_first_run_check();
        if (options_.check_library_map_previews)
            prepare_library_map_preview_check();
    }
    phase_began = oa::platform::tick_ms();
    // The Library's host reads the player's folder, which is known now, and
    // the checks above have written what this run's folder holds. The layer
    // was built earlier, so the host hands it the pointer.
    library_host();
    start_content();
    mark_phase("catalogue and registries", phase_began);
    // The GUI text loops hand characters outside the 8-bit fonts to the
    // system's fonts when the profile's text rendering asks for it.
    install_game_text_hooks();
    // Session start sets the display gamma from the saved Gamma.
    apply_saved_gamma();
    audio_player_.set_volume(wave_volume_, preferences_.fx_volume);
    state_.state = frontend::state_id::main_menu;
    state_.signal = frontend::signal_id::initialize;
    state_.pending_signal = frontend::signal_id::initialize;
    state_.video_context_flags = frontend::flags::fullscreen_mode;
    environment_.messages_enabled = 1;
    environment_.message_target.value = kMessageTargetHandle;
    // Fields the game switches set before the dispatcher first runs; the
    // extension then names the states it runs in place of the engine's.
    state_.skip_intro = options_.launch.skip_intro;
    call_hook_or_raise<&Extension::frontend_states>(extension_, frontend_states_);
    step(frontend::Step::reload_unit_overrides, state_);
    // The dispatcher opens the main menu, which starts its hum unless the
    // setup and the movies after it are still to come (play_menu_voice).
    frontend::dispatch(state_, *this, frontend_states_);
}

Runtime::ExtensionRelease::~ExtensionRelease() {
    // The runtime's state past its match is gone by now, its error report
    // among it, so an error goes straight to stderr.
    call_hook_or_report<&ShellExtension::release_runtime>(
        runtime.shell_,
        [](const char* hook, const char* message) {
            std::fprintf(stderr, "open-annihilation: extension hook %s: %s\n", hook, message);
        },
        shell_session(runtime)
    );
}

void Runtime::run_progress(std::string_view line, const std::function<void(LongWork&)>& job) {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!options_.headless_check) {
        window = sdl_.window;
        renderer = sdl_.renderer;
    }
    std::ignore = run_long_work(
        window,
        renderer,
        nullptr,
        "Open Annihilation",
        line,
        [this](oa::ui::paint::Canvas& canvas) { fill_progress_behind(canvas, &surface_); },
        job
    );
}

std::optional<int> Runtime::begin_run() {
    frame_drive_ = {};
    // The menu draws this window from here. A launch pump must not clear it.
    release_launch_window();
    // The screens before the menu, the setup among them, may have dropped
    // the window's events, so the window's state settles the pointer's hold
    // here: a window that opened in full screen holds the pointer from the
    // menu on, as one Alt+Enter switched to full screen does.
    keep_pointer_on_screen(sdl_.window);
    take_pending_content();
    settle_replay_content();
    log_first_run_gate(false);
    int exit_code = 0;
    const auto extension_run = [&](RunPhase phase) {
        return call_hook_or_raise<&Extension::run_mode>(extension_, *this, phase, exit_code);
    };
    if (extension_run(RunPhase::start))
        return exit_code;
    // The away-pause check needs the window, including when --campaign and
    // --mission name the match it starts. The headless campaign return would
    // run that mission and never reach the check.
    if (options_.headless_check && !options_.check_away_pause) {
        // The minimap movie's files are made before any match is played, so
        // that one that cannot be made stops the run at once.
        open_minimap_movie_files();
        if (!options_.battle_benchmark_report.empty()) {
            run_battle_benchmark();
            return 0;
        }
        if constexpr (self_checks_built) {
            if (options_.check_enhanced_mode) {
                check_enhanced_mode();
                flush_preferences();
                return 0;
            }
        }
        // The director's runs come before the extension's headless runs,
        // which never see them; an extension takes part only through
        // open_recording.
        if (!options_.generate_script.empty()) {
            const int status = run_generate_script();
            flush_preferences();
            return status;
        }
        if (!options_.render_script.empty()) {
            const int status = run_render_script();
            flush_preferences();
            return status;
        }
        if (!options_.replay_index.empty()) {
            const int status = run_replay_index();
            flush_preferences();
            return status;
        }
        if constexpr (self_checks_built) {
            if (options_.check_director_view) {
                check_director_view();
                flush_preferences();
                return 0;
            }
            if (options_.check_director_render) {
                const int status = check_director_render();
                flush_preferences();
                return status;
            }
            if (options_.check_interpolation) {
                check_interpolation();
                flush_preferences();
                return 0;
            }
            if (options_.check_live_renderer)
                return check_live_renderer();
            if (options_.check_unit_playout) {
                check_unit_playout();
                flush_preferences();
                return 0;
            }
        }
        if (extension_run(RunPhase::headless_first))
            return exit_code;
        if constexpr (self_checks_built) {
            if (options_.check_navigation)
                check_navigation();
            if (options_.check_zoom_memory) {
                check_zoom_memory();
                flush_preferences();
                return 0;
            }
        }
        if (extension_run(RunPhase::headless))
            return exit_code;
        if (options_.save_after || !options_.load_file.empty()) {
            run_headless_saveload();
            flush_preferences();
            return 0;
        }
        if (options_.campaign_mission) {
            const auto result =
                run_headless_campaign(options_.match_ticks.value_or(kDefaultCampaignTicks));
            flush_preferences();
            return result;
        }
        if (!options_.brain_match.empty()) {
            const int status = run_headless_brain_match(options_.match_ticks.value_or(0));
            flush_preferences();
            return status;
        }
        if (!options_.brain_lab.empty()) {
            const int status = run_headless_brain_lab(options_.match_ticks.value_or(0));
            flush_preferences();
            return status;
        }
        if (options_.match_ticks) {
            // The restart check steps this match through the shell, then shuts the
            // runtime down, so a second start in this process can be compared with a
            // fresh one. The ordinary headless match run still returns here.
            if (options_.check_game_restart && !options_.frame_rate) {
                prepare_headless_match();
                frame_drive_.restart_match = true;
                frame_drive_.running = true;
                return std::nullopt;
            }
            if (options_.frame_rate)
                run_headless_frames(*options_.match_ticks, *options_.frame_rate);
            else
                run_headless_match(*options_.match_ticks);
            flush_preferences();
            return 0;
        }
        if (options_.skip_intro && !options_.snapshot.empty())
            write_ppm(options_.snapshot, surface_);
        std::cout << "native check: " << surface_.width << 'x' << surface_.height << ", "
                  << resources_.layout.gadgets.size() << " GUI gadgets, " << audio_registry_.size()
                  << " registered sounds\n";
        std::cout << "native check: " << screen_label(screen_) << " open, "
                  << ui::frontend_dialogs::dialog_count() << " dialogs over it\n";
        std::cout << "native check: the game offers " << (offers_movies() ? "" : "no ")
                  << "movies\n";
        flush_preferences();
        return 0;
    }
    initialize_sdl();
    // The app lifecycle's events are acted on as SDL queues them, until the
    // run ends however it ends.
    install_lifecycle_watch();

    if constexpr (self_checks_built) {
        if (options_.check_match_dialogs) {
            check_match_dialogs();
            flush_preferences();
            return 0;
        }
        if (options_.check_load_save) {
            check_load_save();
            flush_preferences();
            return 0;
        }
        if (options_.check_frontend_controls) {
            check_frontend_controls();
            flush_preferences();
            return 0;
        }
        if (options_.check_scroll_bars) {
            check_scroll_bars();
            flush_preferences();
            return 0;
        }
        if (options_.check_engine_settings) {
            check_engine_settings();
            flush_preferences();
            return 0;
        }
        if (options_.check_registered_kit) {
            check_registered_kit();
            flush_preferences();
            return 0;
        }
        if (options_.check_brain_lab) {
            check_brain_lab();
            flush_preferences();
            return 0;
        }
        if (options_.check_kit_gallery) {
            check_kit_gallery();
            flush_preferences();
            return 0;
        }
        if (options_.check_user_folder) {
            check_user_folder();
            flush_preferences();
            return 0;
        }
        if (options_.check_mod_switch) {
            check_mod_switch();
            flush_preferences();
            return 0;
        }
        if (options_.check_map_packs) {
            check_map_packs();
            flush_preferences();
            return 0;
        }
        if (options_.check_map_browser) {
            check_map_browser();
            flush_preferences();
            return 0;
        }
        if (options_.check_key_editor) {
            check_key_editor();
            flush_preferences();
            return 0;
        }
        if (options_.check_replay_viewer) {
            check_replay_viewer();
            flush_preferences();
            return 0;
        }
        if (options_.check_key_capture) {
            check_key_capture();
            flush_preferences();
            return 0;
        }
        if (options_.check_key_share) {
            check_key_share();
            flush_preferences();
            return 0;
        }
        if (options_.check_key_views) {
            check_key_views();
            flush_preferences();
            return 0;
        }
        if (options_.check_keys_overlay) {
            check_keys_overlay();
            flush_preferences();
            return 0;
        }
        if (options_.check_selection_keys) {
            check_selection_keys();
            flush_preferences();
            return 0;
        }
        if (options_.check_mutator_picker) {
            check_mutator_picker();
            flush_preferences();
            return 0;
        }
        if (options_.check_brain_picker) {
            check_brain_picker();
            flush_preferences();
            return 0;
        }
        if (options_.check_brain_seat_buttons) {
            check_brain_seat_buttons();
            flush_preferences();
            return 0;
        }
        if (options_.check_brain_campaign) {
            check_brain_campaign();
            flush_preferences();
            return 0;
        }
        if (options_.check_mutator_prompts) {
            check_mutator_prompts();
            flush_preferences();
            return 0;
        }
        if (options_.check_saved_brains) {
            check_saved_brains();
            flush_preferences();
            return 0;
        }
        if (options_.check_mutator_button) {
            check_mutator_button();
            flush_preferences();
            return 0;
        }
        if (options_.check_mutator_room) {
            check_mutator_room();
            flush_preferences();
            return 0;
        }
        if (options_.check_brain_room) {
            check_brain_room();
            flush_preferences();
            return 0;
        }
        if (options_.check_enhanced_room) {
            check_enhanced_room();
            flush_preferences();
            return 0;
        }
        if (options_.check_guest_mutators) {
            check_guest_mutators();
            flush_preferences();
            return 0;
        }
        if (options_.check_enhanced_skirmish) {
            check_enhanced_skirmish();
            flush_preferences();
            return 0;
        }
        if (options_.check_mod_map_settings) {
            check_mod_map_settings();
            flush_preferences();
            return 0;
        }
        if (options_.check_map_side) {
            check_map_side();
            flush_preferences();
            return 0;
        }
        if (options_.check_largest_map) {
            check_largest_map();
            flush_preferences();
            return 0;
        }
        if (options_.check_map_pack_lists) {
            check_map_pack_lists();
            flush_preferences();
            return 0;
        }
        if (options_.check_mod_warning) {
            check_mod_warning();
            flush_preferences();
            return 0;
        }
        if (options_.check_mod_install) {
            check_mod_install();
            flush_preferences();
            return 0;
        }
        if (options_.check_language_install) {
            check_language_install();
            flush_preferences();
            return 0;
        }
        if (options_.check_shader_install) {
            check_shader_install();
            return 0;
        }
        if (options_.check_challenge) {
            check_challenge();
            flush_preferences();
            return 0;
        }
        if (options_.check_registries) {
            check_registries();
            flush_preferences();
            return 0;
        }
        if (options_.check_library) {
            check_library();
            flush_preferences();
            return 0;
        }
        if (options_.check_library_install) {
            check_library_install();
            flush_preferences();
            return 0;
        }
        if (options_.check_library_map_previews) {
            check_library_map_previews();
            flush_preferences();
            return 0;
        }
        if (options_.check_library_content) {
            check_library_content();
            flush_preferences();
            return 0;
        }
        if (options_.check_library_update_question) {
            check_library_update_question();
            flush_preferences();
            return 0;
        }
        if (options_.check_library_replays) {
            check_library_replays();
            flush_preferences();
            return 0;
        }
        if (!options_.check_library_replay.empty()) {
            check_library_replay();
            flush_preferences();
            return 0;
        }
        if (options_.check_replay_import) {
            check_replay_import();
            flush_preferences();
            return 0;
        }
        if (options_.check_replays_content) {
            check_replays_content();
            flush_preferences();
            return 0;
        }
        if (options_.check_replays_core_prime) {
            check_replays_core_prime();
            flush_preferences();
            return 0;
        }
        if (options_.check_renderer_ladder) {
            const int status = check_renderer_ladder();
            flush_preferences();
            return status;
        }
        if (options_.check_briefing_narration) {
            check_briefing_narration();
            flush_preferences();
            return 0;
        }
        if (options_.check_match_layers) {
            check_match_layers();
            flush_preferences();
            return 0;
        }
        if (options_.check_render_tiers) {
            const int status = check_render_tiers();
            flush_preferences();
            return status;
        }
        if (options_.check_build_preview) {
            const int status = check_build_preview();
            flush_preferences();
            return status;
        }
        if (options_.check_dialog_backdrop) {
            const int status = check_dialog_backdrop();
            flush_preferences();
            return status;
        }
        if (!options_.check_render_corpus.empty()) {
            const int status = check_render_corpus();
            flush_preferences();
            return status;
        }
        if (options_.check_match_orders) {
            check_match_orders();
            flush_preferences();
            return 0;
        }
        if (options_.check_side_orders) {
            check_side_orders();
            flush_preferences();
            return 0;
        }
        if (options_.check_skirmish_sides) {
            check_skirmish_sides();
            flush_preferences();
            return 0;
        }
        if (options_.check_mod_limits) {
            check_mod_limits();
            flush_preferences();
            return 0;
        }
        if (options_.check_factory_orders) {
            check_factory_orders();
            flush_preferences();
            return 0;
        }
        if (options_.check_factory_departure) {
            check_factory_departure();
            flush_preferences();
            return 0;
        }
        if (options_.check_unit_speech) {
            check_unit_speech();
            flush_preferences();
            return 0;
        }
        if (options_.check_mutator_layer) {
            check_mutator_layer();
            flush_preferences();
            return 0;
        }
        if (options_.check_mutator_verdicts) {
            check_mutator_verdicts();
            flush_preferences();
            return 0;
        }
        if (options_.check_mutator_dry_run) {
            check_mutator_dry_run();
            flush_preferences();
            return 0;
        }
        if (options_.check_replay_loadout) {
            check_replay_loadout();
            flush_preferences();
            return 0;
        }
        if (options_.check_side_data_per_match) {
            check_side_data_per_match();
            flush_preferences();
            return 0;
        }
        if (options_.check_gadget_art_per_match) {
            check_gadget_art_per_match();
            flush_preferences();
            return 0;
        }
        if (options_.check_picture_frames) {
            check_picture_frames();
            flush_preferences();
            return 0;
        }
        if (options_.check_build_page_fallback) {
            check_build_page_fallback();
            flush_preferences();
            return 0;
        }
        if (options_.check_download_builds) {
            check_download_builds();
            flush_preferences();
            return 0;
        }
        if (options_.check_stockpile_builds) {
            check_stockpile_builds();
            flush_preferences();
            return 0;
        }
        if (options_.check_unit_page_memory) {
            check_unit_page_memory();
            flush_preferences();
            return 0;
        }
        if (options_.check_side_column) {
            check_side_column();
            flush_preferences();
            return 0;
        }
        if (options_.check_match_bars) {
            check_match_bars();
            flush_preferences();
            return 0;
        }
        if (!options_.check_unit_pages.empty()) {
            check_unit_pages();
            flush_preferences();
            return 0;
        }
        if (!options_.check_unit_language.empty()) {
            check_unit_language();
            flush_preferences();
            return 0;
        }
        if (options_.check_language_switch) {
            check_language_switch();
            flush_preferences();
            return 0;
        }
        if (options_.check_language_registry) {
            check_language_registry();
            flush_preferences();
            return 0;
        }
        if (options_.check_language_notice) {
            check_language_notice();
            flush_preferences();
            return 0;
        }
        if (options_.check_first_run) {
            check_first_run();
            flush_preferences();
            return 0;
        }
        if (options_.check_setup_window) {
            check_setup_window();
            flush_preferences();
            return 0;
        }
        if (options_.check_progress) {
            check_progress();
            flush_preferences();
            return 0;
        }
        if (options_.check_engine_feed) {
            check_engine_feed();
            flush_preferences();
            return 0;
        }
        if (options_.check_update_offer) {
            check_update_offer();
            flush_preferences();
            return 0;
        }
        if (options_.check_update_download) {
            const int download_status = check_update_download();
            flush_preferences();
            return download_status;
        }
        if (options_.check_update_roll_back) {
            const int roll_back_status = check_update_roll_back();
            flush_preferences();
            return roll_back_status;
        }
        if (options_.check_text_fit) {
            check_text_fit();
            flush_preferences();
            return 0;
        }
        if (options_.check_kill_board) {
            check_kill_board();
            flush_preferences();
            return 0;
        }
        if (options_.check_key_latches) {
            check_key_latches();
            flush_preferences();
            return 0;
        }
        if (options_.check_hardware_cursor) {
            check_hardware_cursor();
            flush_preferences();
            return 0;
        }
        if (options_.check_hold_confirm) {
            check_hold_confirm();
            flush_preferences();
            return 0;
        }
        if (options_.check_order_wheel) {
            check_order_wheel();
            flush_preferences();
            return 0;
        }
        if (options_.check_away_pause) {
            check_away_pause();
            flush_preferences();
            return 0;
        }
        if (options_.check_paused_save) {
            check_paused_save();
            flush_preferences();
            return 0;
        }
        if (options_.check_simulation_hash) {
            check_simulation_hash();
            flush_preferences();
            return 0;
        }
        if (options_.check_patrol_reclaim) {
            check_patrol_reclaim();
            flush_preferences();
            return 0;
        }
        if (options_.check_reclaim_cursor) {
            check_reclaim_cursor();
            flush_preferences();
            return 0;
        }
        if (options_.check_wreck_pick) {
            check_wreck_pick();
            flush_preferences();
            return 0;
        }
        if (options_.check_underwater_features) {
            const int status = check_underwater_features();
            flush_preferences();
            return status;
        }
        if (options_.check_click_snap) {
            check_click_snap();
            flush_preferences();
            return 0;
        }
        if (options_.check_build_past_edge) {
            check_build_past_edge();
            flush_preferences();
            return 0;
        }
        if (options_.check_pointer_interfaces) {
            check_pointer_interfaces();
            flush_preferences();
            return 0;
        }
        if (!options_.check_key_table.empty()) {
            check_key_table();
            flush_preferences();
            return 0;
        }
        // Photo mode needs the window: its key, pointer and resize steps
        // go through the same path a player uses. The dummy drivers give
        // that window no screen.
        if (options_.check_photo) {
            const int photo_status = check_photo();
            flush_preferences();
            return photo_status;
        }
        if (options_.check_key_timing) {
            check_key_timing();
            flush_preferences();
            return 0;
        }
        if (options_.check_pointer_keys) {
            check_pointer_keys();
            flush_preferences();
            return 0;
        }
        if (options_.check_megamap_clicks) {
            check_megamap_clicks();
            flush_preferences();
            return 0;
        }
        if (options_.check_single_player_offers) {
            check_single_player_offers();
            flush_preferences();
            return 0;
        }
        if (options_.check_radar_orders) {
            check_radar_orders();
            flush_preferences();
            return 0;
        }
        if (options_.check_touch_controls) {
            check_touch_controls();
            flush_preferences();
            return 0;
        }
        if (options_.check_pad_controls) {
            check_pad_controls();
            flush_preferences();
            return 0;
        }
        if (options_.check_multiplayer_menu) {
            check_multiplayer_menu();
            flush_preferences();
            return 0;
        }
    }
    if (options_.benchmark_frames) {
        run_benchmark(*options_.benchmark_frames);
        flush_preferences();
        return 0;
    }
    // The main menu checks Revision.GPF once, as it first opens.
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    if (oa::data::defs::revision_gpf_mismatch(&files, nullptr))
        std::cerr << "warning: gamedata/version.tdf does not name Revision.GPF "
                  << oa::data::defs::expected_gpf_version
                  << "; the game data may not match this build\n";
    if (!call_hook_or_raise<&Extension::start_scene>(extension_, *this))
        start_menu_music();
    if (options_.showcase != Showcase::none)
        run_showcase();
    else if (!options_.bench_file.empty())
        run_bench();
    // A showcase or a bench has played the whole run; the loop does not start.
    frame_drive_.running = options_.showcase == Showcase::none && options_.bench_file.empty();
    return std::nullopt;
}

bool Runtime::shell_receive() {
    if (frame_drive_.restart_match)
        return frame_drive_.frames < *options_.match_ticks && match_ != nullptr;
    if (!(frame_drive_.running && !exit_requested_ &&
          (!options_.frame_limit || frame_drive_.frames < *options_.frame_limit)))
        return false;

    // The check holds the window inactive before the loop decides whether
    // to wait, and keeps it so for the whole run.
    if constexpr (self_checks_built)
        if (options_.check_running_while_inactive)
            begin_inactive_loop_check();
    // The CD music and the menu's loop are silent while the application
    // is inactive, and play on from where they stopped.
    hold_music_while_inactive();
    audio_player_.hold_loop(!application_active_);
    SDL_Event event{};
    // A frame-limited run is scripted and must finish without focus. A
    // remote-controlled run is served from the frame hooks every frame,
    // and so is a run an extension has asked to keep running while the
    // window is inactive (keep_running_while_inactive). A game played
    // alone runs on with When the window loses focus at Keep playing.
    const bool live =
        keeps_running_inactive() || options_.remote_controlled || keeps_playing_away();
    if (!options_.frame_limit && oa::platform::application_waits_for_events(
                                     application_active_, live, keep_running_while_inactive_
                                 )) {
        // While this copy takes a second start's mod packages, it looks
        // for them once a second even in the background.
        if (package_install::handoff_folder()) {
            if (poll_game_window(event, kHandoffWaitMs))
                dispatch_event(event, frame_drive_.running);
            take_handed_mod_files();
        } else {
            // The writer posts one event when a photo finishes, so this
            // wait returns and the photo is offered on the main thread
            // while the window is still waiting. While a photo is being
            // written, a short timeout is the backstop. A photo that
            // finished after this frame's offer is offered before the wait.
            publish_photo_status();
            const int photo_wait_ms = photo_idle_wait_ms();
            const int timeout_ms = photo_wait_ms >= 0 ? photo_wait_ms : -1;
            if (poll_game_window(event, timeout_ms))
                dispatch_event(event, frame_drive_.running);
        }
        oa::platform::log_files::maintain();
        publish_photo_status();
        frame_drive_.waited = true;
        return true;
    }
    frame_drive_.waited = false;
    begin_frame_input(frame_drive_.running);
    return true;
}

bool Runtime::shell_step() {
    if (frame_drive_.restart_match) {
        try {
            step_match_simulation();
        } catch (const std::exception& error) {
            report_match_tick_error(error.what());
        }
        if constexpr (self_checks_built)
            if (options_.reclaim_check)
                tick_reclaim_check();
        frame_drive_.present = true;
        return true;
    }
    // A frame that only waited has nothing to simulate. A frame that asked to
    // quit still returns true, so that frame is produced.
    if (frame_drive_.waited)
        return true;
    frame_drive_.present = simulate_frame(frame_drive_.profiled);
    return true;
}

void Runtime::shell_produce() {
    if (frame_drive_.restart_match) {
        rebuild_surface();
        ++frame_drive_.frames;
        return;
    }
    if (frame_drive_.waited)
        return;
    if (frame_drive_.present)
        present_simulated_frame(frame_drive_.profiled);
    finish_frame_output();
    ++frame_drive_.frames;
    pace_next_frame(frame_drive_.running);
}

int Runtime::end_run() {
    if (frame_drive_.restart_match) {
        flush_preferences();
        return 0;
    }
    if constexpr (self_checks_built)
        if (options_.check_running_while_inactive)
            finish_inactive_loop_check();
    if (video_capture_) {
        video_capture_->finish();
        video_capture_.reset();
    }
    call_hook_or_raise<&ShellExtension::shutdown>(shell_, shell_session(*this));
    flush_preferences();
    release_pointer(sdl_.window);
    return exit_status_;
}

bool Runtime::service_headless_replay_viewer() {
    tick_screen_packages();
    call_hook_or_raise<&ShellExtension::frame>(shell_, shell_session(*this), FrameStage::pump);
    call_hook_or_raise<&ShellExtension::frame>(
        shell_, shell_session(*this), FrameStage::after_pump
    );
    finish_quit_request();
    if (exit_requested_)
        return false;
    if (match_clock_steps()) {
        const uint32_t now_ms =
            static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                      std::chrono::steady_clock::now().time_since_epoch()
            )
                                      .count());
        // A headless check's clock is the tick count. A live replay arrives on
        // the wall clock, so the first stepping frame starts from now.
        if (options_.fixed_clock && match_timing_.tick == 0 && match_timing_.previous_clock == 0)
            match_timing_.previous_clock =
                oa::base::game_loop::scaled_clock(now_ms, match_clock_scale());
        advance_match_clock(now_ms);
    }
    if (screen_ == Screen::match && match_ != nullptr)
        present_match_outcome();
    call_hook_or_raise<&ShellExtension::frame>(shell_, shell_session(*this), FrameStage::presented);
    // The end screen is not opened: this run only waits for the summary, and
    // a headless check has no window to show it on. A windowed join still
    // opens the end screen from its own frame.
    return !exit_requested_;
}

void Runtime::take_video_capture(std::unique_ptr<VideoCapture> capture) {
    video_capture_ = std::move(capture);
}

void Runtime::run_frame(bool& running) {
    begin_frame_input(running);
    idle_tick();
    finish_frame_output();
}

bool Runtime::poll_game_window(SDL_Event& event, int timeout_ms) {
    if (sdl_.game == nullptr || !sdl_.game->is_open())
        return false;
    InputEvent input;
    return sdl_.game->poll(event, input, timeout_ms);
}

void Runtime::begin_frame_input(bool& running) {
    // A photo that finished since the last frame is copied from here, in
    // play as well as in photo mode. The player can leave photo mode before
    // the write ends.
    publish_photo_status();
    // A size the window reached without a resize is delivered before this
    // frame's events, so the events and the frame use the window on screen.
    // A headless check and a director lay the match out at a size of their
    // own; the window must not replace it.
    if (!options_.headless_check && director_ == nullptr)
        sync_live_window_size();
    begin_loop_frame();
    // A screen reader's press or key is queued before this frame's poll, as
    // ui.click and ui.key are, so this frame takes it.
    take_screen_reader_actions();
    // While a modal screen of the OA layer takes every input, the pointer's
    // moves queued one after another are taken as one move, to where the
    // last ends and as far as they went together: the screen finds what
    // lies under the pointer for each move it takes, and only where the
    // pointer ends shows. Every other event, and every move with no modal
    // screen up, is dispatched as it comes, in order.
    SDL_Event event{};
    std::optional<SDL_Event> held_move;
    while (poll_game_window(event, 0)) {
        if (bench_ignores_event(event))
            continue;
        if (held_move && moves_on_from(held_move->motion, event)) {
            event.motion.xrel += held_move->motion.xrel;
            event.motion.yrel += held_move->motion.yrel;
            held_move = event;
            continue;
        }
        if (held_move) {
            dispatch_event(*held_move, running);
            held_move.reset();
        }
        if (event.type == SDL_EVENT_MOUSE_MOTION && oa_layer_ != nullptr &&
            oa_layer_->modal_shown(screen_ == Screen::match)) {
            held_move = event;
            continue;
        }
        dispatch_event(event, running);
    }
    if (held_move)
        dispatch_event(*held_move, running);
    // Holds finish on the frame's clock, after this frame's events.
    advance_input_actions(running);
    // A hold to confirm fires while the press is still down, on this clock.
    tick_hold_confirm();
    // Whatever showed or hid the system's pointer since the last frame, the
    // rule holds again before this frame is drawn; so does the window's
    // frame, for the screen the events left.
    apply_system_pointer(false);
    apply_window_frame();
    // A pause, a menu or a resize since the last event settles Window edge
    // before this frame is drawn.
    apply_window_edge();
}

void Runtime::finish_frame_output() {
    const auto now_ms = static_cast<uint32_t>(SDL_GetTicks());
    if (oa::platform::finished_stream_sweep_due(now_ms, last_stream_sweep_ms_)) {
        audio_player_.collect_finished();
        // The sound device opened, and how late it asked for sound, for a
        // report of clicks or crackling.
        if (const std::string log = oa::audio::sound_output().take_log(); !log.empty())
            std::cerr << log;
        last_stream_sweep_ms_ = now_ms;
    }
    oa::platform::log_files::maintain();
    // Spoken lines are queued before the tree is published, so this frame's
    // announcement is in the live region. Nothing is recorded unless a
    // screen reader is running or the preference is on.
    speak_updates();
    // The tree is published after the screens have moved. Nothing is built
    // unless a screen reader is running, and an unchanged tree is not sent.
    publish_screen_reader();
}

void Runtime::dispatch_event(SDL_Event& event, bool& running) {
    // The writer's notice is not input. Whichever loop takes it offers the
    // photo now: a notice the frame's own poll takes, after the frame has
    // offered what was ready, would otherwise wait for the next event once
    // the window waits.
    if (is_photo_notice_event(event.type)) {
        publish_photo_status();
        return;
    }

    // With --trace-input, an event of the window or a display is traced once
    // the game, the full-screen switch and Window edge have answered it, so
    // the line shows how the pointer is held after it. The guard is made
    // first, so that it goes last.
    struct WindowTraceGuard {
        Runtime& runtime;
        std::string_view reason;

        ~WindowTraceGuard() {
            if (!reason.empty())
                runtime.trace_window(reason);
        }
    } window_trace{*this, options_.trace_input ? traced_window_event(event) : std::string_view()};

    // Every return, the full-screen one included, settles Window edge after
    // keep_pointer_on_screen has had its say.
    struct WindowEdgeGuard {
        Runtime& runtime;
        bool force_release = false;

        ~WindowEdgeGuard() { runtime.apply_window_edge(force_release); }
    } window_edge{*this};

    // The click that only gives a captured window the focus back, and its
    // release, reach nothing.
    if (take_window_edge_event(event, window_edge.force_release))
        return;
    // The inactive-loop check's wake ends the run. It is not a focus change,
    // and it must not be read as one.
    if constexpr (self_checks_built)
        if (take_inactive_loop_wake(event)) {
            exit_requested_ = true;
            return;
        }
    note_window_activation(event);
    // A game played alone pauses as the window goes away.
    note_window_away(event);
    note_input_activity(event);
    // A hardware keyboard's Cmd alternates stand for their keys while touch
    // controls are on. On desktop Macs, Cmd+P also supplies Pause in a match.
    // The app lifecycle's events, which the watch acted on, reach no screen;
    // the touch controls take fingers and the presses on their controls,
    // and the gamepads their own events.
    remap_command_key(event);
    // The keypad's Enter is Return to everything after this, as it is in
    // 3.1c: it opens and sends the chat line and answers dialogs.
    remap_keypad_enter(event);
    // Escape held in a key editor prompt binds Escape, looks it up or closes
    // that prompt, and its repeats close nothing under it.
    if (take_held_editor_escape(event))
        return;
    // Each key press, whichever screen takes it, forgets the quick key the
    // last one answered a panel with; the press records its own again.
    if (event.type == SDL_EVENT_KEY_DOWN) {
        answered_key_ = 0;
        hold_key_scancode_ = static_cast<uint16_t>(event.key.scancode);
    }
    if (event.type == SDL_EVENT_KEY_UP)
        release_hold_confirm_key(static_cast<uint16_t>(event.key.scancode));
    if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
        release_hold_confirm_button(static_cast<uint8_t>(event.button.button));
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button >= 6 &&
        event.button.button <= 8)
        mouse_extra_buttons_ = true;
    // Shift let go after an order or a building was queued with it returns
    // to the default order before any event that follows acts: a click just
    // after the release gives the default order.
    end_command_on_shift_release();
    if (take_lifecycle_event(event))
        return;
    if (take_touch_event(event, running)) {
        apply_screen_request();
        return;
    }
    if (take_pad_event(event, running)) {
        apply_screen_request();
        return;
    }
    // The renderer's own events reach no screen.
    if (take_render_event(event))
        return;
    // While an input method composes, the keys it uses are its own.
    if (take_composition_event(event))
        return;

    // The action events are kept. The sticky modifiers this event sees are the
    // ones it began with. A key held back or dropped here does not reach the
    // screen.
    struct StickyEventGuard {
        Runtime& runtime;

        explicit StickyEventGuard(Runtime& runtime) : runtime(runtime) {
            runtime.begin_sticky_event();
        }

        ~StickyEventGuard() { runtime.end_sticky_event(); }
    } sticky_event{*this};

    if (feed_input_actions(event)) {
        // A click or a drag the order wheel held back reaches the game now,
        // and not through another feed: that would hold the press back again.
        replay_order_wheel(running);
        return;
    }
    // The screen handlers run after the feed. A key they answer must not be
    // fed again: that second down lets a latch go.
    const bool key_event = event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP;

    struct FedGuard {
        bool& flag;

        ~FedGuard() { flag = false; }
    };

    [[maybe_unused]] FedGuard fed_guard{match_key_already_fed_};
    if (key_event || event.type == SDL_EVENT_MOUSE_WHEEL)
        match_key_already_fed_ = true;
    dispatch_after_actions(event, running);
}

void Runtime::dispatch_after_actions(SDL_Event& event, bool& running) {
    // The full-screen action switches between full screen and a window on
    // every screen, before the screen or a screen package sees the key; its
    // repeats reach no screen either, so a held chord never opens the chat
    // line or presses a dialog's default button.
    if (take_full_screen_event(event))
        return;
    // The settings action opens Settings on every screen, as Alt+Enter
    // switches full screen, and before a screen sees the key. The Library
    // open over Settings is the exception: that screen goes back to Settings.
    // Photo mode ends first, as the game menu does, so Settings opens on
    // the interface the player left. The macOS application menu's
    // Settings… item asks with an event of its own.
    if (photo_mode()) {
        const auto* settings_action = fired_action("ui.settings");
        if ((settings_action != nullptr &&
             settings_action->phase == oa::ui::key_bindings::Phase::pressed) ||
            is_engine_settings_menu_event(event))
            leave_photo_mode();
    }
    if (take_settings_action()) {
        apply_screen_request();
        return;
    }
    // The macOS application menu's Settings… item asks for the settings on
    // whatever screen shows.
    if (take_engine_settings_request(event)) {
        apply_screen_request();
        return;
    }
    // The keys overlay and the release of a captured pointer are global, and
    // come before a display rule, so Primary+/ does not turn a building.
    if (take_keys_overlay_action() || take_release_pointer_action())
        return;
    // Keys the profile's display rules take on every screen come next.
    if (handle_view_rule_key(event)) {
        apply_screen_request();
        return;
    }
    if (!dispatch_screen_input(event))
        handle_sdl_event(event, running);
    apply_screen_request();
}

bool Runtime::take_keys_overlay_action() {
    const auto* action = fired_action("ui.keys-overlay");
    if (action == nullptr || action->phase != oa::ui::key_bindings::Phase::pressed)
        return false;
    if (keys_overlay_hook_ != nullptr)
        keys_overlay_hook_(*this);
    toggle_keys_overlay_screen();
    return true;
}

void Runtime::idle_tick() {
    bool profiled = false;
    if (simulate_frame(profiled))
        present_simulated_frame(profiled);
}

bool Runtime::simulate_frame(bool& profiled) {
    // A program driving the run reads extension_clock, which advances one
    // fixed step a frame. The count is this frame, before the frame hooks,
    // so it matches the frame the endpoint answers with.
    if (options_.remote_controlled)
        ++extension_clock_frame_;
    take_frame_time();
    camera_moved_ = false;
    tick_screen_packages();
    sync_engine_settings_menu_item();
    step_music();
    present_unit_announcements();
    if (exit_requested_)
        return false;
    if (screen_ == Screen::briefing && !briefing_from_pause_)
        tick_mission_briefing();
    move_match_camera();
    // The gamepads' sticks, timers and looks, then the touch controls'
    // timers, camera and layout.
    tick_pad();
    tick_touch();
    // QUEUE let go on the touch controls or the pad returns to the default
    // order as Shift does.
    end_command_on_shift_release();
    // Each game frame opens a profile window, and the pump, the
    // ticks and the drawing are charged as they end.
    profiled = screen_ == Screen::match && match_;
    if (profiled)
        begin_profile_window();
    call_hook_or_raise<&ShellExtension::frame>(shell_, shell_session(*this), FrameStage::pump);
    if constexpr (self_checks_built)
        if (options_.check_running_while_inactive)
            note_inactive_loop_frame();
    if (profiled)
        mark_profile(OA_PROFILE_SYNC);
    call_hook_or_raise<&ShellExtension::frame>(
        shell_, shell_session(*this), FrameStage::after_pump
    );
    // The extension may have asked to end the run (ScreenServices::quit):
    // it ends here, leaving the match first, and nothing more of the frame
    // runs.
    finish_quit_request();
    if (exit_requested_)
        return false;
    // The frame's pointer pass picks the unit under the still pointer too,
    // before the ticks, so a unit that moves under it becomes the cursor unit.
    // Photo mode's pointer picks nothing: the photo would mark that unit.
    if (screen_ == Screen::match && match_ && !match_paused_ && !match_finished_ && !photo_mode())
        pick_cursor_unit(false);
    // A held scroll bar or arrow moves its knob in the frame's update.
    tick_scroll_bars();
    // A picked side's emblem dims in the same update.
    fade_campaign_buttons();
    // The pause the window's absence holds ends a moment after it is back,
    // before the match clock steps.
    settle_away_pause();
    step_match_frame();
    if (screen_ == Screen::match && match_)
        present_match_outcome();
    // A Brain Lab match ends by its own rule, and one that is due starts.
    tick_brain_lab();
    // The frame is drawn between the ticks at the fraction the clock step
    // chose; whatever draws after it shows whole ticks.
    frame_draws_.units_drawn = 0;
    frame_draws_.units_between_ticks = 0;
    frame_draws_.units_as_dots = false;
    frame_draws_.probe_drawn = false;
    // A new renderer record is told of once the main menu shows, the saved
    // games' move once that notice is closed, where the game folder was
    // found after that, and a mod that cannot start a game once both are.
    tell_renderer_records();
    tell_retired_renderer();
    tell_saves_moved();
    tell_found_install();
    tell_incomplete_mod();
    tick_content();
    tick_update_check();
    tick_library();
    // A catalogue that moved on adds its language packs to the registry.
    note_catalogue_languages();
    // After the catalogue, so a size that arrived this frame is on the cards,
    // and before the language notice, which stays closed while this shows.
    tell_first_run();
    // Once the setup is over and the movies after it have played, or a
    // switch skipped them, the main menu's hum that waited starts.
    start_waiting_menu_hum();
    // Content that differs is told with the language notice, and queues first.
    tell_content_difference();
    open_due_game_content_repair();
    tell_missing_language();
    consider_replay_retention();
    tell_mod_installs();
    // An .oareg file the game was opened with opens the Add registry window
    // once the main menu is free.
    take_registry_files();
    // A .oademo or a .tad the game was opened with is copied into Replays
    // once the main menu is free, the next file once its notice has closed.
    take_opened_replays();
    tell_challenges();
    return true;
}

void Runtime::present_simulated_frame(bool profiled) {
    render();
    presentation_alpha_ = 1.0F;
    capture_film_frame();
    if (profiled && match_)
        mark_profile(OA_PROFILE_RENDER_STATIC);
    // The extensions see the frame as it was shown, outside the frame
    // profile's drawing bucket.
    call_hook_or_raise<&ShellExtension::frame>(shell_, shell_session(*this), FrameStage::presented);
    // The frame just drawn showed the outcome's title; the end screen follows
    // on its own.
    if (screen_ == Screen::match && match_finished_)
        finish_match_outcome();
}

void Runtime::move_match_camera() {
    if (screen_ == Screen::match && selected_tnt_)
        step_match_zoom();
    if (screen_ != Screen::match || match_paused_)
        return;
    pan_match_camera();
    // A held picture keeps the camera, including a follow that was already on.
    if (photo_camera_locked() || live_renderer_active())
        return;
    // A photo seek keeps the framed view. A keyframe can put a follow back;
    // following it here would move the camera before the frame can restore it.
    if (photo_ != nullptr && photo_->guard_camera && match_ != nullptr) {
        match_tracking_ = false;
        tracked_match_unit_ = 0;
        match_->state().game.follow_unit = 0;
    }
    if (match_)
        follow_match_camera_unit();
    if (match_tracking_) {
        if (!match_unit_present(tracked_match_unit_))
            stop_match_tracking();
        else
            camera_->follow();
    }
}

uint32_t Runtime::clock_milliseconds() const {
    if (options_.fixed_clock)
        return match_timing_.tick * kFixedClockMsPerTick;
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch()
    )
                                     .count());
}

bool Runtime::match_running() const {
    return match_ && screen_ == Screen::match;
}

bool Runtime::match_clock_steps() const {
    if (!match_running() || match_tick_blocked_)
        return false;
    const bool shared = (current_extension_state() & extension_state::shared_match) != 0;
    // The team menu and its panels hold no match, as 3.1c holds a game on
    // this machine alone only for its in-game menu. Photo mode's freeze and
    // slow hold a match on this machine the same way, beside that rule.
    const bool menu_holds =
        (match_paused_ && !match_finished_ && !team_panel_open()) || photo_clock_held();
    return match_clock_runs(shared, menu_holds, match_finished_);
}

oa::base::game_loop::Timing Runtime::saved_match_timing() const {
    auto timing = match_timing_;
    if (match_)
        timing.flags = clock_flags_with_pause(timing.flags, match_->state().game.sim_run_flags);
    return timing;
}

namespace {

/// Returns the instance generation of a unit slot of the match, which tells
/// the unit playout a unit made in a slot freed within the same tick from
/// the one before (oa::present::unit_playout::Hooks::slot_generation).
///
/// @param context the match (oa::sim::match_runtime::Match)
/// @param slot the unit slot
/// @return SlotRuntime::instance_generation; 0 for a slot outside the pool
uint32_t unit_slot_generation(void* context, uint32_t slot) noexcept {
    try {
        return static_cast<oa::sim::match_runtime::Match*>(context)
            ->runtime_state(static_cast<uint16_t>(slot))
            .instance_generation;
    } catch (const std::exception&) {
        return 0;
    }
}

/// Fills in what a unit's movement holds for the unit playout to move it on
/// by (oa::present::unit_playout::Hooks::motion): its ground movement record,
/// the route its owner shared with its mirrored navigator, and its air
/// driver's point, heading and seek goal. Reads the match only.
///
/// @param context the match (oa::sim::match_runtime::Match)
/// @param slot the unit slot
/// @param[out] motion what its movement holds; left as it is for a slot
///     without a movement record or outside the pool
void unit_motion(void* context, uint32_t slot, oa::present::unit_playout::Motion& motion) noexcept {
    try {
        auto& match = *static_cast<oa::sim::match_runtime::Match*>(context);
        const auto index = static_cast<uint16_t>(slot);
        const auto* ground = std::as_const(match).ground_runtime(index);
        if (ground == nullptr)
            return;
        motion.ground = true;
        motion.speed = ground->movement.speed;
        motion.velocity = {
            ground->movement.velocity[0], ground->movement.velocity[1], ground->movement.velocity[2]
        };
        motion.layer =
            static_cast<uint8_t>(ground->movement.flags & oa::sim::unit_movement::occupancy_mask);
        motion.blocked = (ground->movement.flags & oa::sim::unit_movement::collision_blocked) != 0;
        if (ground->mirrored_driver) {
            const auto& route = ground->mirrored_navigation;
            motion.route_count = static_cast<uint8_t>(std::clamp<int32_t>(route.count, 0, 3));
            for (std::size_t i = 0; i < motion.route.size() && i < route.points.size(); ++i)
                motion.route[i] = route.points[i];
        }
        if (const auto* driver = match.air_driver(index)) {
            motion.air = true;
            motion.air_point = driver->position;
            motion.air_velocity = driver->velocity;
            motion.air_heading = driver->heading;
            if (driver->goal != nullptr && driver->goal->kind == oa::sim::air::AirGoalKind::seek) {
                motion.seek = true;
                motion.seek_step = driver->goal->step;
            }
        }
    } catch (const std::exception&) {
        motion = {};
    }
}

} // namespace

bool Runtime::stepped_clock_holds() const {
    if (!stepped_clock_ || !match_running())
        return false;
    const uint32_t bits = current_extension_state();
    if ((bits & extension_state::shared_match) != 0)
        return false;
    if ((bits & extension_state::replay) != 0)
        return false;
    if ((bits & extension_state::local_watcher) != 0)
        return false;
    return true;
}

void Runtime::snap_held_clock() {
    if (!match_)
        return;
    const uint32_t now_ms = frame_clock_milliseconds();
    match_timing_.previous_clock = oa::base::game_loop::scaled_clock(now_ms, match_clock_scale());
    match_timing_.pending_steps = 0;
    match_timing_.remainder = 0.0F;
}

bool Runtime::run_one_match_step() {
    // Each step that runs a tick is timed for the frame statistics,
    // on the real clock; a step the extension holds runs none.
    const auto step_start = std::chrono::steady_clock::now();
    const uint32_t tick_before = match_timing_.tick;
    // A step the extension fails to run is reported as a simulation
    // error, and the frame's remaining steps are dropped.
    const auto effect_capture = capture_match_effect_events();
    // A replayed Brain Lab match makes its reloads again at their ticks.
    replay_brain_lab_reloads();
    HookError step_error;
    const bool stepped = call_hook<&Extension::simulation_step>(extension_, step_error, *this);
    if (step_error.caught) {
        report_match_tick_error(step_error.message);
        return false;
    }
    if (!stepped) {
        // The pass that ends the match's load runs at the load's
        // tick, before the clock reaches the first tick.
        match_->run_load_pass();
        ++match_timing_.tick;
        match_->simulation().tick = match_timing_.tick;
        // A stage's lines timed for this tick run before it. An order the
        // stepped clock was holding is given on this tick, before the units
        // read their queues.
        run_due_stage_lines();
        give_held_play_orders();
        match_->tick();
    }
    report_script_faults();
    // A fault the step's tick noted, here or in the extension, ends
    // the frame's steps, as an error the tick threw did.
    if (const char* fault = match_->fault()) {
        report_match_tick_error(fault);
        match_->clear_fault();
        return false;
    }
    if (match_timing_.tick != tick_before) {
        const auto tick_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                 std::chrono::steady_clock::now() - step_start
        )
                                 .count();
        frame_pacing::note_frame_measure(
            frame_stats_, frame_pacing::FrameMeasure::tick, static_cast<uint64_t>(tick_ns)
        );
        phase_times_.simulation += tick_ns;
        bench::note_simulation_step(match_timing_.tick, static_cast<uint64_t>(tick_ns));
        // A windowed Brain Lab match samples each seat as the tick ends. Its
        // seats' chat is posted after each tick, not each frame, so a brain
        // hears a line at the same tick at any pace and in a replay. A
        // brain.debug.pause the tick made pauses the match here. Every ten
        // seconds of play it notes each brain behind on its turns.
        sample_brain_lab_tick();
        note_brain_lab_debts();
        if (brain_lab_running()) {
            flush_seat_chat();
            note_brain_lab_pauses();
        }
    }
    // The step's records are applied: the playout of the units of
    // players this machine does not simulate reads where they are.
    // It throws nothing, so it costs the match no step.
    observe_unit_playout();
    observe_match_effect_tick();
    return true;
}

void Runtime::finish_match_steps() {
    // A computer seat's chat is posted and sent here, after the ticks, so
    // the log and the network do not run inside a tick.
    flush_seat_chat();
    if (match_timing_.pending_steps != 0)
        oa::sim::messages::expire_oldest_message(match_->state().game);
    // The map's timed units are placed once a frame, as they come due.
    step_timed_map_units();
}

void Runtime::advance_match_clock(uint32_t now_ms) {
    // Every tick rounds with the settings the game started with.
    oa::base::float_precision::restore_program_float_control();
    // A replay is paced by the viewer's clock. The game clock would neither batch a fast
    // replay nor hold its time while the viewer pauses, and a recorded speed would replace
    // the one the viewer chose.
    if (match_ && (current_extension_state() & extension_state::replay) != 0) {
        match_timing_.flags =
            clock_flags_with_pause(match_timing_.flags, match_->state().game.sim_run_flags);
        const ReplayFrameHost host = replay_frame_host();
        call_hook_or_report<&Extension::replay_frame>(
            extension_, hook_error_report(), *this, now_ms, host
        );
        replay_skip_presentation_ = false;
        if (replay_library_requested_ || replay_end_requested_) {
            const bool to_library = replay_library_requested_;
            replay_library_requested_ = false;
            replay_end_requested_ = false;
            release_replay_recording();
            leave_match();
            if (to_library)
                load(Screen::main_menu);
        }
        return;
    }
    match_timing_.flags =
        clock_flags_with_pause(match_timing_.flags, match_->state().game.sim_run_flags);
    // A clock state the loop refuses runs no step this frame.
    if (const auto clock_error = oa::base::game_loop::update_timing(
            match_timing_, oa::base::game_loop::scaled_clock(now_ms, match_clock_scale())
        );
        clock_error != oa::base::game_loop::LoopError::none) {
        report_match_tick_error(oa::base::game_loop::loop_error_text(clock_error));
        return;
    }
    try {
        for (int32_t step = 0; step < match_timing_.pending_steps; ++step) {
            // A brain.debug.pause stops the frame's steps where it paused.
            if (!run_one_match_step() || take_brain_lab_stop())
                break;
        }
    } catch (const std::exception& error) {
        report_match_tick_error(error.what());
    }
    finish_match_steps();
}

ReplayFrameHost Runtime::replay_frame_host() noexcept {
    ReplayFrameHost host;
    host.context = this;
    host.match = replay_host_match;
    host.clock_tick = replay_host_clock_tick;
    host.set_clock_tick = replay_host_set_clock_tick;
    host.run_tick = replay_host_run_tick;
    host.present = replay_host_present;
    host.sound_millis = replay_host_sound_millis;
    host.set_unit_speech = replay_host_set_unit_speech;
    host.unit_speech = replay_host_unit_speech;
    host.note_error = replay_host_note_error;
    host.stop = replay_host_stop;
    host.tell = replay_host_tell;
    return host;
}

oa::sim::match_runtime::Match* Runtime::replay_host_match(void* context) {
    return static_cast<Runtime*>(context)->match_.get();
}

uint32_t Runtime::replay_host_clock_tick(void* context) {
    return static_cast<Runtime*>(context)->match_timing_.tick;
}

void Runtime::replay_host_set_clock_tick(void* context, uint32_t tick) {
    auto& runtime = *static_cast<Runtime*>(context);
    runtime.match_timing_.tick = tick;
    // A seek restores the colours stored with that moment, which are those
    // of the colour-vision mode in use when it was kept. The HUD keeps the
    // colours of the mode in use now, Off included: a moment kept before
    // the player turned a mode off would otherwise bring that mode back.
    // While the mode has not changed, the table is the one restored.
    if (!runtime.ui_colors_ready_ || runtime.match_ == nullptr)
        return;
    auto& game = runtime.match_->state().game;
    std::copy_n(runtime.ui_colors_.begin(), sizeof game.ui_colors, game.ui_colors);
}

bool Runtime::replay_host_run_tick(void* context, bool draw) {
    auto& runtime = *static_cast<Runtime*>(context);
    runtime.replay_skip_presentation_ = !draw;
    const bool ran = runtime.run_one_match_step();
    runtime.replay_skip_presentation_ = false;
    return ran;
}

void Runtime::replay_host_present(void* context, uint32_t ticks_before) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (runtime.match_ == nullptr)
        return;
    const uint32_t tick_after = runtime.match_->state().game.tick;
    const uint32_t advanced = tick_after >= ticks_before ? tick_after - ticks_before : 0;
    runtime.match_timing_.pending_steps = static_cast<int32_t>(advanced);
    runtime.finish_match_steps();
    runtime.snap_held_clock();
    runtime.match_timing_.pending_steps = static_cast<int32_t>(advanced);
}

uint32_t Runtime::replay_host_sound_millis(void* context) {
    return static_cast<Runtime*>(context)->clock_milliseconds();
}

void Runtime::replay_host_set_unit_speech(void* context, bool on) {
    static_cast<Runtime*>(context)->offline_services_.announcement_gates().unit_speech_mode = on;
}

bool Runtime::replay_host_unit_speech(void* context) {
    return static_cast<Runtime*>(context)->offline_services_.announcement_gates().unit_speech_mode;
}

void Runtime::replay_host_note_error(void* context, const char* what) {
    static_cast<Runtime*>(context)->report_match_tick_error(what != nullptr ? what : "");
}

void Runtime::replay_host_stop(void* context) {
    static_cast<Runtime*>(context)->replay_end_requested_ = true;
}

void Runtime::replay_host_tell(void* context, const char* line) {
    if (line == nullptr || line[0] == '\0')
        return;
    static_cast<Runtime*>(context)->console_post_message(line);
}

Runtime::GrantedTicks Runtime::run_granted_ticks(uint32_t count, bool photo_grant) {
    GrantedTicks grant;
    if (!match_ || count == 0)
        return grant;
    if (photo_grant) {
        // Photo mode's own hold is the reason the grant exists. A menu, a
        // match that is not running, and a match that is not on this machine
        // still refuse it.
        if (!photo_mode() || !photo_time_is_local())
            return grant;
        if (!match_running() || match_tick_blocked_ || match_finished_)
            return grant;
        if (match_paused_ && !team_panel_open())
            return grant;
    } else if (!match_clock_steps()) {
        return grant;
    }
    if ((match_->state().game.sim_run_flags & oa::ui::console::kSimRunPaused) != 0)
        return grant;
    if (match_->outcome() != oa::sim::scenario::Outcome::ongoing) {
        grant.game_over = true;
        return grant;
    }
    // Every tick rounds with the settings the game started with. The count
    // is the ticks to run: the wall clock and the match's speed do not scale it.
    oa::base::float_precision::restore_program_float_control();
    match_timing_.flags =
        clock_flags_with_pause(match_timing_.flags, match_->state().game.sim_run_flags);
    match_timing_.pending_steps = static_cast<int32_t>(count);
    try {
        for (uint32_t step = 0; step < count; ++step) {
            if (match_->outcome() != oa::sim::scenario::Outcome::ongoing) {
                grant.game_over = true;
                break;
            }
            if (!run_one_match_step())
                break;
            grant.ran += 1;
            // A brain.debug.pause stops the grant where it paused.
            if (take_brain_lab_stop())
                break;
        }
    } catch (const std::exception& error) {
        report_match_tick_error(error.what());
    }
    if (match_->outcome() != oa::sim::scenario::Outcome::ongoing)
        grant.game_over = true;
    // A photo grant must not retire a message the headless step leaves. The
    // line is retired when a frame's clock owed steps, which this grant is not.
    if (photo_grant)
        match_timing_.pending_steps = 0;
    finish_match_steps();
    snap_held_clock();
    return grant;
}

void Runtime::offer_stepped_clock(uint8_t mode) {
    if (!match_running()) {
        startup_clock_taken_ = false;
        stepped_clock_ = false;
        return;
    }
    if (startup_clock_taken_)
        return;
    startup_clock_taken_ = true;
    if (mode != 1)
        return;
    const uint32_t bits = current_extension_state();
    if ((bits & extension_state::shared_match) != 0 || (bits & extension_state::replay) != 0 ||
        (bits & extension_state::local_watcher) != 0)
        return;
    stepped_clock_ = true;
    snap_held_clock();
}

void Runtime::observe_unit_playout() noexcept {
    if (match_)
        unit_playout_.observe(match_->state(), {match_.get(), unit_slot_generation, unit_motion});
}

void Runtime::report_match_tick_error(std::string_view message) {
    status_ = "match tick " + std::to_string(match_timing_.tick) + ": " + std::string(message);
    if (message == last_tick_error_) {
        ++tick_error_repeats_;
        if ((tick_error_repeats_ & (tick_error_repeats_ - 1)) != 0)
            return;
    } else {
        last_tick_error_ = message;
        tick_error_repeats_ = 1;
    }
    const auto line =
        status_ + (tick_error_repeats_ > 1 ? " (x" + std::to_string(tick_error_repeats_) + ")"
                                           : std::string());
    std::cerr << "simulation error: " << line << '\n';
    // The error takes as many lines of the match's log as it needs: one line
    // holds 63 characters, too few for the unit, script and code word an
    // error names.
    const auto shown = "Simulation error: " + line;
    if (match_)
        oa::sim::messages::post_wrapped(
            match_->state(), shown.c_str(), oa::sim::messages::kind_status, message_hooks()
        );
    status_ = shown;
}

void Runtime::report_data_fault(const std::string& line) {
    if (reported_data_faults_.insert(line).second)
        std::cerr << line << '\n';
}

void Runtime::report_script_faults() {
    if (!match_)
        return;
    const auto faults = match_->script_faults();
    if (faults.empty())
        return;
    for (const auto& note : faults) {
        // The first type that loaded the program names it.
        const auto type = std::find_if(
            loaded_commander_types_.begin(),
            loaded_commander_types_.end(),
            [&](const auto& loaded) { return loaded.script.get() == note.program; }
        );
        if (type == loaded_commander_types_.end())
            report_data_fault(oa::app::script_fault_line("a unit", "its script", note));
        else
            report_data_fault(oa::app::script_fault_line(type->unit_name, type->script_path, note));
    }
    match_->clear_script_faults();
}

void Runtime::report_hook_error(const char* hook, const char* message) noexcept {
    try {
        std::string line = std::string(hook) + ": " + message;
        if (line == last_hook_error_) {
            ++hook_error_repeats_;
            if ((hook_error_repeats_ & (hook_error_repeats_ - 1)) != 0)
                return;
        } else {
            last_hook_error_ = line;
            hook_error_repeats_ = 1;
        }
        if (hook_error_repeats_ > 1)
            line += " (x" + std::to_string(hook_error_repeats_) + ")";
        std::cerr << "open-annihilation: extension hook " << line << '\n';
    } catch (...) {
        std::fprintf(stderr, "open-annihilation: extension hook %s: %s\n", hook, message);
    }
}

void Runtime::present_unit_announcements() {
    for (auto& event : offline_services_.pump_announcements()) {
        if (event.sound_resource)
            play_wave_file(*event.sound_resource);
        if (event.text)
            post_unit_report(event.unit_index, *event.text);
    }
}

uint32_t Runtime::match_clock_scale() const {
    // 30 clock units per real second. Game speed 10 * 0.1 rate = 30 Hz.
    // +/- changes actual_rate only; folding speed into the clock scale as well
    // made speed 20 run at 4x instead of 2x.
    return 30u;
}

uint32_t Runtime::frontend_tick() const {
    if (fake_frontend_tick_)
        return *fake_frontend_tick_;
    return oa::base::game_loop::scaled_clock(
        static_cast<uint32_t>(SDL_GetTicks()), match_clock_scale()
    );
}

bool Runtime::frame_owned_by_package() const {
    return screen_ == Screen::main_menu && state_.state == frontend::state_id::pump_only;
}

uint32_t Runtime::current_extension_state() const {
    return call_hook_or_raise<&Extension::state>(extension_, *this);
}

void Runtime::load_all_sounds() {
    const auto files =
        oa::data::defs::asset_store_files(&assets_, oa::data::defs::AssetLimit::file);
    const oa::data::defs::SoundCache cache{
        &audio_registry_,
        [](void* context) { static_cast<oa::audio::game_audio::Registry*>(context)->clear(); },
        [](void* context, const char* name, const char* sound) {
            static_cast<oa::audio::game_audio::Registry*>(context)->add(name, sound);
        },
    };
    oa::data::defs::sound_category_table_free(&unit_table_.sound_categories);
    oa::data::defs::load_all_sounds(&files, nullptr, cache, &unit_table_.sound_categories);
}

bool Runtime::frontend_has_keyboard() const {
    return screen_ != Screen::match && screen_ != Screen::loading && !frame_owned_by_package() &&
           !resources_.layout.gadgets.empty() && oa::ui::frontend_dialogs::dialog_count() == 0;
}

int32_t Runtime::frontend_focus() const {
    const auto& gadgets = resources_.layout.gadgets;
    if ((screen_ == Screen::new_campaign || screen_ == Screen::any_mission) &&
        !campaign_setup_focus_.empty()) {
        for (std::size_t index = 1; index < gadgets.size(); ++index)
            if (tdf_names_equal(gadgets[index].common.name, campaign_setup_focus_))
                return static_cast<int32_t>(index);
        return -1;
    }
    return frontend_focus_ > 0 && static_cast<std::size_t>(frontend_focus_) < gadgets.size()
               ? frontend_focus_
               : -1;
}

int32_t Runtime::announced_frontend_focus() const {
    if (!frontend_has_keyboard())
        return -1;
    const int32_t held = frontend_focus();
    if (held >= 0)
        return held;
    // The screen focuses none. The first record of its order is what the
    // first Tab would reach, and the screen's own focus is left where it is.
    return frontend_panel_focus(resources_.layout, 0, oa::ui::gui_input::FocusDirection::next);
}

int32_t Runtime::announced_match_focus() const {
    if (!match_hud_ || match_hud_->layout.gadgets.empty())
        return -1;
    // The pause menu's focus wins over a ring left on the order buttons.
    if (match_panels_keyboard_) {
        if (match_hud_focus_ > 0 &&
            static_cast<std::size_t>(match_hud_focus_) < match_hud_->layout.gadgets.size())
            return match_hud_focus_;
        return frontend_panel_focus(match_hud_->layout, 0, oa::ui::gui_input::FocusDirection::next);
    }
    if (hud_buttons_focused_ && hud_button_focus_ > 0 &&
        static_cast<std::size_t>(hud_button_focus_) < match_hud_->layout.gadgets.size())
        return hud_button_focus_;
    return -1;
}

void Runtime::move_frontend_focus(oa::ui::gui_input::FocusDirection direction) {
    const auto focus = frontend_focus();
    const auto moved = frontend_panel_focus(resources_.layout, std::max(focus, 0), direction);
    frontend_focus_ = moved;
    if ((screen_ == Screen::new_campaign || screen_ == Screen::any_mission) && moved > 0)
        campaign_setup_focus_ =
            resources_.layout.gadgets[static_cast<std::size_t>(moved)].common.name;
}

void Runtime::move_frontend_tab(bool forward) {
    const auto& gadgets = resources_.layout.gadgets;
    const std::vector<int32_t> order = oa::ui::gui_input::tab_order(gadgets);
    if (order.empty())
        return;
    const int32_t focus = frontend_focus();
    int32_t landed = forward ? order.front() : order.back();
    for (std::size_t at = 0; at < order.size(); ++at) {
        if (order[at] != focus)
            continue;
        if (forward)
            landed = order[(at + 1U) % order.size()];
        else
            landed = order[at == 0 ? order.size() - 1U : at - 1U];
        break;
    }
    frontend_focus_ = landed;
    if ((screen_ == Screen::new_campaign || screen_ == Screen::any_mission) && landed > 0 &&
        static_cast<std::size_t>(landed) < gadgets.size())
        campaign_setup_focus_ = gadgets[static_cast<std::size_t>(landed)].common.name;
}

void Runtime::load(Screen screen) {
    begin_screen_change(screen_label(screen));
    // Leaving to the main menu ends both setups' chosen mutators, before a
    // save waiting to load can start a campaign mission with them.
    if (screen == Screen::main_menu) {
        skirmish_mutators_.clear();
        campaign_mutators_.clear();
    }
    if (screen == Screen::main_menu && !pending_save_path_.empty()) {
        const fs::path pending = path_from_utf8(pending_save_path_);
        pending_save_path_.clear();
        if (load_saved_game(pending))
            return;
    }
    // A pack map's files are mounted for the skirmish setup that chose the
    // map and the match it starts; the main menu shows none.
    if (screen == Screen::main_menu)
        release_pack_map();
    // The load and save dialogs are drawn over the screen they open from.
    if (screen == Screen::load_game && screen_ != Screen::load_game)
        capture_load_game_parent();
    // Screens over or after the match read the options the match changed.
    if (screen_ == Screen::match && match_)
        take_match_options(match_->state().game);
    // SKIRMISH keeps its mutators across the map picker and a refused start,
    // whether START refused it or the loading match did, and drops them when
    // it is entered from anywhere else. NEWGAME and Any
    // Mission drop theirs when Single Player or the main menu opens them.
    if (screen == Screen::skirmish && screen_ != Screen::map_selection &&
        screen_ != Screen::skirmish && screen_ != Screen::loading) {
        skirmish_mutators_.clear();
        const oa::data::brain_library::Setup skirmish_setup =
            oa::data::brain_library::Setup::skirmish;
        if (const std::optional<oa::data::brain_library::Seats> remembered =
                remembered_brain_seats(skirmish_setup))
            setup_brain_seats(skirmish_setup) = *remembered;
        else
            setup_brain_seats(skirmish_setup) = {};
        reload_installed_brains();
    }
    if ((screen == Screen::new_campaign || screen == Screen::any_mission) &&
        (screen_ == Screen::single_player || screen_ == Screen::main_menu)) {
        campaign_mutators_.clear();
        if (mutators_held_for_next_match())
            cancel_loadout_once();
        const oa::data::brain_library::Setup campaign_setup =
            oa::data::brain_library::Setup::campaign;
        if (const std::optional<oa::data::brain_library::Seats> remembered =
                remembered_brain_seats(campaign_setup))
            setup_brain_seats(campaign_setup) = *remembered;
        else
            setup_brain_seats(campaign_setup) = {};
    }
    if (const auto* previous = screen_find(&screens_, screen_id(screen_));
        previous != nullptr && previous->leave != nullptr) {
        auto context = screen_context();
        previous->leave(&context, previous->state);
    }
    screen_ = screen;
    widget_gaf_frames_.clear();
    widget_text_stages_.clear();
    widget_sprites_.clear();
    widget_caption_only_.clear();
    typed_key_hook_ = TypedKeyHook::none;
    typed_keys_.fill(0);
    const auto* desc = screen_find(&screens_, screen_id(screen));
    if (desc == nullptr)
        desc = screen_find(&screens_, screen_id(Screen::map_selection));
    // A screen without a panel of its own has no scroll bars.
    frontend_scrolls_layout_ = nullptr;
    auto context = screen_context();
    if (desc->assets.layout != nullptr) {
        const char* background = desc->background != nullptr
                                     ? desc->background(&context, desc->state)
                                     : desc->assets.background;
        // A layout named without a folder lies in the GUI directory.
        const std::string_view named_layout = desc->assets.layout;
        const auto layout = named_layout.find_first_of("/\\") == std::string_view::npos
                                ? oa::data::defs::gui_path(named_layout)
                                : std::string(named_layout);
        const renderer::ScreenAssetNames names{
            layout, "", desc->assets.palette, desc->assets.sprites, desc->assets.shared_sprites
        };
        resources_ = renderer::load_screen(assets_, names);
        set_menu_gui(layout);
        // The panel's pictures in the shown language.
        caption_gaf_pictures(names.sprites, resources_.sprites);
        caption_gaf_pictures(names.shared_sprites, resources_.shared_sprites);
        // A panel's first draw binds its scroll bars: at once for a panel
        // drawn as it loads, in the middle of its setup for NEWGAME.GUI, which
        // loads undrawn.
        if (!first_draw_after_setup(screen))
            bind_frontend_scrolls(names.layout, names.sprites);
        // The panel is up first; its setup then asks for the named background.
        // A bitmap that cannot be read throws; whether the backdrop changed
        // is not needed.
        if (background != nullptr)
            std::ignore = load_named_background(background, false, false, false);
    } else {
        set_menu_gui("");
    }
    if (desc->enter != nullptr)
        desc->enter(&context, desc->state);
    if (desc->assets.layout != nullptr && first_draw_after_setup(screen))
        fill_set_up_frontend_lists();
    selected_ = -1;
    hovered_.reset();
    // The panel takes the focus its loader gives it, from its records as its
    // setup left them.
    frontend_focus_ = -1;
    if (desc->assets.layout != nullptr) {
        auto focused = resources_.layout;
        // The load and save dialogs' records lie from their panel's corner,
        // so the first of them has the focus wherever the panel is placed.
        if (screen == Screen::load_game && !focused.gadgets.empty()) {
            focused.gadgets.front().common.x = 0;
            focused.gadgets.front().common.y = 0;
        }
        frontend_focus_ = frontend_panel_focus(focused);
    }
    // A screen opens on its own first stop. A stop landed on the screen just
    // left must not answer the next Tab. The main menu a movie returns to
    // keeps the stop the player had on it; any other screen forgets it.
    clear_menu_keyboard();
    if (screen == Screen::main_menu)
        take_back_menu_stop();
    else
        menu_stop_before_movie_.reset();
    apply_output_mode();
    // Each new screen has the window system hide the pointer again where
    // the game draws its own.
    apply_system_pointer(true);
    rebuild_surface();
    // The ring stays hidden until a key shows it, unless Always show focus
    // is on. A screen the press opened starts from that rule.
    oa_layer().note_family_opened();
}

void Runtime::rebuild_surface() {
    // The frame is a paint of its own for the text-fit check: its text is
    // compared with the rest of the frame, not with the same text of the
    // frames before it.
    oa::ui::kit::text_fit_begin_paint();
    // The battle room's own draw replaces the surface, so its colour cells
    // are stamped after that draw. A dialog covering the room is left alone.
    const auto stamp_battle_room = [this] {
        namespace mp = oa::ui::frontend_multiplayer;
        if (screen_id(screen_) != mp::kScreenBattleroom)
            return;
        if (!mp::multiplayer_battle_room_open())
            return;
        if (mp::multiplayer_modal_kind() != mp::ModalKind::none)
            return;
        stamp_colour_cell_markers(
            surface_, mp::multiplayer_drawn_layout(), mp::multiplayer_screen_palette(), true
        );
    };
    // A front-end frame painted again is a new picture for its prescale
    // target (accelerated_.screen_revision); one kept as shown is not. The
    // loading screen's frames count their own as the sink presents them.
    if (screen_ == Screen::match) {
        refresh_filtered_terrain();
        render_match_surface();
        draw_screen_packages();
        stamp_battle_room();
        tick_and_draw_cursor();
        return;
    }
    if (screen_ == Screen::loading) {
        draw_loading_screen();
        draw_screen_packages();
        stamp_battle_room();
        tick_and_draw_cursor();
        return;
    }
    if (frame_owned_by_package()) {
        if (surface_.width != kCanvasWidth || surface_.height != kCanvasHeight) {
            surface_.width = kCanvasWidth;
            surface_.height = kCanvasHeight;
            surface_.rgb.assign(static_cast<std::size_t>(kCanvasWidth) * kCanvasHeight * 3U, 0);
        }
        ++accelerated_.screen_revision;
        draw_screen_packages();
        stamp_battle_room();
        tick_and_draw_cursor();
        return;
    }
    if (draw_end_screen_battlefield()) {
        ++accelerated_.screen_revision;
        draw_screen_packages();
        stamp_battle_room();
        return;
    }
    // A panel whose setup has not yet asked for its named background keeps
    // the frame shown until it does.
    if (resources_.background.width == 0 || resources_.background.height == 0)
        return;
    ++accelerated_.screen_revision;
    std::vector<renderer::ButtonPresentation> presentation;
    presentation.reserve(resources_.layout.gadgets.size());
    const bool keyboard = frontend_has_keyboard();
    const auto focus = frontend_focus();
    for (std::size_t index = 0; index < resources_.layout.gadgets.size(); ++index) {
        auto condition = renderer::ButtonCondition::normal;
        // A button whose status is set (the chosen member of its group) shows
        // pressed like one pressed and held with the pointer still over it.
        // The pointer over a button without a press leaves it as it is.
        const auto* button =
            std::get_if<oa::ui::gui_layout::ButtonFields>(&resources_.layout.gadgets[index].fields);
        if (button != nullptr && button->grayed_out)
            condition = renderer::ButtonCondition::disabled;
        else if (
            (selected_ == static_cast<int32_t>(index) && hovered_ == index) ||
            (button != nullptr && button->status != 0)
        )
            condition = renderer::ButtonCondition::pressed;
        const auto& name = resources_.layout.gadgets[index].common.name;
        const auto frame = widget_gaf_frames_.find(name);
        const auto text_stage = widget_text_stages_.find(name);
        const auto sprite = widget_sprites_.find(name);
        // Only a button with stages, or a control given a picture at run
        // time, shows the frame of its number. Any other button shows its
        // face by its condition: the open Options page's stays bright.
        const bool own_frame =
            frame != widget_gaf_frames_.end() &&
            (button == nullptr || button->stages != 0 || sprite != widget_sprites_.end());
        presentation.push_back(
            {name,
             condition,
             own_frame ? std::optional<std::size_t>(frame->second) : std::nullopt,
             text_stage == widget_text_stages_.end()
                 ? std::nullopt
                 : std::optional<std::size_t>(text_stage->second),
             sprite == widget_sprites_.end()
                 ? std::nullopt
                 : std::optional<renderer::SpriteOverride>(sprite->second)}
        );
        // The button's quick key is underlined in its caption, and the record
        // holding the keyboard focus is ringed while the screen has the
        // keyboard.
        if (button != nullptr)
            presentation.back().quick_key = static_cast<char>(button->quick_key);
        presentation.back().focused = keyboard && static_cast<int32_t>(index) == focus;
        if (widget_caption_only_.find(name) != widget_caption_only_.end()) {
            presentation.back().caption_only = true;
            presentation.back().game_text = true;
        }
    }
    std::vector<renderer::ListPresentation> lists;
    if (screen_ == Screen::map_selection && !bound_map_names_.empty()) {
        const auto selected = static_cast<std::size_t>(std::max<int16_t>(0, modal_map_index_));
        const std::vector<std::string>& shown = bound_map_labels_.size() == bound_map_names_.size()
                                                    ? bound_map_labels_
                                                    : bound_map_names_;
        lists.push_back({"MAPNAMES", shown, map_first_visible(), selected});
        if (bound_map_grey_.size() == shown.size())
            lists.back().grey = bound_map_grey_;
    }
    // A list its scroll bar scrolls shows the rows the bar brings into view.
    if (const auto first = frontend_list_first("Campaign"))
        campaign_first_visible_ = *first;
    if (const auto first = frontend_list_first("Missions"))
        campaign_mission_first_visible_ = *first;
    if (screen_ == Screen::any_mission || screen_ == Screen::new_campaign) {
        // The list shows each campaign's name in the language; its file's
        // name stays the row's key.
        const std::vector<std::string>& shown_campaigns =
            campaign_shown_labels_.size() == campaign_labels_.size() ? campaign_shown_labels_
                                                                     : campaign_labels_;
        if (!campaign_labels_.empty())
            lists.push_back(
                {"Campaign", shown_campaigns, campaign_first_visible_, selected_campaign_index_}
            );
        if (screen_ == Screen::any_mission && !campaign_mission_labels_.empty())
            lists.push_back(
                {"Missions",
                 campaign_mission_labels_,
                 campaign_mission_first_visible_,
                 selected_mission_index_}
            );
    }
    if (screen_ == Screen::campaign_end && !end_mission_rows_.empty()) {
        lists.push_back(
            {"Missions",
             end_mission_rows_,
             campaign_mission_first_visible_,
             selected_mission_index_}
        );
    }
    if (screen_ == Screen::load_game)
        present_load_game_panel(lists);
    // A picture the screen's art lacks is drawn as none, and logged once.
    std::vector<renderer::DrawFault> faults;
    if (panel_scale() != 1.0) {
        // An enlarged panel is drawn from the surface's corner and placed
        // afterwards, so the focus outline is kept to the panel drawn there.
        PanelAtCorner at_corner(resources_.layout.gadgets.front().common);
        renderer::render_screen_into(surface_, resources_, presentation, lists, &faults);
    } else {
        renderer::render_screen_into(surface_, resources_, presentation, lists, &faults);
    }
    if (!faults.empty()) {
        // The screen, and the GUI file it was laid out from.
        std::string where = std::string(screen_label(screen_)) + " screen";
        if (!menu_gui_stems_.empty())
            where += " (" + menu_gui_stems_.front() + ".gui)";
        for (const auto& fault : faults)
            report_data_fault(where + ": " + renderer::describe_draw_fault(fault));
    }
    // Colour cells of the skirmish and every other screen drawn this way.
    // The battle room is stamped on its own draw. With cues off the pass
    // draws nothing.
    const auto& drawn_palette =
        resources_.background.palette ? *resources_.background.palette : resources_.gui_palette;
    stamp_colour_cell_markers(surface_, resources_.layout, drawn_palette, false);
    if (auto* scrolls = frontend_scrolls()) {
        renderer::refresh_layout_scrolls(*scrolls, resources_.layout);
        renderer::draw_layout_scrolls(
            surface_,
            renderer::grayed_paint(resources_, frontend_gray_table_),
            frontend_scrolls_own_art_ ? &resources_.sprites : nullptr,
            resources_.shared_sprites,
            *scrolls,
            0,
            0
        );
    }
    if (screen_ == Screen::main_menu) {
        if (menu_sparks_.dest.empty())
            renderer::reset_menu_sparks(menu_sparks_, resources_.background);
        renderer::step_menu_sparks(menu_sparks_, surface_, resources_.background);
    } else {
        menu_sparks_ = {};
    }
    if (screen_ == Screen::briefing)
        draw_briefing_overlays();
    if (const auto* picture = map_picture_.get(); screen_ == Screen::map_selection &&
                                                  picture != nullptr && !picture->rgb.empty() &&
                                                  picture->width > 0 && picture->height > 0) {
        const auto* target = widget("MAPPIC");
        if (target != nullptr && picture->destination_width > 0 &&
            picture->destination_height > 0) {
            // The picture drawer clears the gadget-sized picture to index 0 before the
            // fitted map is drawn into it.
            for (int y = 0; y < target->common.height; ++y)
                for (int x = 0; x < target->common.width; ++x) {
                    const int destination_x = target->common.x + x;
                    const int destination_y = target->common.y + y;
                    if (destination_x < 0 || destination_y < 0 ||
                        destination_x >= static_cast<int>(surface_.width) ||
                        destination_y >= static_cast<int>(surface_.height))
                        continue;
                    std::copy_n(
                        picture->clear_rgb.begin(),
                        3,
                        surface_.rgb.begin() +
                            static_cast<std::ptrdiff_t>(
                                (static_cast<std::size_t>(destination_y) * surface_.width +
                                 static_cast<std::size_t>(destination_x)) *
                                3U
                            )
                    );
                }
            for (int y = 0; y < picture->destination_height; ++y) {
                const auto source_y = static_cast<std::size_t>(y) * picture->source_height /
                                      static_cast<std::size_t>(picture->destination_height);
                for (int x = 0; x < picture->destination_width; ++x) {
                    const int destination_x = target->common.x + picture->destination_x + x;
                    const int destination_y = target->common.y + picture->destination_y + y;
                    if (destination_x < 0 || destination_y < 0 ||
                        destination_x >= static_cast<int>(surface_.width) ||
                        destination_y >= static_cast<int>(surface_.height))
                        continue;
                    const auto source_x = static_cast<std::size_t>(x) * picture->source_width /
                                          static_cast<std::size_t>(picture->destination_width);
                    const auto source = (source_y * picture->width + source_x) * 3U;
                    const auto destination =
                        (static_cast<std::size_t>(destination_y) * surface_.width +
                         static_cast<std::size_t>(destination_x)) *
                        3U;
                    std::copy_n(
                        picture->rgb.begin() + static_cast<std::ptrdiff_t>(source),
                        3,
                        surface_.rgb.begin() + static_cast<std::ptrdiff_t>(destination)
                    );
                }
            }
        }
    }
    if (screen_ == Screen::map_selection && modal_parent_surface_.width == kCanvasWidth &&
        modal_parent_surface_.height == kCanvasHeight) {
        auto composed = modal_parent_surface_;
        const auto& modal_root = resources_.layout.gadgets.front().common;
        const auto modal_width = static_cast<uint32_t>(modal_root.width);
        const auto modal_height = static_cast<uint32_t>(modal_root.height);
        const int offset_x = (kCanvasWidth - static_cast<int>(modal_width)) / 2;
        const int offset_y = (kCanvasHeight - static_cast<int>(modal_height)) / 2;
        for (uint32_t y = 0; y < modal_height; ++y) {
            for (uint32_t x = 0; x < modal_width; ++x) {
                const auto source = (static_cast<std::size_t>(y) * surface_.width + x) * 3U;
                const auto destination =
                    (static_cast<std::size_t>(offset_y + static_cast<int>(y)) * composed.width +
                     static_cast<std::size_t>(offset_x + static_cast<int>(x))) *
                    3U;
                std::copy_n(
                    surface_.rgb.begin() + static_cast<std::ptrdiff_t>(source),
                    3,
                    composed.rgb.begin() + static_cast<std::ptrdiff_t>(destination)
                );
            }
        }
        surface_ = std::move(composed);
    }
    if (screen_ == Screen::campaign_end)
        draw_campaign_end_title();
    if (panel_over_screen())
        compose_panel_over_parent();
    draw_screen_packages();
    enlarge_panel_frame();
    stamp_battle_room();
    if (!end_screen_hides_cursor())
        tick_and_draw_cursor();
}

} // namespace oa::app
