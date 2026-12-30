// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/opened_files.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/package_install/handoff.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/shell/unattended.hpp"
#include "oa/app/shell/window_icon.hpp"
#include "oa/app/startup/game_locate.hpp"
#include "oa/base/threads.hpp"
#include "oa/platform/file_types.hpp"
#include "oa/platform/log_files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace oa::app {

namespace fs = std::filesystem;

namespace {

/// The longest a second start waits for the running copy to take the mod
/// packages it handed over, in milliseconds.
constexpr uint32_t kHandoffWaitMs = 3000;
/// How often it looks whether they were taken, in milliseconds.
constexpr uint32_t kHandoffPollMs = 50;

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
void register_file_types_for_player(const StartOptions& options) {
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
bool hand_over_or_lock(
    const StartOptions& options, std::unique_ptr<package_install::FileLock>& lock
) {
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

} // namespace

bool unattended_display() {
    const char* ci = SDL_getenv("CI");
    const char* video = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    return unattended_environment(
        ci == nullptr ? std::string_view{} : std::string_view{ci},
        video == nullptr ? std::string_view{} : std::string_view{video}
    );
}

bool OpenedFiles::take(const StartOptions& options) {
    if (taken)
        return false;
    taken = true;
    if (hand_over_or_lock(options, instance_lock))
        return true;
    // A connected player can answer on a display without a window manager.
    package_install::refuse_files_nobody_answers(
        options,
        unattended_display() &&
            !(options.game == game_row(GameId::kingdoms).token() && options.remote_controlled)
    );
    for (const auto& file : options.open_files)
        package_install::post_opened_file(file);
    register_file_types_for_player(options);
    return false;
}

} // namespace oa::app
