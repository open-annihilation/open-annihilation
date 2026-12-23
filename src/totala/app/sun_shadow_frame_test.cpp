// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game and reads the mask and the brightness that
// frame published. Full 3D lays a mask, including where no card opened. A
// Kingdoms frame does the same when that game is installed.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "spawn_game_check.hpp"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

const char* argument_after(int argc, char** argv, const char* flag) {
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::strcmp(argv[index], flag) == 0)
            return argv[index + 1];
    }
    return nullptr;
}

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::string line;
    for (char letter : text) {
        if (letter == '\n') {
            lines.push_back(line);
            line.clear();
        } else if (letter != '\r') {
            line.push_back(letter);
        }
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

const std::string* first_line(const std::vector<std::string>& lines, const std::string& prefix) {
    for (const std::string& line : lines) {
        if (line.starts_with(prefix))
            return &line;
    }
    return nullptr;
}

int number_after(const std::string& line, const char* key) {
    const auto at = line.find(key);
    if (at == std::string::npos)
        return -1;
    return std::atoi(line.c_str() + at + std::strlen(key));
}

void show_shadow_lines(const std::string& text) {
    for (const std::string& line : split_lines(text)) {
        if (line.starts_with("sun shadow"))
            std::cerr << line << '\n';
    }
}

// A line is "sun shadow <picture> <width>: <kind> ...". The width is the
// battlefield inside the window, so the check does not pin one width.
const std::string* kind_line(
    const std::vector<std::string>& lines, const char* picture, const char* kind, bool present
) {
    const std::string prefix = std::string("sun shadow ") + picture + " ";
    const std::string label = std::string(": ") + kind;
    for (const std::string& line : lines) {
        if (!line.starts_with(prefix))
            continue;
        const auto colon = line.find(": ");
        if (colon == std::string::npos || line.compare(colon, label.size(), label) != 0)
            continue;
        if (colon + label.size() < line.size() && line[colon + label.size()] != ' ' &&
            line[colon + label.size()] != '\0')
            continue;
        const bool missing = line.find(" missing") != std::string::npos;
        if (present == missing)
            continue;
        return &line;
    }
    return nullptr;
}

bool sample_present(const std::vector<std::string>& lines, const char* picture, const char* kind) {
    const std::string* line = kind_line(lines, picture, kind, true);
    return line != nullptr && line->find(" mask ") != std::string::npos;
}

int sample_mask(const std::vector<std::string>& lines, const char* picture, const char* kind) {
    const std::string* line = kind_line(lines, picture, kind, true);
    if (line == nullptr)
        return -1;
    return number_after(*line, "mask ");
}

int sample_brightness(
    const std::vector<std::string>& lines, const char* picture, const char* kind
) {
    const std::string* line = kind_line(lines, picture, kind, true);
    if (line == nullptr)
        return -1;
    return number_after(*line, "brightness ");
}

void require_wide(const std::vector<std::string>& lines, const char* picture) {
    const std::string* line = kind_line(lines, picture, "wide", true);
    OA_CHECK(line != nullptr);
    if (line == nullptr)
        return;
    // A later wide frame may be the one whose cell grew. Take the grown one.
    for (const std::string& candidate : lines) {
        if (!candidate.starts_with(std::string("sun shadow ") + picture + " "))
            continue;
        if (candidate.find(": wide ") == std::string::npos)
            continue;
        if (number_after(candidate, "cell ") > 16)
            line = &candidate;
    }
    const int cell = number_after(*line, "cell ");
    const int columns = number_after(*line, "columns ");
    const int rows = number_after(*line, "rows ");
    const int draw = number_after(*line, "draw ");
    OA_CHECK(draw == 1);
    OA_CHECK(cell > 16);
    OA_CHECK(columns >= 1);
    OA_CHECK(columns <= 128);
    OA_CHECK(rows >= 1);
    OA_CHECK(rows <= 128);
}

void require_shadows_dropped(const std::vector<std::string>& lines, const char* picture) {
    const std::string* line = nullptr;
    for (const std::string& candidate : lines) {
        if (!candidate.starts_with(std::string("sun shadow ") + picture + " "))
            continue;
        if (candidate.find(": shadows ") == std::string::npos)
            continue;
        const int before = number_after(candidate, "shadows ");
        const auto second = candidate.find(' ', candidate.find("shadows ") + 8);
        const int after = second == std::string::npos ? -1 : std::atoi(candidate.c_str() + second);
        if (before > 0 && after == 0)
            line = &candidate;
    }
    OA_CHECK(line != nullptr);
}

void require_frame(const std::vector<std::string>& lines, const char* picture) {
    require_wide(lines, picture);
    require_shadows_dropped(lines, picture);
    OA_CHECK(sample_present(lines, picture, "unit flat"));
    OA_CHECK(sample_present(lines, picture, "building flat"));
    OA_CHECK(sample_present(lines, picture, "tree flat"));
    const bool slope = sample_present(lines, picture, "unit slope") ||
                       sample_present(lines, picture, "building slope") ||
                       sample_present(lines, picture, "tree slope");
    OA_CHECK(slope);
    const int unit_mask = sample_mask(lines, picture, "unit flat");
    const int building_mask = sample_mask(lines, picture, "building flat");
    const int tree_mask = sample_mask(lines, picture, "tree flat");
    OA_CHECK(unit_mask == 0 || building_mask == 0 || tree_mask == 0);
    const int unit_brightness = sample_brightness(lines, picture, "unit flat");
    const int building_brightness = sample_brightness(lines, picture, "building flat");
    OA_CHECK(unit_brightness >= 0 && unit_brightness <= 255);
    OA_CHECK(building_brightness >= 0 && building_brightness <= 255);
    OA_CHECK(tree_mask >= 0 && tree_mask <= 255);
}

void require_timing(const std::vector<std::string>& lines) {
    // lay_out_match(1920, 1080) keeps the HUD, so the mask's view is the
    // battlefield inside that window. The line names both.
    const std::string* line = nullptr;
    for (const std::string& candidate : lines) {
        if (candidate.find(": lay ") != std::string::npos &&
            candidate.find("window 1920x1080") != std::string::npos)
            line = &candidate;
    }
    OA_CHECK(line != nullptr);
    if (line == nullptr)
        return;
    OA_CHECK(number_after(*line, "lay ") >= 0);
    OA_CHECK(number_after(*line, "mask ") > 0);
    OA_CHECK(number_after(*line, "card ") > 0);
    OA_CHECK(number_after(*line, "casters ") > 0);
    OA_CHECK(number_after(*line, "posed ") > 0);
}

void require_readback(const std::vector<std::string>& lines) {
    const std::string* none = first_line(lines, "sun shadow readback: no device");
    const std::string* moved = first_line(lines, "sun shadow readback: moved ");
    OA_CHECK(none != nullptr || moved != nullptr);
}

void write_preferences(const std::filesystem::path& path, bool sun) {
    std::ofstream out(path, std::ios::binary);
    out << "open-annihilation-preferences 1\n"
        << "\"open-annihilation.update-check\" \"never\"\n"
        << "\"open-annihilation.content-updates\" \"never\"\n";
    if (sun)
        out << "\"open-annihilation.sun-shadows\" \"1\"\n";
    OA_CHECK(static_cast<bool>(out));
}

/// Runs the game without a screen or sound, and with the sun's shadows.
///
/// @param light the game plays as on a light machine
std::vector<std::pair<std::string, std::string>> quiet_drivers(bool light) {
    return {
        {"OA_SUN_SHADOWS", "1"},
        {"OA_LIGHT_MACHINE", light ? "1" : "0"},
        {"SDL_AUDIO_DRIVER", "dummy"},
        {"SDL_VIDEO_DRIVER", "dummy"},
    };
}

/// A light machine lays no sun shadow, whatever the player's setting, and
/// keeps the shadows drawn as pictures.
///
/// @param lines what the run printed
/// @param picture the picture's name in them
void require_no_shadow(const std::vector<std::string>& lines, const std::string& picture) {
    const std::string prefix = "sun shadow " + picture;
    int frames = 0;
    for (const std::string& line : lines) {
        if (!line.starts_with(prefix))
            continue;
        if (line.find(" draw ") != std::string::npos) {
            ++frames;
            OA_CHECK(number_after(line, " draw ") == 0);
        }
        const auto drawn = line.find(": shadows ");
        if (drawn == std::string::npos)
            continue;
        const int before = number_after(line, "shadows ");
        const auto second = line.find(' ', drawn + 10);
        OA_CHECK(before > 0);
        OA_CHECK(second != std::string::npos && std::atoi(line.c_str() + second) == before);
    }
    OA_CHECK(frames > 0);
}

/// A Kingdoms battle's turned view draws the sun's shadows too.
///
/// @param game the program
/// @param data the Kingdoms folder
/// @param scratch takes what the run writes
/// @param preferences the run's preferences file, written here
/// @param data_dir the run's own data folder; empty for the player's
/// @param light the game plays as on a light machine
void check_kingdoms(
    const std::filesystem::path& game,
    const std::filesystem::path& data,
    const std::filesystem::path& scratch,
    const std::filesystem::path& preferences,
    const std::filesystem::path& data_dir,
    bool light
) {
    write_preferences(preferences, true);
    const std::filesystem::path snapshot = scratch / "kingdoms-snapshot.ppm";
    oa::app::GameLaunch launch;
    launch.game = game;
    launch.args = {
        "--game",
        "kingdoms",
        "--game-dir",
        data.string(),
        "--headless-check",
        "--terrain",
        "Abnar's Terrace",
        "--match-ticks",
        "100",
        "--seed",
        "7",
        "--give-orders",
        "--renderer=full-3d",
        "--check-live-renderer",
        "--snapshot",
        snapshot.string(),
        "--resolution",
        "640x480",
        "--skip-intro",
        "--mute",
        "--user-folder",
        scratch.string(),
        "--preferences-file",
        preferences.string(),
    };
    launch.env = quiet_drivers(light);
    // Kingdoms takes no --data-dir. Its data folder is found from the home folder.
    if (!data_dir.empty())
        launch.env.emplace_back("HOME", data_dir.string());
    const int status = oa::app::run_game(launch);
    show_shadow_lines(launch.output);
    if (status != 0)
        std::cerr << launch.output;
    OA_CHECK(status == 0);
    // The split has to outlive the sample. A temporary would free the line
    // before the comparisons read it.
    const std::vector<std::string> lines = split_lines(launch.output);
    if (light) {
        require_no_shadow(lines, "kingdoms: ");
        return;
    }
    const std::string* line = first_line(lines, "sun shadow kingdoms: ");
    OA_CHECK(line != nullptr);
    if (line != nullptr) {
        OA_CHECK(number_after(*line, "draw ") == 1);
        OA_CHECK(number_after(*line, "casters ") > 0);
        OA_CHECK(number_after(*line, "mask ") == 0);
        OA_CHECK(number_after(*line, "columns ") >= 1);
        OA_CHECK(number_after(*line, "columns ") <= 128);
        OA_CHECK(number_after(*line, "rows ") >= 1);
        OA_CHECK(number_after(*line, "rows ") <= 128);
    }
}

} // namespace

int main(int argc, char** argv) {
    OA_CHECK(argc >= 3);
    if (argc < 3)
        return oa::test::check_exit_status();
#if defined(_WIN32)
    OA_CHECK(false);
#else
    const std::filesystem::path game(argv[1]);
    const std::filesystem::path data(argv[2]);
    const char* data_flag = argument_after(argc, argv, "--data-dir");
    const char* preferences_flag = argument_after(argc, argv, "--preferences-file");
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-sun-shadow-frame-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } guard{scratch};

    const std::filesystem::path preferences = preferences_flag != nullptr
                                                  ? std::filesystem::path(preferences_flag)
                                                  : scratch / "preferences.conf";
    const std::filesystem::path data_dir =
        data_flag != nullptr ? std::filesystem::path(data_flag) : std::filesystem::path{};

    bool light = false;
    for (int index = 3; index < argc; ++index)
        light = light || std::string_view(argv[index]) == "--light-machine";
    if (argc > 3 && std::string_view(argv[3]) == "--kingdoms") {
        check_kingdoms(game, data, scratch, preferences, data_dir, light);
        return oa::test::check_exit_status();
    }
    write_preferences(preferences, false);

    oa::app::GameLaunch launch;
    launch.game = game;
    launch.args = {
        "--game-dir",
        data.string(),
        "--check-live-renderer",
        "--skip-intro",
        "--mute",
        "--user-folder",
        scratch.string(),
        "--preferences-file",
        preferences.string(),
    };
    if (!data_dir.empty()) {
        launch.args.push_back("--data-dir");
        launch.args.push_back(data_dir.string());
    }
    launch.env = quiet_drivers(light);
    const int status = oa::app::run_game(launch);
    show_shadow_lines(launch.output);
    if (status != 0)
        std::cerr << launch.output;
    OA_CHECK(status == 0);
    const std::vector<std::string> lines = split_lines(launch.output);
    if (light) {
        require_no_shadow(lines, "full");
        return oa::test::check_exit_status();
    }
    require_frame(lines, "full");
    require_timing(lines);
    require_readback(lines);
#endif
    return oa::test::check_exit_status();
}
