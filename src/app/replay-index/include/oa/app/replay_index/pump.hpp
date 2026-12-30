// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One shelf pump for every game. The games differ in the recording's game,
// the mod folder, and which row is read next. The wait, the retries and the
// one process at a time are the same.
#pragma once

#include "oa/app/replay_index/pass.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace oa::app::replay_index {

namespace fs = std::filesystem;

/// Spawns of one file that fail before that row is left as unread no longer.
inline constexpr int index_spawn_tries = 3;
/// Frames between a spawn that failed and the next try.
inline constexpr int index_backoff_frames = 45;

/// The one index pass a shelf has running, and the tries still owed to a file.
struct IndexJob {
    SDL_Process* process{nullptr}; ///< the process; null while none runs
    int pid{0};                    ///< its process id; 0 when unnamed
    std::string target{};          ///< the replay it is reading, below Recordings
    fs::path output{};             ///< the file it writes
    fs::path errors{};             ///< its standard error
    fs::path scratch{};            ///< its folder, under the player's own
    int failures{0};               ///< spawns that failed for failed_path
    std::string failed_path{};     ///< the replay those failures belong to
    int backoff{0};                ///< frames to wait before the next spawn
};

/// What one game's shelf tells the pump. The function pointers may be null.
struct IndexPump {
    /// False stops a running pass and starts nothing. A match, a closed
    /// library, a shelf that has not listed, or no player folder.
    bool run{false};
    fs::path user_folder{};      ///< the player's folder
    fs::path game_dir{};         ///< the folder this run plays
    fs::path preferences_file{}; ///< this run's preferences
    std::string content{};       ///< `--content`; empty reads the preferences
    void* context{nullptr};      ///< handed to each function
    /// The next replay below Recordings. Empty when every row is read or waiting.
    std::string (*next_path)(void* context){nullptr};
    /// Names the file, the mod folder, the map pack and the game. False when
    /// this row cannot be started.
    bool (*prepare)(void* context, const std::string& path, IndexPassRequest& request){nullptr};
    /// A timeline the pass wrote. True when the row was stored.
    bool (*store_text)(void* context, const std::string& path, std::string text){nullptr};
    /// A pass that ran and could not be read, or a spawn that failed its tries.
    /// True when the row was stored.
    bool (*store_refusal)(void* context, const std::string& path){nullptr};
    /// A line of the pump, the same words for every game.
    void (*log)(void* context, std::string_view line){nullptr};
    /// A pass stopped because `run` became false. The pid was running.
    void (*stopped)(void* context, int pid){nullptr};
};

/// Polls the index pass and starts the next file when none is running.
///
/// One process at a time. While `run` is false a pass is stopped and nothing
/// is stored. A pass that exits is stored at once: the text when it can be
/// read, otherwise a refusal. Only a spawn that does not start is tried again,
/// `index_spawn_tries` times, with `index_backoff_frames` between them.
///
/// @param job the pass this shelf has running
/// @param pump what this game's shelf asks
/// @return true when a timeline or a refusal was stored
[[nodiscard]] bool pump_index(IndexJob& job, const IndexPump& pump);

/// Stops the pass and reaps it. A pass that is stopped writes nothing. The
/// scratch folder is left for the caller. Safe when none is running.
///
/// @param job the pass
/// @return the pid that was stopped; 0 when none was running
[[nodiscard]] int stop_index_job(IndexJob& job) noexcept;

} // namespace oa::app::replay_index
