// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shelf pump. See oa/app/replay_index/pump.hpp.

#include "oa/app/replay_index/pump.hpp"

#include "oa/formats/oademo/timeline_index.hpp"

#include <cstdint>
#include <fstream>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

#ifndef OA_PROCESS_SPAWNING
#error "OA_PROCESS_SPAWNING (0 or 1) says whether the game may start other programs"
#endif

namespace oa::app::replay_index {
namespace {

namespace oademo = oa::formats::oademo;

/// Reads a whole file as text, or empty when it cannot be read or is too large.
///
/// @param file the file
/// @return the text
std::string read_pass_text(const fs::path& file) {
    std::error_code failure;
    const auto size = fs::file_size(file, failure);
    if (failure || size > 64ULL * 1024ULL * 1024ULL)
        return {};
    std::ifstream input(file, std::ios::binary);
    if (!input)
        return {};
    std::string text(static_cast<std::size_t>(size), '\0');
    input.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (input.gcount() != static_cast<std::streamsize>(text.size()))
        return {};
    return text;
}

void say(const IndexPump& pump, std::string line) {
    if (pump.log != nullptr)
        pump.log(pump.context, line);
}

/// Counts a spawn that did not start. After a few tries the row is left
/// until the shelf stores a refusal, so the same file is not started on
/// every frame.
///
/// @param job the pass
/// @param pump the shelf
/// @param path the replay
/// @return true when the refusal was stored
bool note_spawn_failure(IndexJob& job, const IndexPump& pump, const std::string& path) {
    if (job.failed_path != path) {
        job.failed_path = path;
        job.failures = 0;
    }
    ++job.failures;
    if (job.failures >= index_spawn_tries) {
        const bool stored = pump.store_refusal != nullptr && pump.store_refusal(pump.context, path);
        job.failures = 0;
        job.failed_path.clear();
        job.backoff = 0;
        return stored;
    }
    job.backoff = index_backoff_frames;
    return false;
}

/// Starts one pass. Its standard output is discarded.
///
/// @param job the pass
/// @param pump the shelf
/// @param relative the replay, below Recordings
/// @return false when the process did not start
bool spawn_pass(IndexJob& job, const IndexPump& pump, const std::string& relative) {
    IndexPassRequest request;
    request.user_folder = pump.user_folder;
    request.game_dir = pump.game_dir;
    request.preferences_file = pump.preferences_file;
    request.content = pump.content;
    request.scratch = pump.user_folder / ".index-pass";
    request.output_name = "out.json";
    request.pipe_stdout = false;
    if (pump.prepare == nullptr || !pump.prepare(pump.context, relative, request))
        return false;
    const IndexPassHandles started = launch_index_pass(request);
    if (!started.started || started.process == nullptr)
        return false;
    job.process = started.process;
    job.pid = started.pid;
    job.target = relative;
    job.output = started.output;
    job.errors = started.errors;
    job.scratch = request.scratch;
    job.failures = 0;
    job.failed_path.clear();
    say(pump, "index pass started pid " + std::to_string(started.pid));
    return true;
}

} // namespace

int stop_index_job(IndexJob& job) noexcept {
#if defined(__ANDROID__) || !OA_PROCESS_SPAWNING
    static_cast<void>(job);
    return 0;
#else
    if (job.process == nullptr)
        return 0;
    const int pid = job.pid;
    SDL_KillProcess(job.process, true);
    int exit_code = 0;
    std::ignore = SDL_WaitProcess(job.process, true, &exit_code);
    SDL_DestroyProcess(job.process);
    job.process = nullptr;
    job.pid = 0;
    job.target.clear();
    std::error_code failed;
    if (!job.output.empty()) {
        fs::remove(job.output, failed);
        job.output.clear();
    }
    // A pass that was stopped writes nothing, and its output is not the game's.
    if (!job.errors.empty()) {
        fs::remove(job.errors, failed);
        job.errors.clear();
    }
    return pid;
#endif
}

bool pump_index(IndexJob& job, const IndexPump& pump) {
#if defined(__ANDROID__) || !OA_PROCESS_SPAWNING
    static_cast<void>(job);
    static_cast<void>(pump);
    return false;
#else
    if (!pump.run) {
        const int pid = stop_index_job(job);
        if (pid != 0 && pump.stopped != nullptr)
            pump.stopped(pump.context, pid);
        return false;
    }
    if (job.process != nullptr) {
        int exit_code = 0;
        if (!SDL_WaitProcess(job.process, false, &exit_code))
            return false;
        const int pid = job.pid;
        const std::string target = job.target;
        const fs::path output = job.output;
        const fs::path errors = job.errors;
        SDL_DestroyProcess(job.process);
        job.process = nullptr;
        job.pid = 0;
        job.target.clear();
        job.output.clear();
        job.errors.clear();
        say(pump, "index pass stopped pid " + std::to_string(pid));
        std::string text;
        if (exit_code == 0)
            text = read_pass_text(output);
        const std::string reason = index_pass_reason(errors);
        std::error_code failed;
        fs::remove(output, failed);
        fs::remove(errors, failed);
        const bool usable =
            exit_code == 0 && !text.empty() && oademo::parse_timeline_index(text).has_value();
        if (usable) {
            say(pump, "index pass read " + target);
            return pump.store_text != nullptr &&
                   pump.store_text(pump.context, target, std::move(text));
        }
        std::string line =
            "index pass could not read " + target + " (exit " + std::to_string(exit_code) + ")";
        if (!reason.empty()) {
            line += ": ";
            line += reason;
        }
        say(pump, line);
        return pump.store_refusal != nullptr && pump.store_refusal(pump.context, target);
    }
    if (job.backoff > 0) {
        --job.backoff;
        return false;
    }
    if (pump.next_path == nullptr)
        return false;
    const std::string relative = pump.next_path(pump.context);
    if (relative.empty())
        return false;
    if (spawn_pass(job, pump, relative))
        return false;
    say(pump, "the index pass could not start");
    return note_spawn_failure(job, pump, relative);
#endif
}

} // namespace oa::app::replay_index
