// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A start that cannot open the main menu says why. A stand-in archive that
// holds the menu reaches it and prints the report. A start from the command
// line refuses the first option it cannot honour, by name, before it reads
// anything, and passes the folder on.

#include "oa/kingdoms/app/start.hpp"

#include "stand_in_menu.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <string_view>
#include <vector>

namespace {

class SavedVariable {
  public:

    explicit SavedVariable(const char* name) : name_(name) {
        if (const char* old = std::getenv(name))
            old_ = old;
        ::unsetenv(name);
    }

    ~SavedVariable() {
        if (old_)
            ::setenv(name_.c_str(), old_->c_str(), 1);
        else
            ::unsetenv(name_.c_str());
    }

    SavedVariable(const SavedVariable&) = delete;
    SavedVariable& operator=(const SavedVariable&) = delete;

  private:

    std::string name_;
    std::optional<std::string> old_;
};

class TemporaryDirectory {
  public:

    // The name carries a random suffix. Several copies of this test run at
    // once, and they must not remove one another's folders.
    explicit TemporaryDirectory(const char* name) {
        std::mt19937 generator{std::random_device{}()};
        std::uniform_int_distribution<unsigned> values;
        const auto root = std::filesystem::temp_directory_path();
        for (int attempt = 0; attempt < 100; ++attempt) {
            path_ = root / (std::string(name) + "-" + std::to_string(values(generator)));
            if (std::filesystem::create_directory(path_))
                return;
        }
        path_.clear();
    }

    ~TemporaryDirectory() {
        if (path_.empty())
            return;
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    const std::filesystem::path& path() const { return path_; }

  private:

    std::filesystem::path path_;
};

void write_bytes(const std::filesystem::path& path, std::string_view bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

// Eight bytes: the archive marker and the Kingdoms version. A shorter file
// is not an installation, and an empty file hides the archive of its name.
void write_version_stub(const std::filesystem::path& folder) {
    write_bytes(folder / "data.hpi", std::string_view("HAPI\0\0\002\0", 8));
}

int run_in(const std::filesystem::path& folder, std::string& out, std::string& err) {
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous_out = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::run(launch);
    std::cout.rdbuf(previous_out);
    std::cerr.rdbuf(previous_err);
    out = output.str();
    err = errors.str();
    return status;
}

int run_options(
    const std::filesystem::path& folder,
    const std::vector<std::string>& words,
    std::string& out,
    std::string& err
) {
    oa::app::GameStartFacts facts;
    facts.folder = folder;
    facts.command_words = words;
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous_out = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::start_from_command_line(facts);
    std::cout.rdbuf(previous_out);
    std::cerr.rdbuf(previous_err);
    out = output.str();
    err = errors.str();
    return status;
}

void expect_refused(
    int status,
    const std::string& out,
    const std::string& err,
    const std::string& message,
    int expected_status = 1
) {
    const std::string expected = message + "\n";
    if (status != expected_status || !out.empty() || err != expected)
        std::fprintf(stderr, "status %d\nstdout:\n%sstderr:\n%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == expected_status);
    OA_CHECK(out.empty());
    OA_CHECK(err == expected);
}

void expect_could_not_start(int status, const std::string& out, const std::string& err) {
    const std::string prefix = "Kingdoms could not start: ";
    if (status != 1 || !out.empty() || !err.starts_with(prefix) ||
        err.size() <= prefix.size() + 1 || err.back() != '\n')
        std::fprintf(stderr, "status %d\nstdout:\n%sstderr:\n%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == 1);
    OA_CHECK(out.empty());
    OA_CHECK(err.starts_with(prefix));
    OA_CHECK(err.size() > prefix.size() + 1);
    OA_CHECK(!err.empty() && err.back() == '\n');
}

} // namespace

int main() {
    std::string out;
    std::string err;
    const int missing = run_in("/no/such/kingdoms", out, err);
    expect_refused(missing, out, err, "The folder /no/such/kingdoms does not exist.");

    {
        const SavedVariable hidden("OA_KINGDOMS_GAME_DIR");
        const int unnamed = run_in({}, out, err);
        expect_refused(
            unnamed,
            out,
            err,
            "Kingdoms needs a game folder. Pass --game-dir, or set OA_KINGDOMS_GAME_DIR."
        );
    }

    const TemporaryDirectory empty("oa-kingdoms-not-an-install");
    const int present = run_in(empty.path(), out, err);
    expect_refused(present, out, err, "This folder does not hold a Kingdoms installation.");

    const std::vector<std::string> honoured{
        "--game", "--game-dir", "--skip-intro", "--mute", "--preferences-file"
    };
    const int from_options = run_options(empty.path(), honoured, out, err);
    expect_refused(from_options, out, err, "This folder does not hold a Kingdoms installation.");

    // Each option a match, a check or a trace needs is refused by name, the
    // first one given, before the folder is looked at.
    const std::string takes_only =
        " asks yet. This start takes only --game, --game-dir, --skip-intro, --mute and "
        "--preferences-file.";
    const int match = run_options(
        "/no/such/kingdoms",
        {"--game", "--headless-check", "--match-ticks", "--seed", "--trace-digest"},
        out,
        err
    );
    expect_refused(match, out, err, "Kingdoms cannot do what --headless-check" + takes_only, 2);
    const int seeded = run_options(empty.path(), {"--game", "--mute", "--seed"}, out, err);
    expect_refused(seeded, out, err, "Kingdoms cannot do what --seed" + takes_only, 2);
    for (const char* word : {"--host", "--join", "--mod", "--content", "--record", "--frames"}) {
        const int refused = run_options(empty.path(), {"--game", word}, out, err);
        expect_refused(
            refused, out, err, std::string("Kingdoms cannot do what ") + word + takes_only, 2
        );
    }
    const auto listed = oa::kingdoms::app::honoured_options();
    OA_CHECK(std::vector<std::string>(listed.begin(), listed.end()) == honoured);

    const TemporaryDirectory stub("oa-kingdoms-no-menu");
    write_version_stub(stub.path());
    const int no_menu = run_in(stub.path(), out, err);
    expect_refused(no_menu, out, err, "This installation has no main menu screen.");

    const TemporaryDirectory unread("oa-kingdoms-unread-menu");
    write_version_stub(unread.path());
    write_bytes(unread.path() / "guis" / "mainmenu1.gui", "not-a-screen");
    const int unreadable = run_in(unread.path(), out, err);
    expect_refused(unreadable, out, err, "The main menu screen could not be read.");

    const TemporaryDirectory other("oa-kingdoms-other-screen");
    write_version_stub(other.path());
    write_bytes(
        other.path() / "guis" / "mainmenu1.gui",
        "0 2 0 0 10 10 1 1 0 0 3 0 0 0 0 1 0 0 1 0 4 Name 0 1 0 0 0 2 0 0 0"
    );
    const int not_menu = run_in(other.path(), out, err);
    expect_refused(not_menu, out, err, "The screen that opened is not the main menu.");

    {
        // The menu's file record points past the end of the archive: the
        // archive mounts, and reading the menu fails with the reader's own
        // reason, which the start passes on.
        auto bytes = oa::kingdoms::app::stand_in::archive();
        const std::size_t record =
            oa::formats::hpi::HeaderSizeV2 + oa::kingdoms::app::stand_in::menu_text().size() + 40;
        oa::kingdoms::app::stand_in::put_u32(bytes, record + 4, 0x7fff0000U);
        const TemporaryDirectory broken("oa-kingdoms-broken-menu");
        write_bytes(
            broken.path() / "data.hpi",
            std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
        );
        const int unread_menu = run_in(broken.path(), out, err);
        expect_could_not_start(unread_menu, out, err);
    }

    constexpr const char* kReport =
        "Total Annihilation: Kingdoms\n"
        "Archives mounted: 1\n"
        "main menu\n"
        "MainMenu\n"
        "Version\n"
        "PlayComputer\n"
        "PlayStory\n"
        "Options\n"
        "PlayPlayer\n"
        "HelpText\n"
        "Exit\n"
        "Credits\n"
        "The intro is not played.\n"
        "The main menu is not drawn, and its buttons do not open a game.\n"
        "No skirmish, campaign, saved game, sound or network game can be started.\n";
    {
        // The installation variable is hidden, so this case can pass only by
        // reading the folder it was given.
        const SavedVariable hidden("OA_KINGDOMS_GAME_DIR");
        const TemporaryDirectory menu("oa-kingdoms-stand-in-menu");
        const auto bytes = oa::kingdoms::app::stand_in::archive();
        write_bytes(
            menu.path() / "data.hpi",
            std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
        );
        const int reached = run_in(menu.path(), out, err);
        if (reached != 0 || out != kReport || !err.empty())
            std::fprintf(
                stderr,
                "stand-in status %d\nstdout:\n%sstderr:\n%s",
                reached,
                out.c_str(),
                err.c_str()
            );
        OA_CHECK(reached == 0);
        OA_CHECK(out == kReport);
        OA_CHECK(err.empty());

        // The command line's folder reaches the same menu.
        const int started = run_options(menu.path(), honoured, out, err);
        OA_CHECK(started == 0);
        OA_CHECK(out == kReport);
        OA_CHECK(err.empty());
    }

    return oa::test::check_exit_status();
}
