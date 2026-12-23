// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game twice in one folder with the example graphics
// pack, for Full 3D and again for Software, the two at the same time. The
// first game opens Settings in a match with keys, turns the pack
// off, on and off again, and checks the frame after each OK. The second
// finds the pack still off and turns it on. This program checks what each
// game said and what the preferences file holds between and after them.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "spawn_game_check.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <thread>

namespace {

/// The lines the preferences file holds while the example pack is off, and
/// after it was turned on again.
constexpr std::string_view off_line = "\"open-annihilation.graphics-pack.example-units\" \"0\"";
constexpr std::string_view on_line = "\"open-annihilation.graphics-pack.example-units\" \"1\"";
/// The start of every line that would hold the example pack's switch.
constexpr std::string_view key_start = "\"open-annihilation.graphics-pack.example-units\"";

/// Reads a whole file.
///
/// @param path the file
/// @return its text, empty when it cannot be read
std::string file_text(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// Counts the times a text holds another.
///
/// @param text the text
/// @param part what is looked for
/// @return how often it is there
std::size_t times(const std::string& text, std::string_view part) {
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
        ++count;
    return count;
}

/// What two starts of the game in one folder said and stored.
struct Played {
    bool written{};        ///< the folder was made
    std::string before{};  ///< the preferences before the first start
    int first_status{};    ///< the first game's exit status
    std::string first{};   ///< what the first game said
    std::string between{}; ///< the preferences the first game left
    int second_status{};   ///< the second game's exit status
    std::string second{};  ///< what the second game said
    std::string after{};   ///< the preferences the second game left
};

#if !defined(_WIN32)
/// Starts the game twice in one new folder with the example pack.
///
/// @param data the installed game
/// @param game the program
/// @param example the pack's folder in the source tree
/// @param renderer "full-3d" or "software"
/// @return what both said and stored
Played play(
    const std::filesystem::path& data,
    const std::filesystem::path& game,
    const std::filesystem::path& example,
    const std::string& renderer
) {
    const oa::app::GameFolder folder(oa::test::make_scratch_directory("oa-pack-switch-"));
    Played played;
    played.written = folder.written;
    played.before = file_text(folder.preferences);
    // The first game: off, on and off again, each in the frame after OK.
    oa::app::GameLaunch launch;
    launch.game = game;
    launch.args = folder.live_renderer_check(data);
    launch.env = {
        {"OA_PACK_SWITCH", example.string()},
        {"OA_PACK_SWITCH_KEPT", "0"},
        {"OA_PACK_SWITCH_RENDERER", renderer},
        {"SDL_AUDIO_DRIVER", "dummy"},
        {"SDL_VIDEO_DRIVER", "dummy"},
    };
    played.first_status = oa::app::run_game(launch);
    played.first = launch.output;
    played.between = file_text(folder.preferences);
    // The second game starts in the same folder: the pack is installed and
    // still off, and the row turns it on.
    launch.env[1].second = "1";
    launch.output.clear();
    played.second_status = oa::app::run_game(launch);
    played.second = launch.output;
    played.after = file_text(folder.preferences);
    return played;
}
#endif

/// Checks what the two starts said and stored.
///
/// @param played the two starts
void check_played(const Played& played) {
    OA_CHECK(played.written);
    OA_CHECK(times(played.before, key_start) == 0);
    if (played.first_status != 0)
        std::cerr << played.first;
    OA_CHECK(played.first_status == 0);
    OA_CHECK(
        times(played.first, "pack switch: off, the next frame draws the game's own model") == 1
    );
    OA_CHECK(times(played.first, "pack switch: on, the next frame draws the pack's model") == 1);
    OA_CHECK(times(played.first, "pack switch: left off") == 1);
    // The game names the pack's model when it first draws from it.
    const std::string drawn =
        "graphics pack example-units: objects3d/armcom.3do: drawn from the pack's model";
    OA_CHECK(times(played.first, drawn) >= 1);
    // The file holds the choice alone: 0 for the pack that is off.
    OA_CHECK(times(played.between, off_line) == 1);
    OA_CHECK(times(played.between, key_start) == 1);

    if (played.second_status != 0)
        std::cerr << played.second;
    OA_CHECK(played.second_status == 0);
    OA_CHECK(
        times(
            played.second,
            "pack switch: after a restart the pack is off and the game's own model is drawn"
        ) == 1
    );
    OA_CHECK(times(played.second, "pack switch: on, the next frame draws the pack's model") == 1);
    OA_CHECK(times(played.second, drawn) >= 1);
    // The pack turned on again is stored as 1, once.
    OA_CHECK(times(played.after, on_line) == 1);
    OA_CHECK(times(played.after, key_start) == 1);
}

} // namespace

int main(int argc, char** argv) {
    OA_CHECK(argc == 4);
    if (argc != 4)
        return oa::test::check_exit_status();
#if defined(_WIN32)
    OA_CHECK(false);
#else
    // The installed game comes first and the program second, so the online
    // check does not read this driver as a runner that starts the game
    // itself. The driver gives the game a data folder and preferences of its own.
    const std::filesystem::path data(argv[1]);
    const std::filesystem::path game(argv[2]);
    const std::filesystem::path example(argv[3]);
    // Each renderer has a folder and preferences of its own. OA_CHECK is not
    // for two threads, so what the games said is checked once both are done.
    const std::array<std::string, 2> renderers{"full-3d", "software"};
    std::array<Played, 2> played;
    std::thread other([&] { played[1] = play(data, game, example, renderers[1]); });
    played[0] = play(data, game, example, renderers[0]);
    other.join();
    for (const Played& each : played)
        check_played(each);
#endif
    return oa::test::check_exit_status();
}
