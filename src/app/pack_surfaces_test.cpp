// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game with the example graphics pack, whose model
// lists surfaces. The game draws two commanders of different owners in Full
// 3D's default view and checks the colours it reads back, with the model's
// own pictures and then with one piece kept as the commander's own; this
// program checks what the game said of the pack's model.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "spawn_game_check.hpp"

#include <cstddef>
#include <filesystem>
#include <iostream>
#include <string>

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
    const oa::app::GameFolder folder(oa::test::make_scratch_directory("oa-pack-surfaces-"));
    OA_CHECK(folder.written);
    oa::app::GameLaunch launch;
    launch.game = game;
    launch.args = folder.live_renderer_check(data);
    launch.env = {
        {"OA_PACK_SURFACES", example.string()},
        {"SDL_AUDIO_DRIVER", "dummy"},
        {"SDL_VIDEO_DRIVER", "dummy"},
    };
    const int status = oa::app::run_game(launch);
    if (status != 0)
        std::cerr << launch.output;
    OA_CHECK(status == 0);
    const std::string& said = launch.output;
    // The game names the pack's model each time the pack changed and was
    // drawn: without its surfaces, with them, without them again, and with a
    // kept piece.
    const std::string drawn =
        "graphics pack example-units: objects3d/armcom.3do: drawn from the pack's model";
    std::size_t times = 0;
    for (std::size_t at = said.find(drawn); at != std::string::npos; at = said.find(drawn, at + 1))
        ++times;
    OA_CHECK(times == 4);
    // It refuses it once, for the kept piece the commander has not got, in
    // one line that names the piece.
    const std::string refused = "the game's own model is drawn";
    const std::string lacking =
        "graphics pack example-units: objects3d/armcom.3do: the kept piece spinner is not a "
        "piece of the game's own model; the game's own model is drawn\n";
    const std::size_t refused_at = said.find(refused);
    OA_CHECK(refused_at != std::string::npos);
    OA_CHECK(said.find(refused, refused_at + 1) == std::string::npos);
    OA_CHECK(said.find(lacking) != std::string::npos);
    // Both commanders showed the pack's picture and their owners' colours,
    // and the frame without the surfaces came back.
    OA_CHECK(said.find("pack surfaces: commander 0 of team ") != std::string::npos);
    OA_CHECK(said.find("pack surfaces: commander 1 of team ") != std::string::npos);
    OA_CHECK(
        said.find("pack surfaces: the frame without surfaces is drawn as before") !=
        std::string::npos
    );
    // The kept piece was the commander's own, and showed its colours.
    OA_CHECK(
        said.find("pack surfaces: the kept piece head is the game's own: ") != std::string::npos
    );
    OA_CHECK(
        said.find("pack surfaces: a model that keeps a piece the commander lacks is not drawn") !=
        std::string::npos
    );
    OA_CHECK(
        said.find("pack surfaces: the kept piece shows the commander's own colours at ") !=
        std::string::npos
    );
#endif
    return oa::test::check_exit_status();
}
