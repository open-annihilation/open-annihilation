// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/platform/log_files.hpp"

#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <io.h>
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace oa::platform::log_files {
namespace {

namespace fs = std::filesystem;
using std::chrono::sys_seconds;

constexpr std::string_view kPrefix = "open-annihilation-";
constexpr std::string_view kExtension = ".log";

struct State {
    fs::path folder;
    Limits limits;
    fs::path current;
    sys_seconds begun{};
    std::chrono::steady_clock::time_point last_check{};
    int terminal = -1; // descriptor of the standard error the program began with, when a terminal
    bool active = false;
    bool hold = false; // write_line drops text until begin() succeeds
    // Marks taken before begin() succeeds, written once the streams are the log.
    std::vector<std::string> pending_timing;
};

State& state() {
    static State instance;
    return instance;
}

sys_seconds now_utc() {
    return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
}

std::chrono::sys_days utc_day(sys_seconds time) {
    return std::chrono::floor<std::chrono::days>(time);
}

/// Returns a path's name in UTF-8: a name outside the system's code page
/// has no narrow spelling on Windows.
///
/// @param path the path
/// @return its last part, UTF-8
std::string file_name_text(const fs::path& path) {
    const auto text = path.filename().u8string();
    return {text.begin(), text.end()};
}

// Reads the whole of `text` as a decimal number.
std::optional<int32_t> number(std::string_view text) {
    int32_t value = 0;
    const auto* end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != end)
        return std::nullopt;
    return value;
}

struct LogEntry {
    fs::path path;
    sys_seconds begun{};
};

// The folder's log files, oldest first.
std::vector<LogEntry> list_logs(const fs::path& folder) {
    std::vector<LogEntry> logs;
    std::error_code error;
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        if (!it->is_regular_file(error))
            continue;
        if (const auto begun = begun_at(file_name_text(it->path())))
            logs.push_back({it->path(), *begun});
    }
    std::sort(logs.begin(), logs.end(), [](const LogEntry& a, const LogEntry& b) {
        return a.begun != b.begun ? a.begun < b.begun : a.path.filename() < b.path.filename();
    });
    return logs;
}

// A new file name at `now` that no file in the folder has yet.
fs::path new_file(const fs::path& folder, sys_seconds now) {
    std::error_code error;
    for (int32_t sequence = 0;; ++sequence) {
        auto path = folder / file_name(now, sequence);
        if (!fs::exists(path, error))
            return path;
    }
}

std::FILE* reopen(const fs::path& path, std::FILE* stream) {
#if defined(_WIN32)
    // Visual Studio's C library marks _wfreopen unsafe in favour of
    // _wfreopen_s, which denies other programs the file while the stream has
    // it open; a log must stay readable while the game writes it.
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
    return _wfreopen(path.c_str(), L"ab", stream);
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#else
    return std::freopen(path.c_str(), "ab", stream);
#endif
}

bool can_append(const fs::path& path) {
    std::FILE* file = open_file(path, "ab");
    if (file == nullptr)
        return false;
    std::fclose(file);
    return true;
}

// Keeps a descriptor of standard error when it is a terminal, for
// write_to_terminal() once the stream goes to the log.
int keep_terminal() {
#if defined(_WIN32)
    const int descriptor = _fileno(stderr);
    return descriptor >= 0 && _isatty(descriptor) ? _dup(descriptor) : -1;
#else
    const int descriptor = fileno(stderr);
    return descriptor >= 0 && isatty(descriptor) ? dup(descriptor) : -1;
#endif
}

// Points both streams at `path`. Standard output is line buffered where the
// C library supports it, so a crash loses at most a partial line; standard
// error stays unbuffered.
bool redirect(const fs::path& path) {
    if (!can_append(path))
        return false;
    std::fflush(stdout);
    std::fflush(stderr);
    if (reopen(path, stdout) == nullptr || reopen(path, stderr) == nullptr)
        return false;
#if defined(_WIN32)
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#else
    std::setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);
#endif
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    return true;
}

void write_first_line(sys_seconds now) {
    const auto day = utc_day(now);
    const std::chrono::year_month_day date{day};
    const std::chrono::hh_mm_ss time{now - day};
    std::fprintf(
        stderr,
        "open-annihilation log, %04d-%02u-%02u %02d:%02d:%02d UTC\n",
        static_cast<int>(date.year()),
        static_cast<unsigned>(date.month()),
        static_cast<unsigned>(date.day()),
        static_cast<int>(time.hours().count()),
        static_cast<int>(time.minutes().count()),
        static_cast<int>(time.seconds().count())
    );
}

} // namespace

std::string file_name(sys_seconds begun, int32_t sequence) {
    const auto day = utc_day(begun);
    const std::chrono::year_month_day date{day};
    const std::chrono::hh_mm_ss time{begun - day};
    char text[64]{};
    const int length = std::snprintf(
        text,
        sizeof text,
        "%s%04d%02u%02u-%02d%02d%02d",
        std::string(kPrefix).c_str(),
        static_cast<int>(date.year()),
        static_cast<unsigned>(date.month()),
        static_cast<unsigned>(date.day()),
        static_cast<int>(time.hours().count()),
        static_cast<int>(time.minutes().count()),
        static_cast<int>(time.seconds().count())
    );
    std::string name(text, static_cast<std::size_t>(length > 0 ? length : 0));
    if (sequence > 0)
        name += '-' + std::to_string(sequence);
    return name + std::string(kExtension);
}

std::optional<sys_seconds> begun_at(std::string_view name) {
    if (!name.starts_with(kPrefix) || !name.ends_with(kExtension))
        return std::nullopt;
    name.remove_prefix(kPrefix.size());
    name.remove_suffix(kExtension.size());
    // YYYYMMDD-HHMMSS, then an optional -N.
    if (name.size() < 15 || name[8] != '-')
        return std::nullopt;
    if (name.size() > 15 && (name[15] != '-' || !number(name.substr(16))))
        return std::nullopt;
    for (const std::size_t at : {0u, 4u, 6u, 9u, 11u, 13u}) {
        const std::size_t width = at == 0 ? 4 : 2;
        for (std::size_t i = at; i < at + width; ++i)
            if (name[i] < '0' || name[i] > '9')
                return std::nullopt;
    }
    const auto year = number(name.substr(0, 4));
    const auto month = number(name.substr(4, 2));
    const auto day = number(name.substr(6, 2));
    const auto hours = number(name.substr(9, 2));
    const auto minutes = number(name.substr(11, 2));
    const auto seconds = number(name.substr(13, 2));
    const std::chrono::year_month_day date{
        std::chrono::year{*year},
        std::chrono::month{static_cast<unsigned>(*month)},
        std::chrono::day{static_cast<unsigned>(*day)}
    };
    if (!date.ok() || *hours > 23 || *minutes > 59 || *seconds > 59)
        return std::nullopt;
    return std::chrono::sys_days{date} + std::chrono::hours{*hours} +
           std::chrono::minutes{*minutes} + std::chrono::seconds{*seconds};
}

bool must_roll(sys_seconds begun, uint64_t bytes, sys_seconds now, const Limits& limits) {
    return bytes >= limits.max_file_bytes || utc_day(begun) != utc_day(now);
}

fs::path choose_file(const fs::path& folder, sys_seconds now, const Limits& limits) {
    const auto logs = list_logs(folder);
    if (!logs.empty()) {
        std::error_code error;
        const auto& newest = logs.back();
        const auto bytes = fs::file_size(newest.path, error);
        if (!error && !must_roll(newest.begun, bytes, now, limits))
            return newest.path;
    }
    return new_file(folder, now);
}

void prune(const fs::path& folder, sys_seconds now, const Limits& limits, const fs::path& current) {
    auto logs = list_logs(folder);
    std::error_code error;
    const auto oldest_kept = now - std::chrono::days{limits.max_age_days};
    const auto is_current = [&](const LogEntry& entry) {
        return entry.path.filename() == current.filename();
    };
    std::vector<LogEntry> kept;
    for (const auto& entry : logs) {
        if (entry.begun < oldest_kept && !is_current(entry))
            fs::remove(entry.path, error);
        else
            kept.push_back(entry);
    }
    // The current file counts even before anything is written to it.
    std::size_t count = kept.size();
    if (std::none_of(kept.begin(), kept.end(), is_current))
        ++count;
    const auto limit = static_cast<std::size_t>(std::max<int32_t>(limits.max_files, 1));
    for (const auto& entry : kept) {
        if (count <= limit)
            break;
        if (is_current(entry))
            continue;
        if (fs::remove(entry.path, error))
            --count;
    }
}

bool begin(const fs::path& folder, const Limits& limits) {
    std::error_code error;
    fs::create_directories(folder, error);
    if (!fs::is_directory(folder, error))
        return false;
    const auto now = now_utc();
    const auto path = choose_file(folder, now, limits);
    const int terminal = keep_terminal();
    if (!redirect(path)) {
        if (terminal >= 0) {
#if defined(_WIN32)
            _close(terminal);
#else
            close(terminal);
#endif
        }
        return false;
    }
    auto& current = state();
    current.terminal = terminal;
    current.folder = folder;
    current.limits = limits;
    current.current = path;
    current.begun = begun_at(file_name_text(path)).value_or(now);
    current.last_check = std::chrono::steady_clock::now();
    current.active = true;
    prune(folder, now, limits, path);
    write_first_line(now);
    // Marks taken while the streams still went elsewhere, kept in order.
    for (const std::string& line : current.pending_timing) {
        std::fwrite(line.data(), 1, line.size(), stdout);
        std::fputc('\n', stdout);
    }
    current.pending_timing.clear();
    std::fflush(stdout);
    return true;
}

void maintain(sys_seconds now) {
    auto& current = state();
    if (!current.active)
        return;
    std::fflush(stdout);
    std::error_code error;
    const auto bytes = fs::file_size(current.current, error);
    if (!must_roll(current.begun, error ? 0 : bytes, now, current.limits))
        return;
    const auto path = new_file(current.folder, now);
    if (!redirect(path))
        return;
    current.current = path;
    current.begun = now;
    prune(current.folder, now, current.limits, path);
    write_first_line(now);
}

void maintain() {
    auto& current = state();
    if (!current.active)
        return;
    const auto steady = std::chrono::steady_clock::now();
    if (steady - current.last_check < std::chrono::seconds{1})
        return;
    current.last_check = steady;
    maintain(now_utc());
}

void hold_lines_for_log() {
    state().hold = true;
}

bool lines_held_for_log() noexcept {
    return state().hold;
}

void write_line(std::string_view text) {
    if (state().hold && !state().active)
        return;
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

void note_timing_at(std::string_view phase, uint32_t milliseconds) {
    std::string line = "open-annihilation: timing: ";
    line.append(phase);
    line.push_back(' ');
    line.append(std::to_string(milliseconds));
    auto& current = state();
    if (current.active) {
        std::fwrite(line.data(), 1, line.size(), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
        return;
    }
    // A check that never opens the log still has the marks on its output.
    // A launcher that asked to hold lines does not see them on the stream it
    // reads; begin() writes the kept lines into the log.
    if (!current.hold) {
        std::fwrite(line.data(), 1, line.size(), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
    }
    current.pending_timing.push_back(std::move(line));
}

void note_timing(std::string_view phase) {
    note_timing_at(phase, oa::platform::tick_ms());
}

void note_timing_span(std::string_view phase, uint32_t began_ms) {
    const uint32_t now = oa::platform::tick_ms();
    std::string text(phase);
    text.append(" (span ");
    text.append(std::to_string(now - began_ms));
    text.append(" ms)");
    note_timing_at(text, now);
}

Output standard_output() {
    bool file = false;
#if defined(_WIN32)
    for (const DWORD stream : {STD_OUTPUT_HANDLE, STD_ERROR_HANDLE}) {
        const HANDLE handle = GetStdHandle(stream);
        if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
            continue;
        const DWORD type = GetFileType(handle);
        if (type == FILE_TYPE_PIPE)
            return Output::pipe;
        file = file || type == FILE_TYPE_DISK;
    }
#else
    for (std::FILE* stream : {stdout, stderr}) {
        struct stat status{};
        if (fstat(fileno(stream), &status) != 0)
            continue;
        if (S_ISFIFO(status.st_mode))
            return Output::pipe;
        file = file || S_ISREG(status.st_mode);
    }
#endif
    return file ? Output::file : Output::open;
}

bool log_in_folder(const Start& start, Output output) noexcept {
    if (start.scripted)
        return false;
    switch (output) {
    case Output::open:
        return true;
    case Output::file:
        return false;
    case Output::pipe:
        return !start.own_preferences && !start.listing && !start.stand_in_video;
    }
    return false;
}

bool write_to_terminal(std::string_view text) {
    const auto& current = state();
    if (!current.active) {
        std::fwrite(text.data(), 1, text.size(), stderr);
        std::fflush(stderr);
        return true;
    }
    if (current.terminal < 0)
        return false;
#if defined(_WIN32)
    return _write(current.terminal, text.data(), static_cast<unsigned>(text.size())) >= 0;
#else
    return write(current.terminal, text.data(), text.size()) >= 0;
#endif
}

fs::path current_file() {
    return state().active ? state().current : fs::path{};
}

} // namespace oa::platform::log_files
