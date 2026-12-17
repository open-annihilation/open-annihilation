// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A start that cannot open the main menu says why. A stand-in archive that
// holds a menu with no background picture reaches the menu and says that it
// names no picture. A start from the command line refuses the first option
// it cannot honour, by name, before it reads anything, and passes the folder
// on. The reference installation's menu, drawn and presented, is checked by
// running the game (tests/check_native_start.py).

#include "oa/kingdoms/app/start.hpp"

#include "stand_in_menu.hpp"

#include "oa/test/check.hpp"

#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/settings/settings.hpp"

#ifdef OA_KINGDOMS_TEST_WINDOW
#include "cinema.hpp"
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

#include <array>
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
    const int status = oa::kingdoms::app::run(launch);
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
    const int status = oa::kingdoms::app::start_from_command_line(facts);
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
               "OA button oa.library Library / Games 542,60 44x44\n"
               "OA button oa.settings Open Annihilation settings 590,60 44x44\n"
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
std::array<int, 3> snapshot_pixel(const std::string& snapshot, int x, int y) {
    const std::size_t at =
        std::string_view("P6\n30 10\n255\n").size() + static_cast<std::size_t>(y * 30 + x) * 3;
    if (snapshot.size() < at + 3)
        return {-1, -1, -1};
    return {
        static_cast<unsigned char>(snapshot[at]),
        static_cast<unsigned char>(snapshot[at + 1]),
        static_cast<unsigned char>(snapshot[at + 2]),
    };
}

// The controls folder's report, after its background line.
constexpr std::string_view kControlsLines =
    "Control Version: static at 3,2, 24x7, state 1 of 2, no picture, font tiny.gaf, text "
    "\"v4.0BB\": its text is drawn.\n"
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
    "OA button oa.library Library / Games 542,60 44x44\n"
    "OA button oa.settings Open Annihilation settings 590,60 44x44\n"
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
    // "v4.0BB" is 20 pixels wide in a 24-pixel rectangle from column 3, so
    // it starts at column 5; its line of 3 rows starts at row 4 of 2..8, and
    // each glyph sits one row below the line. The glyphs start at columns 5,
    // 8, 12, 15, 19 and 22.
    for (const int pen : {5, 8, 12, 15, 19, 22}) {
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
    // The key pixel of a glyph shows the background.
    OA_CHECK(snapshot_pixel(snapshot, 6, 6) == black);
    OA_CHECK(snapshot_pixel(snapshot, 23, 6) == grey);
    // Between glyphs, and before the first, the background.
    OA_CHECK(snapshot_pixel(snapshot, 4, 5) == black);
    OA_CHECK(snapshot_pixel(snapshot, 7, 5) == black);
    OA_CHECK(snapshot_pixel(snapshot, 24, 5) == grey);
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

// The frame as a snapshot without a window writes it.
std::string expected(const Frame& frame) {
    const std::filesystem::path path = scratch_picture("oa-kingdoms-window-expected");
    OA_CHECK(oa::kingdoms::present::output::write_snapshot(path, frame));
    std::string bytes = read_all(path);
    std::filesystem::remove(path);
    return bytes;
}

// What the window shows now, read back from its renderer.
std::string presented(oa::kingdoms::app::Window& window, const Frame& frame, bool changed) {
    const std::filesystem::path path = scratch_picture("oa-kingdoms-window-shown");
    window.present(frame, changed, &path);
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
    // A reset device makes the texture again, and the next present fills it
    // even though the frame is said to be unchanged.
    paint(frame, 0x2108);
    push(SDL_EVENT_RENDER_DEVICE_RESET);
    OA_CHECK(window.pump(0));
    OA_CHECK(presented(window, frame, false) == expected(frame));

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
    for (Size invalid : {Size{0, 600}, Size{600, 0}, Size{-1, 480}, Size{320, -1}}) {
        window.resize(invalid);
        OA_CHECK((window.size() == Size{799, 601}));
    }
    const auto desktop = window.display().desktop.size;
    OA_CHECK(desktop.width > 0 && desktop.height > 0);
    window.resize({});
    OA_CHECK(window.size() == desktop);

    OA_CHECK(!SDL_CursorVisible());
    Frame cursor(17, 13);
    paint(cursor, 0x1084);
    OA_CHECK(window.show_cursor(&cursor));
    auto* shown = SDL_GetCursor();
    OA_CHECK(shown && shown != SDL_GetDefaultCursor());
    OA_CHECK(SDL_CursorVisible());
    OA_CHECK(!window.show_cursor(nullptr));
    OA_CHECK(!SDL_CursorVisible());
    OA_CHECK(window.show_cursor(&cursor));
    OA_CHECK(SDL_GetCursor() == shown);
    OA_CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
    window.close();
    OA_CHECK(SDL_GetCursor() == SDL_GetDefaultCursor());
    OA_CHECK(SDL_WasInit(SDL_INIT_GAMEPAD) == 0);
    OA_CHECK(SDL_WasInit(SDL_INIT_VIDEO) == SDL_INIT_VIDEO);
    window.open("New window", 640, 480);
    OA_CHECK(window.show_cursor(&cursor));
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
    const std::vector<std::string> words{"--game", "--game-dir", "--input-events"};
    facts.command_words = words;
    facts.headless = headless;
    facts.frame_limit = frames;
    facts.snapshot = snapshot;
    facts.input_events = input;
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

/// The installed button and the settings mark open the same dialog.
constexpr std::string_view kClickLines = "OA screen oa_settings\nOA screen mainmenu1\n";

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
        const bool clicked = button == "left";
        constexpr std::string_view exit_line = "Exit was clicked: the game ends.\n";
        OA_CHECK((out.find(exit_line) != std::string::npos) == clicked);
        OA_CHECK(out.find(exit_line) == out.rfind(exit_line));
        if (clicked && !headless)
            OA_CHECK(out.ends_with("The run ended after 0 of 2 frames: no snapshot is written.\n"));
        OA_CHECK(std::filesystem::exists(shot) == (headless || !clicked));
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
        input, R"({"steps":[{"frame":1,"events":[{"kind":"pad_down","button":"start"}]}]})"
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
    write_bytes(input, R"({"steps":[{"frame":1,"events":[
        {"kind":"pad_down","button":"start"},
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

// A full-size canvas over a tiny picture. Exercise the same switch with and
// without SDL. Cancelling the first question must leave the menu running.
void the_menu_switches_only_after_confirmation() {
    namespace settings = oa::ui::settings;
    using oa::kingdoms::app::stand_in::picture_menu_text;
    const ControlsFolder folder;
    const auto root = folder.path();
    const auto input = root / "switch.json";
    const auto panel = picture_menu_text(0, 0, 640, 480, 1, "Knobs.gaf", "Knob");
    write_bytes(root / "guis" / "mainmenu.gui", panel);
    write_bytes(root / "guis" / "f2menusingleplayer.gui", panel);
    write_bytes(
        input,
        R"({"menu":"mainmenu","steps":[)"
        R"({"frame":2,"events":[{"kind":"pad_down","button":"start"}]},)"
        R"({"frame":3,"events":[{"kind":"finger_down","x":410,"y":224},)"
        R"({"kind":"finger_up","x":410,"y":224}]},)"
        R"({"frame":4,"events":[{"kind":"pad_down","button":"a"},{"kind":"pad_down","button":"b"}]},)"
        R"({"frame":5,"events":[{"kind":"key_down","scancode":41,"keycode":27}]},)"
        R"({"frame":6,"events":[{"kind":"finger_down","x":585,"y":103}]},)"
        R"({"frame":7,"events":[{"kind":"pad_down","button":"b"}]},)"
        R"({"frame":8,"events":[{"kind":"key_down","scancode":79,"keycode":1073741903},)"
        R"({"kind":"pad_down","button":"a"}]},)"
        R"({"frame":9,"events":[{"kind":"key_down","scancode":41,"keycode":27}]},)"
        R"({"frame":10,"events":[{"kind":"finger_down","x":6,"y":384}]},)"
        R"({"frame":11,"events":[{"kind":"pad_down","button":"b"}]},)"
        R"({"frame":12,"events":[{"kind":"key_down","scancode":44,"keycode":32}]},)"
        R"({"frame":13,"events":[{"kind":"pad_down","button":"right"}]},)"
        R"({"frame":14,"events":[{"kind":"key_down","scancode":40,"keycode":13}]}]})"
    );
    int switches = 0;
    settings::SwitchHooks hooks;
    hooks.request.both_installed = true;
    hooks.request.playing = settings::GameShown::kingdoms;
    hooks.context = &switches;
    hooks.press = [](void* count, oa::ui::library::GameSlot game) {
        OA_CHECK(game == oa::ui::library::GameSlot::totala);
        ++*static_cast<int*>(count);
        return true;
    };
    settings::set_switch_hooks(hooks);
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
    const auto wrapped = narrow_header.size() + (83 * 320 + 292) * 3;
    OA_CHECK(bytes.size() >= wrapped + 3 && bytes.compare(wrapped, 3, std::string(3, '\0')) == 0);
    write_bytes(main_menu, panel);
    OA_CHECK(lit(1, 28, 406));
    OA_CHECK(lit(1, 564, 82));
    OA_CHECK(lit(1, 612, 82));
    OA_CHECK(!lit(1, 612, 400));
    OA_CHECK(!lit(1, 414, 226));
    OA_CHECK(lit(2, 414, 226));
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
            "OA screen oa_confirm_switch\n"
            "OA screen mainmenu\n"
            "OA screen oa_confirm_switch\n"
        ));
    };
    run(true);
#ifdef OA_KINGDOMS_TEST_WINDOW
    run(false);
#endif
    settings::set_switch_hooks({});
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
    OA_CHECK(out.find("text \"v4.0BB\"") != std::string::npos);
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

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        missing_options_artwork();
        return oa::test::check_exit_status();
    }
    edition_selection();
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
        "--game",
        "--game-dir",
        "--skip-intro",
        "--mute",
        "--preferences-file",
        "--headless-check",
        "--frames",
        "--snapshot",
        "--input-events",
        "--terrain",
        "--match-ticks",
        "--seed",
        "--trace-digest",
        "--give-orders",
        "--resolution",
        "--play-demo",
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
        " asks yet. This start takes only --game, --game-dir, --skip-intro, --mute, "
        "--preferences-file, --headless-check, --frames, --snapshot, --input-events, --terrain, "
        "--match-ticks, --seed, --trace-digest, --give-orders, --resolution, --play-demo, --host "
        "and --join.";
    for (const char* word : {"--mod", "--content", "--record", "--trace-units"}) {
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
        const int none = oa::kingdoms::app::start_from_command_line(facts);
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
    auto listed_options = honoured;
    listed_options.push_back("--host");
    listed_options.push_back("--join");
    const auto listed = oa::kingdoms::app::honoured_options();
    OA_CHECK(std::vector<std::string>(listed.begin(), listed.end()) == listed_options);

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
    the_menu_switches_only_after_confirmation();
    an_input_file_it_cannot_follow_is_named();
    the_cursor_is_drawn_at_the_pointer();
#ifdef OA_KINGDOMS_TEST_WINDOW
    movie_devices();
    the_window_shows_the_frame();
    the_window_opens_and_releases_gamepads();
    a_close_request_ends_the_events();
    the_bars_are_black();
    visual_choices_reach_the_window();
#endif
    return oa::test::check_exit_status();
}
