// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation behind the shell's game hooks, and the check that a
// runtime shut down completely can be started again in the same process.
#include "ta_shell.hpp"

#include "photo_clipboard.hpp"

#include "oa/app/shell/game_hooks.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/ui/gadget_render.hpp"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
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

    /// Digests the match the runtime is playing.
    [[nodiscard]] static uint64_t digest(const Runtime& runtime) {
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

    std::unique_ptr<Runtime> runtime;
    Runtime* object = nullptr;
    int status = 1;
    bool skip_end = false;
    bool armed = false;
    int depth = std::uncaught_exceptions();

    ~Launch() {
        if (object == nullptr)
            return;
        ShellGameAccess::remove_watch(*object);
        if (!armed)
            return;
        keep_offered_photo_after_quit();
        if (std::uncaught_exceptions() == depth)
            ShellGameAccess::clear_mutator(*object);
    }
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
    launch->runtime = std::make_unique<Runtime>(
        std::move(launch->options),
        *launch->assets,
        *launch->extension,
        launch->window,
        launch->renderer,
        launch->renderer_host,
        shell
    );
    launch->object = launch->runtime.get();
    if (launch->attach_window)
        launch->object->attach_window_place();
    launch->object->take_video_capture(std::move(launch->capture));
    if (launch->full_screen != nullptr)
        launch->object->take_full_screen_switch(*launch->full_screen);
    launch->object->take_library_return(std::move(launch->library));
    if (launch->after_create != nullptr)
        launch->after_create(launch->after_context);
    // Armed here, not at construction: a throw while the runtime is taking
    // the capture leaves the crash record, as a throw before run() did.
    launch->armed = true;
    if (const std::optional<int> ended = ShellGameAccess::begin_run(*launch->object)) {
        launch->status = *ended;
        launch->skip_end = true;
    }
    return true;
}

/// Takes one frame's input, or ends a run that finished during preparation.
bool receive_frame(void* context) {
    auto* launch = static_cast<Launch*>(context);
    if (launch->skip_end || launch->object == nullptr)
        return false;
    return ShellGameAccess::receive(*launch->object);
}

/// Steps one frame.
bool step_frame(void* context) {
    auto* launch = static_cast<Launch*>(context);
    if (launch->object == nullptr)
        return false;
    return ShellGameAccess::step(*launch->object);
}

/// Produces one frame.
void produce_frame(void* context) {
    auto* launch = static_cast<Launch*>(context);
    if (launch->object != nullptr)
        ShellGameAccess::produce(*launch->object);
}

/// Finishes a run the loop ended. A run that finished during preparation
/// has already done its own finish.
void shutdown_runtime(void* context) {
    auto* launch = static_cast<Launch*>(context);
    if (launch->skip_end || launch->object == nullptr)
        return;
    launch->status = ShellGameAccess::end_run(*launch->object);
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
    std::srand(1);
    PlayedRuntime played = play_runtime(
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
        shell
    );
    if (played.runtime == nullptr)
        throw std::runtime_error("the game did not start");
    PlayedMatch played_match;
    played_match.digest = ShellGameAccess::digest(*played.runtime);
    played_match.tick = ShellGameAccess::tick(*played.runtime);
    played_match.status = played.runtime->finish_minimap_movie(played.status);
    detach_window_place_values();
    played.runtime->release_renderer_textures();
    oa::ui::frontend_renderer::forget_gui_font_characters();
    oa::ui::gadget_render::forget_font_characters();
    played.runtime.reset();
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

} // namespace

PlayedRuntime play_runtime(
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
    const ShellExtension& shell
) {
    Launch launch;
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

    PlayedRuntime played;
    played.status = launch.status;
    played.runtime = std::move(launch.runtime);
    return played;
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
    const ShellExtension& shell
) {
    const auto child_flag = oa::platform::environment_value("OA_GAME_RESTART_CHILD");
    const bool child = child_flag.has_value() && *child_flag == "1";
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
        "game-restart: digest %s matches a fresh process\n", digest_text(first.digest).c_str()
    );
    std::fflush(stdout);
    return 0;
}

} // namespace oa::app
