// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saving over an older save: whatever fails on the way, a whole save and a
// whole note are there, and nothing else is left in the folder. The names of the
// files are outside ASCII, as a player's may be.

#include "oa/data/save_bank/bank.hpp"
#include "oa/data/save_bank/replace.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>

#if defined(_WIN32)
#include <thread>
#else
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdio>

/// What the system does with the renames of this program, one letter for
/// each: a dot does it, an x refuses it, an e ends the program in its place.
static std::string_view renames;
/// Whether the system refuses to change a file's permissions, as a disk that
/// holds none does.
static bool permissions_refused = false;

// These two stand in for the C library's, which the module calls. Only the
// GNU library declares them as functions that throw nothing.
#if defined(__GLIBC__)
#define OA_AS_THE_LIBRARY noexcept
#else
#define OA_AS_THE_LIBRARY
#endif

extern "C" int rename(const char* from, const char* to) OA_AS_THE_LIBRARY {
    const char next = renames.empty() ? '.' : renames.front();
    if (!renames.empty())
        renames.remove_prefix(1);
    if (next == 'e')
        _exit(0);
    if (next == 'x') {
        errno = EACCES;
        return -1;
    }
    return renameat(AT_FDCWD, from, AT_FDCWD, to);
}

extern "C" int fchmod(int file, mode_t mode) OA_AS_THE_LIBRARY {
    if (permissions_refused) {
        errno = EPERM;
        return -1;
    }
    char name[32];
    std::snprintf(name, sizeof name, "/dev/fd/%d", file);
    return chmod(name, mode);
}
#endif

namespace {

namespace fs = std::filesystem;
using oa::data::save_bank::replace_save;
using oa::data::save_bank::stdio_file_sink;

/// A saved games' folder, removed when the case ends.
struct Folder {
    fs::path path = oa::test::make_scratch_directory("oa-overwrite");
    fs::path save = path / oa::platform::path_from_utf8("\xC3\xA4lter.sav");
    fs::path note = path / oa::platform::path_from_utf8("\xC3\xA4lter.sav.oa-content");

    Folder() = default;
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    ~Folder() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }

    std::ptrdiff_t entries() const {
        return std::distance(fs::directory_iterator(path), fs::directory_iterator{});
    }
};

std::span<const uint8_t> bytes_of(std::string_view text) {
    return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

std::string contents(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void put(const fs::path& file, std::string_view text) {
    std::ofstream(file, std::ios::binary) << text;
}

/// Writes one file as each game's bank writer does.
bool write_alone(const fs::path& file, std::string_view text) {
    const auto sink = stdio_file_sink();
    const auto bytes = bytes_of(text);
    return sink.write_file(
        sink.context, oa::platform::path_to_utf8(file).c_str(), bytes.data(), bytes.size()
    );
}

#if !defined(_WIN32)
/// Lets no file of this program grow past a size, as a disk with that much
/// room left would: the write that crosses it stores a part and then fails.
struct RoomFor {
    rlimit before{};

    explicit RoomFor(rlim_t bytes) {
        std::signal(SIGXFSZ, SIG_IGN);
        getrlimit(RLIMIT_FSIZE, &before);
        const rlimit limit{bytes, before.rlim_max};
        setrlimit(RLIMIT_FSIZE, &limit);
    }

    RoomFor(const RoomFor&) = delete;
    RoomFor& operator=(const RoomFor&) = delete;

    ~RoomFor() { setrlimit(RLIMIT_FSIZE, &before); }
};

const std::string large(100'000, 'n');
constexpr rlim_t room = 40'000;

void a_save_that_does_not_fit_keeps_the_old_one() {
    const Folder folder;
    const auto write_short = [&](std::string_view text) {
        const RoomFor limit(room);
        return write_alone(folder.save, text);
    };
    OA_CHECK(!write_short(large));
    OA_CHECK(folder.entries() == 0);
    put(folder.save, "old save");
    OA_CHECK(!write_short(large));
    OA_CHECK(contents(folder.save) == "old save");
    OA_CHECK(folder.entries() == 1);
    const auto target = folder.path / "oa-save0.tmp";
    fs::rename(folder.save, target);
    fs::create_symlink(target, folder.save);
    fs::last_write_time(target, fs::file_time_type::clock::now() - std::chrono::hours(2));
    OA_CHECK(!write_short(large));
    OA_CHECK(contents(folder.save) == "old save");
}

void a_pair_that_does_not_fit_keeps_both_old_files() {
    const Folder folder;
    const auto write_short = [&](std::string_view save, std::string_view note) {
        const RoomFor limit(room);
        return replace_save(folder.save, bytes_of(save), folder.note, note);
    };
    // The save does not fit, then the note does not.
    OA_CHECK(!write_short(large, "new note") && !write_short("new save", large));
    OA_CHECK(folder.entries() == 0);
    put(folder.save, "old save");
    put(folder.note, "old note");
    OA_CHECK(!write_short(large, "new note") && !write_short("new save", large));
    OA_CHECK(contents(folder.save) == "old save" && contents(folder.note) == "old note");
    OA_CHECK(folder.entries() == 2);
}

void a_save_keeps_its_permissions() {
    const Folder folder;
    put(folder.path / "usual", "");
    const auto usual = fs::status(folder.path / "usual").permissions();
    OA_CHECK(write_alone(folder.save, "first"));
    OA_CHECK(fs::status(folder.save).permissions() == usual);
    const auto shared = fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read;
    fs::permissions(folder.save, shared);
    OA_CHECK(write_alone(folder.save, "second"));
    OA_CHECK(fs::status(folder.save).permissions() == shared);
    permissions_refused = true;
    OA_CHECK(write_alone(folder.save, "third"));
    permissions_refused = false;
    OA_CHECK(contents(folder.save) == "third" && folder.entries() == 2);
}

void a_rename_that_is_refused_loses_nothing() {
    const Folder folder;
    put(folder.save, "old save");
    put(folder.note, "old note");
    renames = "x";
    OA_CHECK(!replace_save(folder.save, bytes_of("new save"), folder.note, "new note"));
    OA_CHECK(contents(folder.save) == "old save" && contents(folder.note) == "old note");
    OA_CHECK(folder.entries() == 2);
    // The save has its name by the time the note is refused.
    renames = ".x";
    OA_CHECK(replace_save(folder.save, bytes_of("new save"), folder.note, "new note"));
    OA_CHECK(contents(folder.save) == "new save" && contents(folder.note) == "old note");
    OA_CHECK(folder.entries() == 2);
    renames = {};
}

/// A program that ends before the first rename leaves the old save, before
/// the second the new one. A later save removes what it left.
void a_program_that_ends_leaves_a_whole_save() {
    for (const std::string_view end : {"e", ".e"}) {
        const Folder folder;
        put(folder.save, "old save");
        put(folder.note, "old note");
        const pid_t child = fork();
        if (child == 0) {
            renames = end;
            std::ignore = replace_save(folder.save, bytes_of("new save"), folder.note, "new note");
            _exit(1);
        }
        int status = -1;
        OA_CHECK(waitpid(child, &status, 0) == child && status == 0);
        const bool placed = end.size() == 2;
        OA_CHECK(contents(folder.save) == (placed ? "new save" : "old save"));
        OA_CHECK(contents(folder.note) == "old note");
        // The names are taken for an hour, in case another program is writing there.
        const std::ptrdiff_t left = placed ? 1 : 2;
        OA_CHECK(folder.entries() == 2 + left);
        OA_CHECK(replace_save(folder.save, bytes_of("next"), folder.note, "next note"));
        OA_CHECK(folder.entries() == 2 + left);
        for (const auto& entry : fs::directory_iterator(folder.path))
            if (entry.path().extension() == ".tmp")
                fs::last_write_time(
                    entry.path(), fs::file_time_type::clock::now() - std::chrono::hours(2)
                );
        OA_CHECK(replace_save(folder.save, bytes_of("last"), folder.note, "last note"));
        OA_CHECK(contents(folder.save) == "last" && contents(folder.note) == "last note");
        OA_CHECK(folder.entries() == 2);
    }
}

/// Every name the system takes can be saved over.
void a_long_name_is_saved() {
    const Folder folder;
    const auto longest = folder.path / (std::string(251, 'n') + ".sav");
    put(longest, "old");
    auto note = longest;
    note += ".oa-content";
    OA_CHECK(replace_save(longest, bytes_of("new"), note, "note"));
    OA_CHECK(contents(longest) == "new" && folder.entries() == 1);
}

/// A save and a note that are links stay links, and the files they lead to
/// are written, whether or not they are there.
void a_link_is_written_through() {
    const Folder folder;
    const Folder other;
    fs::create_directory(folder.path / "near");
    fs::create_symlink(other.save, folder.path / "near" / "step");
    fs::create_symlink(fs::path("near") / "step", folder.save);
    fs::create_symlink(other.note, folder.note);
    // At first neither file is there.
    for (const std::string_view text : {"first", "second"}) {
        OA_CHECK(replace_save(folder.save, bytes_of(text), folder.note, text));
        OA_CHECK(fs::is_symlink(folder.save) && fs::is_symlink(folder.note));
        OA_CHECK(contents(other.save) == text && contents(other.note) == text);
        OA_CHECK(folder.entries() == 3 && other.entries() == 2);
    }
    renames = "x";
    OA_CHECK(!replace_save(folder.save, bytes_of("third"), folder.note, "third"));
    renames = {};
    OA_CHECK(contents(folder.save) == "second" && contents(folder.note) == "second");
    OA_CHECK(folder.entries() == 3 && other.entries() == 2);
    // A note that leads back to the save must never replace it.
    fs::remove(folder.note);
    fs::create_symlink(folder.save, folder.note);
    OA_CHECK(replace_save(folder.save, bytes_of("fourth"), folder.note, "note"));
    OA_CHECK(contents(folder.save) == "fourth" && fs::is_symlink(folder.note));
    // A link to itself leads to no file.
    fs::remove(folder.save);
    fs::create_symlink(folder.save, folder.save);
    OA_CHECK(!write_alone(folder.save, "new") && fs::is_symlink(folder.save));
    OA_CHECK(folder.entries() == 3);
}
#endif

/// Neither file's temporary name may be the other one's destination.
void temporary_names_leave_both_destinations_alone() {
    const Folder folder;
    const auto save = folder.path / "oa-save1.tmp";
    OA_CHECK(replace_save(save, bytes_of("first"), folder.note, "one"));
    OA_CHECK(contents(save) == "first" && contents(folder.note) == "one");
    const auto note = folder.path / "oa-save0.tmp";
    put(note, "old note");
    fs::last_write_time(note, fs::file_time_type::clock::now() - std::chrono::hours(2));
    OA_CHECK(replace_save(folder.save, bytes_of("second"), note, "two"));
    OA_CHECK(contents(folder.save) == "second" && contents(note) == "two");
}

void both_files_are_written() {
    const Folder folder;
    OA_CHECK(replace_save(folder.save, bytes_of("first"), folder.note, "one"));
    OA_CHECK(contents(folder.save) == "first" && contents(folder.note) == "one");
    OA_CHECK(replace_save(folder.save, bytes_of("second"), folder.note, "two"));
    OA_CHECK(contents(folder.save) == "second" && contents(folder.note) == "two");
    OA_CHECK(replace_save(folder.save, bytes_of("third"), folder.note, "two"));
    OA_CHECK(contents(folder.save) == "third" && contents(folder.note) == "two");
    // A save without a note leaves the one that is there.
    OA_CHECK(replace_save(folder.save, bytes_of("fourth"), folder.note, ""));
    OA_CHECK(contents(folder.save) == "fourth" && contents(folder.note) == "two");
    OA_CHECK(folder.entries() == 2);
}

/// The save is written without a note that may not be written to.
void a_note_that_cannot_be_written_is_left_alone() {
    const Folder folder;
    put(folder.save, "old save");
    fs::create_directory(folder.note);
    OA_CHECK(replace_save(folder.save, bytes_of("new save"), folder.note, "new note"));
    OA_CHECK(contents(folder.save) == "new save" && fs::is_directory(folder.note));
    fs::remove(folder.note);
    put(folder.note, "old note");
    fs::permissions(folder.note, fs::perms::owner_read);
    // Some users may write to every file.
    const bool refused = !std::ofstream(folder.note, std::ios::app).is_open();
    OA_CHECK(replace_save(folder.save, bytes_of("next save"), folder.note, "new note"));
    OA_CHECK(contents(folder.save) == "next save");
    OA_CHECK(!refused || contents(folder.note) == "old note");
    OA_CHECK(folder.entries() == 2);
    fs::permissions(folder.note, fs::perms::owner_all);
}

void a_file_that_may_not_be_written_is_refused() {
    const Folder folder;
    put(folder.save, "kept");
    fs::permissions(folder.save, fs::perms::owner_read);
    // Some users may write to every file.
    const bool refused = !std::ofstream(folder.save, std::ios::app).is_open();
    const bool written = write_alone(folder.save, "new");
    OA_CHECK(!refused || !written);
    OA_CHECK(contents(folder.save) == (written ? "new" : "kept"));
    OA_CHECK(folder.entries() == 1);
    fs::permissions(folder.save, fs::perms::owner_all);
    OA_CHECK(!write_alone(folder.path / "missing" / "a.sav", "new"));
    OA_CHECK(folder.entries() == 1);
}

#if defined(_WIN32)
/// A program that has the save open for a moment only delays it.
void a_save_that_is_open_for_a_moment_is_written() {
    const Folder folder;
    put(folder.save, "old save");
    std::ifstream reader(folder.save, std::ios::binary);
    std::thread closes([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        reader.close();
    });
    OA_CHECK(replace_save(folder.save, bytes_of("new save"), folder.note, "new note"));
    closes.join();
    OA_CHECK(contents(folder.save) == "new save" && contents(folder.note) == "new note");
    OA_CHECK(folder.entries() == 2);
}
#endif

/// Windows gives no new file the name of one that stays open. The save is
/// then refused after two seconds, and nothing has changed.
void a_save_that_stays_open_is_not_waited_for_long() {
    const Folder folder;
    put(folder.save, "old save");
    put(folder.note, "old note");
    std::ifstream reader(folder.save, std::ios::binary);
    const auto started = std::chrono::steady_clock::now();
    const bool written = replace_save(folder.save, bytes_of("new save"), folder.note, "new note");
    OA_CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(20));
    reader.close();
#if defined(_WIN32)
    OA_CHECK(!written);
#else
    OA_CHECK(written);
#endif
    OA_CHECK(contents(folder.save) == (written ? "new save" : "old save"));
    OA_CHECK(contents(folder.note) == (written ? "new note" : "old note"));
    OA_CHECK(folder.entries() == 2);
}

} // namespace

int main() {
#if !defined(_WIN32)
    a_save_that_does_not_fit_keeps_the_old_one();
    a_pair_that_does_not_fit_keeps_both_old_files();
    a_save_keeps_its_permissions();
    a_rename_that_is_refused_loses_nothing();
    a_program_that_ends_leaves_a_whole_save();
    a_long_name_is_saved();
    a_link_is_written_through();
#endif
    temporary_names_leave_both_destinations_alone();
    both_files_are_written();
    a_note_that_cannot_be_written_is_left_alone();
    a_file_that_may_not_be_written_is_refused();
#if defined(_WIN32)
    a_save_that_is_open_for_a_moment_is_written();
#endif
    a_save_that_stays_open_is_not_waited_for_long();
    return oa::test::check_exit_status();
}
