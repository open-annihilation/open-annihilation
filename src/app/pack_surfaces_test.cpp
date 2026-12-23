// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game with the example graphics pack, whose model
// lists surfaces. The game draws two commanders of different owners in Full
// 3D's default view and checks the colours it reads back, with the model's
// own pictures and then with one piece kept as the commander's own, and then
// draws them in its turned view; this program checks what the game said of
// the pack's model.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "spawn_game_check.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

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
    // What the game measured and what it held of the packs goes to this
    // test's log, whether it passed or not.
    for (std::size_t start = 0; start < said.size();) {
        const std::size_t end = std::min(said.find('\n', start), said.size());
        const std::string line = said.substr(start, end - start);
        if (line.find("pack surfaces: ") != std::string::npos ||
            line.find("graphics packs for ") != std::string::npos)
            std::cout << line << '\n';
        start = end + 1;
    }
    // The game names the pack's model each time the pack changed or another
    // renderer read it, and it was drawn: in Full 3D without its surfaces,
    // with them, without them again, with a kept piece, and with its surfaces
    // for the turned view; in Software whole and as its model alone; in
    // Hardware 2D; in Software for the thirty; and in Full 3D for the thirty.
    const std::string drawn =
        "graphics pack example-units: objects3d/armcom.3do: drawn from the pack's model";
    std::size_t times = 0;
    for (std::size_t at = said.find(drawn); at != std::string::npos; at = said.find(drawn, at + 1))
        ++times;
    OA_CHECK(times == 10);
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
    // The turned view showed them too, drawn by the processor where the
    // machine has no graphics device and by the card where it has one.
    for (const char* commander : {": commander 0 of team ", ": commander 1 of team "})
        OA_CHECK(
            said.find(std::string("pack surfaces: turned, by the processor") + commander) !=
                std::string::npos ||
            said.find(std::string("pack surfaces: turned, by the card") + commander) !=
                std::string::npos
        );
    // It timed thirty of the pack's commanders in the turned view, and the
    // same thirty once the pack was gone.
    OA_CHECK(
        said.find("pack surfaces: thirty commanders turned with the pack") != std::string::npos
    );
    OA_CHECK(
        said.find("pack surfaces: thirty commanders turned without the pack") != std::string::npos
    );
    // Software and Hardware 2D drew both commanders from the pack's model,
    // finished, being built and damaged, and nothing else of the pack.
    for (const char* line : {
             "pack surfaces: Software, finished: commander 0 of team ",
             "pack surfaces: Software, finished: commander 1 of team ",
             "pack surfaces: Software, being built: commander 0 of team ",
             "pack surfaces: Software, being built: commander 1 of team ",
             "pack surfaces: Software, damaged: commander 0 of team ",
             "pack surfaces: Software, damaged: commander 1 of team ",
             "pack surfaces: Hardware 2D, finished: commander 0 of team ",
             "pack surfaces: Hardware 2D, finished: commander 1 of team ",
             "pack surfaces: Hardware 2D, being built: commander 0 of team ",
             "pack surfaces: Hardware 2D, being built: commander 1 of team ",
             "pack surfaces: Hardware 2D, damaged: commander 0 of team ",
             "pack surfaces: Hardware 2D, damaged: commander 1 of team ",
             "pixels, all by a replaced unit",
             "pack surfaces: Hardware 2D in place of Full 3D draws the pack's model",
             "pack surfaces: Software draws the whole pack as its model alone",
             "inside the building's bright square, the largest channel difference: mean ",
             "pack surfaces: Hardware 2D's battlefield is Software's, pixel for pixel",
             // The model's file and its two pictures of 64 by 64, and no
             // other part of the pack, are held for these renderers.
             "graphics packs for software: 1 models of ",
             "graphics packs for hardware-2d: 1 models of ",
             " bytes, pictures of 32768 bytes, materials of 0 bytes, 0 suns, 0 effect lists, "
             "0 shader sources",
             "pack surfaces: thirty commanders in Software with the pack: ",
             "pack surfaces: thirty commanders in Software without the pack: 0 drawn",
         })
        OA_CHECK(said.find(line) != std::string::npos);
    // Full 3D holds the whole pack: its eight pictures, the ground among them.
    OA_CHECK(said.find("graphics packs for full-3d: 1 models of ") != std::string::npos);
#endif
    return oa::test::check_exit_status();
}
