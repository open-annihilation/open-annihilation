// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A start that cannot open the main menu says why. A stand-in archive that
// holds a menu with no background picture reaches the menu and says that it
// names no picture. A start from the command line refuses the first option
// it cannot honour, by name, before it reads anything, and passes the folder
// on. The reference installation's menu, drawn and presented, is checked by
// running the game (tests/check_native_start.py).

#include "loopback_address.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include "stand_in_menu.hpp"

#include "oa/test/blank_movie.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "packet_capture.hpp"
#include "relay_datagrams.hpp"
#include "oa/test/check.hpp"

#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#ifdef OA_KINGDOMS_TEST_WINDOW
#include "oa/app/shell/hardware_cursor.hpp"
#include "oa/app/shell/kept_window.hpp"
#include "oa/app/shell/settings_folder.hpp"
#include "oa/app/shell/user_folder.hpp"
#endif
#include "oa/platform/system.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/ui/settings/settings.hpp"

#ifdef OA_KINGDOMS_TEST_WINDOW
#include "cinema.hpp"
#include "oa_screens_probe.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "skirmish.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/paint/painter.hpp"
#include "oa/ui/settings/profile.hpp"
#include "menu_audio.hpp"
#include "oa/formats/hpi.hpp"
#include "window.hpp"

#include <SDL3/SDL.h>
#endif

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "oa/formats/hpi.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <chrono>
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
#include <thread>
#include <vector>
#if defined(__linux__)
#include <unistd.h>
#endif

namespace oa::kingdoms::app {
std::string exchange_lan_setup(
    bool hosting,
    std::ostream& output,
    const oa::ui::game_switch::GameServices& services,
    const std::string& local,
    const std::string& target,
    const std::string& player,
    const std::string& game,
    const std::string& advertised
);
}

namespace {

/// The shell of every run here. It counts the presses on Total Annihilation.
struct CountedServices : oa::test::QuietGameServices {
    int switches{};

    bool press(oa::ui::library::GameSlot game) override {
        OA_CHECK(game == oa::ui::library::slot_of(oa::platform::GameId::totala, false));
        ++switches;
        return true;
    }

    /// Leaves the next run without a profile or settings.
    void reset() {
        request = {};
        viewport = {};
        settings = nullptr;
    }
} quiet{};

/// Sets or clears an environment variable of the process.
///
/// @param name the variable
/// @param value its value; null clears it
void set_environment(const char* name, const char* value) {
#ifdef _WIN32
    (void)_putenv_s(name, value != nullptr ? value : "");
#else
    if (value != nullptr)
        (void)::setenv(name, value, 1);
    else
        (void)::unsetenv(name);
#endif
}

class SavedVariable {
  public:

    explicit SavedVariable(const char* name) : name_(name) {
        old_ = oa::platform::environment_value(name);
        set_environment(name, nullptr);
    }

    ~SavedVariable() { set_environment(name_.c_str(), old_ ? old_->c_str() : nullptr); }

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

int run_launch(const oa::kingdoms::app::Launch& launch, std::string& out, std::string& err) {
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous_out = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::run(launch, quiet);
    std::cout.rdbuf(previous_out);
    std::cerr.rdbuf(previous_err);
    out = output.str();
    err = errors.str();
    return status;
}

int run_in(const std::filesystem::path& folder, std::string& out, std::string& err) {
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    return run_launch(launch, out, err);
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
    const int status = oa::kingdoms::app::start_from_command_line(facts, quiet);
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

/// A broken map must not fall through to the main menu or write a partial view.
void terrain_failures() {
    const TemporaryDirectory folder("oa-kingdoms-terrain");
    write_version_stub(folder.path());
    oa::kingdoms::app::Launch launch;
    launch.folder = folder.path();
    launch.headless = true;
    launch.snapshot = folder.path() / "ground.ppm";
    launch.terrain_map = "broken";
    const auto refused = [&](const std::string& message) {
        std::string out;
        std::string err;
        const int status = run_launch(launch, out, err);
        expect_refused(status, out, err, message);
        OA_CHECK(!std::filesystem::exists(launch.snapshot));
    };
    const auto ota = folder.path() / "maps" / "broken.ota";
    const auto tnt = folder.path() / "maps" / "broken.tnt";
    write_bytes(ota, "[GlobalHeader]{}");
    refused("Expected a skirmish map in maps/broken.ota.");
    write_bytes(ota, "[GlobalHeader]{[Map Data]{Type=Network 1;}}");
    refused("No StartPos1 in maps/broken.ota.");
    write_bytes(
        ota,
        "[GlobalHeader]{[Map Data]{Type=Network 1;[specials]{[special0]{"
        "specialwhat=StartPos1;XPos=1;ZPos=1;}}}}"
    );
    refused("Could not find maps/broken.tnt.");
    write_bytes(tnt, "bad");
    refused("maps/broken.tnt: truncated TNT header");
    write_bytes(tnt, std::string_view("\0\040\0\0", 4));
    refused("maps/broken.tnt: unsupported TNT version");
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

// A folder that holds a Kingdoms installation by its version stub and, as
// loose files, a main menu whose picture list names the three-block picture.
struct PictureFolder {
    TemporaryDirectory folder{"oa-kingdoms-picture-menu"};

    explicit PictureFolder(
        std::string_view menu = "",
        std::string_view list_text = "",
        bool picture = true,
        bool cursor = true
    ) {
        write_version_stub(folder.path());
        write_bytes(
            folder.path() / "guis" / "mainmenu1.gui",
            menu.empty() ? oa::kingdoms::app::stand_in::picture_menu_text(
                               2, 1, 30, 10, 1, "Pics.tsf", "AShown"
                           )
                         : std::string(menu)
        );
        write_bytes(
            folder.path() / "anims" / "pics.tsf",
            list_text.empty() ? std::string_view(
                                    "[Other] { [Frame0] { [Layer0] { Filename = grey.jpg; } } }\n"
                                    "[ashown] { [Frame0] { [Layer0] { Filename = missing.jpg; } }\n"
                                    "  [Frame1] { Delay = 0; [Layer0] { AnchorX = 0; AnchorY = 0;"
                                    " Filename = Blocks.JPG; } } }\n"
                                )
                              : list_text
        );
        if (picture) {
            const auto& blocks = oa::kingdoms::app::stand_in::three_blocks_jpeg;
            write_bytes(
                folder.path() / "anims" / "blocks.jpg",
                std::string_view(reinterpret_cast<const char*>(blocks), sizeof blocks)
            );
        }
        const auto& grey = oa::kingdoms::app::stand_in::grey_jpeg;
        write_bytes(
            folder.path() / "anims" / "grey.jpg",
            std::string_view(reinterpret_cast<const char*>(grey), sizeof grey)
        );
        if (cursor) {
            // The resting cursor: one transparent pixel, so it draws nothing
            // over the pictures these tests compare.
            using oa::kingdoms::app::stand_in::GafFrame;
            const auto cursors = oa::kingdoms::app::stand_in::gaf_file(
                "cursornormal", {GafFrame{1, 1, 0, 0, 4, {4}}}
            );
            write_bytes(
                folder.path() / "anims" / "cursors.gaf",
                std::string_view(reinterpret_cast<const char*>(cursors.data()), cursors.size())
            );
            const auto colours = oa::kingdoms::app::stand_in::palette_picture({{4, 0, 248, 0}});
            write_bytes(
                folder.path() / "anims" / "cursors.pcx",
                std::string_view(reinterpret_cast<const char*>(colours.data()), colours.size())
            );
        }
    }

    const std::filesystem::path& path() const { return folder.path(); }
};

int run_picture(
    const std::filesystem::path& folder,
    bool headless,
    std::optional<std::size_t> frames,
    const std::filesystem::path& snapshot,
    std::string& out,
    std::string& err
) {
    oa::app::GameStartFacts facts;
    facts.folder = folder;
    // The window must use the fixture size even when the player saved another one.
    facts.preferences_file = folder / "preferences.conf";
    const std::vector<std::string> words{"--game", "--game-dir"};
    facts.command_words = words;
    facts.headless = headless;
    facts.frame_limit = frames;
    facts.snapshot = snapshot;
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous_out = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::start_from_command_line(facts, quiet);
    std::cout.rdbuf(previous_out);
    std::cerr.rdbuf(previous_err);
    out = output.str();
    err = errors.str();
    return status;
}

// The report without its line of mounted archives, which counts the stub.
std::string without_archive_line(const std::string& report) {
    const std::size_t first = report.find('\n');
    const std::size_t second = first == std::string::npos ? first : report.find('\n', first + 1);
    if (second == std::string::npos)
        return report;
    return report.substr(0, first + 1) + report.substr(second + 1);
}

std::string read_all(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream bytes;
    bytes << in.rdbuf();
    return bytes.str();
}

// The snapshot of the three-block picture drawn at (2, 1) in a frame of 30
// by 10: black, white, then grey 128 widened from five bits to 132.
std::string three_block_snapshot() {
    std::string bytes = "P6\n30 10\n255\n";
    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 30; ++x) {
            char level = 0;
            if (y >= 1 && y < 9 && x >= 10 && x < 18)
                level = static_cast<char>(255);
            else if (y >= 1 && y < 9 && x >= 18 && x < 26)
                level = static_cast<char>(132);
            bytes.append(3, level);
        }
    return bytes;
}

constexpr char kPlayHelp[] = "The main menu is ready.\n";

std::string picture_report(bool window) {
    return std::string(
               "Total Annihilation: Kingdoms\n"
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
               "Background: anims/Blocks.JPG, 30x10\n"
               "Control Version: window at 0,0, 1x1, state 0 of 1, no picture: nothing is "
               "drawn.\n"
               "Control PlayComputer: window at 0,0, 1x1, state 0 of 1, no picture: the main "
               "menu makes it a movie button, which draws nothing at rest.\n"
               "Control PlayStory: window at 0,0, 1x1, state 0 of 1, no picture: the main menu "
               "makes it a movie button, which draws nothing at rest.\n"
               "Control Options: window at 0,0, 1x1, state 0 of 1, no picture: nothing is "
               "drawn.\n"
               "Control PlayPlayer: window at 0,0, 1x1, state 0 of 1, no picture: the main "
               "menu makes it a movie button, which draws nothing at rest.\n"
               "Control HelpText: window at 0,0, 1x1, state 0 of 1, no picture: nothing is "
               "drawn.\n"
               "Control Exit: window at 0,0, 1x1, state 0 of 1, no picture: nothing is drawn.\n"
               "Control Credits: window at 0,0, 1x1, state 0 of 1, no picture: the main menu "
               "makes it a movie button, which draws nothing at rest.\n"
               "OA button oa.library Library / Games 520,12 48x48\n"
               "OA button oa.settings Open Annihilation settings 580,12 48x48\n"
               "The intro is not played.\n"
               "The main menu shows its background picture, its controls and the pointer. Options "
               "and Exit show themselves pressed while held, the help line names the control "
               "under the pointer, and Exit ends the game. Play the Machine opens skirmish setup. "
               "Credits plays over the menu.\n"
           ) +
           (window ? "The frame is presented in the window.\n"
                   : "The frame is not presented: this run has no window.\n") +
           kPlayHelp;
}

// The menu's picture, named for the state the menu opens in, drawn at the
// first control's corner: headless, and in a window on SDL's dummy driver
// read back from the renderer. Both write the same snapshot.
void the_picture_is_drawn_and_presented() {
    const PictureFolder stand_in;
    std::string out;
    std::string err;
    const std::filesystem::path headless_picture = stand_in.path() / "headless.ppm";
    const int headless =
        run_picture(stand_in.path(), true, std::nullopt, headless_picture, out, err);
    if (headless != 0 || !err.empty())
        std::fprintf(stderr, "headless %d\n%s%s", headless, out.c_str(), err.c_str());
    OA_CHECK(headless == 0);
    OA_CHECK(err.empty());
    OA_CHECK(without_archive_line(out) == picture_report(false));
    OA_CHECK(read_all(headless_picture) == three_block_snapshot());

    const std::filesystem::path window_less = stand_in.path() / "unframed.ppm";
    // Two frames without a window write the same picture once.
    const std::filesystem::path two_frames = stand_in.path() / "two.ppm";
    OA_CHECK(run_picture(stand_in.path(), true, 2, two_frames, out, err) == 0);
    OA_CHECK(read_all(two_frames) == three_block_snapshot());

#ifdef OA_KINGDOMS_TEST_WINDOW
    const std::filesystem::path window_picture = stand_in.path() / "window.ppm";
    const int windowed = run_picture(stand_in.path(), false, 3, window_picture, out, err);
    if (windowed != 0 || !err.empty())
        std::fprintf(stderr, "window %d\n%s%s", windowed, out.c_str(), err.c_str());
    OA_CHECK(windowed == 0);
    OA_CHECK(err.empty());
    OA_CHECK(out.ends_with(picture_report(true).substr(picture_report(true).find("Background"))));
    OA_CHECK(read_all(window_picture) == three_block_snapshot());

    // A window run of frames with no snapshot writes nothing.
    const int plain = run_picture(stand_in.path(), false, 2, {}, out, err);
    OA_CHECK(plain == 0);
    OA_CHECK(err.empty());
#endif

    // A window's snapshot needs the frames it is taken on.
    const int unframed = run_picture(stand_in.path(), false, std::nullopt, window_less, out, err);
    OA_CHECK(unframed == 2);
    OA_CHECK(out.empty());
    OA_CHECK(
        err == "Kingdoms takes a snapshot of its window on the last of the frames --frames asks "
               "for: give --frames, or --headless-check.\n"
    );
    OA_CHECK(!std::filesystem::exists(window_less));

    // A snapshot that cannot be written fails the run after its report.
    const std::filesystem::path nowhere = stand_in.path() / "no-folder" / "x.ppm";
    const int unwritten = run_picture(stand_in.path(), true, 1, nowhere, out, err);
    OA_CHECK(unwritten == 1);
    OA_CHECK(without_archive_line(out) == picture_report(false));
    OA_CHECK(
        err == "The snapshot could not be written to " + oa::platform::path_to_utf8(nowhere) + ".\n"
    );
}

void expect_picture_refused(const PictureFolder& folder, const std::string& message) {
    std::string out;
    std::string err;
    const int status = run_picture(folder.path(), true, std::nullopt, {}, out, err);
    if (status != 1 || !out.empty() || err != message + "\n")
        std::fprintf(stderr, "status %d\n%s%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == 1);
    OA_CHECK(out.empty());
    OA_CHECK(err == message + "\n");
}

// Each way the menu's picture cannot be drawn ends the start with its reason.
void a_picture_that_cannot_be_drawn_is_named() {
    using oa::kingdoms::app::stand_in::picture_menu_text;
    expect_picture_refused(
        PictureFolder(picture_menu_text(0, 0, 30, 10, 2, "Pics.tsf", "AShown")),
        "The main menu names no background picture."
    );
    expect_picture_refused(
        PictureFolder(picture_menu_text(0, 0, 30, 10, -1, "Pics.tsf", "AShown")),
        "The main menu names no background picture."
    );
    // State 0 names frame 0, whose picture is not in the folder.
    expect_picture_refused(
        PictureFolder(picture_menu_text(0, 0, 30, 10, 0, "Pics.tsf", "AShown")),
        "The picture anims/missing.jpg is not in this installation."
    );
    expect_picture_refused(
        PictureFolder(picture_menu_text(0, 0, 30, 10, 1, "Gone.tsf", "Shown")),
        "The picture list anims/Gone.tsf is not in this installation."
    );
    expect_picture_refused(
        PictureFolder(picture_menu_text(0, 0, 30, 10, 1, "Pics.tsf", "Absent")),
        "The picture list anims/Pics.tsf does not hold the main menu's picture."
    );
    // The first sequence has one frame: frame 1 is not there.
    expect_picture_refused(
        PictureFolder(picture_menu_text(0, 0, 30, 10, 1, "Pics.tsf", "OTHER")),
        "The picture list anims/Pics.tsf does not hold the main menu's picture."
    );
    expect_picture_refused(
        PictureFolder("", "[AShown] { [Frame0] { } [Frame1] { } }\n"),
        "The picture list anims/Pics.tsf does not hold the main menu's picture."
    );
    expect_picture_refused(
        PictureFolder("", "[AShown] {\n"), "The picture list anims/Pics.tsf could not be read."
    );
    const auto layer = [](std::string_view fields) {
        return "[AShown] { [Frame0] { } [Frame1] { [Layer0] { " + std::string(fields) + " } } }\n";
    };
    expect_picture_refused(
        PictureFolder("", layer("AnchorX = 1; Filename = blocks.jpg;")),
        "The picture anims/blocks.jpg is placed by an anchor, which is not implemented."
    );
    expect_picture_refused(
        PictureFolder("", layer("AnchorY = -1; Filename = blocks.jpg;")),
        "The picture anims/blocks.jpg is placed by an anchor, which is not implemented."
    );
    expect_picture_refused(
        PictureFolder("", layer("Filename = blocks.png;")),
        "Only JPEG pictures are drawn, and anims/blocks.png is not one."
    );
    expect_picture_refused(
        PictureFolder("", layer("Filename = jpg;")),
        "Only JPEG pictures are drawn, and anims/jpg is not one."
    );
    // A name that is only the extension is a JPEG picture's name.
    expect_picture_refused(
        PictureFolder("", layer("Filename = .jpg;")),
        "The picture anims/.jpg is not in this installation."
    );
    expect_picture_refused(
        PictureFolder("", layer("Filename = grey.jpg;")),
        "The picture anims/grey.jpg could not be read as a colour picture."
    );
    {
        const PictureFolder junk("", layer("Filename = junk.jpg;"));
        write_bytes(junk.path() / "anims" / "junk.jpg", "not a picture");
        expect_picture_refused(
            junk, "The picture anims/junk.jpg could not be read as a colour picture."
        );
    }
}

// A folder whose menu has a Version static in a stand-in font, an Options
// button and a PlayComputer button in a stand-in picture file, and a
// HelpText static showing "I" and an Exit button, both opening in state 0,
// over the three-block background.
//
// The picture file's sequence Knob has three frames of 3 by 2 with their
// origin one column in. Frame 2 is red (7) with green (5), its key, at
// (1, 0) and (2, 1); frames 0 and 1 swap the two. The font's 256 glyphs are
// 2 by 3, origin row 2, blue (3) with green (9), their key, at (1, 1). The
// font's tracking is 1 and its numeral tracking 2.
struct ControlsFolder : PictureFolder {
    explicit ControlsFolder(
        std::string_view sequence = "Knob", int frames = 3, bool colours = true, bool font = true
    )
        : PictureFolder(
              oa::kingdoms::app::stand_in::controls_menu_text("tiny.gaf", "Knobs.gaf", sequence)
          ) {
        using oa::kingdoms::app::stand_in::GafFrame;
        std::vector<GafFrame> knobs;
        for (int frame = 0; frame < frames; ++frame) {
            const bool shown = frame == 2;
            const uint8_t a = shown ? 7 : 5;
            const uint8_t b = shown ? 5 : 7;
            knobs.push_back(GafFrame{3, 2, 1, 0, 5, {a, b, a, a, a, b}});
        }
        write_file("anims/knobs.gaf", oa::kingdoms::app::stand_in::gaf_file("Knob", knobs));
        if (colours)
            write_file(
                "anims/knobs.pcx",
                oa::kingdoms::app::stand_in::palette_picture({{5, 0, 248, 0}, {7, 248, 0, 0}})
            );
        if (font) {
            std::vector<GafFrame> glyphs(256, GafFrame{2, 3, 0, 2, 9, {3, 3, 3, 9, 3, 3}});
            write_file("fonts/tiny.gaf", oa::kingdoms::app::stand_in::gaf_file("Tiny", glyphs));
            write_file(
                "fonts/tiny.pcx",
                oa::kingdoms::app::stand_in::palette_picture({{3, 0, 0, 248}, {9, 0, 248, 0}})
            );
            write_bytes(
                path() / "fonts" / "tiny.tdf",
                "[Kerning Table]\n{\n\tTracking = 1;\n\tNumeralTracking = 2;\n}\n"
            );
        }
    }

    void write_file(const char* name, const std::vector<uint8_t>& bytes) const {
        write_bytes(
            path() / name,
            std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
        );
    }
};

// One pixel of a 30 by 10 snapshot: red, green and blue.
std::array<int, 3> snapshot_pixel(const std::string& snapshot, int x, int y, int width = 30) {
    constexpr std::string_view end = "\n255\n";
    const auto header = snapshot.find(end);
    if (header == std::string::npos)
        return {-1, -1, -1};
    const std::size_t at = header + end.size() + static_cast<std::size_t>(y * width + x) * 3;
    if (snapshot.size() < at + 3)
        return {-1, -1, -1};
    return {
        static_cast<unsigned char>(snapshot[at]),
        static_cast<unsigned char>(snapshot[at + 1]),
        static_cast<unsigned char>(snapshot[at + 2]),
    };
}

#ifndef OA_ENGINE_VERSION
#error "OA_ENGINE_VERSION names this build's version, which the menu's version line shows"
#endif

// The controls folder's report, after its background line. The stand-in uses
// the same version line as the full game.
constexpr std::string_view kControlsLines =
    "Control Version: static at 3,2, 24x7, state 1 of 2, no picture, font tiny.gaf, text "
    "\"v4.0BB  Open Annihilation v" OA_ENGINE_VERSION "\": its text is drawn.\n"
    "Control PlayComputer: button at 20,8, 3x2, state 2 of 3, picture Knobs.gaf Knob frame 2: "
    "the main menu makes it a movie button, which draws nothing at rest.\n"
    "Control PlayStory: window at 0,0, 1x1, state 0 of 1, no picture: the main menu makes it a "
    "movie button, which draws nothing at rest.\n"
    "Control Options: button at 12,1, 3x2, state 2 of 3, picture Knobs.gaf Knob frame 2: its "
    "picture is drawn.\n"
    "Control PlayPlayer: window at 0,0, 1x1, state 0 of 1, no picture: the main menu makes it a "
    "movie button, which draws nothing at rest.\n"
    "Control HelpText: static at 20,0, 10x3, state 0 of 2, no picture, font tiny.gaf, text "
    "\"I\": its text is drawn.\n"
    "Control Exit: button at 4,8, 3x2, state 0 of 3, picture Knobs.gaf Knob frame 0: its picture "
    "is drawn.\n"
    "Control Credits: window at 0,0, 1x1, state 0 of 1, no picture: the main menu makes it a "
    "movie button, which draws nothing at rest.\n"
    "OA button oa.library Library / Games 520,12 48x48\n"
    "OA button oa.settings Open Annihilation settings 580,12 48x48\n"
    "The intro is not played.\n";

// The controls are drawn over the background as they rest: the Options
// picture's frame for state 2 with its origin at the control's corner and
// its key left out, the version text in the font, centred, with its glyphs'
// key left out, and nothing for the movie button.
void the_controls_are_drawn() {
    const ControlsFolder stand_in;
    std::string out;
    std::string err;
    const std::filesystem::path picture = stand_in.path() / "controls.ppm";
    const int status = run_picture(stand_in.path(), true, std::nullopt, picture, out, err);
    if (status != 0 || !err.empty())
        std::fprintf(stderr, "controls %d\n%s%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == 0);
    OA_CHECK(err.empty());
    const std::string lines =
        std::string("Background: anims/Blocks.JPG, 30x10\n") + std::string(kControlsLines);
    OA_CHECK(out.find(lines) != std::string::npos);
    const std::string snapshot = read_all(picture);
    using Pixel = std::array<int, 3>;
    const Pixel red{255, 0, 0};
    const Pixel blue{0, 0, 255};
    const Pixel black{0, 0, 0};
    const Pixel white{255, 255, 255};
    const Pixel grey{132, 132, 132};
    // Options: frame 2 drawn one column left of (12, 1).
    OA_CHECK(snapshot_pixel(snapshot, 11, 1) == red);
    OA_CHECK(snapshot_pixel(snapshot, 12, 1) == white);
    OA_CHECK(snapshot_pixel(snapshot, 13, 1) == red);
    OA_CHECK(snapshot_pixel(snapshot, 11, 2) == red);
    OA_CHECK(snapshot_pixel(snapshot, 12, 2) == red);
    OA_CHECK(snapshot_pixel(snapshot, 13, 2) == white);
    OA_CHECK(snapshot_pixel(snapshot, 14, 1) == white);
    OA_CHECK(snapshot_pixel(snapshot, 10, 1) == white);
    // The movie button draws nothing.
    OA_CHECK(snapshot_pixel(snapshot, 19, 8) == grey);
    OA_CHECK(snapshot_pixel(snapshot, 20, 8) == grey);
    // Each glyph is 2 wide and its tracking is part of the advance (1 for a
    // letter, 2 for a digit), including the last glyph, so the old "v4.0BB"
    // is 20 pixels and sits centred. The longer line is wider than the
    // 24-pixel rectangle, and a line that does not fit is placed at the
    // rectangle's left, column 3. What is drawn of it is "v4.0BB": a space
    // takes its advance and draws nothing. The line of 3 rows starts at row 4
    // of 2..8, and each glyph sits one row below the line.
    for (const int pen : {3, 6, 10, 13, 17, 20}) {
        OA_CHECK(snapshot_pixel(snapshot, pen, 5) == blue);
        OA_CHECK(snapshot_pixel(snapshot, pen + 1, 5) == blue);
        OA_CHECK(snapshot_pixel(snapshot, pen, 6) == blue);
        OA_CHECK(snapshot_pixel(snapshot, pen, 7) == blue);
        OA_CHECK(snapshot_pixel(snapshot, pen + 1, 7) == blue);
        OA_CHECK(snapshot_pixel(snapshot, pen, 4) != blue);
        OA_CHECK(snapshot_pixel(snapshot, pen, 8) != blue);
    }
    // Exit opens in state 0: frame 0 has red at (1, 0) and (2, 1), drawn one
    // column left of (4, 8).
    OA_CHECK(snapshot_pixel(snapshot, 4, 8) == red);
    OA_CHECK(snapshot_pixel(snapshot, 5, 9) == red);
    OA_CHECK(snapshot_pixel(snapshot, 3, 8) == black);
    OA_CHECK(snapshot_pixel(snapshot, 4, 9) == black);
    // HelpText's "I" is 3 wide in 10 from column 20: column 23, rows 1 to 3.
    OA_CHECK(snapshot_pixel(snapshot, 23, 1) == blue);
    OA_CHECK(snapshot_pixel(snapshot, 24, 3) == blue);
    OA_CHECK(snapshot_pixel(snapshot, 24, 2) == grey);
    OA_CHECK(snapshot_pixel(snapshot, 22, 1) == grey);
    // The key pixel of "v" shows the black background, and the gap after it.
    OA_CHECK(snapshot_pixel(snapshot, 4, 6) == black);
    OA_CHECK(snapshot_pixel(snapshot, 5, 5) == black);
}

void expect_controls_refused(const ControlsFolder& folder, const std::string& message) {
    std::string out;
    std::string err;
    const int status = run_picture(folder.path(), true, std::nullopt, {}, out, err);
    if (status != 1 || !out.empty() || err != message + "\n")
        std::fprintf(stderr, "status %d\n%s%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == 1);
    OA_CHECK(out.empty());
    OA_CHECK(err == message + "\n");
}

// Each way a control's picture or font cannot be drawn ends the start with
// its reason.
void a_control_that_cannot_be_drawn_is_named() {
    expect_controls_refused(
        ControlsFolder("Nope"), "The picture anims/Knobs.gaf has no frame 2 of Nope."
    );
    expect_controls_refused(
        ControlsFolder("Knob", 2), "The picture anims/Knobs.gaf has no frame 2 of Knob."
    );
    expect_controls_refused(
        ControlsFolder("Knob", 3, false),
        "The picture anims/Knobs.gaf has no colours in this installation."
    );
    expect_controls_refused(
        ControlsFolder("Knob", 3, true, false),
        "The font fonts/tiny.gaf is not in this installation."
    );
    {
        const ControlsFolder gone;
        std::filesystem::remove(gone.path() / "anims" / "knobs.gaf");
        expect_controls_refused(gone, "The picture anims/Knobs.gaf is not in this installation.");
    }
    {
        const ControlsFolder junk;
        write_bytes(junk.path() / "anims" / "knobs.gaf", "not a picture");
        expect_controls_refused(junk, "The picture anims/Knobs.gaf could not be read.");
    }
    {
        const ControlsFolder junk;
        write_bytes(junk.path() / "fonts" / "tiny.gaf", "not a font");
        expect_controls_refused(junk, "The font fonts/tiny.gaf could not be read.");
    }
}

#ifdef OA_KINGDOMS_TEST_WINDOW

// The window itself, on SDL's dummy video driver: what it presents, read
// back from its renderer, is the frame in the window's colours; an unchanged
// frame is not filled again, a reset device makes the texture again and
// fills it, the bars beside a letterboxed frame are black, and closing the
// window or quitting ends its events.

using oa::kingdoms::present::surface::Frame;

std::filesystem::path scratch_picture(const char* name) {
    std::mt19937 generator{std::random_device{}()};
    return std::filesystem::temp_directory_path() /
           (std::string(name) + "-" + std::to_string(generator()) + ".ppm");
}

// The frame as a snapshot without a window writes it: the header, then each
// sample's window colour, red first.
std::string expected(const Frame& frame) {
    std::string bytes =
        "P6\n" + std::to_string(frame.width()) + ' ' + std::to_string(frame.height()) + "\n255\n";
    for (int32_t y = 0; y < frame.height(); ++y)
        for (int32_t x = 0; x < frame.width(); ++x) {
            const uint32_t colour = oa::kingdoms::present::output::display_colour(
                frame.pixels()[y * frame.stride() + x]
            );
            bytes += static_cast<char>(colour >> 16);
            bytes += static_cast<char>(colour >> 8);
            bytes += static_cast<char>(colour);
        }
    return bytes;
}

// What the window shows now, read back from its renderer.
std::string presented(
    oa::kingdoms::app::Window& window,
    const Frame& frame,
    bool changed,
    const oa::kingdoms::app::CursorOver* over = nullptr
) {
    const std::filesystem::path path = scratch_picture("oa-kingdoms-window-shown");
    window.present(frame, changed, &path, over);
    std::string bytes = read_all(path);
    std::filesystem::remove(path);
    return bytes;
}

void paint(Frame& frame, uint16_t base) {
    for (int32_t i = 0; i < frame.pixel_count(); ++i)
        frame.pixels()[i] = static_cast<uint16_t>(base + 0x0421 * (i % 29) + 3 * (i / 29));
}

void push(uint32_t type, SDL_WindowID window = 0) {
    SDL_Event event{};
    event.type = type;
    event.window.windowID = window;
    OA_CHECK(SDL_PushEvent(&event));
}

/// A cancelled system dialog must not open another dialog. The in-game
/// locator needs a window, and its Kingdoms copy needs a player folder.
void folder_choices(SDL_Window* window) {
    namespace fs = std::filesystem;
    const auto player = fs::path("player");
    const auto choice = fs::path("chosen");
    const auto found = fs::path("found");
    for (bool visible : {false, true}) {
        OA_CHECK(visible ? SDL_ShowCursor() : SDL_HideCursor());
        const auto pick = [&](bool available,
                              fs::path chosen,
                              SDL_Window* parent,
                              bool kingdoms,
                              fs::path user,
                              bool fallback) {
            std::string error;
            bool asked = false;
            bool located = false;
            const auto result = oa::app::choose_settings_folder(
                parent,
                kingdoms,
                error,
                [&](fs::path& path, std::string& problem) {
                    OA_CHECK(SDL_CursorVisible());
                    asked = true;
                    if (available)
                        path = chosen;
                    else
                        problem = "Unavailable";
                    return available;
                },
                [&] { return user; },
                [&](const fs::path& folder) {
                    OA_CHECK(folder == user && SDL_CursorVisible());
                    located = true;
                    return found;
                }
            );
            OA_CHECK(asked && located == fallback);
            OA_CHECK(SDL_CursorVisible() == visible);
            OA_CHECK(error == (!available && !parent ? "Unavailable" : ""));
            OA_CHECK(result == (fallback ? found : chosen));
        };
        pick(true, choice, window, true, {}, false);
        pick(true, {}, window, true, player, false);
        pick(false, {}, nullptr, true, player, false);
        pick(false, {}, window, true, {}, false);
        pick(false, {}, window, true, player, true);
        pick(false, {}, window, false, {}, true);
    }
    OA_CHECK(SDL_HideCursor());
}

void the_window_applies_settings() {
    namespace settings = oa::ui::settings;
    namespace prefs = oa::platform::preferences;
    TemporaryDirectory directory("window-settings");
    const auto profile = directory.path() / "profile";
    prefs::save(
        profile,
        {{"open-annihilation.max-fps", "30"},
         {"open-annihilation.vertical-sync", "0"},
         {"open-annihilation.menu-scaling", "whole-steps"},
         {"open-annihilation.native-density", "0"},
         {"open-annihilation.window-frame", "hidden-in-play"}}
    );
    quiet.request.profile = &profile;
    oa::kingdoms::app::Runtime run(quiet);
    auto& screens = *run.oa_screens;
    screens.open_menu("mainmenu1");
    OA_CHECK(screens.frame_wait_ms() == 33);
    oa::kingdoms::app::Window window;
    window.open("settings", 40, 30, screens.display());
    int count{};
    SDL_Window** windows = SDL_GetWindows(&count);
    OA_CHECK(count == 1);
    SDL_Window* shown = count == 1 ? windows[0] : nullptr;
    SDL_free(windows);
    if (shown) {
        OA_CHECK(!SDL_CursorVisible());
        folder_choices(shown);
        const auto flags = SDL_GetWindowFlags(shown);
        OA_CHECK((flags & SDL_WINDOW_BORDERLESS) != 0);
        OA_CHECK((flags & SDL_WINDOW_HIGH_PIXEL_DENSITY) == 0);
        // An unchanged preference leaves a host border adjustment alone.
        // The dummy driver can accept the request without changing the flag.
        if (SDL_SetWindowBordered(shown, true) &&
            (SDL_GetWindowFlags(shown) & SDL_WINDOW_BORDERLESS) == 0) {
            window.configure(screens.display());
            OA_CHECK((SDL_GetWindowFlags(shown) & SDL_WINDOW_BORDERLESS) == 0);
            auto framed = screens.display();
            framed.framed = true;
            window.configure(framed);
            window.configure(screens.display());
            OA_CHECK((SDL_GetWindowFlags(shown) & SDL_WINDOW_BORDERLESS) != 0);
        }
        OA_CHECK(window.pump(0));
        const auto before_first = SDL_GetTicksNS();
        OA_CHECK(window.pump(30));
        OA_CHECK(SDL_GetTicksNS() - before_first >= SDL_MS_TO_NS(28));
        auto* renderer = SDL_GetRenderer(shown);
        int sync{};
        OA_CHECK(SDL_GetRenderVSync(renderer, &sync) && sync == 0);
        OA_CHECK(SDL_SetRenderVSync(renderer, 1));
        window.configure(screens.display());
        OA_CHECK(SDL_GetRenderVSync(renderer, &sync) && sync == 1);
        OA_CHECK(SDL_SetRenderVSync(renderer, 0));
        Frame frame(24, 18);
        paint(frame, 0x0421);
        const auto begin = SDL_GetTicksNS();
        window.present(frame, true, nullptr);
        window.present(frame, false, nullptr);
        OA_CHECK(SDL_GetTicksNS() - begin >= SDL_MS_TO_NS(30));
        SDL_FRect rect{};
        OA_CHECK(SDL_GetRenderLogicalPresentationRect(renderer, &rect));
        OA_CHECK(rect.w == 24 && rect.h == 18);
        push(SDL_EVENT_RENDER_DEVICE_RESET);
        OA_CHECK(window.pump(0));
        window.present(frame, false, nullptr);
        renderer = SDL_GetRenderer(shown);
        OA_CHECK(SDL_GetRenderVSync(renderer, &sync) && sync == 0);
        prefs::save(
            profile,
            {{"open-annihilation.max-fps", "60"},
             {"open-annihilation.vertical-sync", "1"},
             {"open-annihilation.menu-scaling", "unfiltered"}}
        );
        screens.open_menu("mainmenu1");
        OA_CHECK(screens.display().frame_rate == 60);
        OA_CHECK(screens.frame_wait_ms() == 16);
        window.configure(screens.display());
        OA_CHECK(SDL_GetRenderVSync(renderer, &sync) && sync == 1);
        push(SDL_EVENT_RENDER_DEVICE_RESET);
        OA_CHECK(window.pump(0));
        window.present(frame, false, nullptr);
        renderer = SDL_GetRenderer(shown);
        OA_CHECK(SDL_GetRenderVSync(renderer, &sync) && sync == 1);
        OA_CHECK(SDL_GetRenderLogicalPresentationRect(renderer, &rect));
        OA_CHECK(rect.w == 40 && rect.h == 30);
        prefs::save(
            profile,
            {{"open-annihilation.screen-size", "desktop"}, {"open-annihilation.max-fps", "120"}}
        );
        screens.open_menu("mainmenu1");
        OA_CHECK(screens.frame_wait_ms() == 8);
        // Desktop is no longer full screen. Alt+Enter is.
        window.configure(screens.display());
        OA_CHECK(!window.full_screen());
        for (const bool full : {true, false}) {
            SDL_Event keys{};
            keys.type = SDL_EVENT_KEY_DOWN;
            keys.key.windowID = SDL_GetWindowID(shown);
            keys.key.key = SDLK_RETURN;
            keys.key.scancode = SDL_SCANCODE_RETURN;
            keys.key.mod = SDL_KMOD_LALT;
            keys.key.down = true;
            OA_CHECK(SDL_PushEvent(&keys));
            OA_CHECK(window.pump(0));
            OA_CHECK(window.full_screen() == full);
        }
    }
    window.close();
    quiet.reset();
}

// Use the same dummy video and audio devices as the other window checks.
// A movie owns its texture updates, pointer queue and sound until it stops.
void movie_devices() {
    namespace app = oa::kingdoms::app;
    using oa::kingdoms::ui::screens_movies::Event;
    TemporaryDirectory folder("oa-kingdoms-movie");
    oa::AssetStore assets(folder.path());
    app::Window window;
    window.open("movie", 640, 480);
    app::Cinema cinema;
    cinema.window = &window;
    auto hooks = cinema.screens(assets).hooks;
    OA_CHECK(cinema.canvas.width() == 640 && cinema.canvas.height() == 480);
    OA_CHECK(window.pump(0));
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_ESCAPE;
    OA_CHECK(SDL_PushEvent(&key));
    key.key.key = SDLK_PERIOD;
    OA_CHECK(SDL_PushEvent(&key));
    key.key.key = U'\u00e9';
    OA_CHECK(SDL_PushEvent(&key));
    key.key.mod = SDL_KMOD_ALT;
    key.key.key = SDLK_F3;
    OA_CHECK(SDL_PushEvent(&key));
    OA_CHECK(hooks.poll(hooks.context) == Event::character);
    OA_CHECK(hooks.poll(hooks.context) == Event::character);
    OA_CHECK(hooks.poll(hooks.context) == Event::character);
    OA_CHECK(hooks.poll(hooks.context) == Event::system_key);
    // The device keeps the menu chord and the cinema system key independent.
    auto comma = [&](SDL_Keymod modifiers, bool system, bool primary) {
        key.key.key = SDLK_COMMA;
        key.key.mod = modifiers;
        OA_CHECK(SDL_PushEvent(&key));
        std::vector<app::MenuEvent> input;
        OA_CHECK(window.pump(0, input));
        OA_CHECK(input.size() == 1);
        if (input.size() == 1) {
            OA_CHECK(input[0].kind == app::MenuEvent::Kind::key);
            OA_CHECK(input[0].key == ',');
            OA_CHECK(input[0].system == system);
            OA_CHECK(input[0].primary == primary);
        }
    };
    comma(SDL_KMOD_NONE, false, false);
    comma(SDL_KMOD_LCTRL, false, true);
    comma(SDL_KMOD_RGUI, false, true);
    comma(SDL_KMOD_RALT, true, false);
    comma(SDL_KMOD_LALT | SDL_KMOD_RCTRL, true, true);
    for (const int code : {0, 0xd800, 0xdfff, 0x110000, app::menu_keys::left}) {
        cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, code});
        OA_CHECK(hooks.poll(hooks.context) == Event::other);
        hooks.dispatch(hooks.context);
        OA_CHECK(!hooks.peek(hooks.context));
    }

    // The keypad's Enter types a character, its digits only with Num Lock on,
    // and Delete none.
    struct {
        SDL_Keycode code;
        SDL_Keymod held;
        Event event;
    } const typed[] = {
        {SDLK_KP_ENTER, SDL_KMOD_NONE, Event::character},
        {SDLK_KP_4, SDL_KMOD_NUM, Event::character},
        {SDLK_KP_4, SDL_KMOD_NONE, Event::other},
        {SDLK_DELETE, SDL_KMOD_NUM, Event::other},
    };

    for (const auto& press : typed) {
        key.key.key = press.code;
        key.key.mod = press.held;
        OA_CHECK(SDL_PushEvent(&key));
        OA_CHECK(hooks.poll(hooks.context) == press.event);
        hooks.dispatch(hooks.context);
        OA_CHECK(!hooks.peek(hooks.context));
    }
    cinema.input.push_back({app::MenuEvent::Kind::release});
    OA_CHECK(hooks.poll(hooks.context) == Event::other);
    hooks.dispatch(hooks.context);
    OA_CHECK(hooks.peek(hooks.context));
    if (hooks.peek(hooks.context))
        hooks.pop(hooks.context);
    OA_CHECK(!hooks.peek(hooks.context));

    oa::formats::bink::Movie movie;
    movie.fps_numerator = 1;
    movie.fps_denominator = 1;
    hooks.playing(hooks.context, true);
    OA_CHECK(!hooks.early(hooks.context, 0, movie));
    OA_CHECK(hooks.early(hooks.context, 60, movie));
    oa::formats::bink::Frame picture;
    picture.sound.push_back({22050, 1, {1, 2, 3, 4}});
    paint(cinema.canvas, 0);
    cinema.muted = true;
    hooks.present(hooks.context, "movie", cinema.canvas, picture);
    OA_CHECK(!oa::audio::sound_output().started());
    OA_CHECK(presented(window, cinema.canvas, false) == expected(cinema.canvas));
    cinema.muted = false;
    hooks.present(hooks.context, "movie", cinema.canvas, picture);
    OA_CHECK(oa::audio::sound_output().started());
    cinema.canvas.fill(0);
    hooks.clear(hooks.context, cinema.canvas);
    hooks.playing(hooks.context, false);
    OA_CHECK(!oa::audio::sound_output().started());
    const auto black = expected(cinema.canvas);
    paint(cinema.canvas, 0);
    OA_CHECK(presented(window, cinema.canvas, false) == black);
    push(SDL_EVENT_QUIT);
    OA_CHECK(hooks.poll(hooks.context) == Event::quit);
    OA_CHECK(cinema.quit && !cinema.failure);
}

void the_window_shows_the_frame() {
    oa::kingdoms::app::Window window;
    window.open("frame", 20, 10);
    int count{};
    SDL_Window** windows = SDL_GetWindows(&count);
    SDL_Window* shown = count == 1 ? windows[0] : nullptr;
    SDL_free(windows);
    int sync{};
    OA_CHECK(shown && SDL_GetRenderVSync(SDL_GetRenderer(shown), &sync) && sync == 1);
    Frame frame(20, 10);
    paint(frame, 0x0000);
    const std::string first = expected(frame);
    OA_CHECK(presented(window, frame, true) == first);

    // An unchanged frame is not filled again: the window keeps what it had.
    paint(frame, 0x1084);
    OA_CHECK(presented(window, frame, false) == first);
    const std::string second = expected(frame);
    OA_CHECK(second != first);
    OA_CHECK(presented(window, frame, true) == second);

    // No event waits: the window stays open.
    OA_CHECK(window.pump(0));
    // A bare comma does nothing. The platform shortcuts open Settings,
    // and holding a modifier with another key preserves that key.
    const auto send_key = [](SDL_Keycode key, SDL_Keymod mod) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = key;
        event.key.mod = mod;
        OA_CHECK(SDL_PushEvent(&event));
    };
    send_key(SDLK_COMMA, SDL_KMOD_NONE);
    send_key(SDLK_COMMA, SDL_KMOD_CTRL);
    send_key(SDLK_COMMA, SDL_KMOD_GUI);
    send_key(SDLK_Q, SDL_KMOD_CTRL);
    std::vector<oa::kingdoms::app::MenuEvent> keys;
    OA_CHECK(window.pump(0, keys));
    OA_CHECK(keys.size() == 4);
    if (keys.size() == 4) {
        OA_CHECK(keys[0].key == ',' && !keys[0].settings_shortcut);
        OA_CHECK(keys[1].settings_shortcut && keys[2].settings_shortcut);
        OA_CHECK(keys[3].key == 'q' && !keys[3].settings_shortcut);
    }
    // A reset device makes the texture again, and the next present fills it
    // even though the frame is said to be unchanged.
    paint(frame, 0x2108);
    push(SDL_EVENT_RENDER_DEVICE_RESET);
    OA_CHECK(window.pump(0));
    OA_CHECK(presented(window, frame, false) == expected(frame));

    OA_CHECK(shown && SDL_GetRenderVSync(SDL_GetRenderer(shown), &sync) && sync == 1);

    // A snapshot that cannot be written ends the present with the reason.
    const std::filesystem::path nowhere =
        std::filesystem::temp_directory_path() / "oa-no-such-folder-here" / "x.ppm";
    bool refused = false;
    try {
        window.present(frame, false, &nowhere);
    } catch (const std::runtime_error&) {
        refused = true;
    }
    OA_CHECK(refused);

    push(SDL_EVENT_QUIT);
    OA_CHECK(!window.pump(0));
    window.close();
    // A second close must not shut down SDL state the next game has created.
    const auto properties = SDL_GetGlobalProperties();
    OA_CHECK(SDL_SetBooleanProperty(properties, "oa.next-game", true));
    window.close();
    OA_CHECK(SDL_GetBooleanProperty(properties, "oa.next-game", false));
    SDL_ClearProperty(properties, "oa.next-game");
}

// A second user of SDL can keep its subsystem after the window closes.
// The opened device itself belongs to the menu and must close with it.
void the_window_opens_and_releases_gamepads() {
    using oa::kingdoms::app::MenuEvent;
    oa::kingdoms::app::Window window;
    window.open("gamepad", 640, 480);
    OA_CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) == SDL_INIT_GAMEPAD);
    OA_CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
    SDL_VirtualJoystickDesc pad;
    SDL_INIT_INTERFACE(&pad);
    pad.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    pad.name = "Menu gamepad";
    pad.button_mask = 1U << SDL_GAMEPAD_BUTTON_START;
    pad.nbuttons = 1;
    const auto id = SDL_AttachVirtualJoystick(&pad);
    OA_CHECK(id != 0);
    OA_CHECK(window.pump(0));
    auto* gamepad = SDL_GetGamepadFromID(id);
    OA_CHECK(gamepad != nullptr);
    if (gamepad) {
        auto* joystick = SDL_GetGamepadJoystick(gamepad);
        OA_CHECK(SDL_SetJoystickVirtualButton(joystick, 0, true));
        SDL_UpdateJoysticks();
        std::vector<MenuEvent> events;
        OA_CHECK(window.pump(0, events));
        bool start = false;
        for (const auto& event : events)
            if (event.kind == MenuEvent::Kind::pad && event.key == SDL_GAMEPAD_BUTTON_START)
                start = true;
        OA_CHECK(start);
    }
    window.close();
    OA_CHECK(SDL_GetGamepadFromID(id) == nullptr);
    OA_CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);
    OA_CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) == SDL_INIT_GAMEPAD);
    OA_CHECK(SDL_DetachVirtualJoystick(id));
    SDL_Quit();
}

/// Typed text reaches the menu only while a screen takes it.
void the_window_takes_typed_text() {
    using oa::kingdoms::app::MenuEvent;
    oa::kingdoms::app::Window window;
    window.open("typing", 64, 48);
    int count{};
    SDL_Window** windows = SDL_GetWindows(&count);
    OA_CHECK(count == 1);
    SDL_Window* shown = count == 1 ? windows[0] : nullptr;
    SDL_free(windows);
    window.accept_text(false);
    OA_CHECK(!SDL_TextInputActive(shown));
    window.accept_text(true);
    OA_CHECK(SDL_TextInputActive(shown));
    window.accept_text(true);
    OA_CHECK(SDL_TextInputActive(shown));
    std::vector<oa::app::automation::InputEvent> typed(2);
    typed[0].kind = oa::app::automation::InputKind::text;
    typed[0].text = "\xd0\x96";
    typed[1].kind = oa::app::automation::InputKind::text;
    typed[1].text = "ab";
    OA_CHECK(window.push(typed).empty());
    std::vector<MenuEvent> events;
    OA_CHECK(window.pump(0, events));
    std::string text;
    for (const auto& event : events)
        if (event.kind == MenuEvent::Kind::text)
            text += event.text + ";";
    OA_CHECK(text == "\xd0\x96;ab;");
    window.accept_text(false);
    OA_CHECK(!SDL_TextInputActive(shown));
    window.close();
}

void a_close_request_ends_the_events() {
    oa::kingdoms::app::Window window;
    window.open("close", 20, 10);
    push(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
    // Events after the close request are still taken.
    push(SDL_EVENT_RENDER_TARGETS_RESET);
    OA_CHECK(!window.pump(0));
    OA_CHECK(window.pump(0));
}

/// Exercises SDL's real window size, rendered extent and cursor lifetime.
void visual_choices_reach_the_window() {
    using oa::platform::display_modes::Size;
    oa::kingdoms::app::Window window;
    window.open("Visual", 640, 480);
    int count{};
    auto** windows = SDL_GetWindows(&count);
    OA_CHECK(count == 1);
    if (count == 1)
        OA_CHECK((SDL_GetWindowFlags(windows[0]) & SDL_WINDOW_RESIZABLE) != 0);
    SDL_free(windows);
    OA_CHECK((window.size() == Size{640, 480}));
    window.resize({799, 601});
    OA_CHECK((window.size() == Size{799, 601}));
    Frame frame(640, 480);
    OA_CHECK(presented(window, frame, true).starts_with("P6\n799 601\n255\n"));
    // Desktop leaves the window at its own size.
    window.resize({});
    OA_CHECK((window.size() == Size{799, 601}));
    const auto offered = window.offered_sizes();
    OA_CHECK(!offered.empty() && std::ranges::is_sorted(offered, {}, [](const auto& size) {
        return std::pair{size.width, size.height};
    }));

    OA_CHECK(!SDL_CursorVisible());
    const std::vector<uint32_t> ink(17 * 13, 0xff212121u);
    const oa::app::HardwareCursorPicture cursor{17, 13, 8, 6, ink};
    constexpr uint64_t first = 7;
    constexpr uint64_t second = 8;
    OA_CHECK(!window.holds_cursor(first));
    OA_CHECK(window.show_cursor(first, &cursor));
    auto* shown = SDL_GetCursor();
    OA_CHECK(shown && shown != SDL_GetDefaultCursor());
    OA_CHECK(SDL_CursorVisible());
    OA_CHECK(window.holds_cursor(first) && !window.holds_cursor(second));
    OA_CHECK(!window.show_cursor(first, nullptr));
    OA_CHECK(!SDL_CursorVisible());
    OA_CHECK(window.show_cursor(first, &cursor));
    OA_CHECK(SDL_GetCursor() == shown);
    // A kept cursor is shown again without its pixels; another identity is
    // another cursor, and the first comes back as the one it was.
    const oa::app::HardwareCursorPicture unread{};
    OA_CHECK(window.show_cursor(first, &unread));
    OA_CHECK(SDL_GetCursor() == shown);
    OA_CHECK(!window.show_cursor(second, &unread));
    OA_CHECK(window.show_cursor(second, &cursor));
    OA_CHECK(SDL_GetCursor() != shown && SDL_GetCursor() != SDL_GetDefaultCursor());
    OA_CHECK(window.show_cursor(first, &unread));
    OA_CHECK(SDL_GetCursor() == shown);
    OA_CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
    window.close();
    OA_CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
    OA_CHECK(!window.holds_cursor(first));
    OA_CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) == 0);
    OA_CHECK(SDL_WasInit(SDL_INIT_VIDEO) == SDL_INIT_VIDEO);
    window.open("New window", 640, 480);
    OA_CHECK(window.show_cursor(first, &cursor));
    OA_CHECK(SDL_CursorVisible());
    window.close();
    OA_CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
    SDL_Quit();
}

void the_bars_are_black() {
    oa::kingdoms::app::Window window;
    window.open("bars", 20, 20);
    Frame frame(20, 10);
    for (int32_t i = 0; i < frame.pixel_count(); ++i)
        frame.pixels()[i] = 0x7fff;
    const std::string bytes = presented(window, frame, true);
    const std::string header = "P6\n20 20\n255\n";
    OA_CHECK(bytes.size() == header.size() + 20U * 20U * 3U);
    OA_CHECK(bytes.starts_with(header));
    // Five black rows above the frame, ten white, five black below.
    for (int y = 0; y < 20; ++y) {
        const char level = (y >= 5 && y < 15) ? static_cast<char>(255) : 0;
        for (int x = 0; x < 20 * 3; ++x)
            OA_CHECK(bytes[header.size() + static_cast<std::size_t>(y * 60 + x)] == level);
    }
}

/// A dialog lies over the frame in the window's own pixels, one for one,
/// under the game's cursor, and pointer events give their place there.
void a_dialog_is_drawn_in_the_windows_pixels() {
    using oa::kingdoms::app::MenuEvent;
    // Twice the pixels of a 40x30 window: the 20x15 frame is drawn four times as large.
    OA_CHECK(SDL_SetHint("OA_PIXEL_DENSITY", "2"));
    oa::kingdoms::app::Window window;
    window.open("dialog", 40, 30);
    const auto canvas = window.canvas();
    OA_CHECK(canvas.width == 80 && canvas.height == 60 && canvas.density == 2.0F);
    Frame frame(20, 15);
    std::fill_n(frame.pixels(), frame.pixel_count(), uint16_t{0x7fff});
    const std::string header = "P6\n80 60\n255\n";
    using Colour = std::array<uint8_t, 3>;
    constexpr Colour white{255, 255, 255};
    std::string bytes;
    const auto at = [&](int x, int y) {
        Colour found{};
        const auto first = header.size() + static_cast<std::size_t>(3 * (y * 80 + x));
        for (std::size_t channel = 0; channel < found.size(); ++channel)
            found[channel] = static_cast<uint8_t>(bytes.at(first + channel));
        return found;
    };

    // The layer draws a 5x3 picture whose pixels each have their own colour.
    const auto colour = [](int x, int y) {
        return Colour{
            static_cast<uint8_t>(40 * x), static_cast<uint8_t>(60 * y), static_cast<uint8_t>(17)
        };
    };

    struct Layer {
        SDL_Renderer* renderer{};
        SDL_FRect frame{};
        int dropped{};
    } drawn;

    int windows_open{};
    SDL_Window** opened = SDL_GetWindows(&windows_open);
    OA_CHECK(windows_open == 1);
    drawn.renderer = windows_open == 1 ? SDL_GetRenderer(opened[0]) : nullptr;
    SDL_free(opened);
    OA_CHECK(drawn.renderer != nullptr);
    oa::kingdoms::app::WindowLayer layer;
    layer.context = &drawn;
    layer.present = [](void* context, const SDL_FRect& placed) {
        auto& self = *static_cast<Layer*>(context);
        self.frame = placed;
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 5; ++x) {
                const SDL_FRect pixel{
                    static_cast<float>(51 + x), static_cast<float>(37 + y), 1.0F, 1.0F
                };
                OA_CHECK(SDL_SetRenderDrawColor(
                    self.renderer,
                    static_cast<uint8_t>(40 * x),
                    static_cast<uint8_t>(60 * y),
                    17,
                    255
                ));
                OA_CHECK(SDL_RenderFillRect(self.renderer, &pixel));
            }
    };
    layer.drop = [](void* context) noexcept { ++static_cast<Layer*>(context)->dropped; };
    window.draw_over(layer);
    oa::kingdoms::app::CursorOver over;
    bytes = presented(window, frame, true, &over);
    OA_CHECK(bytes.starts_with(header));
    OA_CHECK(drawn.frame.x == 0.0F && drawn.frame.y == 0.0F);
    OA_CHECK(drawn.frame.w == 80.0F && drawn.frame.h == 60.0F);
    for (int y = -1; y <= 3; ++y)
        for (int x = -1; x <= 5; ++x) {
            const bool inside = x >= 0 && x < 5 && y >= 0 && y < 3;
            OA_CHECK(at(51 + x, 37 + y) == (inside ? colour(x, y) : white));
        }

    // The cursor is as large as the frame's own, first at the frame's pointer.
    Frame cursor(2, 2);
    std::fill_n(cursor.pixels(), cursor.pixel_count(), uint16_t{0x7c00});
    constexpr Colour red{255, 0, 0};
    over.cursor = &cursor;
    over.pointer = {5, 5};
    bytes = presented(window, frame, false, &over);
    OA_CHECK(at(16, 16) == red && at(23, 23) == red);
    OA_CHECK(at(15, 16) == white && at(24, 23) == white);

    // The next frame still places events in the frame, and the cursor follows.
    const auto move = [&] {
        window.present(frame, false, nullptr, &over);
        int count{};
        SDL_Window** windows = SDL_GetWindows(&count);
        OA_CHECK(count == 1);
        SDL_Event moved{};
        moved.type = SDL_EVENT_MOUSE_MOTION;
        moved.motion.windowID = count == 1 ? SDL_GetWindowID(windows[0]) : 0;
        SDL_free(windows);
        moved.motion.x = 53;
        moved.motion.y = 38;
        OA_CHECK(SDL_PushEvent(&moved));
        std::vector<MenuEvent> events;
        OA_CHECK(window.pump(0, events));
        OA_CHECK(!events.empty());
        if (events.empty())
            return;
        const MenuEvent& event = events.back();
        OA_CHECK(event.kind == MenuEvent::Kind::move);
        OA_CHECK(event.window_x == 53 && event.window_y == 38);
        OA_CHECK(event.x == 53 / 4 && event.y == 38 / 4);
    };
    move();
    bytes = presented(window, frame, false, &over);
    OA_CHECK(at(49, 34) == red && at(56, 41) == red && at(16, 16) == white);
    // Without the dialog the frame is alone.
    bytes = presented(window, frame, false);
    OA_CHECK(at(51, 37) == white && at(56, 41) == white);
    // Another layer, or the window's end, has the first drop what it holds.
    OA_CHECK(drawn.dropped == 0);
    window.draw_over({});
    OA_CHECK(drawn.dropped == 1);
    OA_CHECK(SDL_ResetHint("OA_PIXEL_DENSITY"));
}

#endif

} // namespace

int run_input(
    const std::filesystem::path& folder,
    bool headless,
    std::size_t frames,
    const std::filesystem::path& snapshot,
    const std::filesystem::path& input,
    std::string& out,
    std::string& err
) {
    oa::app::GameStartFacts facts;
    facts.folder = folder;
    // The window must use the fixture size even when the player saved another one.
    facts.preferences_file = folder / "preferences.conf";
    const std::vector<std::string> words{
        "--game", "--game-dir", "--skip-intro", "--mute", "--input-events"
    };
    facts.command_words = words;
    facts.headless = headless;
    facts.frame_limit = frames;
    facts.snapshot = snapshot;
    facts.input_events = input;
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous_out = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::start_from_command_line(facts, quiet);
    std::cout.rdbuf(previous_out);
    std::cerr.rdbuf(previous_err);
    out = output.str();
    err = errors.str();
    return status;
}

/// The stand-in's Options button is at 12,1, 3 by 2: its centre.
constexpr std::string_view kOntoOptions = R"({"kind": "pointer_move", "x": 13, "y": 2})";

/// An input file that hovers Options before frame 1, clicks it before frame
/// 2 (the release without a point, where the pointer is), and presses
/// Escape before frame 3.
std::string clicks_and_escape() {
    return std::string(R"({"steps": [{"frame": 1, "events": [)") + std::string(kOntoOptions) +
           R"(]}, {"frame": 2, "events": [{"kind": "button_down", "x": 13, "y": 2}, )"
           R"({"kind": "button_up"}]}, {"frame": 3, "events": [{"kind": "key_down", )"
           R"("scancode": 41, "keycode": 27}]}]})";
}

/// What the stand-in's clicks print after the report: Options clicked, then
/// clicked again by Escape, which the menu's help text gives it.
constexpr std::string_view kClickLines = "Missing screen guis/options.gui\n"
                                         "Missing screen guis/options.gui\n";

// Escape dismisses Settings. The pointer still rests on Options and the
// help caption differs from the one at rest.
void the_input_file_drives_the_menu() {
    const ControlsFolder stand_in;
    std::string out;
    std::string err;
    const std::filesystem::path input = stand_in.path() / "input.json";
    write_bytes(input, clicks_and_escape());
    const std::filesystem::path clicked = stand_in.path() / "clicked.ppm";
    const int status = run_input(stand_in.path(), true, 3, clicked, input, out, err);
    if (status != 0 || !err.empty())
        std::fprintf(stderr, "input %d\n%s%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == 0);
    OA_CHECK(err.empty());
    OA_CHECK(out.ends_with(kPlayHelp + std::string(kClickLines)));

    // At rest, and with the pointer over Options: the help line draws "OO".
    const std::filesystem::path rest = stand_in.path() / "rest.ppm";
    OA_CHECK(run_picture(stand_in.path(), true, 1, rest, out, err) == 0);
    const std::filesystem::path hover_input = stand_in.path() / "hover.json";
    write_bytes(
        hover_input,
        std::string(R"({"steps": [{"frame": 1, "events": [)") + std::string(kOntoOptions) + "]}]}"
    );
    const std::filesystem::path hovered = stand_in.path() / "hovered.ppm";
    OA_CHECK(run_input(stand_in.path(), true, 1, hovered, hover_input, out, err) == 0);
    OA_CHECK(err.empty());
    const std::string at_rest = read_all(rest);
    const std::string over = read_all(hovered);
    OA_CHECK(!at_rest.empty() && at_rest.size() == over.size());
    // The help line is 20,0 10x3, and its glyphs reach one row below it:
    // only rows 0 to 3 change, at columns 20 to 29 (with the help line's own
    // text, "I", gone).
    bool help_changed = false;
    bool elsewhere = false;
    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 30; ++x) {
            const bool same = snapshot_pixel(at_rest, x, y) == snapshot_pixel(over, x, y);
            if (!same && x >= 20 && y < 4)
                help_changed = true;
            else if (!same)
                elsewhere = true;
        }
    // Both letters of "OO" are centred, with a one-pixel gap. Clearing
    // the resting caption alone would also change the help rectangle.
    const std::array<int, 3> blue{0, 0, 255};
    OA_CHECK(snapshot_pixel(over, 22, 1) == blue);
    OA_CHECK(snapshot_pixel(over, 24, 1) != blue);
    OA_CHECK(snapshot_pixel(over, 25, 1) == blue);
    OA_CHECK(help_changed);
    OA_CHECK(!elsewhere);

#ifdef OA_KINGDOMS_TEST_WINDOW
    // The same events pushed into a window on SDL's dummy driver give the
    // same lines and the same picture.
    const std::filesystem::path window_picture = stand_in.path() / "window-clicked.ppm";
    const int windowed = run_input(stand_in.path(), false, 3, window_picture, input, out, err);
    if (windowed != 0 || !err.empty())
        std::fprintf(stderr, "window input %d\n%s%s", windowed, out.c_str(), err.c_str());
    OA_CHECK(windowed == 0);
    OA_CHECK(err.empty());
    OA_CHECK(out.ends_with(kPlayHelp + std::string(kClickLines)));
    OA_CHECK(read_all(window_picture) == read_all(clicked));
    // Options let go over it rests again: the picture is the hovered one.
    OA_CHECK(read_all(clicked) == over);

    // Options held on the last frame shows its pressed state in the window
    // too, which the frame before did not.
    const std::filesystem::path held_input = stand_in.path() / "held.json";
    write_bytes(
        held_input,
        std::string(R"({"steps": [{"frame": 1, "events": [)") + std::string(kOntoOptions) +
            R"(]}, {"frame": 2, "events": [{"kind": "button_down"}]}]})"
    );
    const std::filesystem::path held_headless = stand_in.path() / "held-headless.ppm";
    const std::filesystem::path held_window = stand_in.path() / "held-window.ppm";
    OA_CHECK(run_input(stand_in.path(), true, 2, held_headless, held_input, out, err) == 0);
    OA_CHECK(run_input(stand_in.path(), false, 2, held_window, held_input, out, err) == 0);
    OA_CHECK(err.empty());
    OA_CHECK(read_all(held_headless) != over);
    OA_CHECK(read_all(held_window) == read_all(held_headless));
#endif
}

// A click on Exit can finish the run before the first frame. A right
// button at the same point never activates it.
void exit_before_the_first_frame_is_reported() {
    const ControlsFolder folder;
    namespace stand_in = oa::kingdoms::app::stand_in;
    auto menu = stand_in::picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob");
    const auto exit = stand_in::window("Exit", 1, 1, 0);
    menu.replace(
        menu.find(exit),
        exit.size(),
        stand_in::button_control("Exit", 68, 407, 39, 51, "Knobs.gaf", "Knob")
    );
    write_bytes(folder.path() / "guis" / "mainmenu.gui", menu);
    const auto input = folder.path() / "exit.json";
    const auto run = [&](bool headless, std::string_view button) {
        // Once Exit has been released, the second click of a double
        // click belongs to a menu that has already gone away.
        const std::string click = std::string(R"({"kind":"button_down","button":")") +
                                  std::string(button) + R"("},{"kind":"button_up","button":")" +
                                  std::string(button) + R"("})";
        write_bytes(
            input,
            R"({"menu":"mainmenu","steps":[{"frame":1,"events":[)"
            R"({"kind":"pointer_move","x":80,"y":421},)" +
                click + "," + click + R"(]}]})"
        );
        std::string out;
        std::string err;
        const auto shot =
            folder.path() / (std::string(button) + (headless ? "-headless.ppm" : "-window.ppm"));
        OA_CHECK(run_input(folder.path(), headless, 2, shot, input, out, err) == 0);
        OA_CHECK(err.empty());
        OA_CHECK(out.find("main menu\n") != std::string::npos);
        constexpr std::string_view exit_line = "Exit was clicked: the game ends.\n";
        // Either button presses Exit.
        OA_CHECK(out.find(exit_line) != std::string::npos);
        OA_CHECK(out.find(exit_line) == out.rfind(exit_line));
        if (!headless)
            OA_CHECK(out.ends_with("The run ended after 0 of 2 frames: no snapshot is written.\n"));
        OA_CHECK(std::filesystem::exists(shot) == headless);
    };
    run(true, "left");
    run(true, "right");
#ifdef OA_KINGDOMS_TEST_WINDOW
    run(false, "left");
    run(false, "right");
#endif
}

void pause_uses_its_own_panel() {
    using oa::kingdoms::app::stand_in::picture_menu_text;
    const ControlsFolder folder;
    const auto root = folder.path();
    const auto input = root / "pause.json";
    const auto pause = root / "guis" / "f2menusingleplayer.gui";
    const auto shot = root / "paused.ppm";
    write_bytes(
        input,
        R"({"battle_menu_preview":true,"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]}]})"
    );
    std::string out;
    std::string err;
    const auto refused = [&](std::string_view reason) {
        OA_CHECK(run_input(root, true, 1, {}, input, out, err) == 1);
        OA_CHECK(out.empty());
        OA_CHECK(err == reason);
    };
    refused("The game folder has no f2menusingleplayer menu.\n");
    write_bytes(pause, "not a menu");
    refused("The f2menusingleplayer menu could not be read.\n");
    write_bytes(pause, "  ");
    refused("The f2menusingleplayer menu is empty.\n");
    write_bytes(pause, picture_menu_text(8, 4, 10, 4, 1, "Absent.gaf", "Knob"));
    refused("The picture anims/Absent.gaf is not in this installation.\n");

    // Frame 1 has a red pixel at its origin. The panel keeps the game's
    // coordinates even though the picture's own origin is a column in.
    write_bytes(pause, picture_menu_text(8, 4, 10, 4, 1, "Knobs.gaf", "Knob"));
    OA_CHECK(run_input(root, true, 1, shot, input, out, err) == 0);
    OA_CHECK(err.empty());
    OA_CHECK(out.ends_with("OA screen f2menusingleplayer\n"));
    const auto pixels = read_all(shot);
    const std::array<int, 3> red{255, 0, 0};
    OA_CHECK(snapshot_pixel(pixels, 8, 4) == red);
    OA_CHECK(snapshot_pixel(pixels, 4, 8) != red);

    // With no battle on, F2, Start and Escape open no battle menu, though its panel is there.
    write_bytes(
        input,
        R"({"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]},)"
        R"({"frame":2,"events":[{"kind":"pad_down","button":"start"},{"kind":"pad_up","button":"start"}]},)"
        R"({"frame":3,"events":[{"kind":"key_down","scancode":41,"keycode":27}]}]})"
    );
    OA_CHECK(run_input(root, true, 3, {}, input, out, err) == 0);
    OA_CHECK(out.find("OA screen f2menu") == std::string::npos);

    // A button named like a main-menu choice belongs to the covering
    // desktop. Its activation must not open a movie over the pause menu.
    auto covered = picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob");
    constexpr std::string_view credits = "Credits ";
    covered.replace(covered.find(credits) + credits.size(), 3, "2 8");
    write_bytes(pause, covered);
    write_bytes(
        input,
        R"({"battle_menu_preview":true,"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]},)"
        R"({"frame":2,"events":[{"kind":"pointer_move","x":159,"y":107},{"kind":"button_down"}]}]})"
    );
    OA_CHECK(run_input(root, true, 2, shot, input, out, err) == 0);
    OA_CHECK(out.ends_with("OA screen f2menusingleplayer\n"));
    OA_CHECK(out.find("Credits.bik") == std::string::npos);

    // The question is the installation's own line for this id.
    write_bytes(
        root / "translate" / "messages.tdf",
        "[SURRENDER_BATTLE_TO_WINDOWS]\n"
        "{\n"
        "\tEnglish = Surrender this battle and exit to Windows?;\n"
        "}\n"
    );

    // A broken question must never silently accept an exit. Go through both
    // buttons before the first frame, with a missing or empty message field.
    using oa::kingdoms::app::stand_in::button_control;
    using oa::kingdoms::app::stand_in::window;
    write_bytes(
        pause,
        window("F2Menu", 640, 480, 1) + " " +
            button_control("Exit", 4, 8, 3, 2, "Knobs.gaf", "Knob")
    );
    write_bytes(
        root / "guis" / "singleplayerexitmenu.gui",
        window("ExitMenu", 640, 480, 1) + " " +
            button_control("ExitToWindows", 20, 8, 3, 2, "Knobs.gaf", "Knob")
    );
    write_bytes(input, R"({"battle_menu_preview":true,"steps":[{"frame":1,"events":[
        {"kind":"key_down","scancode":59,"keycode":1073741883},
        {"kind":"pointer_move","x":5,"y":9},
        {"kind":"finger_down","x":5,"y":9},{"kind":"finger_up","x":5,"y":9},
        {"kind":"pointer_move","x":21,"y":9},
        {"kind":"finger_down","x":21,"y":9},{"kind":"finger_up","x":21,"y":9}]}]})");
    using oa::kingdoms::app::stand_in::static_control;
    const auto question = root / "guis" / "yesno.gui";
    auto panel = picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob");
    panel.replace(panel.find("8 MainMenu"), 10, "5 YesNo");
    panel.resize(panel.find(" 8 " + window("Version", 1, 1, 0)));
    panel += " 1 ";
    // A caption on another control cannot serve as the question.
    write_bytes(question, panel + static_control("Other", 0, 0, 20, 8, "tiny.gaf", "No"));
    refused("The exit question has no message field.\n");
    write_bytes(question, panel + window("Message", 10, 10, 0));
    refused("The exit question has no message field.\n");
    write_bytes(question, panel + static_control("Message", 0, 0, 20, 8, "tiny.gaf", "No"));
    OA_CHECK(run_input(root, true, 1, {}, input, out, err) == 0);
    OA_CHECK(err.empty());
    OA_CHECK(out.find("Surrender this battle and exit to the system?") != std::string::npos);

    // The earlier main menu has its own panel too. A missing picture
    // must name the file before any of its controls can be drawn.
    write_bytes(input, R"({"menu":"mainmenu","steps":[]})");
    write_bytes(
        root / "guis" / "mainmenu.gui", picture_menu_text(0, 0, 640, 480, 1, "Title.gaf", "Knob")
    );
    refused("The picture anims/Title.gaf is not in this installation.\n");
}

void an_incomplete_battle_panel_does_not_open() {
    using oa::kingdoms::app::stand_in::picture_menu_text;
    const ControlsFolder folder;
    const auto root = folder.path();
    auto panel = picture_menu_text(0, 0, 640, 480, 1, "Pics.tsf", "AShown");
    constexpr std::string_view computer = "PlayComputer ";
    panel.replace(panel.find(computer) + computer.size(), 3, "2 8");
    write_bytes(root / "guis" / "mainmenu1.gui", panel);
    std::filesystem::create_directories(root / "gamedata");
    write_bytes(root / "gamedata" / "sidedata.tdf", "[SIDE0]{name=ARAMON;}[SIDE1]{name=TAROS;}");
    write_bytes(root / "maps" / "example.ota", "[GlobalHeader]{}");
    write_bytes(root / "maps" / "example.tnt", "terrain");
    const auto battle = root / "guis" / "battlemenusingle.gui";
    write_bytes(battle, picture_menu_text(8, 4, 10, 4, 1, "Knobs.gaf", "Knob"));
    const auto input = root / "panel.json";
    const auto shot = root / "screen.ppm";
    write_bytes(
        input,
        R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":121,"y":298},)"
        R"({"kind":"button_down"},{"kind":"button_up"}]},)"
        R"({"frame":2,"events":[{"kind":"key_down","scancode":41,"keycode":27}]}]})"
    );
    std::string out, err;
    const std::array<int, 3> red{255, 0, 0};
    // Play the Machine opens the complete battle room. This panel holds only
    // one knob, so the room cannot open and the run says so.
    OA_CHECK(run_input(root, true, 1, shot, input, out, err) == 1);
    OA_CHECK(err == "Could not open battlemenusingle.\n");
    OA_CHECK(snapshot_pixel(read_all(shot), 8, 4, 640) != red);
    write_bytes(battle, "not a screen");
    OA_CHECK(run_input(root, true, 1, {}, input, out, err) == 1);
    OA_CHECK(err == "Cannot read guis/battlemenusingle.gui\n");
}

// The movie player stops on reaching its last frame number. A second
// packet therefore lets it present the first 8 by 8 picture.
constexpr char short_film[1080] = {'B', 'I', 'K', 'f', 48, 4, 0,  0, 2, 0, 0,  0, 0, 2,
                                   0,   0,   2,   0,   0,  0, 8,  0, 0, 0, 8,  0, 0, 0,
                                   15,  0,   0,   0,   1,  0, 0,  0, 0, 0, 0,  0, 0, 0,
                                   0,   0,   56,  0,   0,  0, 56, 2, 0, 0, 56, 4, 0, 0};

void credits_return_to_menu() {
    using oa::kingdoms::app::stand_in::picture_menu_text;
    auto panel = picture_menu_text(0, 0, 640, 480, 1, "Pics.tsf", "AShown");
    constexpr std::string_view credits = "Credits ";
    panel.replace(panel.find(credits) + credits.size(), 3, "2 8");
    const PictureFolder folder(panel);
    const auto root = folder.path();
    const auto input = root / "credits.json";
    const auto shot = root / "credits.ppm";
    write_bytes(
        input,
        R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":159,"y":107},)"
        R"({"kind":"button_down"},{"kind":"button_up"}]}]})"
    );
    std::string out, err;
    OA_CHECK(run_input(root, true, 1, shot, input, out, err) == 0);
    OA_CHECK(out.ends_with("Credits could not be displayed.\n"));
    const auto menu = read_all(shot);
    write_bytes(root / "Movies" / "Credits.bik", {short_film, sizeof(short_film)});
    OA_CHECK(run_input(root, true, 1, shot, input, out, err) == 0);
    OA_CHECK(out.ends_with("Movies\\Credits.bik finished. MainMenu1.gui\n"));
    OA_CHECK(read_all(shot) == menu);
}

/// A run without a window takes the story's preferences from their usual
/// file. The campaign's titles stay in the language the run started in.
void story_language() {
    using oa::kingdoms::app::stand_in::picture_menu_text;
    auto panel = picture_menu_text(0, 0, 640, 480, 1, "Pics.tsf", "AShown");
    constexpr std::string_view story = "PlayStory ";
    panel.replace(panel.find(story) + story.size(), 3, "2 8");
    const ControlsFolder folder;
    const auto root = folder.path();
    write_bytes(root / "guis" / "mainmenu1.gui", panel);
    std::filesystem::create_directories(root / "camps");
    std::filesystem::create_directories(root / "translate");
    write_bytes(
        root / "camps" / "first.tdf",
        "[MISSION0]\n{\nmissionname=Chapter;\nmissionfile=one.ota;\n}\n"
    );
    write_bytes(
        root / "translate" / "titles.tdf",
        "[first.tdf]{english=First Book; french=Premier Livre;}"
        "[Chapter]{english=Chapter; french=Chapitre;}"
    );
    for (const auto* name : {"bod.gui", "playerdialogue.gui"})
        write_bytes(
            root / "guis" / name, picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob")
        );
    oa::kingdoms::app::Launch launch;
    launch.folder = root;
    launch.skip_intro = true;
    launch.mute = true;
    launch.headless = true;
    launch.interface_language = "french";
    launch.input_events = root / "story.json";
    launch.frame_limit = 1;
    write_bytes(
        launch.input_events,
        R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":320,"y":300},)"
        R"({"kind":"button_down"},{"kind":"button_up"}]}]})"
    );
    std::string out, err;
    const int status = run_launch(launch, out, err);
    if (status != 0)
        std::fprintf(stderr, "story language:\n%s%s", out.c_str(), err.c_str());
    OA_CHECK(status == 0);
    OA_CHECK(out.find("Premier Livre: 1 chapters\n1. Chapitre (one.ota)\n") != std::string::npos);
}

#ifdef OA_KINGDOMS_TEST_WINDOW
/// Start with a menu list whose first play selects track five. The other
/// selection after draining the first track must play track 250.
void menu_soundtrack() {
    using oa::kingdoms::app::stand_in::picture_menu_text;
    const ControlsFolder folder;
    const auto root = folder.path();
    auto panel = picture_menu_text(0, 0, 640, 480, 1, "Pics.tsf", "AShown");
    for (std::string_view name : {"PlayStory ", "PlayPlayer ", "Credits "})
        panel.replace(panel.find(name) + name.size(), 3, "2 8");
    write_bytes(root / "guis/mainmenu1.gui", panel);
    write_bytes(root / "gamedata/interface.tdf", "[InterfaceMusic]{musictracks=4,7,5,250;}");
    // Four samples at 22,050 Hz fit inside the resampler's initial window.
    // It emits the whole clip at end of input, so the first audio callback
    // that gets samples can also drain the track before the first menu tick.
    constexpr char wave[] = "RIFF\x2c\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0"
                            "\x22\x56\0\0\x44\xac\0\0\2\0\x10\0data\10\0\0\0"
                            "\0\x40\0\x20\0\x10\0\x08";
    write_bytes(root / "Music/track5.wav", {wave, sizeof(wave) - 1});
    write_bytes(
        root / "camps/first.tdf", "[MISSION0]\n{\nmissionname=Chapter;\nmissionfile=one.ota;\n}\n"
    );
    for (const auto* name : {"bod.gui", "playerdialogue.gui"})
        write_bytes(
            root / "guis" / name, picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob")
        );
    oa::kingdoms::app::Launch launch;
    launch.folder = root;
    launch.skip_intro = true;
    launch.input_events = root / "input.json";
    launch.frame_limit = 1;
    MovieAudio output;
    oa::audio::set_sound_output(&output);
    std::string out, err;
    const auto run = [&](bool drain = false) {
        output = {};
        output.drain = drain;
        output.available = true;
        OA_CHECK(run_launch(launch, out, err) == 0);
        OA_CHECK(err.empty());
        OA_CHECK(output.starts == output.stops);
        OA_CHECK(output.active_music == 0);
    };
    for (bool story : {false, true}) {
        const auto film = root / "Movies" / (story ? "intro.bik" : "Credits.bik");
        for (const auto mode : {0, 1, 2}) {
            if (mode == 1)
                write_bytes(film, {short_film, sizeof(short_film)});
            const auto point = story ? R"("x":320,"y":300)" : R"("x":159,"y":107)";
            const auto skip = mode == 2 ? R"(,{"kind":"key_down","scancode":41,"keycode":27})" : "";
            write_bytes(
                launch.input_events,
                std::string(R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move",)") + point +
                    R"(},{"kind":"button_down"},{"kind":"button_up"})" + skip + "]}]}"
            );
            run();
            OA_CHECK(output.music == "play pause resume pause close ");
            // The effects session and the single music file each own one output reference.
            OA_CHECK(output.starts == 2 && output.blocks == 1);
            OA_CHECK(output.volume > 0.50f && output.volume < 0.51f);
            if (story) {
                OA_CHECK(out.find("Requested guis/playerdialogue.gui") != std::string::npos);
                OA_CHECK(
                    out.find(mode ? "intro.bik finished" : "Cannot play") != std::string::npos
                );
            } else {
                OA_CHECK(
                    out.find(mode ? "Credits.bik finished" : "Credits could not") !=
                    std::string::npos
                );
            }
        }
    }
    launch.mute = true;
    write_bytes(launch.input_events, R"({"steps":[]})");
    run();
    OA_CHECK(output.starts == 0 && output.music.empty());
    launch.mute = false;
    const auto profile = root / "prefs";
    quiet.request.profile = &profile;
    oa::platform::preferences::save(profile, {{"MusicOptions\\MusicOn", "0"}});
    run();
    OA_CHECK(output.starts == 1 && output.music.empty() && output.blocks == 0);
    oa::platform::preferences::save(profile, {{"MusicOptions\\MusicVolume", "127"}});
    run();
    OA_CHECK(output.volume == 1.0f && output.music == "play pause close ");
    quiet.reset();
    write_bytes(root / "Music/track250.wav", {wave, sizeof(wave) - 1});
    run(true);
    OA_CHECK(output.music == "play pause close play pause close ");
    OA_CHECK(output.starts == 3 && output.blocks == 2);

    // The first list is 4,5,250,7. Each return prepares 7,250,5,4 without
    // interrupting the current song. The third completed selection must
    // open track four. Track seven is deliberately absent.
    write_bytes(root / "Music/track4.wav", {wave, sizeof(wave) - 1});
    write_bytes(
        root / "guis/selectgame.gui", oa::kingdoms::app::stand_in::window("SelectGame", 640, 480, 0)
    );
    std::filesystem::remove(root / "Movies/intro.bik");
    launch.frame_limit = 3;
    for (bool story : {true, false}) {
        const auto point = story ? R"("x":320,"y":300)" : R"("x":518,"y":300)";
        write_bytes(
            launch.input_events,
            std::string(R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move",)") + point +
                R"(},{"kind":"button_down"},{"kind":"button_up"},)"
                R"({"kind":"key_down","scancode":41,"keycode":27}]}]})"
        );
        run();
        OA_CHECK(output.blocks == 1);
        OA_CHECK(
            out.find(
                story ? "Requested guis/playerdialogue.gui" : "Multiplayer screen selectgame"
            ) != std::string::npos
        );
        if (out.find("OA screen mainmenu1") == std::string::npos)
            std::fprintf(stderr, "soundtrack return:\n%s", out.c_str());
        OA_CHECK(out.find("OA screen mainmenu1") != std::string::npos);
        run(true);
        OA_CHECK(output.blocks == 3);
        OA_CHECK(output.starts == 4);
        launch.mute = true;
        run();
        OA_CHECK(output.starts == 0 && output.music.empty());
        launch.mute = false;
    }
    oa::audio::set_sound_output(nullptr);
}
#endif

void startup_and_hover() {
    using oa::test::blank_movie;
    using oa::kingdoms::app::stand_in::picture_menu_text;
    auto panel = picture_menu_text(0, 0, 640, 480, 1, "Pics.tsf", "AShown");
    constexpr std::string_view story = "PlayStory ";
    panel.replace(panel.find(story) + story.size(), 3, "2 8");
    const ControlsFolder folder;
    const auto root = folder.path();
    write_bytes(root / "guis" / "mainmenu1.gui", panel);
    write_bytes(root / "camps" / "book of darien.tdf", "[Campaign] {}");
    const std::string_view clip(blank_movie, sizeof(blank_movie));
    const std::string_view film(short_film, sizeof(short_film));
    write_bytes(root / "Movies" / "logo.bik", film);
    write_bytes(root / "Movies" / "intro.bik", film);
    write_bytes(root / "Movies" / "Gui" / "girl5.bik", clip);
    const auto script = root / "script.json";
    const auto shot = root / "played.ppm";
    oa::kingdoms::app::Launch launch;
    launch.headless = true;
    launch.folder = root;
    launch.input_events = script;
    launch.snapshot = shot;
    // The book makes this folder look like a campaign install without the
    // expansion. Remember the notice so the scripted menu presses are not taken.
    launch.preferences_file = root / "preferences.conf";
    {
        oa::kingdoms::platform::Options options;
        options.set_text("", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(root));
        oa::platform::preferences::save(*launch.preferences_file, options.preference_entries());
    }
    std::string out, err;
    write_bytes(
        script, R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":10,"y":20}]}]})"
    );
    const auto play = [&](int frames) {
        launch.frame_limit = frames;
        const auto status = run_launch(launch, out, err);
        if (status)
            std::fprintf(stderr, "Frame %d: %s%s", frames, out.c_str(), err.c_str());
        OA_CHECK(status == 0);
        OA_CHECK(err.empty());
        return snapshot_pixel(read_all(shot), 320, 240, 640);
    };
    const auto menu = play(1);
    OA_CHECK(out.ends_with("Movies\\logo.bik finished. MainMenu1.gui\n"));
    // After playback the first menu frame is ready for input.
    std::filesystem::create_directories(root / "camps");
    write_bytes(
        root / "camps" / "first.tdf",
        "[MISSION0]\n{\nmissionname=Chapter;\nmissionfile=one.ota;\n}\n"
    );
    write_bytes(
        root / "guis" / "bod.gui", picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob")
    );
    write_bytes(
        root / "guis" / "playerdialogue.gui",
        picture_menu_text(8, 4, 640, 480, 1, "Knobs.gaf", "Knob")
    );
    const auto adventure = [&](bool logo, bool skip_story) {
        const std::string escape = R"({"kind":"key_down","scancode":41,"keycode":27})";
        const std::string click =
            R"({"kind":"pointer_move","x":320,"y":300},{"kind":"button_down"})";
        write_bytes(
            script,
            R"({"steps":[{"frame":1,"events":[)" + click + (skip_story ? "," + escape : "") +
                R"(]},{"frame":2,"events":[)" + escape + R"(]},{"frame":3,"events":[)" + click +
                "]}]}"
        );
        (void)play(3);
        const std::array<int, 3> red{255, 0, 0};
        OA_CHECK(snapshot_pixel(read_all(shot), 8, 4, 640) == red);
        OA_CHECK((out.find("Movies\\logo.bik finished.") != std::string::npos) == logo);
        const std::string adventure_report =
            "first.tdf: 1 chapters\n1. Chapter (one.ota)\n"
            "Opened guis/bod.gui\nMovies\\intro.bik finished.\n"
            "Requested guis/playerdialogue.gui\nOpened campaign choice.\n"
            "OA screen playerdialogue\nMainMenu\nOA screen mainmenu1\n"
            "first.tdf: 1 chapters\n1. Chapter (one.ota)\n"
            "Opened guis/bod.gui\n"
            "Requested guis/playerdialogue.gui\nOpened campaign choice.\n"
            "OA screen playerdialogue\n";
        if (!out.ends_with(adventure_report))
            std::fprintf(stderr, "adventure report:\n%s", out.c_str());
        OA_CHECK(out.ends_with(adventure_report));
        OA_CHECK(out.find("Movies\\intro.bik") == out.rfind("Movies\\intro.bik"));
    };
    write_bytes(
        root / "guis" / "mainmenu.gui", picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob")
    );
    write_bytes(script, R"({"menu":"mainmenu","steps":[]})");
    (void)play(1);
    OA_CHECK(out.find("Movies\\logo.bik") == std::string::npos);
    adventure(true, false);
    launch.skip_intro = true;
    adventure(false, true);
    launch.skip_intro = false;
    std::filesystem::remove(root / "Movies" / "logo.bik");
    adventure(false, false);
    write_bytes(
        script, R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":10,"y":20}]}]})"
    );
    OA_CHECK(play(1) == menu);
    const std::array<int, 3> green{0, 156, 0};
    launch.skip_intro = true;
    write_bytes(
        script,
        R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":320,"y":300}]},)"
        R"({"frame":3,"events":[{"kind":"pointer_move","x":10,"y":30}]}]})"
    );
    (void)play(2);
    OA_CHECK(out.find("Movies\\") == std::string::npos);
    OA_CHECK(snapshot_pixel(read_all(shot), 3, 3, 640) == green);
    (void)play(3);
    OA_CHECK(snapshot_pixel(read_all(shot), 3, 3, 640) != green);
    // The same button name on a covering desktop must not start the menu figure.
    write_bytes(
        root / "guis" / "f2menusingleplayer.gui",
        picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob")
    );
    write_bytes(
        script,
        R"({"battle_menu_preview":true,"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]},)"
        R"({"frame":2,"events":[{"kind":"pointer_move","x":320,"y":300}]}]})"
    );
    (void)play(3);
    OA_CHECK(out.ends_with("OA screen f2menusingleplayer\n"));
    OA_CHECK(snapshot_pixel(read_all(shot), 3, 3, 640) != green);
    std::filesystem::remove(root / "Movies" / "Gui" / "girl5.bik");

    struct Figure {
        const char* stem;
        int x;
        int y;
    };

    for (const auto& figure :
         {Figure{"girl", 320, 300},
          {"machine", 121, 298},
          {"knight", 518, 300},
          {"snort", 159, 107}}) {
        const auto file = [&](int state) {
            return root / "Movies" / "Gui" /
                   (std::string(figure.stem) + std::to_string(state) + ".bik");
        };
        for (int state : {5, 6, 7})
            write_bytes(file(state), clip);
        write_bytes(
            script,
            R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":)" +
                std::to_string(figure.x) + R"(,"y":)" + std::to_string(figure.y) +
                R"(}]},)"
                R"({"frame":66,"events":[{"kind":"pointer_move","x":10,"y":30}]},)"
                R"({"frame":130,"events":[{"kind":"pointer_move","x":)" +
                std::to_string(figure.x) + R"(,"y":)" + std::to_string(figure.y) + R"(}]}]})"
        );
        for (int frames : {1, 2, 65, 66, 129, 130, 131}) {
            (void)play(frames);
            const bool animated = snapshot_pixel(read_all(shot), 3, 3, 640) == green;
            OA_CHECK(animated == (frames == 2 || frames == 65 || frames == 66 || frames == 131));
        }
        for (int state : {5, 6, 7})
            std::filesystem::remove(file(state));
    }
}

void installation_notices() {
    namespace settings = oa::ui::settings;
    namespace prefs = oa::platform::preferences;
    using oa::kingdoms::app::stand_in::picture_menu_text;
    auto panel = picture_menu_text(0, 0, 640, 480, 1, "Pics.tsf", "AShown");
    // Give the movie button its ready state and eight faces.
    constexpr std::string_view player = "PlayPlayer ";
    panel.replace(panel.find(player) + player.size(), 3, "2 8");
    const PictureFolder folder(panel);
    const auto root = folder.path();
    const auto profile = root / "profile.txt";
    const auto input = root / "notices.json";
    // Moving over the first notice must not replace it with the second.
    write_bytes(
        input,
        R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":40,"y":20}]},)"
        R"({"frame":2,"events":[{"kind":"pad_down","button":"b"}]},)"
        R"({"frame":3,"events":[{"kind":"pad_down","button":"a"}]}]})"
    );
    quiet.request.profile = &profile;
    quiet.request.found_from = "your Steam library";
    std::string out, err;
    OA_CHECK(run_input(root, true, 1, {}, input, out, err) == 0);
    OA_CHECK(out.find("OA screen") == std::string::npos);
    {
        // The notice names the game and where its folder was found, then the
        // folder. A narrow dialog breaks the text into lines, and the folder
        // is on a line of its own, so the lines are joined before the search.
        const SavedVariable noted("OA_NOTE_LIBRARY");
        set_environment("OA_NOTE_LIBRARY", "1");
        OA_CHECK(run_input(root, true, 1, {}, input, out, err) == 0);
        constexpr std::string_view mark = "Dialog line ";
        std::string shown = out;
        for (auto at = shown.find(mark); at != std::string::npos; at = shown.find(mark, at))
            shown.erase(at, mark.size());
        const auto unspaced = [](std::string text) {
            std::erase_if(text, [](char letter) { return letter == ' ' || letter == '\n'; });
            return text;
        };
        const std::string words = "Playing Total Annihilation: Kingdoms from your Steam library:\n";
        OA_CHECK(
            unspaced(shown).find(unspaced(words + oa::platform::path_to_utf8(root))) !=
            std::string::npos
        );
    }
    OA_CHECK(run_input(root, true, 3, {}, input, out, err) == 0);
    OA_CHECK(err.empty());
    OA_CHECK(out.ends_with("OA screen oa_box_iron_plague_missing\nOA screen mainmenu1\n"));
    const auto values = prefs::load(profile);
    const auto saved = values.find(std::string(oa::platform::kingdoms().install_folder_preference));
    OA_CHECK(saved != values.end() && saved->second == oa::platform::path_to_utf8(root));
#ifdef OA_KINGDOMS_TEST_WINDOW
    std::vector<std::filesystem::path> opened;
    const auto opener = oa::app::recorded_folder_opener(opened);
    oa::kingdoms::app::Launch interactive;
    interactive.folder = root;
    interactive.frame_limit = 3;
    interactive.input_events = root / "open.json";
    interactive.opener = &opener;
    write_bytes(
        interactive.input_events,
        R"({"steps":[{"frame":1,"events":[{"kind":"pad_down","button":"right"},)"
        R"({"kind":"pad_down","button":"a"}]},{"frame":2,"events":[{"kind":"pointer_move","x":10,"y":5}]}]})"
    );
    OA_CHECK(run_launch(interactive, out, err) == 0);
    OA_CHECK(opened == std::vector<std::filesystem::path>{root});
#endif
    quiet.request.found_from = {};
    OA_CHECK(run_input(root, true, 2, {}, input, out, err) == 0);
    OA_CHECK(out.find("OA screen") == std::string::npos);
    OA_CHECK(prefs::load(profile) == values);
#ifdef OA_KINGDOMS_TEST_WINDOW
    // A comma is ordinary movie input. Only the platform shortcuts open
    // Settings from the menu, including after a plain comma was released.
    for (const auto modifier : {224, 227}) {
        const auto shortcut = root / "shortcut.json";
        write_bytes(
            shortcut,
            R"({"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":54,"keycode":44},)"
            R"({"kind":"key_up","scancode":54,"keycode":44}]},)"
            R"({"frame":2,"events":[{"kind":"key_down","scancode":)" +
                std::to_string(modifier) + R"(},{"kind":"key_down","scancode":54,"keycode":44}]}]})"
        );
        OA_CHECK(run_input(root, false, 1, {}, shortcut, out, err) == 0);
        OA_CHECK(out.find("OA screen") == std::string::npos);
        OA_CHECK(run_input(root, false, 2, {}, shortcut, out, err) == 0);
        OA_CHECK(out.ends_with("OA screen oa_settings\n"));
    }
    // Use the current dialog geometry to send real clicks to the running
    // window. Inspect the renderer on the next visit to Games.
    oa::kingdoms::app::Runtime planned(quiet);
    planned.screen.width = 640;
    planned.screen.height = 480;
    auto& layout = *planned.oa_screens;
    layout.open_menu("mainmenu1");
    int step{};
    std::ostringstream clicks;
    clicks << R"({"steps":[)";
    const oa::kingdoms::app::OaScreensProbe pointer{
        layout, [&](int x, int y, int notches) {
            if (step)
                clicks << ',';
            clicks << R"({"frame":)" << ++step << R"(,"events":[{"kind":"pointer_move","x":)" << x
                   << R"(,"y":)" << y;
            if (notches)
                clicks << R"(},{"kind":"wheel","dx":0,"dy":)" << notches << "}]}";
            else
                clicks << R"(},{"kind":"button_down"},)"
                       << R"({"kind":"button_up"}]})";
        }
    };
    pointer.click(604, 36);
    OA_CHECK(pointer.press("settings.nav.graphics"));
    OA_CHECK(pointer.press("settings.vertical-sync"));
    OA_CHECK(pointer.press("settings.ok"));
    OA_CHECK(layout.display().sync);
    pointer.click(604, 36);
    OA_CHECK(pointer.press("settings.nav.games"));
    OA_CHECK(pointer.press("settings.games.playing.open"));
    clicks << "]}";
    prefs::save(profile, values);
    int observed = -1;
    const oa::app::FolderOpenerHooks inspect{
        &observed, [](void* state, const std::filesystem::path&) {
            int count{};
            SDL_Window** list = SDL_GetWindows(&count);
            OA_CHECK(
                count == 1 && SDL_GetRenderVSync(SDL_GetRenderer(list[0]), static_cast<int*>(state))
            );
            SDL_free(list);
            return oa::app::FolderOpening{true, {}, {}};
        }
    };
    interactive.opener = &inspect;
    interactive.frame_limit = static_cast<std::size_t>(step);
    write_bytes(interactive.input_events, clicks.str());
    OA_CHECK(run_launch(interactive, out, err) == 0);
    OA_CHECK(observed == 1);
#endif
    auto custom = values;
    custom["open-annihilation.escape-opens-menu"] = "1";
    prefs::save(profile, custom);
    write_bytes(
        root / "guis" / "f2menusingleplayer.gui",
        picture_menu_text(0, 0, 8, 8, 0, "cursors.gaf", "cursornormal")
    );
    write_bytes(
        input,
        R"({"battle_menu_preview":true,"steps":[)"
        R"({"frame":1,"events":[{"kind":"key_down","scancode":43,"keycode":9},)"
        R"({"kind":"key_down","scancode":41,"keycode":27}]},)"
        R"({"frame":2,"events":[{"kind":"key_down","scancode":41,"keycode":27}]}]})"
    );
    OA_CHECK(run_input(root, true, 1, {}, input, out, err) == 0);
    OA_CHECK(out.find("OA screen") == std::string::npos);
    OA_CHECK(run_input(root, true, 2, {}, input, out, err) == 0);
    OA_CHECK(out.ends_with("OA screen f2menusingleplayer\n"));
    quiet.reset();
    write_bytes(
        input,
        R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":510,"y":230},)"
        R"({"kind":"button_down","x":510,"y":230}]}]})"
    );
    OA_CHECK(run_input(root, true, 1, {}, input, out, err) == 0);
    OA_CHECK(out.ends_with("Missing screen guis/selectgame.gui\n"));
}

// A full-size canvas over a tiny picture. Exercise the same switch with and
// without SDL. Closing the Library must leave the menu running.
void the_library_switches_the_game() {
    using oa::kingdoms::app::stand_in::picture_menu_text;
    const ControlsFolder folder;
    const auto root = folder.path();
    const auto input = root / "switch.json";
    const auto panel = picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob");
    write_bytes(root / "guis" / "mainmenu.gui", panel);
    write_bytes(root / "guis" / "f2menusingleplayer.gui", panel);
    write_bytes(
        input,
        R"({"menu":"mainmenu","battle_menu_preview":true,"steps":[)"
        R"({"frame":2,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]},)"
        R"({"frame":3,"events":[{"kind":"finger_down","x":94,"y":212},)"
        R"({"kind":"finger_up","x":94,"y":212}]},)"
        R"({"frame":4,"events":[{"kind":"pad_down","button":"a"},{"kind":"pad_down","button":"b"}]},)"
        R"({"frame":5,"events":[{"kind":"key_down","scancode":41,"keycode":27}]},)"
        R"({"frame":6,"events":[{"kind":"finger_down","x":567,"y":59},)"
        R"({"kind":"finger_up","x":567,"y":59}]},)"
        R"({"frame":7,"events":[{"kind":"pad_down","button":"b"}]},)"
        R"({"frame":8,"events":[{"kind":"key_down","scancode":79,"keycode":1073741903},)"
        R"({"kind":"pad_down","button":"a"}]},)"
        R"({"frame":9,"events":[{"kind":"key_down","scancode":41,"keycode":27}]},)"
        R"({"frame":10,"events":[{"kind":"finger_down","x":544,"y":36},)"
        R"({"kind":"finger_up","x":544,"y":36}]},)"
        R"({"frame":11,"events":[{"kind":"pad_down","button":"b"}]},)"
        R"({"frame":12,"events":[{"kind":"key_down","scancode":44,"keycode":32}]},)"
        R"({"frame":13,"events":[{"kind":"finger_down","x":505,"y":150},)"
        R"({"kind":"finger_up","x":505,"y":150}]},)"
        R"({"frame":14,"events":[{"kind":"finger_down","x":480,"y":288},)"
        R"({"kind":"finger_up","x":480,"y":288}]}]})"
    );
    int& switches = quiet.switches;
    switches = 0;
    quiet.request.both_installed = true;
    quiet.request.playing = oa::platform::GameId::kingdoms;
    std::string out;
    std::string err;
    // The picture occupies three columns at the top. Away from it only
    // the drawn menu marks and modal dialogs can colour the black frame.
    const auto lit = [&](std::size_t frames, int x, int y) {
        const auto shot = root / "screen.ppm";
        OA_CHECK(run_input(root, true, frames, shot, input, out, err) == 0);
        const auto bytes = read_all(shot);
        constexpr std::string_view header = "P6\n640 480\n255\n";
        OA_CHECK(bytes.starts_with(header));
        const auto pixel = header.size() + static_cast<std::size_t>(y * 640 + x) * 3;
        return bytes.size() >= pixel + 3 && bytes.compare(pixel, 3, std::string(3, '\0')) != 0;
    };
    // On a narrow menu the right mark falls outside the picture. A
    // write beyond its right edge would wrap onto the following row.
    const auto main_menu = root / "guis" / "mainmenu.gui";
    write_bytes(main_menu, picture_menu_text(0, 0, 320, 480, 1, "Knobs.gaf", "Knob"));
    const auto narrow = root / "narrow.ppm";
    OA_CHECK(run_input(root, true, 1, narrow, input, out, err) == 0);
    constexpr std::string_view narrow_header = "P6\n320 480\n255\n";
    const auto bytes = read_all(narrow);
    OA_CHECK(bytes.starts_with(narrow_header));
    const auto wrapped = narrow_header.size() + (37 * 320 + 284) * 3;
    OA_CHECK(bytes.size() >= wrapped + 3 && bytes.compare(wrapped, 3, std::string(3, '\0')) == 0);
    write_bytes(main_menu, panel);
    OA_CHECK(!lit(1, 36, 444));
    OA_CHECK(lit(1, 544, 36));
    OA_CHECK(lit(1, 604, 36));
    OA_CHECK(!lit(1, 612, 400));
    OA_CHECK(!lit(1, 94, 212));
    OA_CHECK(lit(2, 94, 212));
    OA_CHECK(!lit(2, 414, 226));
    OA_CHECK(lit(3, 123, 174));
    OA_CHECK(lit(6, 123, 174));
    OA_CHECK(switches == 0);
    const auto run = [&](bool headless) {
        switches = 0;
        const int result = run_input(root, headless, 14, {}, input, out, err);
        if (result != 0 || switches != 1)
            std::fprintf(stderr, "switch %d\n%s%s", result, out.c_str(), err.c_str());
        OA_CHECK(result == 0);
        OA_CHECK(err.empty());
        OA_CHECK(switches == 1);
        OA_CHECK(out.find("Background: anims/Knobs.gaf, 640x480") != std::string::npos);
        OA_CHECK(out.ends_with(
            "OA screen f2menusingleplayer\n"
            "OA screen oa_settings\n"
            "OA screen f2menusingleplayer\n"
            "OA screen mainmenu\n"
            "OA screen oa_library\n"
            "OA screen mainmenu\n"
            "OA screen oa_settings\n"
            "OA screen mainmenu\n"
            "OA screen oa_library\n"
            "OA screen mainmenu\n"
            "OA screen oa_library\n"
            "OA screen oa_game-switch\n"
        ));
    };
    run(true);
#ifdef OA_KINGDOMS_TEST_WINDOW
    run(false);
#endif
    quiet.reset();
}

// An input file the start cannot follow ends it with the reason.
void an_input_file_it_cannot_follow_is_named() {
    const ControlsFolder stand_in;
    std::string out;
    std::string err;
    const std::filesystem::path missing = stand_in.path() / "missing.json";
    const int absent = run_input(stand_in.path(), true, 1, {}, missing, out, err);
    expect_refused(
        absent,
        out,
        err,
        "The input file " + oa::platform::path_to_utf8(missing) + " could not be read."
    );

    const std::filesystem::path broken = stand_in.path() / "broken.json";
    write_bytes(broken, R"({"steps": [{"frame": 0, "events": []}]})");
    const int early = run_input(stand_in.path(), true, 1, {}, broken, out, err);
    expect_refused(
        early, out, err, "Step 1 of the input file needs a frame from 1, after the step before it."
    );

    // Headless, a key needs its key code and a point the game's space; the
    // report is out by then, so standard output holds it.
    const std::filesystem::path keyless = stand_in.path() / "keyless.json";
    write_bytes(
        keyless, R"({"steps": [{"frame": 2, "events": [{"kind": "key_down", "scancode": 41}]}]})"
    );
    OA_CHECK(run_input(stand_in.path(), true, 2, {}, keyless, out, err) == 1);
    OA_CHECK(err == "A key of a run without a window needs its keycode.\n");
    const std::filesystem::path windowed = stand_in.path() / "windowed.json";
    write_bytes(
        windowed,
        R"({"steps": [{"frame": 1, "events": [{"kind": "pointer_move", "x": 1, "y": 1, )"
        R"("space": "window"}]}]})"
    );
    OA_CHECK(run_input(stand_in.path(), true, 1, {}, windowed, out, err) == 1);
    OA_CHECK(err == "A run without a window takes points in the game's space only.\n");

    // No cursor picture: the start ends with its name.
    const PictureFolder no_cursor("", "", true, false);
    const int cursorless = run_picture(no_cursor.path(), true, std::nullopt, {}, out, err);
    expect_refused(
        cursorless, out, err, "The picture anims/cursors.gaf is not in this installation."
    );
}

// The cursor is drawn with its origin at the pointer, column then row: a
// one-pixel red cursor rests at 0,0, and a pointer moved to 7,2 marks that
// pixel and leaves 2,7 and 0,0 as the picture has them.
void the_cursor_is_drawn_at_the_pointer() {
    using oa::kingdoms::app::stand_in::GafFrame;
    const PictureFolder stand_in;
    const auto cursors =
        oa::kingdoms::app::stand_in::gaf_file("cursornormal", {GafFrame{1, 1, 0, 0, 4, {5}}});
    write_bytes(
        stand_in.path() / "anims" / "cursors.gaf",
        std::string_view(reinterpret_cast<const char*>(cursors.data()), cursors.size())
    );
    const auto colours =
        oa::kingdoms::app::stand_in::palette_picture({{4, 0, 248, 0}, {5, 248, 0, 0}});
    write_bytes(
        stand_in.path() / "anims" / "cursors.pcx",
        std::string_view(reinterpret_cast<const char*>(colours.data()), colours.size())
    );
    std::string out;
    std::string err;
    const std::filesystem::path rest = stand_in.path() / "rest.ppm";
    OA_CHECK(run_picture(stand_in.path(), true, 1, rest, out, err) == 0);
    const std::filesystem::path input = stand_in.path() / "pointer.json";
    write_bytes(
        input, R"({"steps": [{"frame": 1, "events": [{"kind": "pointer_move", "x": 7, "y": 2}]}]})"
    );
    const std::filesystem::path pointed = stand_in.path() / "pointed.ppm";
    OA_CHECK(run_input(stand_in.path(), true, 1, pointed, input, out, err) == 0);
    OA_CHECK(err.empty());
    const std::string at_rest = read_all(rest);
    const std::string moved = read_all(pointed);
    const std::array<int, 3> red{255, 0, 0};
    OA_CHECK(snapshot_pixel(at_rest, 0, 0) == red);
    OA_CHECK(snapshot_pixel(at_rest, 7, 2) != red);
    OA_CHECK(snapshot_pixel(moved, 7, 2) == red);
    OA_CHECK(snapshot_pixel(moved, 2, 7) == snapshot_pixel(at_rest, 2, 7));
    OA_CHECK(snapshot_pixel(moved, 0, 0) != red);
    write_bytes(
        input,
        R"({"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":7,"y":2}]},)"
        R"({"frame":2,"events":[{"kind":"pointer_move","x":8,"y":2}]}]})"
    );
    OA_CHECK(run_input(stand_in.path(), true, 2, pointed, input, out, err) == 0);
    OA_CHECK(snapshot_pixel(read_all(pointed), 8, 2) == red);
    OA_CHECK(snapshot_pixel(read_all(pointed), 7, 2) != red);
}

// A full install beside the demo keeps its own menu. A demo alone ignores
// expansion archives and uses its own key.
void edition_selection() {
    const ControlsFolder menu;
    const auto path = menu.path();
    const auto bytes = oa::kingdoms::app::stand_in::archive();
    menu.write_file("demo.hpi", bytes);
    std::string out, err;
    OA_CHECK(run_picture(path, true, 1, path / "full.ppm", out, err) == 0);
    OA_CHECK(out.starts_with("Total Annihilation: Kingdoms\nArchives mounted: 0\nmain menu\n"));
    OA_CHECK(
        out.find("text \"v4.0BB  Open Annihilation v" OA_ENGINE_VERSION "\"") != std::string::npos
    );
    std::filesystem::remove(path / "data.hpi");
    menu.write_file("extra.hpi", bytes);
    menu.write_file("extra.ufo", bytes);
    write_bytes(path / "Kingdoms.key", "broken");
    OA_CHECK(run_picture(path, true, 1, path / "demo.ppm", out, err) == 0);
    OA_CHECK(
        out.starts_with("Total Annihilation: Kingdoms demo\nArchives mounted: 1\nmain menu\n")
    );
    OA_CHECK(out.find("text \"v2.0 Demo\"") != std::string::npos);
    OA_CHECK(
        out.find("The full game adds more maps, missions, units and multiplayer.") !=
        std::string::npos
    );
    OA_CHECK(read_all(path / "demo.ppm") != read_all(path / "full.ppm"));
    write_bytes(
        path / "Movies" / "logo.bik",
        std::string_view(oa::test::blank_movie, sizeof(oa::test::blank_movie))
    );
    oa::kingdoms::app::Launch launch;
    launch.folder = path;
    launch.headless = true;
    launch.frame_limit = 1;
    OA_CHECK(run_launch(launch, out, err) == 0);
    OA_CHECK(out.find("Movies\\") == std::string::npos);
    OA_CHECK(out.find("The intro is not played.") != std::string::npos);
    write_bytes(path / "demo.key", "broken");
    const int invalid = run_picture(path, true, 1, path / "invalid.ppm", out, err);
    expect_refused(invalid, out, err, "This folder does not hold a Kingdoms installation.");
}

/// A menu with its own artwork can still lack the pictures for a dialog.
void missing_options_artwork() {
    ControlsFolder stand_in;
    oa::AssetStore assets(oa::test::require_kingdoms_game_directory("Options artwork"));
    (void)assets.discover(oa::kingdoms_discovery_plan());
    for (auto name : {"guis/Options.gui", "guis/InterfaceOptions.gui"}) {
        const auto file = assets.read(name);
        write_bytes(stand_in.path() / name, std::string(file.bytes.begin(), file.bytes.end()));
    }
    std::string out, err;
    const auto input = stand_in.path() / "input.json";
    write_bytes(input, clicks_and_escape());
    OA_CHECK(run_input(stand_in.path(), true, 3, {}, input, out, err) == 1);
    OA_CHECK(err.find("is not in this installation.") != std::string::npos);
}

#ifdef OA_KINGDOMS_TEST_WINDOW
/// Closes a live battle through SDL, declines, then accepts or ends the session.
void close_in_battle(int width, int height, bool shutdown) {
    namespace app = oa::kingdoms::app;
    namespace prefs = oa::platform::preferences;
    using Kind = app::MenuEvent::Kind;
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (shutdown && corpus.empty())
        return;
    const TemporaryDirectory scratch("oa-kingdoms-close");
    const auto profile = scratch.path() / "preferences.conf";
    const auto folder = oa::test::require_kingdoms_game_directory("closing a battle");
    prefs::save(
        profile,
        {{"IronPlagueNoticeFolder", oa::platform::path_to_utf8(folder)},
         {"open-annihilation.access.always-show-focus", "1"}}
    );
    quiet.request.playing = oa::platform::GameId::kingdoms;
    quiet.request.profile = &profile;
    quiet.viewport = {width, height};
    app::Runtime run(quiet);
    run.folder = folder;
    run.skip_intro = true;
    run.cinema.muted = true;
    run.frame_limit = 100;
    run.seed = 7;
    run.preferences_file = profile;
    if (shutdown) {
        run.play_demo = scratch.path() / "host.tkd";
        oa::test::capture::write_recording(
            corpus / "captures" / "2026-12-12-two-client-tcp" / "host.pcap", run.play_demo
        );
    }
    auto game = run.game_hooks();
    if (!game.create(&run)) {
        OA_CHECK(false);
        quiet.reset();
        return;
    }
    const app::OaScreensProbe probe{*run.oa_screens};
    oa::ui::frontend_renderer::Surface presented;
    OA_CHECK(run.window->start_copying(&presented));
    const auto frame = [&] {
        OA_CHECK(game.receive_input(&run));
        OA_CHECK(game.step(&run));
        game.produce_frame(&run);
    };
    frame();
    OA_CHECK(run.window->size().width == width && run.window->size().height == height);
    const auto ring = [&] {
        std::vector<oa::app::AutomationControl> controls;
        run.oa_screens->list_controls(controls);
        OA_CHECK(probe.layer().family_ring_shown());
        // The bronze edge outside the button, in the Kingdoms theme. The
        // copied picture leaves out the black bars on either side of a menu.
        const auto focused = [](const auto& item) {
            return item.enabled && item.focused && item.focus_shown;
        };
        OA_CHECK(std::ranges::count_if(controls, focused) == 1);
        const auto button = std::ranges::find_if(controls, focused);
        if (button == controls.end())
            return;
        const int left = button->window_x - (width - static_cast<int>(presented.width)) / 2;
        const int top = button->window_y - (height - static_cast<int>(presented.height)) / 2;
        const int right = left + button->window_width;
        const int bottom = top + button->window_height;
        int bronze = 0;
        for (int y = std::max(0, top - 12);
             y < bottom + 12 && y < static_cast<int>(presented.height);
             ++y) {
            for (int x = std::max(0, left - 12);
                 x < right + 12 && x < static_cast<int>(presented.width);
                 ++x) {
                if (x >= left && x < right && y >= top && y < bottom)
                    continue;
                const auto i =
                    (static_cast<std::size_t>(y) * presented.width + static_cast<std::size_t>(x)) *
                    3;
                if (presented.rgb[i] == 0x5c && presented.rgb[i + 1] == 0x37 &&
                    presented.rgb[i + 2] == 0x13)
                    ++bronze;
            }
        }
        OA_CHECK(bronze > 40);
    };
    if (shutdown) {
        OA_CHECK(run.showing_battle && run.watch);
        push(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
        frame();
        OA_CHECK(probe.shows("Playback will stop") && probe.shows("recording"));
        push(SDL_EVENT_QUIT);
        OA_CHECK(!game.receive_input(&run));
        run.window->stop_copying(&presented);
        game.shutdown(&run);
        quiet.reset();
        return;
    }
    ring();
    OA_CHECK(!probe.key(app::menu_keys::escape));
    OA_CHECK(!probe.key(app::menu_keys::escape));
    for (const auto at : {oa::ui::kit::Point{121, 298}, oa::ui::kit::Point{563, 432}}) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            run.cinema.input.push_back({kind, at.x, at.y});
        frame();
    }
    frame();
    run.window->stop_copying(&presented);
    const auto* battle = run.battle.get();
    OA_CHECK(run.showing_battle && battle);
    push(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
    frame();
    OA_CHECK(probe.shows("skirmish") && probe.shows("unsaved"));
    push(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
    frame();
    run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::escape});
    frame();
    OA_CHECK(!run.oa_screens->modal() && run.battle.get() == battle);
    // Keep the live battle and vary the owner's context for each warning.
    const auto decline = [&](const char* loss) {
        push(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
        OA_CHECK(game.receive_input(&run));
        OA_CHECK(probe.shows(loss));
        run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::escape});
        OA_CHECK(game.receive_input(&run));
        OA_CHECK(!run.oa_screens->modal() && run.battle.get() == battle);
    };
    // As opening the story does, which makes the game that the campaign plays.
    run.game = std::make_unique<oa::kingdoms::KingdomsGame>();
    run.story = std::make_unique<app::Campaign>(*run.store, *run.game);
    decline("mission");
    run.story.reset();
    run.game.reset();
    run.in_room = true;
    decline("network battle");
    run.in_room = false;
    OA_CHECK(run.window->start_copying(&presented));
    run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::f1});
    frame();
    OA_CHECK(battle && app::battle_menu_open(*battle));
    OA_CHECK(run.oa_screens->marks.menu().focus == -1);
    for (const auto key : {app::menu_keys::up, app::menu_keys::down, app::menu_keys::tab}) {
        OA_CHECK(probe.key(app::menu_keys::right));
        OA_CHECK(!probe.key(key));
    }
    run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::right});
    frame();
    ring();
    run.window->stop_copying(&presented);
    push(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
    frame();
    OA_CHECK(probe.control("close-battle.cancel") && probe.control("close-battle.quit"));
    run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::right});
    run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::enter});
    OA_CHECK(!game.receive_input(&run));
    game.shutdown(&run);
    quiet.reset();
}

/// Plays the installed game in a window and changes Settings from the main
/// menu, from a panel and from a battle. Each change shows at once
/// and the profile keeps what another writer put there.
void settings_reach_the_running_game() {
    namespace app = oa::kingdoms::app;
    namespace settings = oa::ui::settings;
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    using Kind = app::MenuEvent::Kind;
    const auto folder = oa::test::require_kingdoms_game_directory("Settings in the game");
    const TemporaryDirectory scratch("oa-kingdoms-live-settings");
    const auto profile = scratch.path() / "preferences.conf";
    const std::string frame_key(engine::key::window_frame);
    const std::string language_key(engine::key::language);
    const std::string other_game("Total Annihilation|fxvol");
    prefs::save(
        profile,
        {{"IronPlagueNoticeFolder", oa::platform::path_to_utf8(folder)},
         {frame_key, "hidden-in-play"},
         {language_key, "en"},
         {other_game, "27"}}
    );
    quiet.request.playing = oa::platform::GameId::kingdoms;
    quiet.request.profile = &profile;
    auto stored = settings::read_profile_settings(
        prefs::load(profile), {.units_per_player = app::unit_limits}
    );
    quiet.settings = &stored;

    app::Runtime run(quiet);
    run.folder = folder;
    run.skip_intro = true;
    run.frame_limit = 1000;
    run.seed = 7;
    run.preferences_file = profile;
    auto game = run.game_hooks();
    if (!game.create(&run)) {
        OA_CHECK(false);
        return;
    }
    const auto window = [] {
        int count{};
        SDL_Window** list = SDL_GetWindows(&count);
        SDL_Window* shown = count == 1 ? list[0] : nullptr;
        SDL_free(list);
        return shown;
    };
    OA_CHECK(window() && (SDL_GetWindowFlags(window()) & SDL_WINDOW_BORDERLESS) == 0);
    const auto send = [&](std::initializer_list<app::MenuEvent> events) {
        // The menu reads one place and an open dialog the other.
        for (app::MenuEvent event : events) {
            event.window_x = event.x;
            event.window_y = event.y;
            run.cinema.input.push_back(event);
        }
        OA_CHECK(game.receive_input(&run));
    };
    const auto show = [&] {
        OA_CHECK(game.step(&run));
        game.produce_frame(&run);
    };
    const auto click = [&](int32_t x, int32_t y) {
        send({{Kind::move, x, y}, {Kind::press, x, y}, {Kind::release, x, y}});
    };
    const auto key = [&](int32_t code) {
        send({{Kind::key, 0, 0, code}, {Kind::key_up, 0, 0, code}});
        show();
    };
    const app::OaScreensProbe pointer{*run.oa_screens};
    const auto said = [&](const char* line) {
        return std::ranges::find(run.pending, line) != run.pending.end();
    };
    // OK goes through the game's own input, which applies what it accepts.
    const auto choose_language = [&](const char* tag) {
        OA_CHECK(run.oa_screens->modal());
        OA_CHECK(pointer.press("settings.nav.language"));
        OA_CHECK(pointer.choose("settings.language", tag));
        const auto ok = pointer.control("settings.ok");
        const auto rect = ok.value_or(oa::ui::kit::Control{}).rect;
        const auto at = pointer.shown_at({rect.x + rect.width / 2, rect.y + rect.height / 2});
        click(at.x, at.y);
        OA_CHECK(!run.oa_screens->modal());
    };
    show();

    // A finger and a pad are remembered once they were used, so Settings
    // lists their pages.
    app::MenuEvent finger{Kind::move, 5, 5};
    finger.finger = true;
    send({finger});
    OA_CHECK(run.oa_screens->open_settings());
    OA_CHECK(pointer.control("settings.nav.touch") && !pointer.control("settings.nav.controller"));
    key(app::menu_keys::escape);
    send({{Kind::pad, 0, 0, static_cast<int32_t>(oa::app::automation::PadButton::right)}});
    click(604, 36);
    show();
    OA_CHECK(pointer.press("settings.nav.touch"));
    OA_CHECK(pointer.press("settings.touch-left-handed"));
    OA_CHECK(pointer.press("settings.nav.controller"));
    OA_CHECK(pointer.press("settings.pad-left-handed"));
    OA_CHECK(pointer.press("settings.nav.graphics"));
    OA_CHECK(pointer.press("settings.vertical-sync"));
    // The pad and touch rows wait for OK. The page still shows the pad row.
    OA_CHECK(!run.touch_left && !run.pad_left);
    // The trackpad's side waits for OK, as the battle's side does.
    OA_CHECK(!run.pad_settings.left_handed);
    choose_language("fr");
    OA_CHECK(said("Interface language french"));
    OA_CHECK(run.touch_left && run.pad_left);
    OA_CHECK(run.pad_settings.left_handed);
    show();
    int sync{};
    OA_CHECK(SDL_GetRenderVSync(SDL_GetRenderer(window()), &sync) && sync == 1);
    send({{Kind::move, 121, 298}});
    show();
    OA_CHECK(run.menu->help_text() == "Escarmouche");
    OA_CHECK(run.reported_help == "Escarmouche");

    // Behind Settings a setup or a network room keeps its own panel, where
    // the main menu above was built again.
    const auto panel = run.menu;
    for (auto [open, tag] : {std::pair{&run.in_setup, "es"}, {&run.in_multiplayer, "de"}}) {
        *open = true;
        OA_CHECK(run.oa_screens->open_settings());
        choose_language(tag);
        OA_CHECK(run.menu == panel);
        *open = false;
    }
    OA_CHECK(said("Interface language spanish") && said("Interface language german"));
    OA_CHECK(app::window_display(run).framed);
    show();
    click(121, 298);
    show();
    OA_CHECK(run.in_setup);

    // The battle hides the frame, and its menu and Settings show it again.
    click(563, 432);
    show();
    show();
    OA_CHECK(run.showing_battle && run.battle);
    OA_CHECK(!app::window_display(run).framed);
    // The king stands where the battle starts.
    click(256, 170);
    show();
    // The king's action can change on the first tick. Keep the battle
    // paused when the menu closes so only the language changes between pictures.
    if (run.battle)
        key(app::installed_key_for_command(*run.battle, "TogglePause"));
    key(app::menu_keys::f1);
    OA_CHECK(run.battle && app::battle_menu_open(*run.battle));
    OA_CHECK(app::window_display(run).framed);
    const auto words = [&](const char* tag) {
        click(76, 278);
        choose_language(tag);
        // The help line names the button under the pointer.
        send({{Kind::move, 88, 204}});
        show();
        const auto* pixels = run.frame->pixels();
        return std::vector<uint16_t>(pixels, pixels + run.frame->pixel_count());
    };
    const auto french = words("fr");
    const auto german = words("de");
    OA_CHECK(german != french);
    OA_CHECK(words("en") != german);
    OA_CHECK(words("de") == german);
    // The panel says what the king is doing, in the battle's own words.
    const auto status = [&] {
        key(app::menu_keys::escape);
        send({{Kind::move, 256, 170}});
        show();
        const auto* match = run.battle ? app::battle_game(*run.battle) : nullptr;
        OA_CHECK(match && (match->pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0);
        std::vector<uint16_t> line;
        for (int32_t y = 440; y < 455; ++y) {
            const auto* row = run.frame->pixels() + y * run.screen.width + 240;
            line.insert(line.end(), row, row + 160);
        }
        key(app::menu_keys::f1);
        return line;
    };
    const auto ready = status();
    OA_CHECK(status() == ready);
    const auto behind = run.menu;
    (void)words("fr");
    OA_CHECK(run.menu == behind);
    OA_CHECK(status() != ready);
    (void)words("de");
    OA_CHECK(status() == ready);
    key(app::menu_keys::escape);
    OA_CHECK(run.showing_battle && !app::window_display(run).framed);
    key(app::menu_keys::f1);
    click(256, 204);
    show();
    click(256, 200);
    show();
    OA_CHECK(!run.showing_battle && !run.in_setup);

    // The game's own Options page saves this game's options alone.
    auto values = prefs::load(profile);
    OA_CHECK(values.at(language_key) == "de");
    values[language_key] = "it";
    values[other_game] = "12";
    prefs::save(profile, values);
    click(553, 434);
    OA_CHECK(run.options_dialog != nullptr);
    click(500, 368);
    OA_CHECK(run.options_dialog == nullptr);
    values = prefs::load(profile);
    OA_CHECK(values.at(language_key) == "it");
    OA_CHECK(values.at(other_game) == "12");
    oa::kingdoms::platform::Options saved;
    saved.restore(values);
    OA_CHECK(saved.text("InterfaceOptions", "Language").value_or("") == "german");

    // A notice the player closed is remembered beside the shared settings.
    const std::string told("IronPlagueNoticeFolder");
    values.erase(told);
    prefs::save(profile, values);
    run.oa_screens->notice("oa_box_iron_plague_missing", "Missing", "Creon is unavailable.");
    key(app::menu_keys::escape);
    OA_CHECK(run.oa_screens->modal() && !prefs::load(profile).contains(told));
    key(app::menu_keys::enter);
    values = prefs::load(profile);
    OA_CHECK(values.contains(told) && values.at(told) == oa::platform::path_to_utf8(folder));
    OA_CHECK(values.at(language_key) == "it");

    // Files without an Options page have none after a change of language either.
    run.options_installed = false;
    OA_CHECK(run.oa_screens->open_settings());
    choose_language("es");
    (void)run.menu->handle({Kind::press, 553, 434});
    (void)run.menu->handle({Kind::release, 553, 434});
    OA_CHECK(!run.menu->take_options());
    game.shutdown(&run);
    quiet.reset();
}

/// The first picture the window is given is the welcome's: the menu under it
/// does not show for a moment before.
void the_welcome_is_the_first_picture() {
    namespace app = oa::kingdoms::app;
    const TemporaryDirectory scratch("oa-kingdoms-first-picture");
    app::Launch launch;
    launch.first_run = true;
    app::Runtime run(quiet);
    run.folder = oa::test::require_kingdoms_game_directory("The welcome's first picture");
    run.skip_intro = true;
    run.frame_limit = 1000;
    run.preferences_file = scratch.path() / "preferences.conf";
    run.launch = &launch;
    run.tour.facts = app::runtime_calls::tour_facts(launch);
    auto game = run.game_hooks();
    if (!game.create(&run)) {
        OA_CHECK(false);
        return;
    }
    oa::ui::frontend_renderer::Surface presented;
    OA_CHECK(run.window->start_copying(&presented));
    for (int frame = 0; frame < 10 && presented.rgb.empty(); ++frame) {
        OA_CHECK(game.receive_input(&run));
        OA_CHECK(game.step(&run));
        game.produce_frame(&run);
    }
    run.window->stop_copying(&presented);
    OA_CHECK(!presented.rgb.empty());
    OA_CHECK(run.oa_screens->tour_step() == oa::ui::first_run::Step::language);
    game.shutdown(&run);
}

/// The options stay as chosen, and the game goes on, when their file cannot be written.
void options_that_cannot_be_saved() {
    const TemporaryDirectory scratch("oa-kingdoms-options-refused");
    // A file stands where the options' folder would be made.
    const auto taken = scratch.path() / "taken";
    std::ofstream(taken) << "a file\n";
    oa::kingdoms::app::Runtime run(quiet);
    run.preferences_file = taken / "preferences.conf";
    run.options.set_text("GameOptions", "FavoriteUser", "Walk");
    std::ostringstream told;
    auto* const before = std::cerr.rdbuf(told.rdbuf());
    std::string thrown;
    try {
        oa::kingdoms::app::runtime_calls::save_game_options(run);
    } catch (const std::exception& failure) {
        thrown = failure.what();
    }
    std::cerr.rdbuf(before);
    OA_CHECK(thrown.empty());
    OA_CHECK(told.str().find("the options were not saved: ") != std::string::npos);
    OA_CHECK(run.options.text("GameOptions", "FavoriteUser") == "Walk");
}

/// The window ends SDL for the next part of the program even while it stays on
/// the screen, but leaves alone what someone else still uses.
void a_kept_window_leaves_sdl_fresh() {
    constexpr const char* hint = SDL_HINT_MOUSE_DOUBLE_CLICK_TIME;
    const auto close_kept = [] {
        oa::kingdoms::app::Window window;
        window.open("kept", 64, 48);
        OA_CHECK(SDL_SetHint(hint, "321"));
        oa::app::keep_window({});
        window.close();
        OA_CHECK(oa::app::window_parked());
        OA_CHECK(SDL_WasInit(SDL_INIT_VIDEO) == SDL_INIT_VIDEO);
    };
    close_kept();
    OA_CHECK(SDL_GetHint(hint) == nullptr);
    OA_CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) == 0);
    oa::app::drop_parked_window();
    OA_CHECK(SDL_WasInit(0) == 0);

    OA_CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
    close_kept();
    OA_CHECK(SDL_GetHint(hint) != nullptr);
    OA_CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) == SDL_INIT_GAMEPAD);
    oa::app::drop_parked_window();
    SDL_Quit();
}
#endif

/// Requires `line` in the launch's standard output.
void require_line(int status, const std::string& out, const std::string& err, const char* line) {
    if (status != 0 || out.find(line) == std::string::npos)
        std::fprintf(stderr, "status %d\nstdout:\n%sstderr:\n%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == 0);
    OA_CHECK(out.find(line) != std::string::npos);
}

/// The text after "sim hash " on the profile report.
std::string sim_hash_of(const std::string& out) {
    const std::string marker = "sim hash ";
    const auto at = out.find(marker);
    if (at == std::string::npos)
        return {};
    const auto start = at + marker.size();
    const auto end = out.find_first_of(" ;\n", start);
    return out.substr(start, end == std::string::npos ? std::string::npos : end - start);
}

/// Kingdoms ground, thirteen little-endian words, then the grids.
/// Width 1282 is past the side the game ships. Height 32 keeps the 640x480
/// play area inside the map (each cell is 16 pixels).
std::string wide_ground() {
    constexpr uint32_t width = 1282;
    constexpr uint32_t height = 32;
    constexpr uint32_t cells = width * height;
    constexpr uint32_t tiles = (width / 2U) * (height / 2U);
    constexpr uint32_t header = 13U * 4U;
    const uint32_t heights_at = header;
    const uint32_t features_at = heights_at + cells;
    const uint32_t names_at = features_at + cells * 2U;
    const uint32_t textures_at = names_at;
    const uint32_t columns_at = textures_at + tiles * 4U;
    const uint32_t rows_at = columns_at + tiles;
    std::string bytes(static_cast<std::size_t>(rows_at + tiles), '\0');
    const auto put = [&](uint32_t at, uint32_t value) {
        bytes[at] = static_cast<char>(value);
        bytes[at + 1U] = static_cast<char>(value >> 8U);
        bytes[at + 2U] = static_cast<char>(value >> 16U);
        bytes[at + 3U] = static_cast<char>(value >> 24U);
    };
    put(0, 0x00004000U);
    put(4, width);
    put(8, height);
    put(16, heights_at);
    put(20, features_at);
    put(24, names_at);
    put(32, textures_at);
    put(36, columns_at);
    put(40, rows_at);
    for (uint32_t index = 0; index < cells; ++index) {
        bytes[features_at + index * 2U] = static_cast<char>(0xff);
        bytes[features_at + index * 2U + 1U] = static_cast<char>(0xff);
    }
    return bytes;
}

/// A raised profile lets a map past 1280 through the in-match ground load.
/// The shipped side stops that load with the oversized sentence.
void wide_ground_reaches_the_match() {
    const auto game = oa::test::require_kingdoms_game_directory("a wide skirmish");
    const TemporaryDirectory root("oa-kingdoms-wide-match");
    const auto mod = root.path() / "mod";
    constexpr std::string_view profile = "oamod: 1\n"
                                         "id: wide-map\n"
                                         "name: t\n"
                                         "version: \"1\"\n"
                                         "requires: {base: tak-30bb, catalogue: 1}\n"
                                         "author: {name: unknown}\n"
                                         "packaging: {revision: 1, date: 2026-10-04, packager: t}\n"
                                         "limits: {map-side: 2040}\n";
    write_bytes(mod / "oamod.yaml", profile);
    write_bytes(
        mod / "maps" / "wide.ota",
        "[GlobalHeader]{kingdom=nosuch;[Map Data]{Type=Network 1;[specials]{"
        "[special0]{specialwhat=StartPos1;XPos=0;ZPos=0;}"
        "[special1]{specialwhat=StartPos2;XPos=1;ZPos=0;}}}}"
    );
    write_bytes(mod / "maps" / "wide.tnt", wide_ground());
    oa::kingdoms::app::Launch launch;
    launch.folder = game;
    launch.headless = true;
    launch.mute = true;
    launch.skip_intro = true;
    launch.frame_limit = 1;
    launch.mod_folder = mod;
    launch.mod_file = mod / "oamod.yaml";
    launch.terrain_map = "wide";
    launch.match_ticks = 0;
    launch.seed = 7;
    launch.user_folder = root.path() / "user";
    std::string out;
    std::string err;
    const int status = run_launch(launch, out, err);
    constexpr std::string_view sentence = "This map is larger than this game plays.";
    const bool sentence_seen =
        out.find(sentence) != std::string::npos || err.find(sentence) != std::string::npos;
    // The in-match load prints this after it reads the ground again. A stored
    // side that was dropped names the oversized sentence instead.
    const bool reloaded = out.find("Terrain: wide, 1282x32 cells\n") != std::string::npos &&
                          (out.find("Stopped at ") != std::string::npos ||
                           out.find("Terrain loaded:") != std::string::npos);
    if (sentence_seen || !reloaded) {
        std::fprintf(stderr, "status %d\nstdout:\n%sstderr:\n%s", status, out.c_str(), err.c_str());
    }
    OA_CHECK(!sentence_seen);
    OA_CHECK(reloaded);
}

/// A version stub is enough for the map-side launch: the picker, not the menu.
void map_side_on_stub() {
    const TemporaryDirectory root("oa-kingdoms-map-side");
    write_version_stub(root.path());
    const auto mod = root.path() / "mod";
    std::filesystem::create_directories(mod);
    oa::kingdoms::app::Launch launch;
    launch.folder = root.path();
    launch.headless = true;
    launch.mod_folder = mod;
    launch.check_map_side = true;
    std::string out;
    std::string err;
    const int base = run_launch(launch, out, err);
    require_line(
        base,
        out,
        err,
        "map side check: the map picker left out Wide; "
        "\"This map is larger than this game plays.\""
    );
    OA_CHECK(out.find("holds no oamod.yaml") != std::string::npos);

    constexpr std::string_view head = "oamod: 1\n"
                                      "id: wide-map\n"
                                      "name: t\n"
                                      "version: \"1\"\n"
                                      "requires: {base: tak-30bb, catalogue: 1}\n"
                                      "author: {name: unknown}\n"
                                      "packaging: {revision: 1, date: 2026-10-04, packager: t}\n";
    write_bytes(mod / "oamod.yaml", std::string(head) + "limits: {map-side: 2040}\n");
    launch.mod_file = mod / "oamod.yaml";
    const int high = run_launch(launch, out, err);
    require_line(high, out, err, "map side check: the map picker kept Wide at 2040");
    OA_CHECK(out.find("mod profile wide-map") != std::string::npos);

    std::string foreign(head);
    const auto at = foreign.find("tak-30bb");
    OA_CHECK(at != std::string::npos);
    if (at != std::string::npos)
        foreign.replace(at, std::string("tak-30bb").size(), "ta-3.1c");
    write_bytes(mod / "oamod.yaml", foreign + "limits: {map-side: 2040}\n");
    const int other = run_launch(launch, out, err);
    if (other != 1 || err.find("the mod profile cannot be used:") == std::string::npos)
        std::fprintf(stderr, "status %d\nstdout:\n%sstderr:\n%s", other, out.c_str(), err.c_str());
    OA_CHECK(other == 1);
    OA_CHECK(err.find("the mod profile cannot be used:") != std::string::npos);
    OA_CHECK(err.find("Total Annihilation") != std::string::npos);
}

/// A preferences file changes the profile the map-side launch resolves.
void preferences_reach_the_profile() {
    const TemporaryDirectory root("oa-kingdoms-profile-preferences");
    write_version_stub(root.path());
    const auto mod = root.path() / "mod";
    std::filesystem::create_directories(mod);
    constexpr std::string_view profile =
        "oamod: 1\n"
        "id: wide-map\n"
        "name: t\n"
        "version: \"1\"\n"
        "requires: {base: tak-30bb, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-04, packager: t}\n"
        "limits: {map-side: 2040, units-per-player: {default: 100, min: 20, max: 500}}\n"
        "settings: {limits.units-per-player: {registry: FavoriteUnitsPerPlayer}}\n";
    write_bytes(mod / "oamod.yaml", profile);
    oa::kingdoms::app::Launch launch;
    launch.folder = root.path();
    launch.headless = true;
    launch.mod_folder = mod;
    launch.mod_file = mod / "oamod.yaml";
    launch.check_map_side = true;
    std::string plain_out;
    std::string plain_err;
    const int plain = run_launch(launch, plain_out, plain_err);
    require_line(plain, plain_out, plain_err, "map side check: the map picker kept Wide at 2040");
    const auto plain_hash = sim_hash_of(plain_out);
    const auto preferences = root.path() / "preferences.conf";
    oa::platform::preferences::save(
        preferences, {{"Total Annihilation|FavoriteUnitsPerPlayer", "300"}}
    );
    launch.preferences_file = preferences;
    std::string bound_out;
    std::string bound_err;
    const int bound = run_launch(launch, bound_out, bound_err);
    require_line(bound, bound_out, bound_err, "map side check: the map picker kept Wide at 2040");
    const auto bound_hash = sim_hash_of(bound_out);
    if (plain_hash.empty() || plain_hash == bound_hash) {
        std::fprintf(
            stderr,
            "plain %s\nbound %s\nstdout:\n%sstderr:\n%s",
            plain_hash.c_str(),
            bound_hash.c_str(),
            bound_out.c_str(),
            bound_err.c_str()
        );
    }
    OA_CHECK(!plain_hash.empty());
    OA_CHECK(plain_hash != bound_hash);
}

/// One host-form name is enough to copy it, and 17 characters are refused.
void one_host_name_is_copied() {
    oa::kingdoms::app::Launch launch;
    launch.folder = "/no/such/kingdoms";
    launch.headless = true;
    launch.player_name = "Ada";
    std::string out;
    std::string err;
    const int status = run_launch(launch, out, err);
    if (status != 1 || out.find("Host form Ada") == std::string::npos ||
        err.find("does not exist") == std::string::npos)
        std::fprintf(
            stderr, "one name %d\nstdout:\n%sstderr:\n%s", status, out.c_str(), err.c_str()
        );
    OA_CHECK(status == 1);
    OA_CHECK(out.find("Host form Ada") != std::string::npos);
    OA_CHECK(err.find("does not exist") != std::string::npos);

    launch.player_name = std::string(17, 'B');
    const int refused = run_launch(launch, out, err);
    if (refused != 2 || err != "--player-name: is longer than 16 characters\n" ||
        out.find("Host form") != std::string::npos)
        std::fprintf(
            stderr, "long name %d\nstdout:\n%sstderr:\n%s", refused, out.c_str(), err.c_str()
        );
    OA_CHECK(refused == 2);
    OA_CHECK(err == "--player-name: is longer than 16 characters\n");
    OA_CHECK(out.find("Host form") == std::string::npos);
}

oa::formats::gui::TextSpan text_span(std::string_view text) {
    oa::formats::gui::TextSpan made;
    made.length = static_cast<int32_t>(text.size());
    made.text = std::string(text);
    return made;
}

oa::formats::gui::Widget
gadget(oa::formats::gui::Kind kind, std::string_view name, int x, int y, int width, int height) {
    oa::formats::gui::Widget made{};
    made.kind = kind;
    made.x = x;
    made.y = y;
    made.width = width;
    made.height = height;
    made.enabled = 1;
    made.hittable = 1;
    made.name = text_span(name);
    made.state_count = 1;
    made.help.kind = 2;
    return made;
}

/// The address edit keeps 253 characters, and a control that is not that edit is refused.
void address_edit_keeps_two_hundred_fifty_three() {
    using oa::formats::gui::Kind;
    using oa::kingdoms::app::MenuEvent;
    using oa::kingdoms::app::MenuInput;
    auto root = gadget(Kind::window, "EnterTCPIPAddress", 0, 0, 640, 480);
    root.children.push_back(gadget(Kind::single_edit, "TCPIPAddress", 10, 10, 400, 24));
    root.children.push_back(gadget(Kind::button, "OK", 10, 80, 40, 20));
    MenuInput menu(root);
    for (int i = 0; i < 254; ++i)
        (void)menu.handle(MenuEvent{MenuEvent::Kind::key, 0, 0, 'A'});
    OA_CHECK(menu.edit_text() == std::string(253, 'A'));

    MenuInput filled(root);
    filled.set_address_text("open-annihilation.local");
    OA_CHECK(filled.edit_text() == "open-annihilation.local");

    auto bare = gadget(Kind::window, "EnterTCPIPAddress", 0, 0, 640, 480);
    bare.children.push_back(gadget(Kind::button, "TCPIPAddress", 10, 10, 80, 24));
    MenuInput missing(bare);
    bool threw = false;
    try {
        missing.set_address_text("open-annihilation.local");
    } catch (const std::runtime_error& error) {
        threw = std::string_view(error.what()).find("address") != std::string_view::npos;
    }
    OA_CHECK(threw);
}

std::string control_body(
    std::string_view name,
    int x,
    int y,
    int width,
    int height,
    int children,
    int state,
    std::string_view font = {}
) {
    const std::string face =
        font.empty() ? "1 0" : "1 " + std::to_string(font.size()) + " " + std::string(font);
    return "2 " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(width) + " " +
           std::to_string(height) + " 1 1 0 0 3 0 0 0 0 1 0 0 " + face + " " +
           std::to_string(name.size()) + " " + std::string(name) + " " + std::to_string(state) +
           " 3 0 0 0 2 0 0 " + std::to_string(children);
}

std::string control_window(std::string_view name, int width, int height, int children) {
    // An opened panel is drawn as a GAF. The stand-in cursor is one frame of one.
    return "0 2 0 0 " + std::to_string(width) + " " + std::to_string(height) +
           " 1 1 0 0 3 0 0 0 0 1 0 0 1 0 " + std::to_string(name.size()) + " " + std::string(name) +
           " 0 1 1 1 11 cursors.gaf 12 cursornormal 0 9 0 0 2 0 0 " + std::to_string(children);
}

std::string control_button(std::string_view name, int x, int y, int width, int height) {
    // State 0 is the disabled face, so a click never reports. State 2 is raised.
    return "4 1 1 " + control_body(name, x, y, width, height, 0, 2);
}

std::string control_edit(std::string_view name, int x, int y, int width, int height) {
    return "21 3 18 256 0 0 0 0 0 5 16 1 1 0 0 3 255 192 192 192 3 255 128 128 128 1 " +
           control_body(name, x, y, width, height, 0, 0, "tiny.gaf");
}

std::string tap(int frame, int x, int y) {
    return R"({"frame":)" + std::to_string(frame) + R"(,"events":[{"kind":"button_down","x":)" +
           std::to_string(x) + R"(,"y":)" + std::to_string(y) + R"(},{"kind":"button_up","x":)" +
           std::to_string(x) + R"(,"y":)" + std::to_string(y) + "}]}";
}

void show_run(const char* name, int status, const std::string& out, const std::string& err) {
    std::fprintf(
        stderr, "%s status %d\nstdout:\n%sstderr:\n%s", name, status, out.c_str(), err.c_str()
    );
}

/// The Join screen has no Name, so the product menu, not the screen stack, owns the click.
std::string join_menu_text() {
    auto panel =
        oa::kingdoms::app::stand_in::picture_menu_text(0, 0, 640, 480, 1, "Pics.tsf", "AShown");
    constexpr std::string_view player = "PlayPlayer ";
    panel.replace(panel.find(player) + player.size(), 3, "2 8");
    return panel;
}

void install_join_font(const std::filesystem::path& root) {
    using oa::kingdoms::app::stand_in::GafFrame;
    const std::vector<GafFrame> glyphs(256, GafFrame{2, 3, 0, 2, 9, {3, 3, 3, 9, 3, 3}});
    const auto font = oa::kingdoms::app::stand_in::gaf_file("Tiny", glyphs);
    const auto colours =
        oa::kingdoms::app::stand_in::palette_picture({{3, 0, 0, 248}, {9, 0, 248, 0}});
    const auto view = [](const std::vector<uint8_t>& bytes) {
        return std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    };
    write_bytes(root / "fonts" / "tiny.gaf", view(font));
    write_bytes(root / "fonts" / "tiny.pcx", view(colours));
    write_bytes(
        root / "fonts" / "tiny.tdf",
        "[Kerning Table]\n{\n\tTracking = 1;\n\tNumeralTracking = 2;\n}\n"
    );
}

void install_join_screens(const std::filesystem::path& root) {
    install_join_font(root);
    write_bytes(
        root / "guis" / "selectgame.gui",
        control_window("SelectGame", 640, 480, 2) + " " + control_button("Join", 10, 10, 80, 40) +
            " " + control_button("EnterTCPIPAddress", 100, 10, 160, 40)
    );
    write_bytes(
        root / "guis" / "entertcpipaddress.gui",
        control_window("EnterTCPIPAddress", 640, 480, 2) + " " +
            control_edit("TCPIPAddress", 10, 10, 400, 24) + " " +
            control_button("OK", 10, 80, 40, 20)
    );
}

void remember_address(const std::filesystem::path& folder, std::string_view address) {
    oa::kingdoms::platform::Options options;
    options.set_text("", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(folder));
    options.set_text("GameOptions", "IPAddress", std::string(address));
    oa::platform::preferences::save(folder / "preferences.conf", options.preference_entries());
}

/// A saved host name that is not an address still reaches resolve, and is not replaced by a label.
void saved_address_is_resolved() {
    const PictureFolder folder(join_menu_text());
    install_join_screens(folder.path());
    remember_address(folder.path(), "not-a-host.invalid");
    const auto input = folder.path() / "join.json";
    write_bytes(input, R"({"steps":[)" + tap(1, 510, 230) + "," + tap(2, 50, 30) + "]}");
    std::string out;
    std::string err;
    const int status = run_input(folder.path(), true, 2, {}, input, out, err);
    const bool resolved = err.find("Could not resolve") != std::string::npos;
    const bool labelled = out.find("Kingdoms join") != std::string::npos;
    if (status != 1 || !resolved || labelled ||
        out.find("Multiplayer screen selectgame") == std::string::npos)
        show_run("saved address", status, out, err);
    OA_CHECK(status == 1);
    OA_CHECK(resolved);
    OA_CHECK(!labelled);
    OA_CHECK(out.find("Multiplayer screen selectgame") != std::string::npos);
}

/// A given name longer than an address is cut to 253 and is the name resolve is asked for.
void given_name_reaches_resolve() {
    const SavedVariable saved("OA_KINGDOMS_JOIN_ADDRESS");
    std::string given(254, 'B');
    given.front() = 'A';
    given.back() = 'C';
    set_environment("OA_KINGDOMS_JOIN_ADDRESS", given.c_str());
    const std::string kept = given.substr(0, 253);
    const PictureFolder folder(join_menu_text());
    install_join_screens(folder.path());
    remember_address(folder.path(), "1.2.3.4");
    const auto input = folder.path() / "join.json";
    write_bytes(
        input,
        R"({"steps":[)" + tap(1, 510, 230) + "," + tap(2, 180, 30) + "," + tap(3, 30, 90) + "]}"
    );
    std::string out;
    std::string err;
    const int status = run_input(folder.path(), true, 3, {}, input, out, err);
    const auto line = "Kingdoms join " + kept;
    const auto at = out.find(line);
    if (at == std::string::npos || at + line.size() >= out.size() ||
        out[at + line.size()] != '\n' || out.find("Kingdoms join local") != std::string::npos)
        show_run("given name", status, out, err);
    OA_CHECK(at != std::string::npos);
    OA_CHECK(at + line.size() < out.size() && out[at + line.size()] == '\n');
    OA_CHECK(out.find("Kingdoms join local") == std::string::npos);
    OA_CHECK(kept.size() == 253 && kept.front() == 'A' && kept.back() == 'B');
    (void)status;
}

#if defined(__linux__)
/// Two loopback addresses let the host and the guest bind in one process.
void two_players_finish_the_opening() {
    const auto address = oa::kingdoms::app::tests::loopback_address;
    const auto host_address = address(63);
    const auto guest_address = address(64);
    std::string host_error;
    std::string guest_error;
    std::string host_log;
    std::string guest_log;
    std::thread host([&] {
        std::ostringstream recorded;
        host_error = oa::kingdoms::app::exchange_lan_setup(
            true, recorded, quiet, host_address, "", "", "", ""
        );
        host_log = recorded.str();
    });
    std::this_thread::sleep_for(std::chrono::seconds(1));
    std::thread guest([&] {
        std::ostringstream recorded;
        guest_error = oa::kingdoms::app::exchange_lan_setup(
            false, recorded, quiet, guest_address, host_address, "", "", ""
        );
        guest_log = recorded.str();
    });
    host.join();
    guest.join();
    if (!host_error.empty() || !guest_error.empty()) {
        std::fprintf(
            stderr,
            "host %s: %s\n%.*s\nguest %s: %s\n%.*s\n",
            host_address.c_str(),
            host_error.c_str(),
            2000,
            host_log.c_str(),
            guest_address.c_str(),
            guest_error.c_str(),
            2000,
            guest_log.c_str()
        );
    }
    OA_CHECK(host_error.empty());
    OA_CHECK(guest_error.empty());
}
#endif

/// Saved player and password fill the host form when only the battle name was given.
void saved_names_open_the_host_room() {
    struct Caught {
        bool called{};
        std::string player;
        std::string title;
        std::string password;
    } caught;

    oa::kingdoms::ui::screens_multiplayer::Session session;
    session.context = &caught;
    session.host = [](void* pointer,
                      const oa::kingdoms::ui::screens_multiplayer::HostedGame& game) {
        auto& box = *static_cast<Caught*>(pointer);
        box.called = true;
        box.player = game.player;
        box.title = game.title;
        box.password = game.password;
    };
    const auto game = oa::test::require_kingdoms_game_directory("saved host names");
    const TemporaryDirectory folder("oa-kingdoms-saved-host");
    oa::kingdoms::platform::Options options;
    options.set_text("GameOptions", "PlayerName", "Ada");
    options.set_text("GameOptions", "GamePassword", "secret");
    options.set_text("", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(game));
    const auto preferences = folder.path() / "preferences.conf";
    oa::platform::preferences::save(preferences, options.preference_entries());
    const auto input = folder.path() / "events.json";
    write_bytes(
        input,
        R"({"steps":[)" + tap(1, 518, 300) + "," + tap(2, 520, 45) + "," + tap(3, 110, 385) + "," +
            tap(4, 488, 418) +
            R"(,{"frame":5,"events":[{"kind":"key_down","scancode":40,"keycode":13}]}]})"
    );
    oa::kingdoms::app::Launch launch;
    launch.folder = game;
    launch.headless = true;
    launch.mute = true;
    launch.skip_intro = true;
    launch.preferences_file = preferences;
    launch.input_events = input;
    launch.frame_limit = 5;
    launch.game_name = "Isle";
    launch.multiplayer = &session;
    launch.user_folder = folder.path();
    std::string out;
    std::string err;
    const int status = run_launch(launch, out, err);
    if (status != 0 || !caught.called || caught.player != "Ada" || caught.title != "Isle" ||
        caught.password != "secret")
        std::fprintf(
            stderr,
            "saved host %d called %d player %s title %s password %s\nstdout:\n%sstderr:\n%s",
            status,
            static_cast<int>(caught.called),
            caught.player.c_str(),
            caught.title.c_str(),
            caught.password.c_str(),
            out.c_str(),
            err.c_str()
        );
    OA_CHECK(status == 0);
    OA_CHECK(caught.called);
    OA_CHECK(caught.player == "Ada");
    OA_CHECK(caught.title == "Isle");
    OA_CHECK(caught.password == "secret");
}

/// A recording plays on its own map from the command line and from the
/// Library, and an unreadable one stops the start.
void watching_reaches_the_battle() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        return;
    const auto game = oa::test::require_kingdoms_game_directory("watching a recording");
    const TemporaryDirectory root("oa-kingdoms-watching");
    oa::kingdoms::app::Launch launch;
    launch.folder = game;
    launch.headless = true;
    launch.mute = true;
    launch.skip_intro = true;
    launch.frame_limit = 1;
    launch.match_ticks = 100;
    launch.play_demo = root.path() / "host.tkd";
    oa::test::capture::write_recording(
        corpus / "captures" / "2026-12-12-two-client-tcp" / "host.pcap", launch.play_demo
    );
    std::string out;
    std::string err;
    const int status = run_launch(launch, out, err);
    if (status != 0)
        std::fprintf(stderr, "watching %d\n%s%s", status, out.c_str(), err.c_str());
    OA_CHECK(status == 0);
    OA_CHECK(out.find("Terrain: abnar's terrace,") != std::string::npos);
    OA_CHECK(out.find("Loading screen players: Join 100% Host 100%") != std::string::npos);
    OA_CHECK(out.find("FINAL slot 252 ARAKING #14") != std::string::npos);
    OA_CHECK(out.find("Ticks run: 100 of 100.") != std::string::npos);

    // Another map cannot be named for it.
    launch.terrain_map = "Athri Cay";
    OA_CHECK(run_launch(launch, out, err) != 0);
    OA_CHECK(err.find("The recording was played on abnar's terrace.") != std::string::npos);
    launch.terrain_map.clear();

    launch.play_demo = corpus / "index.tsv";
    const int refused = run_launch(launch, out, err);
    OA_CHECK(refused != 0);
    OA_CHECK(out.find("Watching ") == std::string::npos);

    // A relay log, picked in the Library and watched from it.
    const TemporaryDirectory user("oa-kingdoms-recordings");
    const auto listed = user.path() / "Recordings" / "default";
    std::filesystem::create_directories(listed);
    std::filesystem::copy_file(
        corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst",
        listed / "relay.tkd"
    );
    const auto input = user.path() / "input.json";
    const auto click = [](int x, int y) {
        const auto at = ", \"x\": " + std::to_string(x) + ", \"y\": " + std::to_string(y);
        return R"({"kind": "pointer_move")" + at + R"(}, {"kind": "button_down")" + at +
               R"(, "button": "left"}, {"kind": "button_up")" + at + R"(, "button": "left"})";
    };
    const auto key = [](const char* name, int scancode, int keycode) {
        return std::string(R"({"kind": "key_down", "key": ")") + name + R"(", "scancode": )" +
               std::to_string(scancode) + R"(, "keycode": )" + std::to_string(keycode) + "}";
    };
    const auto menu = key("F1", 58, 1073741882);
    const auto escape = key("Escape", 41, 27);
    const auto stop = click(274, 139);
    // The list's Details, and Watch on the card.
    const auto details = click(458, 383);
    const auto watch = click(116, 383);
    // Watch from stands beside it once a place is kept, and takes a second row.
    const auto watch_again = click(116, 351);
    const std::pair<int, std::string> steps[] = {
        {5, click(518, 300)},
        {8, click(570, 60)},
        {11, details},
        {14, watch},
        {18, R"({"kind": "pointer_move", "x": 300, "y": 300})"},
        {21, key("=", 46, '=') + ", " + key("-", 45, '-')},
        {33, menu},
        {38, stop},
        {43, details},
        {46, watch_again},
        {66, menu},
        {71, stop},
        {76, escape},
        {81, escape},
    };
    std::string script;
    for (const auto& [frame, events] : steps)
        script += (script.empty() ? R"({"steps": [{"frame": )" : R"(, {"frame": )") +
                  std::to_string(frame) + R"(, "events": [)" + events + "]}";
    write_bytes(input, script + "]}");
    oa::kingdoms::app::Launch menus;
    menus.folder = game;
    menus.headless = true;
    menus.mute = true;
    menus.skip_intro = true;
    menus.frame_limit = 86;
    menus.user_folder = user.path();
    menus.input_events = input;
    const int watched = run_launch(menus, out, err);
    if (watched != 0)
        std::fprintf(stderr, "recordings %d\n%s%s", watched, out.c_str(), err.c_str());
    OA_CHECK(watched == 0);
    OA_CHECK(out.find("Terrain: Athri Cay,") != std::string::npos);
    OA_CHECK(out.find("Loading screen players: steve 100% Player 2 100%") != std::string::npos);
    // Watched twice: the menu opened once each time, and Stop watching showed the list again.
    const auto count = [&](std::string_view part) {
        int found = 0;
        for (auto at = out.find(part); at != std::string::npos; at = out.find(part, at + 1))
            ++found;
        return found;
    };
    OA_CHECK(count("Recorded battle at tick 1,") == 2);
    OA_CHECK(count("Playback menu oa_f2menu_replay") == 2);
    OA_CHECK(count("Stop watching\nStopped at tick ") == 2);
    OA_CHECK(count("Multiplayer screen selectgame") == 3);
    OA_CHECK(count("OA screen oa_library") == 3);
    OA_CHECK(count("WATCH slot 126 ARAKING #14 XYZ 382730240,4849664,217055232 ") == 2);
    OA_CHECK(count("\n\nMultiplayer screen") == 0);
    OA_CHECK(count("Game speed 11 at tick ") == 1);
    OA_CHECK(count("Game speed 10 at tick ") == 1);
    OA_CHECK(out.rfind("Multiplayer screen ") > out.rfind("Stopped at tick "));

    // A recording that changes the speed goes on under a clock of one tick a frame.
    oa::kingdoms::app::Launch faster;
    faster.folder = game;
    faster.headless = true;
    faster.mute = true;
    faster.skip_intro = true;
    faster.frame_limit = 1310;
    faster.play_demo = corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-second-out.rec.zst";
    OA_CHECK(run_launch(faster, out, err) == 0);
    OA_CHECK(out.find("Tick 1300: state ") != std::string::npos);

    // The battle stays on screen after the last record, and its ticks stop there.
    auto& held = faster;
    held.frame_limit = 2150;
    const oa::test::capture::Recording password(corpus / "captures" / "password" / "host.pcap");
    held.play_demo = password.file();
    OA_CHECK(run_launch(held, out, err) == 0);
    OA_CHECK(out.find("Tick 1900: state ") != std::string::npos);
    OA_CHECK(out.find("Recording ended at tick 1910, ") != std::string::npos);
    OA_CHECK(out.find("Tick 2000: state ") == std::string::npos);
    OA_CHECK(out.find("Tick 2100: state ") == std::string::npos);
}

/// A recording plays only with the mod it was made with.
void a_recording_names_its_mod(const std::filesystem::path& log, const std::filesystem::path& mod) {
    const TemporaryDirectory root("oa-kingdoms-recorded-mod");
    namespace recorder = oa::kingdoms::session::recorder;
    const auto watched = [&](const char* recorded, bool with_mod, std::string& err) {
        const auto file = root.path() / "game.tkd";
        oa::kingdoms::session::recording::game_file::Header header;
        header.mod = recorded;
        recorder::Recorder kept;
        OA_CHECK(kept.open(header, {}, file).empty());
        for (const auto& datagram : oa::test::relay::datagrams(log))
            kept.sent(0, datagram.from, datagram.to, datagram.sealed);
        kept.finish(0);
        oa::kingdoms::app::Launch launch;
        launch.folder = oa::test::require_kingdoms_game_directory("a recorded mod");
        launch.headless = true;
        launch.mute = true;
        launch.user_folder = root.path() / "user";
        launch.play_demo = file;
        launch.match_ticks = 1;
        if (with_mod) {
            launch.mod_folder = mod;
            launch.mod_file = mod / "oamod.yaml";
        }
        std::string out;
        return run_launch(launch, out, err);
    };
    std::string err;
    OA_CHECK(watched("sunday-mod", false, err) != 0);
    OA_CHECK(err.find("The recording was played with the mod sunday-mod.") != std::string::npos);
    OA_CHECK(watched("", true, err) != 0);
    OA_CHECK(err.find("The recording was played without a mod.") != std::string::npos);
    const bool played = watched("sunday-mod", true, err) == 0;
    if (!played)
        std::fprintf(stderr, "a recorded mod: %s\n", err.c_str());
    OA_CHECK(played);
}

/// Recordings are checked against the installation the game plays, whatever another
/// one the environment names.
void a_recording_is_checked_against_the_game_played() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        return;
    const auto game =
        oa::test::require_kingdoms_game_directory("the game a recording is checked by");
    const TemporaryDirectory other("oa-kingdoms-other-installation");
    const auto log = corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst";
    constexpr std::size_t unit_state = 0x2c;
    const auto checked = [&](const std::filesystem::path& played,
                             const std::filesystem::path& named) {
        const SavedVariable environment("OA_KINGDOMS_GAME_DIR");
        set_environment("OA_KINGDOMS_GAME_DIR", oa::platform::path_to_utf8(named).c_str());
        oa::kingdoms::app::Launch launch;
        launch.folder = played;
        launch.headless = true;
        launch.mute = true;
        launch.skip_intro = true;
        launch.user_folder = other.path() / "user";
        launch.frame_limit = 1;
        std::string out;
        std::string err;
        (void)run_launch(launch, out, err);
        return oa::kingdoms::session::recording::read_file(log).rewritten_type[unit_state];
    };
    OA_CHECK(checked(other.path(), game) == 0);
    OA_CHECK(checked(game, other.path()) > 0);
}

/// The Library lists the played mod's recordings and every other mod's, names a
/// game by its map, and turns a relay log into a recording once.
void recordings_of_a_mod_are_listed() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        return;
    const TemporaryDirectory root("oa-kingdoms-mod-recordings");
    const auto mod = root.path() / "mod";
    write_bytes(
        mod / "oamod.yaml",
        "oamod: 1\n"
        "id: sunday-mod\n"
        "name: t\n"
        "version: \"1\"\n"
        "requires: {base: tak-30bb, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-04, packager: t}\n"
    );
    const auto click = [](int x, int y) {
        const auto at = R"(, "x": )" + std::to_string(x) + R"(, "y": )" + std::to_string(y) + "}";
        return R"({"kind": "pointer_move")" + at + R"(, {"kind": "button_down")" + at +
               R"(, {"kind": "button_up")" + at;
    };
    const auto shown = [&](uint64_t frames, std::string& out) {
        const auto input = root.path() / "input.json";
        std::string script = R"({"steps": [{"frame": 5, "events": [)" + click(518, 300) +
                             R"(]}, {"frame": 8, "events": [)" + click(570, 60) + "]}";
        // Details, Watch, then Stop watching from the menu, twice.
        for (const int frame : {14, 45})
            script += R"(, {"frame": )" + std::to_string(frame - 3) + R"(, "events": [)" +
                      click(458, 383) + R"(]}, {"frame": )" + std::to_string(frame) +
                      R"(, "events": [)" + click(116, frame == 14 ? 383 : 351) +
                      R"(]}, {"frame": )" + std::to_string(frame + 14) +
                      R"(, "events": [{"kind": "key_down", "key": "F1", "scancode": 58, )" +
                      R"("keycode": 1073741882}]}, {"frame": )" + std::to_string(frame + 19) +
                      R"(, "events": [)" + click(274, 139) + "]}";
        write_bytes(input, script + "]}");
        oa::kingdoms::app::Launch launch;
        launch.folder = oa::test::require_kingdoms_game_directory("a mod's recordings");
        launch.headless = true;
        launch.mute = true;
        launch.skip_intro = true;
        launch.mod_folder = mod;
        launch.mod_file = mod / "oamod.yaml";
        launch.user_folder = root.path() / "user";
        launch.input_events = input;
        launch.frame_limit = frames;
        std::string err;
        const int status = run_launch(launch, out, err);
        if (status != 0)
            std::fprintf(stderr, "a mod's recordings %d\n%s%s", status, out.c_str(), err.c_str());
        OA_CHECK(status == 0);
    };
    const SavedVariable noted("OA_NOTE_LIBRARY");
    set_environment("OA_NOTE_LIBRARY", "1");
    const auto folder = root.path() / "user" / "Recordings" / "sunday-mod";
    const auto log = corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst";
    a_recording_names_its_mod(log, mod);

    // A game with a short name: the list calls it by its map.
    std::string out;
    std::vector<uint8_t> game;
    namespace game_file = oa::kingdoms::session::recording::game_file;
    game_file::Header header;
    header.map = "Athri Cay";
    header.game = "77";
    header.player = "Ada";
    header.mod = "sunday-mod";
    game_file::put_header(header, game);
    write_bytes(folder / "a.tkd", {reinterpret_cast<const char*>(game.data()), game.size()});
    shown(10, out);
    OA_CHECK(out.find("OA screen oa_library") != std::string::npos);
    OA_CHECK(out.find("Dialog value library.tab.replays Replays (1)") != std::string::npos);
    OA_CHECK(
        out.find("Dialog value library.row.replay.1 Athri Cay · Multiplayer · ") !=
        std::string::npos
    );

    // A log's title names its game, for it tells no map. Another mod's folder is
    // listed too.
    std::filesystem::remove(folder / "a.tkd");
    std::filesystem::copy_file(log, folder / "a.cgr1");
    const auto other = folder.parent_path() / "monday-mod";
    std::filesystem::create_directories(other);
    std::filesystem::copy_file(log, other / "b.cgr1");
    shown(10, out);
    OA_CHECK(out.find("Dialog value library.tab.replays Replays (2)") != std::string::npos);
    for (const char* place : {"1", "2"})
        OA_CHECK(
            out.find(
                std::string("Dialog value library.row.replay.") + place +
                " Core Prime: game 513a65dedcef72, steve · Multiplayer · steve · 9:26 · "
            ) != std::string::npos
        );
    std::filesystem::remove_all(other);

    // Watched twice, imported once.
    shown(70, out);
    const std::string_view imported = "Imported 1 relay logs into a.tkd.";
    const auto first = out.find(imported);
    OA_CHECK(first != std::string::npos);
    OA_CHECK(out.find(imported, first + 1) == std::string::npos);
    OA_CHECK(std::filesystem::is_regular_file(folder / "a.tkd"));
    const auto battle = out.find("Recorded battle at tick 1,");
    OA_CHECK(battle != std::string::npos);
    OA_CHECK(out.find("Recorded battle at tick 1,", battle + 1) != std::string::npos);
}

#ifdef OA_KINGDOMS_TEST_WINDOW
/// A start a player watches shows the welcome tour without --first-run. A
/// start that checks something, or that nobody watches, does not.
void a_watched_start_shows_the_tour() {
    using oa::ui::first_run::Hold;
    const SavedVariable automation("CI");
    const SavedVariable driver("SDL_VIDEO_DRIVER");
    const auto hold = [](const oa::kingdoms::app::Launch& launch) {
        return oa::ui::first_run::decide(oa::kingdoms::app::runtime_calls::tour_facts(launch));
    };
    const oa::kingdoms::app::Launch played;
    OA_CHECK(hold(played) == Hold::show);

    auto headless = played;
    headless.headless = true;
    OA_CHECK(hold(headless) == Hold::headless_check);
    auto profiled = played;
    profiled.preferences_file = "preferences.conf";
    OA_CHECK(hold(profiled) == Hold::preferences_file);
    auto counted = played;
    counted.frame_limit = 1;
    OA_CHECK(hold(counted) == Hold::unattended);
    auto scripted = played;
    scripted.input_events = "events.json";
    OA_CHECK(hold(scripted) == Hold::unattended);
    scripted.first_run = true;
    OA_CHECK(hold(scripted) == Hold::show);

    set_environment("SDL_VIDEO_DRIVER", "dummy");
    OA_CHECK(hold(played) == Hold::unattended);
    set_environment("SDL_VIDEO_DRIVER", nullptr);
    set_environment("CI", "true");
    OA_CHECK(hold(played) == Hold::unattended);
}
#endif

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        missing_options_artwork();
        wide_ground_reaches_the_match();
        watching_reaches_the_battle();
        recordings_of_a_mod_are_listed();
        a_recording_is_checked_against_the_game_played();
        saved_names_open_the_host_room();
#ifdef OA_KINGDOMS_TEST_WINDOW
        for (bool shutdown : {false, true}) {
            close_in_battle(640, 480, shutdown);
            close_in_battle(1920, 1080, shutdown);
        }
        settings_reach_the_running_game();
        the_welcome_is_the_first_picture();
#endif
        return oa::test::check_exit_status();
    }
    edition_selection();
#ifdef OA_KINGDOMS_TEST_WINDOW
    a_watched_start_shows_the_tour();
    a_kept_window_leaves_sdl_fresh();
    options_that_cannot_be_saved();
#endif
    terrain_failures();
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
        "--game",           "--game-dir",     "--skip-intro",
        "--mute",           "--first-run",    "--preferences-file",
        "--headless-check", "--frames",       "--snapshot",
        "--input-events",   "--terrain",      "--match-ticks",
        "--seed",           "--trace-digest", "--give-orders",
        "--resolution",     "--play-demo",    "--replay-index",
        "--output",         "--content",      "--replay-map-pack",
        "--net-record",     "--mutator",      "--no-mutators",
        "--user-folder",
    };
    const int from_options = run_options(empty.path(), honoured, out, err);
    expect_refused(from_options, out, err, "This folder does not hold a Kingdoms installation.");

    // A seed or a trace needs a match. Neither should open the installation.
    oa::kingdoms::app::Launch request;
    request.folder = "/no/such/kingdoms";
    request.match_width = 640;
    request.match_height = 480;
    const auto bad_size = [&] {
        const int result = run_launch(request, out, err);
        expect_refused(
            result, out, err, "A skirmish takes --resolution from 640x480 to 2048x2048.", 2
        );
    };
    bad_size();
    request.headless = true;
    request.terrain_map = "Abnar's Terrace";
    request.match_ticks = 1;
    request.match_width = 639;
    bad_size();
    request.match_width = 2049;
    bad_size();
    request.match_width = 800;
    request.match_height = 479;
    bad_size();
    request.match_height = 2049;
    bad_size();
    request.match_ticks.reset();
    request.terrain_map.clear();
    request.match_width = request.match_height = 0;
    request.give_orders = true;
    const int no_ticks = run_launch(request, out, err);
    expect_refused(no_ticks, out, err, "--give-orders requires a positive --match-ticks count.", 2);
    request.give_orders = false;
    request.seed = 0;
    const int seeded = run_launch(request, out, err);
    expect_refused(seeded, out, err, "--seed and --trace-digest require --match-ticks.", 2);
    request.seed.reset();
    request.trace_digest = empty.path() / "refused.oat";
    const int traced = run_launch(request, out, err);
    expect_refused(traced, out, err, "--seed and --trace-digest require --match-ticks.", 2);
    OA_CHECK(!std::filesystem::exists(request.trace_digest));

    // Refuse the first unsupported option before looking at the folder.
    const std::string takes_only =
        " asks yet. This start takes only --game, --game-dir, --skip-intro, --mute, --first-run, "
        "--preferences-file, --headless-check, --frames, --snapshot, --input-events, --terrain, "
        "--match-ticks, --seed, --trace-digest, --give-orders, --resolution, --play-demo, "
        "--replay-index, --output, --content, --replay-map-pack, --net-record, "
        "--mutator, --no-mutators, --user-folder, --host, --join, --player-name, --game-name, "
        "--game-password, --mod, --mod-dir, --base-game, --check-map-side, --brain-match, "
        "--brain-levels, --brain-sides, --brain-map, --brain-shadow, --brain-shadow-sections, "
        "--brain-shadow-log, --language, --keys, --keys-reset, "
        "--capture-video, "
        "--check-first-run, --update-channel, --update-feed, --update-key, "
        "--update-install-folder, --update-and-quit, --updated-from, --rolled-back-from, "
        "--roll-back-reason, --data-dir, --fark, --fark-address, --fark-file, --open, "
        "--install-mod and --replay-seek.";
    // World shots draw through Total Annihilation's renderer, which a Kingdoms
    // match does not have.
    for (const char* word : {"--record", "--trace-units", "--world-shots"}) {
        const int refused = run_options(empty.path(), {"--game", word}, out, err);
        expect_refused(
            refused, out, err, std::string("Kingdoms cannot do what ") + word + takes_only, 2
        );
    }
    {
        // No frame at all is refused before the folder is looked at.
        oa::app::GameStartFacts facts;
        facts.folder = "/no/such/kingdoms";
        const std::vector<std::string> words{"--game", "--frames"};
        facts.command_words = words;
        facts.frame_limit = 0;
        std::ostringstream errors;
        std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
        const int none = oa::kingdoms::app::start_from_command_line(facts, quiet);
        std::cerr.rdbuf(previous_err);
        OA_CHECK(none == 2);
        OA_CHECK(errors.str() == "Kingdoms draws at least one frame: --frames 0 asks for none.\n");
    }
    for (const char* word : {"--host", "--join"}) {
        const int refused = run_options(empty.path(), {"--game", word, "--frames"}, out, err);
        expect_refused(
            refused,
            out,
            err,
            "Kingdoms takes --host or --join ADDRESS alone with --headless-check for the opening "
            "exchange.",
            2
        );
    }
    {
        // A width with no height is still a sized match, refused before the folder.
        oa::app::GameStartFacts facts;
        facts.headless = true;
        const std::vector<std::string> words{"--game", "--host"};
        facts.command_words = words;
        facts.match_width = 640;
        facts.match_height = 0;
        facts.folder = "/no/such/kingdoms";
        std::ostringstream errors;
        std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
        const int sized = oa::kingdoms::app::start_from_command_line(facts, quiet);
        std::cerr.rdbuf(previous_err);
        OA_CHECK(sized == 2);
        OA_CHECK(
            errors.str() ==
            "Kingdoms takes --host or --join ADDRESS alone with --headless-check for the "
            "opening exchange.\n"
        );
    }
    {
        oa::app::GameStartFacts facts;
        facts.folder = "/no/such/kingdoms";
        const std::vector<std::string> words{
            "--game", "--player-name", "--game-name", "--game-password"
        };
        facts.command_words = words;
        facts.player_name = std::string(17, 'B');
        facts.game_name = "Isle";
        facts.game_password = "pw";
        std::ostringstream errors;
        std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
        const int longer = oa::kingdoms::app::start_from_command_line(facts, quiet);
        std::cerr.rdbuf(previous_err);
        OA_CHECK(longer == 2);
        OA_CHECK(errors.str() == "--player-name: is longer than 16 characters\n");

        facts.player_name = std::string(16, 'A');
        std::ostringstream accepted;
        std::ostringstream host_form;
        std::streambuf* const previous_again = std::cerr.rdbuf(accepted.rdbuf());
        std::streambuf* const previous_out = std::cout.rdbuf(host_form.rdbuf());
        const int named = oa::kingdoms::app::start_from_command_line(facts, quiet);
        std::cout.rdbuf(previous_out);
        std::cerr.rdbuf(previous_again);
        OA_CHECK(named == 1);
        OA_CHECK(accepted.str().find("longer than") == std::string::npos);
        OA_CHECK(accepted.str().find("does not exist") != std::string::npos);
        OA_CHECK(
            host_form.str().find("Host form " + std::string(16, 'A') + " Isle pw") !=
            std::string::npos
        );

        auto refuse_long = [&](std::string game, std::string password, const char* message) {
            facts.player_name = "Ada";
            facts.game_name = std::move(game);
            facts.game_password = std::move(password);
            std::ostringstream errors;
            std::ostringstream echoed;
            std::streambuf* const prior_err = std::cerr.rdbuf(errors.rdbuf());
            std::streambuf* const prior_out = std::cout.rdbuf(echoed.rdbuf());
            const int status = oa::kingdoms::app::start_from_command_line(facts, quiet);
            std::cout.rdbuf(prior_out);
            std::cerr.rdbuf(prior_err);
            OA_CHECK(status == 2);
            OA_CHECK(errors.str() == std::string(message) + "\n");
            OA_CHECK(echoed.str().find("Host form") == std::string::npos);
            OA_CHECK(errors.str().find(facts.game_password) == std::string::npos);
        };
        refuse_long(std::string(16, 'G'), "pw", "--game-name: is longer than 15 characters");
        refuse_long("Isle", std::string(16, 'x'), "--game-password: is longer than 15 characters");
    }
    auto listed_options = honoured;
    listed_options.push_back("--host");
    listed_options.push_back("--join");
    listed_options.push_back("--player-name");
    listed_options.push_back("--game-name");
    listed_options.push_back("--game-password");
    listed_options.push_back("--mod");
    listed_options.push_back("--mod-dir");
    listed_options.push_back("--base-game");
    listed_options.push_back("--check-map-side");
    listed_options.push_back("--brain-match");
    listed_options.push_back("--brain-levels");
    listed_options.push_back("--brain-sides");
    listed_options.push_back("--brain-map");
    listed_options.push_back("--brain-shadow");
    listed_options.push_back("--brain-shadow-sections");
    listed_options.push_back("--brain-shadow-log");
    listed_options.push_back("--language");
    listed_options.push_back("--keys");
    listed_options.push_back("--keys-reset");
    listed_options.push_back("--capture-video");
    listed_options.push_back("--check-first-run");
    listed_options.push_back("--update-channel");
    listed_options.push_back("--update-feed");
    listed_options.push_back("--update-key");
    listed_options.push_back("--update-install-folder");
    listed_options.push_back("--update-and-quit");
    listed_options.push_back("--updated-from");
    listed_options.push_back("--rolled-back-from");
    listed_options.push_back("--roll-back-reason");
    listed_options.push_back("--data-dir");
    listed_options.push_back("--fark");
    listed_options.push_back("--fark-address");
    listed_options.push_back("--fark-file");
    listed_options.push_back("--open");
    listed_options.push_back("--install-mod");
    listed_options.push_back("--replay-seek");
    const auto listed = oa::kingdoms::app::honoured_options();
    OA_CHECK(std::vector<std::string>(listed.begin(), listed.end()) == listed_options);

    const int missing_language = run_options(empty.path(), {"--language"}, out, err);
    expect_refused(
        missing_language, out, err, "Kingdoms takes --language with the language's word.", 2
    );
    const int empty_language = run_options(empty.path(), {"--language", ""}, out, err);
    expect_refused(
        empty_language, out, err, "Kingdoms takes --language with the language's word.", 2
    );
    const int named_language = run_options(empty.path(), {"--language", "Pseudo"}, out, err);
    expect_refused(named_language, out, err, "This folder does not hold a Kingdoms installation.");

    // A layout the run cannot use ends it before the game is read.
    {
        oa::app::GameStartFacts facts;
        facts.folder = empty.path();
        facts.headless = true;
        facts.user_folder = empty.path();
        const auto refused = [&](const std::string& layout) {
            facts.keys = layout;
            std::ostringstream errors;
            std::streambuf* const prior = std::cerr.rdbuf(errors.rdbuf());
            const int status = oa::kingdoms::app::start_from_command_line(facts, quiet);
            std::cerr.rdbuf(prior);
            OA_CHECK(status == 2);
            return errors.str();
        };
        OA_CHECK(
            refused("ridge-keys") ==
            "open-annihilation: keys: --keys: ridge-keys: it is not installed\n"
        );
        OA_CHECK(refused("no/such").ends_with("--keys: no/such: the layout cannot be read\n"));
        facts.keys_reset = true;
        std::ostringstream errors;
        std::streambuf* const prior = std::cerr.rdbuf(errors.rdbuf());
        OA_CHECK(oa::kingdoms::app::start_from_command_line(facts, quiet) == 1);
        std::cerr.rdbuf(prior);
        OA_CHECK(errors.str().find("--keys") == std::string::npos);
    }

    const int bare = run_options(empty.path(), {"--check-map-side"}, out, err);
    expect_refused(
        bare,
        out,
        err,
        "Kingdoms takes --check-map-side with --headless-check and a mod folder (--mod-dir).",
        2
    );
    const int with_host = run_options(empty.path(), {"--check-map-side", "--host"}, out, err);
    expect_refused(
        with_host,
        out,
        err,
        "Kingdoms takes --check-map-side on its own, not with --host or --join.",
        2
    );
    map_side_on_stub();
    preferences_reach_the_profile();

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

    {
        // The installation variable is hidden, so this case can pass only by
        // reading the folder it was given. The stand-in menu opens and names
        // no picture for the state it opens in, so the start stops there,
        // before any window, and says so.
        const SavedVariable hidden("OA_KINGDOMS_GAME_DIR");
        const TemporaryDirectory menu("oa-kingdoms-stand-in-menu");
        const auto bytes = oa::kingdoms::app::stand_in::archive();
        write_bytes(
            menu.path() / "data.hpi",
            std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
        );
        const int reached = run_in(menu.path(), out, err);
        expect_refused(reached, out, err, "The main menu names no background picture.");

        // The command line's folder reaches the same menu.
        const int started = run_options(menu.path(), honoured, out, err);
        expect_refused(started, out, err, "The main menu names no background picture.");
    }

    the_picture_is_drawn_and_presented();
    a_picture_that_cannot_be_drawn_is_named();
    the_controls_are_drawn();
    a_control_that_cannot_be_drawn_is_named();
    the_input_file_drives_the_menu();
    exit_before_the_first_frame_is_reported();
    pause_uses_its_own_panel();
    an_incomplete_battle_panel_does_not_open();
    credits_return_to_menu();
    story_language();
    startup_and_hover();
#ifdef OA_KINGDOMS_TEST_WINDOW
    menu_soundtrack();
#endif
    installation_notices();
    the_library_switches_the_game();
    an_input_file_it_cannot_follow_is_named();
    the_cursor_is_drawn_at_the_pointer();
#ifdef OA_KINGDOMS_TEST_WINDOW
    movie_devices();
    the_window_shows_the_frame();
    the_window_applies_settings();
    the_window_opens_and_releases_gamepads();
    the_window_takes_typed_text();
    a_close_request_ends_the_events();
    the_bars_are_black();
    a_dialog_is_drawn_in_the_windows_pixels();
    visual_choices_reach_the_window();
#endif
    one_host_name_is_copied();
    address_edit_keeps_two_hundred_fifty_three();
    saved_address_is_resolved();
    given_name_reaches_resolve();
#if defined(__linux__)
    two_players_finish_the_opening();
#else
    oa::kingdoms::app::tests::leave_out_rooms("two players who open a room");
#endif
    return oa::test::check_exit_status();
}
