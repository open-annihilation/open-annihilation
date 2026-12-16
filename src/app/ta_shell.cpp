// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation behind the shell's game hooks, and the check that a
// runtime shut down completely can be started again in the same process.
#include "ta_shell.hpp"

#include "photo_clipboard.hpp"

#include "oa/app/extension_list.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/game_switch.hpp"
#include "oa/app/shell/game_files_hooks.hpp"
#include "oa/app/shell/game_hooks.hpp"
#include "oa/app/shell/platform_hooks.hpp"
#include "oa/app/shell/game_starts.hpp"
#include "oa/app/shell/tone_for_game.hpp"
#include "oa/data/languages/translation.hpp"
#include "oa/data/languages/unit_texts.hpp"
#include "oa/platform/allocator.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/system.hpp"
#include "oa/present/game_text.hpp"
#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/ui/gadget_render.hpp"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace oa::app {

namespace fs = std::filesystem;

/// The shell's view of a runtime. Runtime names it as a friend.
struct ShellGameAccess {
    /// Prepares the run. A status means the run ended before the loop.
    [[nodiscard]] static std::optional<int> begin_run(Runtime& runtime) {
        return runtime.begin_run();
    }

    /// Takes one frame's input. False ends the run.
    [[nodiscard]] static bool receive(Runtime& runtime) { return runtime.shell_receive(); }

    /// Steps one frame. False ends the run before the frame is produced.
    [[nodiscard]] static bool step(Runtime& runtime) { return runtime.shell_step(); }

    /// Produces the frame the step prepared.
    static void produce(Runtime& runtime) { runtime.shell_produce(); }

    /// Finishes a run the loop has ended.
    [[nodiscard]] static int end_run(Runtime& runtime) { return runtime.end_run(); }

    /// Each comparison must have been stepped by the shell. A headless
    /// match completed during preparation can give the same world digest
    /// without exercising the frame or presentation hooks.
    [[nodiscard]] static uint64_t digest(const Runtime& runtime, std::size_t ticks) {
        if (runtime.frame_drive_.frames != ticks)
            throw std::runtime_error("the shell did not produce the requested match frames");
        return runtime.match_world_digest();
    }

    /// Takes down the lifecycle watch. A runtime with none is left as it is.
    static void remove_watch(Runtime& runtime) { runtime.remove_lifecycle_watch(); }

    /// Deletes the crash record. A fatal unwind does not call this.
    static void clear_mutator(Runtime& runtime) { runtime.clear_mutator_sentinel(); }

    /// Returns the match clock's tick.
    [[nodiscard]] static uint32_t tick(const Runtime& runtime) {
        return runtime.match_timing_.tick;
    }
};

namespace {

/// How long a fresh process may run before it is stopped, in seconds.
constexpr int kChildTimeoutSeconds = 600;
/// How often a fresh process is polled, in milliseconds.
constexpr Uint32 kChildPollMs = 50;

/// Owns the runtime until shutdown, including a start that throws.
struct ActiveRuntime {
    std::unique_ptr<Runtime> runtime;
    bool armed = false;
    int depth = std::uncaught_exceptions();

    ActiveRuntime() = default;
    ActiveRuntime(ActiveRuntime&&) = default;

    /// Stops the watch before keeping the photo. A fatal unwind leaves the crash record.
    void finish_run() {
        ShellGameAccess::remove_watch(*runtime);
        keep_offered_photo_after_quit();
        if (std::uncaught_exceptions() == depth)
            ShellGameAccess::clear_mutator(*runtime);
        armed = false;
    }

    ~ActiveRuntime() {
        if (!runtime)
            return;
        if (armed)
            finish_run();
        detach_window_place_values();
        runtime->release_renderer_textures();
        // Font caches key characters by glyph address. Another game's fonts
        // may reuse those addresses as soon as this runtime goes away.
        oa::ui::frontend_renderer::forget_gui_font_characters();
        oa::ui::gadget_render::forget_font_characters();
    }
};

/// One launch: the runtime, and the sentinels that cover its run.
struct Launch {
    Options options;
    oa::AssetStore* assets = nullptr;
    const Extension* extension = nullptr;
    const ShellExtension* shell = nullptr;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    RendererHost* renderer_host = nullptr;
    std::unique_ptr<VideoCapture> capture;
    const FullScreenSwitch* full_screen = nullptr;
    std::shared_ptr<const Runtime::LibraryReturn> library;
    bool attach_window = false;
    void (*after_create)(void*) = nullptr;
    void* after_context = nullptr;

    const std::function<int(Runtime&, int)>& finish;
    ActiveRuntime active;
    int status = 1;
    bool skip_end = false;

    explicit Launch(const std::function<int(Runtime&, int)>& on_finish) : finish(on_finish) {}
};

/// Creates the runtime and prepares its run. A status from preparation ends
/// the session before the loop and skips the loop's own finish.
///
/// @param context the launch
/// @return true once the runtime exists
bool create_runtime(void* context) {
    auto* launch = static_cast<Launch*>(context);
    const ShellExtension no_shell{};
    const ShellExtension& shell = launch->shell != nullptr ? *launch->shell : no_shell;
    launch->active.runtime = std::make_unique<Runtime>(
        std::move(launch->options),
        *launch->assets,
        *launch->extension,
        launch->window,
        launch->renderer,
        launch->renderer_host,
        shell
    );
    if (launch->attach_window)
        launch->active.runtime->attach_window_place();
    launch->active.runtime->take_video_capture(std::move(launch->capture));
    if (launch->full_screen != nullptr)
        launch->active.runtime->take_full_screen_switch(*launch->full_screen);
    launch->active.runtime->take_library_return(std::move(launch->library));
    if (launch->after_create != nullptr)
        launch->after_create(launch->after_context);
    // Armed here, not at construction: a throw while the runtime is taking
    // the capture leaves the crash record, just as a failed start does.
    launch->active.armed = true;
    if (const std::optional<int> ended = ShellGameAccess::begin_run(*launch->active.runtime)) {
        launch->status = *ended;
        launch->skip_end = true;
    }
    return true;
}

/// Takes one frame's input, or ends a run that finished during preparation.
bool receive_frame(void* context) {
    auto* launch = static_cast<Launch*>(context);
    if (launch->skip_end || launch->active.runtime == nullptr)
        return false;
    return ShellGameAccess::receive(*launch->active.runtime);
}

/// Steps one frame.
bool step_frame(void* context) {
    auto* launch = static_cast<Launch*>(context);
    if (launch->active.runtime == nullptr)
        return false;
    return ShellGameAccess::step(*launch->active.runtime);
}

/// Produces one frame.
void produce_frame(void* context) {
    auto* launch = static_cast<Launch*>(context);
    if (launch->active.runtime != nullptr)
        ShellGameAccess::produce(*launch->active.runtime);
}

/// Keeps ownership inside the hook even if finishing the run throws.
void shutdown_runtime(void* context) {
    auto& launch = *static_cast<Launch*>(context);
    ActiveRuntime active = std::move(launch.active);
    if (!launch.skip_end)
        launch.status = ShellGameAccess::end_run(*active.runtime);
    active.finish_run();
    if (std::uncaught_exceptions() == active.depth) {
        const int status = active.runtime->finish_minimap_movie(launch.status);
        launch.status = launch.finish(*active.runtime, status);
    }
}

/// Returns this process's id.
unsigned long process_id() noexcept {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<unsigned long>(getpid());
#endif
}

/// Sets or clears the variable that marks the fresh process.
void set_child_marker(bool child) {
#ifdef _WIN32
    _putenv_s("OA_GAME_RESTART_CHILD", child ? "1" : "");
#else
    if (child)
        ::setenv("OA_GAME_RESTART_CHILD", "1", 1);
    else
        ::unsetenv("OA_GAME_RESTART_CHILD");
#endif
}

/// Clears the fresh-process marker however the spawn ends.
struct ChildMarker {
    ChildMarker() { set_child_marker(true); }

    ~ChildMarker() { set_child_marker(false); }

    ChildMarker(const ChildMarker&) = delete;
    ChildMarker& operator=(const ChildMarker&) = delete;
};

/// How a fresh process ended.
struct ChildEnd {
    bool started = false;
    bool timed_out = false;
    int status = 1;
};

/// Runs the program with `arguments` and writes its output to `output`.
///
/// @param arguments the program and its arguments, not null-terminated
/// @param output where standard output and standard error go
/// @return how the process ended
ChildEnd run_child(const std::vector<std::string>& arguments, const fs::path& output) {
    ChildEnd ended;
    std::vector<const char*> argv;
    argv.reserve(arguments.size() + 1);
    for (const std::string& argument : arguments)
        argv.push_back(argument.c_str());
    argv.push_back(nullptr);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0)
        throw std::runtime_error(std::string("SDL process: ") + SDL_GetError());
    const std::string output_utf8 = oa::platform::path_to_utf8(output);
    SDL_IOStream* stream = SDL_IOFromFile(output_utf8.c_str(), "wb");
    if (stream == nullptr) {
        SDL_DestroyProperties(properties);
        throw std::runtime_error("cannot write " + output_utf8);
    }
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, argv.data());
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(
        properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_REDIRECT
    );
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_POINTER, stream);
    SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    const ChildMarker marker;
    SDL_Process* process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    SDL_CloseIO(stream);
    if (process == nullptr)
        throw std::runtime_error(std::string("SDL process: ") + SDL_GetError());
    ended.started = true;
    const auto start = std::chrono::steady_clock::now();
    while (!SDL_WaitProcess(process, false, &ended.status)) {
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
                                 std::chrono::steady_clock::now() - start
        )
                                 .count();
        if (seconds > kChildTimeoutSeconds) {
            ended.timed_out = true;
            std::ignore = SDL_KillProcess(process, true);
            std::ignore = SDL_WaitProcess(process, true, &ended.status);
            break;
        }
        SDL_Delay(kChildPollMs);
    }
    SDL_DestroyProcess(process);
    return ended;
}

/// Reads a whole file. An unreadable file is empty.
std::string read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

/// Writes `bytes` over `path`.
void write_file(const fs::path& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        throw std::runtime_error("cannot write " + oa::platform::path_to_utf8(path));
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out)
        throw std::runtime_error("cannot write " + oa::platform::path_to_utf8(path));
}

/// The preferences file as this check found it.
struct PreferencesSnapshot {
    fs::path path;
    bool existed = false;
    std::string bytes;
};

/// Puts the preferences file back as the snapshot found it.
void restore_preferences(const PreferencesSnapshot& snapshot) {
    std::error_code error;
    if (snapshot.existed) {
        write_file(snapshot.path, snapshot.bytes);
        return;
    }
    fs::remove(snapshot.path, error);
}

/// The last `game-restart-digest` line in `text`.
///
/// @param text the fresh process's output
/// @return the digest
/// @throws std::runtime_error when no such line was printed
uint64_t digest_from_output(const std::string& text) {
    const std::string prefix = "game-restart-digest ";
    std::size_t found = std::string::npos;
    for (std::size_t at = 0; (at = text.find(prefix, at)) != std::string::npos;) {
        found = at;
        at += prefix.size();
    }
    if (found == std::string::npos) {
        const std::string tail = text.size() > 2000 ? text.substr(text.size() - 2000) : text;
        throw std::runtime_error("the fresh process printed no match digest\n" + tail);
    }
    const char* start = text.c_str() + found + prefix.size();
    char* end = nullptr;
    const unsigned long long value = std::strtoull(start, &end, 16);
    if (end == start)
        throw std::runtime_error("the fresh process printed no match digest");
    return static_cast<uint64_t>(value);
}

/// Prints a digest as 16 hexadecimal digits.
std::string digest_text(uint64_t digest) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%016llx", static_cast<unsigned long long>(digest));
    return buffer;
}

/// One played match.
struct PlayedMatch {
    uint64_t digest = 0;
    uint32_t tick = 0;
    int status = 1;
};

/// Plays one skirmish and shuts the runtime down, fonts and textures included.
PlayedMatch play_match(
    Options options,
    oa::AssetStore& assets,
    const Extension& extension,
    SDL_Window* window,
    SDL_Renderer* renderer,
    RendererHost* renderer_host,
    const FullScreenSwitch& full_screen,
    bool attach_window,
    const PreferencesSnapshot& preferences,
    std::size_t ticks,
    const ShellExtension& shell
) {
    restore_preferences(preferences);
    // Every match in this comparison uses the restart path. Only the shell
    // needs to know whether the two matches have a different game between them.
    options.check_game_restart = true;
    PlayedMatch played_match;
    played_match.status = play_runtime(
        std::move(options),
        assets,
        extension,
        window,
        renderer,
        renderer_host,
        nullptr,
        full_screen,
        nullptr,
        attach_window,
        nullptr,
        nullptr,
        shell,
        [&](Runtime& runtime, int status) {
            played_match.digest = ShellGameAccess::digest(runtime, ticks);
            played_match.tick = ShellGameAccess::tick(runtime);
            return status;
        }
    );
    if (played_match.status != 0)
        throw std::runtime_error(
            "the restarted game returned " + std::to_string(played_match.status)
        );
    if (static_cast<uint64_t>(played_match.tick) < ticks) {
        throw std::runtime_error(
            "the match stopped at tick " + std::to_string(played_match.tick) + " of " +
            std::to_string(ticks)
        );
    }
    return played_match;
}

/// Appends a path argument when `path` is set.
void add_path(std::vector<std::string>& argv, const char* flag, const fs::path& path) {
    if (path.empty())
        return;
    argv.emplace_back(flag);
    argv.push_back(oa::platform::path_to_utf8(path));
}

/// The process's registrations stay put across a switch. A game must leave
/// no live session, game-owned hook, folder overlay or engine heap block.
/// The heap counters cover the engine allocator, including the storage of
/// Kingdoms' extension table, not third-party or general C++ allocations.
struct SwitchAudit {
    const ShellExtension shell;
    const std::span<const GameStart> starts = registered_game_starts();
    const oa::platform::HeapStats heap = oa::platform::heap_stats();
    const PlatformHooks platform = platform_hooks();
    const GameFilesHooks files = game_files_hooks();
    const GameFilesOverlay overlay = game_files_overlay_query();
    const unsigned long process = process_id();

    /// Each registered game extension must be active again before play.
    void before_match(const ExtensionList& list) const {
        if (!float_mode_is_active(GameId::totala))
            throw std::runtime_error("Total Annihilation precision was not restored");
        if (game_files_overlay_query() != overlay)
            throw std::runtime_error("Total Annihilation's folder overlay was not restored");
        for (const auto& item : registered_extensions()) {
            if (item.game != ExtensionGame::totala)
                continue;
            if (!list.active(item.game))
                throw std::runtime_error("Total Annihilation's extensions are inactive");
        }
        if (const auto name = oa::platform::environment_value("OA_CHECK_OVERLAY_EXTENSION")) {
            if (list.context_of(name->c_str()) == nullptr || overlay == nullptr)
                throw std::runtime_error("the expansion extension or its overlay is missing");
        }
    }

    /// Compares the running process with its state before the first match.
    void after_shutdown(const ExtensionList& list, const char* game) const {
        const auto fail = [game](const char* what) {
            throw std::runtime_error(std::string("game-switch-leaks after ") + game + ": " + what);
        };
        if (process_id() != process)
            fail("process changed");
        if (GameSession::active())
            fail("game session still running");
        const auto registered = registered_game_starts();
        if (registered.data() != starts.data() || registered.size() != starts.size())
            fail("game-start registrations changed");
        if (list.shell() != shell)
            fail("shell extension hooks changed");
        if (platform_hooks().context != platform.context ||
            platform_hooks().window_ready != platform.window_ready ||
            game_files_hooks().context != files.context ||
            game_files_hooks().show_picker != files.show_picker)
            fail("platform hooks changed");
        if (list.active(ExtensionGame::totala) || list.combined().register_screens ||
            list.combined().draw_match_overlay || list.combined().run_mode)
            fail("Total Annihilation extension hooks still active");
        for (const auto& item : registered_extensions()) {
            if (item.game == ExtensionGame::totala && list.context_of(item.name) != nullptr)
                fail(item.name);
        }
        if (game_files_overlay_query() != nullptr)
            fail("folder overlay still installed");
        if (oa::present::game_text_hooks() != oa::present::GameTextHooks{})
            fail("game text hooks still installed");
        if (oa::data::languages::translation_hooks() != oa::data::languages::TranslationHooks{} ||
            oa::data::languages::unit_text_sink())
            fail("language hooks still installed");
        const auto live = oa::platform::heap_stats();
        if (live.live_blocks != heap.live_blocks || live.live_bytes != heap.live_bytes)
            fail("live engine heap blocks or bytes changed");
        std::printf("game-switch-leaks 0 after %s\n", game);
    }
};

/// Runs Kingdoms through its registered start with no Total Annihilation
/// hooks active, then restores Total Annihilation for the second match.
void visit_kingdoms(const SwitchAudit& audit, ExtensionList& extensions) {
    const auto folder = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR");
    if (!folder || folder->empty())
        throw std::runtime_error("OA_KINGDOMS_GAME_DIR is not set");
    const GameStart* kingdoms = find_game_start(audit.starts, "kingdoms");
    if (!kingdoms || !kingdoms->start)
        throw std::runtime_error("this build cannot start Total Annihilation: Kingdoms");

    const std::vector<std::string> words{
        "--game", "--game-dir", "--skip-intro", "--mute", "--headless-check", "--frames"
    };
    GameStartFacts facts;
    facts.folder = oa::platform::path_from_utf8(*folder);
    facts.command_words = words;
    facts.headless = true;
    facts.frame_limit = 1;
    select_tone_set(&oa::platform::kingdoms());
    apply_float_mode(GameId::kingdoms);
    const auto before = oa::platform::heap_stats();
    const int status = kingdoms->start(facts);
    if (!float_mode_is_active(GameId::kingdoms))
        throw std::runtime_error("Kingdoms precision changed during the game");
    if (status != 0)
        throw std::runtime_error(
            "Kingdoms returned " + std::to_string(status) + " from the switch"
        );
    audit.after_shutdown(extensions, "Kingdoms");
    if (oa::platform::heap_stats().total_allocations == before.total_allocations)
        throw std::runtime_error("Kingdoms did not allocate its extension table");

    apply_float_mode(GameId::totala);
    select_tone_set(&oa::platform::total_annihilation());
    extensions.activate(ExtensionGame::totala);
    set_game_files_overlay(audit.overlay);
    audit.before_match(extensions);
}

} // namespace

int play_runtime(
    Options options,
    oa::AssetStore& assets,
    const Extension& extension,
    SDL_Window* window,
    SDL_Renderer* renderer,
    RendererHost* renderer_host,
    std::unique_ptr<VideoCapture> capture,
    const FullScreenSwitch& full_screen,
    std::shared_ptr<const Runtime::LibraryReturn> library,
    bool attach_window,
    void (*after_create)(void* context),
    void* after_context,
    const ShellExtension& shell,
    const std::function<int(Runtime&, int)>& finish
) {
    Launch launch(finish);
    launch.options = std::move(options);
    launch.assets = &assets;
    launch.extension = &extension;
    launch.shell = &shell;
    launch.window = window;
    launch.renderer = renderer;
    launch.renderer_host = renderer_host;
    launch.capture = std::move(capture);
    launch.full_screen = &full_screen;
    launch.library = std::move(library);
    launch.attach_window = attach_window;
    launch.after_create = after_create;
    launch.after_context = after_context;

    GameHooks hooks;
    hooks.context = &launch;
    hooks.create = create_runtime;
    hooks.receive_input = receive_frame;
    hooks.step = step_frame;
    hooks.produce_frame = produce_frame;
    hooks.shutdown = shutdown_runtime;

    GameSession session;
    if (!session.start(hooks))
        throw std::runtime_error("the game refused to start");
    session.drive();

    return launch.status;
}

int run_game_restart_check(
    Options options,
    oa::AssetStore& assets,
    const Extension& extension,
    SDL_Window* window,
    SDL_Renderer* renderer,
    RendererHost* renderer_host,
    const FullScreenSwitch& full_screen,
    bool attach_window,
    const ShellExtension& shell,
    ExtensionList& extensions
) {
    const auto child_flag = oa::platform::environment_value("OA_GAME_RESTART_CHILD");
    const bool child = !options.check_game_switch && child_flag.has_value() && *child_flag == "1";
    if (!options.match_ticks)
        options.match_ticks = 30;
    if (!options.seed)
        options.seed = 1;
    const std::size_t ticks = *options.match_ticks;

    if (!options.preferences_file) {
        const fs::path scratch =
            fs::temp_directory_path() / ("oa-game-restart-" + std::to_string(process_id()));
        std::error_code error;
        fs::create_directories(scratch, error);
        if (error)
            throw std::runtime_error("cannot make " + oa::platform::path_to_utf8(scratch));
        options.preferences_file = scratch / "preferences.conf";
    }

    PreferencesSnapshot preferences;
    preferences.path = *options.preferences_file;
    {
        std::error_code error;
        preferences.existed = fs::is_regular_file(preferences.path, error);
        if (preferences.existed)
            preferences.bytes = read_file(preferences.path);
    }
    const fs::path child_preferences = preferences.path.parent_path() / "game-restart-child.conf";
    if (preferences.existed)
        write_file(child_preferences, preferences.bytes);
    else {
        std::error_code error;
        fs::remove(child_preferences, error);
    }

    if (child) {
        const PlayedMatch played = play_match(
            options,
            assets,
            extension,
            window,
            renderer,
            renderer_host,
            full_screen,
            attach_window,
            preferences,
            ticks,
            shell
        );
        std::printf("game-restart-digest %s\n", digest_text(played.digest).c_str());
        std::fflush(stdout);
        return 0;
    }

    const SwitchAudit audit{shell};
    if (options.check_game_switch)
        audit.before_match(extensions);
    const PlayedMatch first = play_match(
        options,
        assets,
        extension,
        window,
        renderer,
        renderer_host,
        full_screen,
        attach_window,
        preferences,
        ticks,
        shell
    );
    if (options.check_game_switch) {
        extensions.deactivate(ExtensionGame::totala);
        set_game_files_overlay(nullptr);
        audit.after_shutdown(extensions, "first Total Annihilation match");
        visit_kingdoms(audit, extensions);
    }
    const PlayedMatch second = play_match(
        options,
        assets,
        extension,
        window,
        renderer,
        renderer_host,
        full_screen,
        attach_window,
        preferences,
        ticks,
        shell
    );

    if (options.check_game_switch) {
        extensions.deactivate(ExtensionGame::totala);
        set_game_files_overlay(nullptr);
        audit.after_shutdown(extensions, "second Total Annihilation match");
    }
#ifdef SDL_PLATFORM_IOS
    // An app on this platform cannot start a second copy of itself.
    if (options.check_game_switch) {
        if (first.digest != second.digest)
            throw std::runtime_error("The match digest changed after switching games");
        std::printf(
            "game-switch: digest %s matches the first match\n", digest_text(first.digest).c_str()
        );
        std::printf("game-switch: same process\n");
        std::fflush(stdout);
        return 0;
    }
#endif
    const std::string executable = oa::platform::program_executable();
    if (executable.empty())
        throw std::runtime_error("the game's program was not found");
    std::vector<std::string> argv;
    argv.push_back(executable);
    add_path(argv, "--game-dir", options.game_dir);
    argv.emplace_back("--skip-intro");
    argv.emplace_back("--mute");
    argv.emplace_back("--headless-check");
    argv.emplace_back("--check-game-restart");
    argv.emplace_back("--match-ticks");
    argv.push_back(std::to_string(ticks));
    argv.emplace_back("--seed");
    argv.push_back(std::to_string(*options.seed));
    add_path(argv, "--mod", options.mod_file);
    add_path(argv, "--mod-dir", options.mod_dir);
    if (options.data_dir)
        add_path(argv, "--data-dir", *options.data_dir);
    if (options.user_folder)
        add_path(argv, "--user-folder", *options.user_folder);
    add_path(argv, "--preferences-file", child_preferences);

    const fs::path output =
        fs::temp_directory_path() / ("oa-game-restart-" + std::to_string(process_id()) + ".txt");
    const ChildEnd ended = run_child(argv, output);
    const std::string printed = read_file(output);
    if (!ended.started || ended.timed_out || ended.status != 0) {
        const std::string tail =
            printed.size() > 2000 ? printed.substr(printed.size() - 2000) : printed;
        throw std::runtime_error(
            "the fresh process " + std::string(ended.timed_out ? "was stopped" : "failed") + "\n" +
            tail
        );
    }
    const uint64_t fresh = digest_from_output(printed);
    if (second.digest != first.digest || fresh != first.digest) {
        throw std::runtime_error(
            "a restarted match digested " + digest_text(second.digest) + " and a fresh process " +
            digest_text(fresh) + " where the first start digested " + digest_text(first.digest)
        );
    }
    std::printf(
        "%s: digest %s matches a fresh process\n",
        options.check_game_switch ? "game-switch" : "game-restart",
        digest_text(first.digest).c_str()
    );
    if (options.check_game_switch)
        std::printf("game-switch: same process\n");
    std::fflush(stdout);
    return 0;
}
} // namespace oa::app
