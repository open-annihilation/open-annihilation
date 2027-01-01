// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --benchmark-suite: every run of every scene in a child process of the
// game, one at a time, each after the pre-flight and a rest, and the result
// file written after each scene.
#include "oa/app/benchmark_suite.hpp"

#include "oa/platform/files.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <system_error>
#include <tuple>
#include <vector>

namespace oa::app::benchmark_suite {
namespace {

namespace fs = std::filesystem;

/// The longest one run may take before it is stopped, in seconds.
constexpr uint32_t kRunTimeoutSeconds = 1'800;
/// The longest a check's run may take, in seconds.
constexpr uint32_t kCheckRunTimeoutSeconds = 300;
/// How often the pre-flight looks at the machine again while it waits, in milliseconds.
constexpr uint32_t kQuietPollMilliseconds = 5'000;
/// How often a running child is asked whether it has ended, in milliseconds.
constexpr uint32_t kChildPollMilliseconds = 100;
/// Milliseconds in a second.
constexpr uint32_t kMillisecondsPerSecond = 1'000;

using Clock = std::chrono::steady_clock;

/// Returns seconds since a time.
double seconds_since(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

/// Returns the time now, UTC, as ISO 8601.
std::string utc_now() {
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
#if defined(_WIN32)
    gmtime_s(&parts, &now);
#else
    gmtime_r(&now, &parts);
#endif
    char text[32]{};
    std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%SZ", &parts);
    return text;
}

/// Returns a file's text; empty when it cannot be read.
std::string file_text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// Writes a file's text; false when it cannot be written.
bool write_file(const fs::path& path, std::string_view text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return static_cast<bool>(out);
}

/// Writes the result file through a file beside it, so that a reader never
/// sees half of one.
bool write_result(const fs::path& out, const Result& result) {
    fs::path partial = out;
    partial += ".partial";
    if (!write_file(partial, result_json(result)))
        return false;
    std::error_code error;
    fs::rename(partial, out, error);
    return !error;
}

/// How a child run ended.
struct Ended {
    bool started{};   ///< whether it started at all
    bool timed_out{}; ///< whether it was stopped for taking too long
    int status{};     ///< its exit status
};

/// Plays one run: the game with its arguments, its output to a file.
Ended play(const std::vector<std::string>& arguments, const fs::path& output, uint32_t timeout) {
    Ended ended;
    std::vector<const char*> argv;
    argv.reserve(arguments.size() + 1);
    for (const auto& argument : arguments)
        argv.push_back(argument.c_str());
    argv.push_back(nullptr);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0)
        return ended;
    const std::string output_utf8 = oa::platform::path_to_utf8(output);
    SDL_IOStream* stream = SDL_IOFromFile(output_utf8.c_str(), "wb");
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, argv.data());
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    if (stream != nullptr) {
        SDL_SetNumberProperty(
            properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_REDIRECT
        );
        SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_POINTER, stream);
        SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    } else {
        SDL_SetNumberProperty(
            properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL
        );
        SDL_SetNumberProperty(
            properties, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL
        );
    }
    SDL_Process* process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (stream != nullptr)
        SDL_CloseIO(stream);
    if (process == nullptr)
        return ended;
    ended.started = true;
    const auto start = Clock::now();
    while (!SDL_WaitProcess(process, false, &ended.status)) {
        if (seconds_since(start) > timeout) {
            ended.timed_out = true;
            std::ignore = SDL_KillProcess(process, true);
            std::ignore = SDL_WaitProcess(process, true, &ended.status);
            break;
        }
        SDL_Delay(kChildPollMilliseconds);
    }
    SDL_DestroyProcess(process);
    return ended;
}

/// Returns what a run printed: its output and the log folder's logs.
std::string run_output(const fs::path& folder) {
    std::string text = file_text(folder / "stdout.txt");
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(folder / "logs", error))
        if (entry.is_regular_file(error))
            text += "\n" + file_text(entry.path());
    return text;
}

/// The longest a run of a suite waits for a quiet machine, in seconds.
uint32_t longest_wait(const Choice& choice) {
    return choice.suite == "battle" ? battle_quiet_wait_seconds : quiet_wait_seconds;
}

/// Waits for a quiet machine, up to some seconds, telling the waits.
Quiet wait_for_quiet(std::ostream& out, uint32_t longest) {
    const auto start = Clock::now();
    Quiet quiet = look_at_machine();
    while (!quiet.quiet && seconds_since(start) < longest) {
        out << "benchmark-suite: waiting for a quiet machine:";
        if (quiet.load)
            out << " load " << *quiet.load << " of " << quiet.load_limit;
        if (quiet.busy_percent)
            out << " processors " << static_cast<int>(*quiet.busy_percent) << "% busy";
        for (const auto& [name, percent] : quiet.busy)
            out << ", " << name << " " << static_cast<int>(percent) << "%";
        out << '\n' << std::flush;
        SDL_Delay(kQuietPollMilliseconds);
        quiet = look_at_machine();
    }
    quiet.waited_seconds = seconds_since(start);
    return quiet;
}

/// Returns the metric of a name in a run, if it measured it.
std::optional<double> metric(const std::vector<Metric>& metrics, std::string_view name) {
    for (const Metric& entry : metrics)
        if (entry.name == name)
            return entry.value;
    return std::nullopt;
}

/// Returns the settings the whole suite holds to.
std::vector<std::pair<std::string, std::string>> suite_settings(const Choice& choice) {
    return {
        {"resolution", choice.resolution},
        {"seed", std::to_string(scene_seed)},
        {"warmup_ticks", std::to_string(warmup_ticks)},
        {"max_fps", "0 (no cap)"},
        {"vertical_sync", "off"},
        {"renderer", "each scene's own (its renderer)"},
        {"presented",
         choice.offscreen ? "offscreen: no window, each frame waits for the card to finish it"
                          : "in a window"},
        {"anti_aliasing", "4"},
        {"draw_threads", "automatic"},
        {"simulation_threads", "1 (this build's simulation runs on one thread)"},
        {"frame_policy", "the player's interactive frame, never the director's render"},
        {"rest_seconds", std::to_string(rest_seconds)},
        {"quiet_load", "under 2 for every 8 logical processors"},
        {"quiet_process_percent", "20"},
        {"quiet_wait_seconds", std::to_string(longest_wait(choice))},
    };
}

} // namespace

int run(const Request& request, std::ostream& out) {
    Result result;
    result.suite = request.choice.suite;
    result.game = request.choice.game;
    result.offscreen = request.choice.offscreen;
    result.check = request.check;
    result.runs = request.choice.runs;
    result.started = utc_now();
    result.engine_version = request.engine_version;
    result.engine_build = request.engine_build;
    result.version_line = request.version_line;
    result.machine = read_machine();
    result.settings = suite_settings(request.choice);
    std::error_code error;
    const fs::path work =
        fs::temp_directory_path(error) /
        ("oa-benchmark-suite-" + std::to_string(Clock::now().time_since_epoch().count()));
    fs::create_directories(work, error);
    if (error) {
        out << "benchmark-suite: cannot make the runs' folder " << oa::platform::path_to_utf8(work)
            << ": " << error.message() << '\n';
        return 1;
    }
    if (!write_result(request.out, result)) {
        out << "benchmark-suite: cannot write " << oa::platform::path_to_utf8(request.out) << '\n';
        return 1;
    }
    out << "benchmark-suite: " << game_name(result.game) << " " << result.suite << ", "
        << (result.offscreen ? "offscreen, " : "") << request.choice.scenes.size() << " scenes, "
        << result.runs << (result.runs == 1 ? " run" : " runs") << " each"
        << (request.check ? ", a check's short runs" : "") << ", on " << result.machine.cpu << '\n'
        << std::flush;
    bool keep_work = false;
    bool first = true;
    for (const Scene& scene : request.choice.scenes) {
        SceneResult scene_result;
        scene_result.scene = scene;
        for (uint32_t index = 0; index < request.choice.runs; ++index) {
            if (!first && !request.check) {
                out << "benchmark-suite: resting " << rest_seconds << " s\n" << std::flush;
                SDL_Delay(rest_seconds * kMillisecondsPerSecond);
            }
            first = false;
            Run played;
            if (!request.check)
                played.quiet = wait_for_quiet(out, longest_wait(request.choice));
            const fs::path folder = work / (scene.name + "-" + std::to_string(index + 1));
            fs::create_directories(folder / "data", error);
            fs::create_directories(folder / "logs", error);
            const RunFiles files = run_files(scene, request.check);
            for (const auto& [name, text] : files.files)
                std::ignore = write_file(folder / name, text);
            RunPlace place;
            place.program = request.program;
            place.folder = folder;
            place.game_dir = request.game_dir;
            place.mod_dir = request.mod_dir;
            place.report = folder / "report.json";
            place.resolution = request.choice.resolution;
            place.offscreen = request.choice.offscreen;
            if (!request.choice.shots.empty() && scene.kind != SceneKind::ticks)
                place.shot = folder / "shot.png";
            out << "benchmark-suite: " << scene.name << " run " << index + 1 << " of "
                << request.choice.runs << '\n'
                << std::flush;
            const auto start = Clock::now();
            const Ended ended = play(
                run_arguments(scene, files, place),
                folder / "stdout.txt",
                request.check ? kCheckRunTimeoutSeconds : kRunTimeoutSeconds
            );
            played.seconds = seconds_since(start);
            if (!ended.started) {
                played.reason = std::string("the game could not be started: ") + SDL_GetError();
            } else if (scene.kind == SceneKind::ticks) {
                read_battle_report(file_text(place.report), played);
            } else {
                read_bench_output(run_output(folder), played);
            }
            if (ended.timed_out) {
                played.measured = false;
                played.reason =
                    "the run took longer than " +
                    std::to_string(request.check ? kCheckRunTimeoutSeconds : kRunTimeoutSeconds) +
                    " s and was stopped";
            }
            if (ended.started && !ended.timed_out && ended.status != 0) {
                const std::string status =
                    "the game ended with status " + std::to_string(ended.status);
                played.reason = played.measured ? status : played.reason + " (" + status + ")";
                played.measured = false;
            }
            // The frame the run presented after its span, kept beside the
            // result whether or not the run measured.
            if (!place.shot.empty() && fs::exists(place.shot, error)) {
                fs::create_directories(request.choice.shots, error);
                const fs::path kept =
                    request.choice.shots / (scene.name + "-" + std::to_string(index + 1) + ".png");
                fs::copy_file(place.shot, kept, fs::copy_options::overwrite_existing, error);
                if (!error)
                    out << "benchmark-suite: " << scene.name << " screenshot "
                        << oa::platform::path_to_utf8(kept) << '\n';
                error.clear();
            }
            if (!played.measured) {
                keep_work = true;
                played.reason += " (its files: " + oa::platform::path_to_utf8(folder) + ")";
                out << "benchmark-suite: " << scene.name << " not measured: " << played.reason
                    << '\n';
            } else if (const auto fps = metric(played.metrics, "fps")) {
                out << "benchmark-suite: " << scene.name << " " << *fps << " fps, 1% low "
                    << metric(played.metrics, "low1_fps").value_or(0) << " fps, frame p99 "
                    << metric(played.metrics, "frame_p99_ms").value_or(0) << " ms\n";
            } else {
                out << "benchmark-suite: " << scene.name << " tick p50 "
                    << metric(played.metrics, "tick_p50_ms").value_or(0) << " ms, p99 "
                    << metric(played.metrics, "tick_p99_ms").value_or(0) << " ms\n";
            }
            out << std::flush;
            if (result.graphics.empty() && !played.device.empty())
                result.graphics = played.device;
            scene_result.runs.push_back(std::move(played));
        }
        summarise(scene_result);
        result.scenes.push_back(std::move(scene_result));
        if (!write_result(request.out, result)) {
            out << "benchmark-suite: cannot write " << oa::platform::path_to_utf8(request.out)
                << '\n';
            return 1;
        }
    }
    result.finished = utc_now();
    if (!write_result(request.out, result)) {
        out << "benchmark-suite: cannot write " << oa::platform::path_to_utf8(request.out) << '\n';
        return 1;
    }
    if (!keep_work)
        fs::remove_all(work, error);
    std::size_t measured = 0;
    for (const SceneResult& scene : result.scenes)
        measured += scene.measured;
    out << "benchmark-suite: " << measured << " of " << result.scenes.size()
        << " scenes measured; the result is in " << oa::platform::path_to_utf8(request.out) << '\n';
    return 0;
}

} // namespace oa::app::benchmark_suite
