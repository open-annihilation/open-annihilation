// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The guard counts an unconfirmed start before the game loads; a start the
// player quits takes its count back.
#include "oa/app/update/start_count.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/update/build.hpp"
#include "oa/app/update/plan.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/system.hpp"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#if defined(__APPLE__)
#include <TargetConditionals.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <unistd.h>
extern char** environ;
#endif

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace update = oa::app::update;

#if defined(_WIN32)
/// The command line as UTF-16. False when it cannot be converted.
bool wide_command(const std::string& utf8, std::wstring& wide) {
    wide.clear();
    if (utf8.empty() || utf8.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return false;
    const int bytes = static_cast<int>(utf8.size());
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), bytes, nullptr, 0);
    if (needed <= 0)
        return false;
    wide.assign(static_cast<std::size_t>(needed), L'\0');
    const int written = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), bytes, wide.data(), needed);
    return written == needed;
}

/// Starts a program from a command line and does not wait. The wide form is
/// tried first; a system whose wide entry points are stubs uses the other.
bool start_command(const std::string& command, std::string& why) {
    std::wstring wide;
    const bool have_wide = wide_command(command, wide);
    STARTUPINFOW wide_info{};
    wide_info.cb = sizeof wide_info;
    PROCESS_INFORMATION process{};
    // The helper must not be given this process's open files. An open font
    // file would keep the fonts folder from being renamed after this process
    // leaves.
    static_assert(!oa::app::update::helper_inherits_open_files());
    const BOOL inherit = FALSE;
    if (have_wide && CreateProcessW(
                         nullptr,
                         wide.data(),
                         nullptr,
                         nullptr,
                         inherit,
                         DETACHED_PROCESS,
                         nullptr,
                         nullptr,
                         &wide_info,
                         &process
                     )) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return true;
    }
    // A wide entry point that is a stub answers this, and the other form is
    // used. Any other failure of a wide start is the result.
    if (have_wide && GetLastError() != ERROR_CALL_NOT_IMPLEMENTED) {
        why = "cannot start the helper";
        return false;
    }
    process = PROCESS_INFORMATION{};
    std::string narrow = command;
    STARTUPINFOA narrow_info{};
    narrow_info.cb = sizeof narrow_info;
    if (!CreateProcessA(
            nullptr,
            narrow.data(),
            nullptr,
            nullptr,
            inherit,
            DETACHED_PROCESS,
            nullptr,
            nullptr,
            &narrow_info,
            &process
        )) {
        why = "cannot start the helper";
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}
#endif

} // namespace

#if defined(_WIN32)
bool start_helper_process(
    const std::filesystem::path& helper, const std::vector<std::string>& arguments, std::string& why
) {
    const std::string command =
        oa::app::update::windows_helper_command(path_to_utf8(helper), arguments);
    return start_command(command, why);
}
#endif

namespace {

/// The start the guard counted in this process, so a quit can take it back.
struct CountedStart {
    bool counted{};                ///< the guard counted this start
    std::filesystem::path updates; ///< the data folder's updates directory
};

/// The process's counted start. The guard runs once, before any runtime.
CountedStart& counted_start() {
    static CountedStart counted;
    return counted;
}

/// Reads a state file, capped at the plan's limit. Nothing when it cannot be read.
std::optional<update::State> read_state_file(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return std::nullopt;
    std::vector<char> raw(
        (std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>()
    );
    if (raw.size() > update::max_plan_bytes)
        return std::nullopt;
    const std::vector<uint8_t> bytes(raw.begin(), raw.end());
    std::string error;
    return update::read_state(bytes, &error);
}

/// An absolute path as UTF-8.
std::string guard_absolute(const fs::path& path) {
    std::error_code error;
    const fs::path full = fs::absolute(path, error);
    if (error || full.empty())
        return path_to_utf8(path);
    return path_to_utf8(full);
}

/// True when this start must not be counted.
///
/// A check, a headless check and an unattended run are decided from the
/// arguments before any state file is read.
bool guard_skipped(int argc, char** argv, const StartOptions& options) {
    if (options.unattended || options.headless_check)
        return true;
    if (argv == nullptr)
        return false;
    for (int index = 1; index < argc; ++index) {
        const char* const argument = argv[index];
        if (argument == nullptr)
            continue;
        const std::string_view text{argument};
        if (text.starts_with("--check-") || text == "--headless-check" || text == "--unattended")
            return true;
    }
    return false;
}

// The early guard runs where a helper can take a start back: Windows and macOS.
#if defined(_WIN32) || (defined(__APPLE__) && !TARGET_OS_IPHONE)

/// The file this process was started from. Empty when the system will not name it.
fs::path guard_executable() {
#if defined(_WIN32)
    std::wstring wide(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length =
            GetModuleFileNameW(nullptr, wide.data(), static_cast<DWORD>(wide.size()));
        if (length == 0) {
            std::string narrow(MAX_PATH, '\0');
            const DWORD narrow_length =
                GetModuleFileNameA(nullptr, narrow.data(), static_cast<DWORD>(narrow.size()));
            if (narrow_length == 0 || narrow_length >= narrow.size())
                return {};
            narrow.resize(narrow_length);
            return fs::path(narrow);
        }
        if (length < wide.size()) {
            wide.resize(length);
            return fs::path(wide);
        }
        if (wide.size() >= 32768)
            return {};
        wide.resize(wide.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(static_cast<std::size_t>(size) + 1U, '\0');
    if (_NSGetExecutablePath(buffer.data(), &size) != 0)
        return {};
    return fs::path(buffer.data());
#endif
}

/// Starts the helper and does not wait for it.
bool guard_spawn(const fs::path& helper, const fs::path& plan_file, std::string& why) {
#if defined(_WIN32)
    const std::vector<std::string> arguments{"--plan", path_to_utf8(plan_file)};
    return start_helper_process(helper, arguments, why);
#elif defined(__APPLE__)
    std::string helper_text = path_to_utf8(helper);
    std::string plan_flag = "--plan";
    std::string plan_text = path_to_utf8(plan_file);
    char* args[] = {helper_text.data(), plan_flag.data(), plan_text.data(), nullptr};
    pid_t child = 0;
    const int spawned = posix_spawn(&child, helper_text.c_str(), nullptr, nullptr, args, environ);
    if (spawned != 0) {
        why = "cannot start the helper";
        return false;
    }
    return true;
#endif
}

#endif

} // namespace

std::vector<std::string> restart_arguments(const StartOptions& options) {
    std::vector<std::string> arguments;
    const auto add = [&arguments](std::string_view flag, std::string value) {
        arguments.emplace_back(flag);
        arguments.push_back(std::move(value));
    };
    const auto add_path = [&add](std::string_view flag, const fs::path& path) {
        if (!path.empty())
            add(flag, guard_absolute(path));
    };
    // A start that names no game, and a folder given without one, mean the first game.
    const auto* game =
        options.game.empty() ? &oa::platform::first_game() : oa::platform::find_game(options.game);
    const bool first = game == &oa::platform::first_game();
    // A game the player chose is the one played last, which the next start
    // goes to by itself; naming it would keep that start from changing games.
    if (options.game_named)
        add("--game", options.game);
    // The folder on the command line is the named game's.
    if (options.game_dir_named && (first || options.game_named))
        add_path("--game-dir", options.game_dir);
    if (options.data_dir)
        add_path("--data-dir", *options.data_dir);
    if (options.user_folder)
        add_path("--user-folder", *options.user_folder);
    // Only a preferences file this run was started with: the player's own
    // file, named, would keep the started copy's folders beside it.
    if (options.preferences_file)
        add_path("--preferences-file", *options.preferences_file);
    if (options.log_dir && game != nullptr && game->keeps_own_log)
        add_path("--log-dir", *options.log_dir);
    if (options.skip_intro)
        arguments.emplace_back("--skip-intro");
    if (options.mute)
        arguments.emplace_back("--mute");
    return arguments;
}

int guard_unconfirmed_start(int argc, char** argv, const StartOptions& options) {
    // A start is counted once, whichever games it goes on to play.
    if (counted_start().counted || guard_skipped(argc, argv, options))
        return -1;
#if !defined(_WIN32) && !defined(__APPLE__)
    return -1;
#elif defined(__APPLE__) && TARGET_OS_IPHONE
    return -1;
#else
    const fs::path executable = guard_executable();
    if (executable.empty())
        return -1;
    fs::path data;
    try {
        data = options.data_dir ? *options.data_dir : oa::platform::preferences::data_directory();
    } catch (const std::exception& thrown) {
        std::cerr << "open-annihilation: update: " << thrown.what() << '\n';
        return -1;
    }
    const fs::path updates = data / "updates";
    const std::optional<update::State> loaded = read_state_file(updates / "state.json");
    if (!loaded)
        return -1;
    update::State state = *loaded;
    const update::ThisBuild built = update::this_build({});
    if (state.confirmed || state.installed_version != built.version_text)
        return -1;
    if (state.kept_version.empty() || state.kept_path.empty()) {
        std::cerr << "open-annihilation: update: nothing is kept, so this start continues\n";
        return -1;
    }
    const int32_t counted = update::count_failed_start(state);
    std::string write_error;
    if (!update::write_state(updates / "state.json", state, &write_error)) {
        std::cerr << "open-annihilation: update: " << write_error << '\n';
        return -1;
    }
    counted_start().counted = true;
    counted_start().updates = updates;
    if (counted < update::failed_starts_that_roll_back)
        return -1;

    const fs::path executable_dir = executable.parent_path();
#if defined(__APPLE__)
    const fs::path helper = executable_dir / "oa-update";
    const bool bundle = executable_dir.filename() == "MacOS";
    const fs::path install = bundle ? executable_dir.parent_path().parent_path() : executable_dir;
    const update::Route route = update::Route::macos_bundle;
    const bool installer = false;
#else
    const fs::path helper = executable_dir / "oa-update.exe";
    const fs::path install = executable_dir;
    std::error_code uninstall_error;
    const bool installer = fs::is_regular_file(executable_dir / "Uninstall.exe", uninstall_error);
    const update::Route route =
        installer ? update::Route::windows_installer : update::Route::windows_folder;
#endif
    fs::path preferences;
    try {
        preferences = options.preferences_file && !options.preferences_file->empty()
                          ? *options.preferences_file
                          : oa::platform::preferences::default_file();
    } catch (const std::exception& thrown) {
        std::cerr << "open-annihilation: update: " << thrown.what() << '\n';
        return -1;
    }

    update::Plan plan;
    plan.plan = update::plan_format;
    plan.action = update::Action::roll_back;
    plan.roll_back_reason = update::RollBackReason::failed_starts;
    plan.route = route;
#if defined(_WIN32)
    plan.wait_for = static_cast<int64_t>(GetCurrentProcessId());
#else
    plan.wait_for = static_cast<int64_t>(getpid());
#endif
    plan.install = guard_absolute(install);
    plan.program = guard_absolute(executable);
    plan.arguments = restart_arguments(options);
    plan.from_version = built.version_text;
    plan.feed = guard_absolute(updates / "feed.json");
    plan.signature = guard_absolute(updates / "feed.json.sig");
    plan.release = state.installed_release;
    plan.package = "kept";
    plan.file = guard_absolute(updates / "kept.pkg");
    plan.installer = installer;
    plan.preferences = guard_absolute(preferences);
    plan.updates = guard_absolute(updates);
    plan.title = "Going back to " + state.kept_version;
    if (plan.title.size() > update::max_window_line_bytes)
        plan.title.resize(update::max_window_line_bytes);
    plan.line.clear();

    std::error_code directory_error;
    fs::create_directories(updates, directory_error);
    if (directory_error) {
        std::cerr << "open-annihilation: update: " << directory_error.message() << '\n';
        return -1;
    }
    const fs::path plan_file = updates / "roll-back.json";
    std::string why;
    const std::string text = update::plan_text(plan);
    const std::vector<uint8_t> bytes(text.begin(), text.end());
    if (!oa::platform::replace_file(plan_file, bytes, &why)) {
        std::cerr << "open-annihilation: update: " << why << '\n';
        return -1;
    }
    if (!guard_spawn(helper, plan_file, why)) {
        std::cerr << "open-annihilation: update: " << why << '\n';
        return -1;
    }
    std::cerr << "open-annihilation: update: going back to " << state.kept_version << '\n';
    return 0;
#endif
}

fs::path update_starts_file() {
#if defined(__linux__)
    fs::path folder{oa::platform::program_directory()};
    if (folder.empty())
        return {};
    if (folder.filename().empty())
        folder = folder.parent_path();
    fs::path install = folder;
    if (folder.filename() == "current")
        install = folder.parent_path();
    else if (folder.parent_path().filename() == "versions")
        install = folder.parent_path().parent_path();
    else if (folder.parent_path().filename() == "current")
        install = folder.parent_path().parent_path();
    return install / "update-starts";
#else
    return {};
#endif
}

void release_quit_start(const StartOptions& options) {
    fs::path updates = counted_start().updates;
#if defined(__linux__)
    // The launcher counted this start, whatever ran it.
    if (updates.empty()) {
        try {
            const fs::path data =
                options.data_dir ? *options.data_dir : oa::platform::preferences::data_directory();
            updates = data / "updates";
        } catch (const std::exception& thrown) {
            std::cerr << "open-annihilation: update: " << thrown.what() << '\n';
            return;
        }
    }
#else
    (void)options;
    // On macOS and Windows only a start the guard counted is taken back.
    if (!counted_start().counted)
        return;
#endif
    if (updates.empty())
        return;
    std::optional<update::State> state = read_state_file(updates / "state.json");
    if (!state || state->confirmed ||
        state->installed_version != update::this_build({}).version_text)
        return;
    update::uncount_quit_start(*state);
    std::string why;
    if (!update::write_state(updates / "state.json", *state, &why)) {
        std::cerr << "open-annihilation: update: " << why << '\n';
        return;
    }
    counted_start().counted = false;
    const fs::path starts = update_starts_file();
    std::error_code error;
    if (starts.empty() || !fs::is_regular_file(starts, error))
        return;
    std::ifstream input(starts);
    long long count = 0;
    if (!(input >> count) || count <= 0)
        return;
    input.close();
    const std::string text = std::to_string(count - 1) + "\n";
    const std::vector<uint8_t> bytes(text.begin(), text.end());
    if (!oa::platform::replace_file(starts, bytes, &why))
        std::cerr << "open-annihilation: update: " << why << '\n';
    else
        std::cerr << "open-annihilation: update: a quit before the main menu is not counted\n";
}

} // namespace oa::app
