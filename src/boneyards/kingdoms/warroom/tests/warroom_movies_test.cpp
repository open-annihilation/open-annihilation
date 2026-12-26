// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Crusades' movie screens in the running game. The program starts Kingdoms
// without a window, enters the War Room over a recorded Rover session and
// enters the Crusades as their console does; the war's end does the rest. It
// checks the screens the game goes through, the file it asks for and the
// picture on the screen.

#include "war_room_run.hpp"

#include <array>
#include <initializer_list>

namespace {

/// Gives the War Room the recorded session to play, as the command line does.
void take_replay_option(const char* file) {
    oa::app::ShellExtension shell{};
    oa_extension_init_kingdoms_warroom_shell(&shell);
    const oa::app::OptionValues values{&file, nullptr, [](void* arguments) {
                                           return *static_cast<const char**>(arguments);
                                       }};
    uint32_t effects = 0;
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", values, effects));
}

constexpr const char* kFetched = ".frd";
/// The installed map's territories: one letter each in a replay's first file.
constexpr std::size_t kTerritories = 313;

const std::string kToViewer = "Multiplayer screen byupdateconsole\n"
                              "Multiplayer screen byloginconsole\n"
                              "Multiplayer screen bywarconsole\n"
                              "Multiplayer screen bymetamovie\n"
                              "Multiplayer screen bymovieviewerdialogue\n";

/// Lays out the recorded session beside a war replay for the installed map:
/// every territory Honor's, then one taken by Terror at frame 3.
/// @return the recorded session's file
std::string session_beside_replay(const std::filesystem::path& folder) {
    const std::filesystem::path session = folder / "movies.replay";
    std::filesystem::copy_file(
        OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_crusades_movies.replay", session
    );
    std::ofstream file(folder / "war_replay0.frd", std::ios::binary);
    file << "1\n" << std::string(kTerritories, 'H') << "\n3 8200 T 0\n0 8200 T 0\n";
    return session.string();
}

/// The movies' clock: it moves with the frame, not with the machine, and far
/// enough that each frame is a whole step of a movie.
uint32_t movie_clock() {
    return static_cast<uint32_t>(script.frame) * 100;
}

const std::string kPointerAway = "{\"kind\":\"pointer_move\",\"x\":5,\"y\":205}";

/// Returns the steps into the Crusades, whose war ends at once. The pointer
/// waits beside the first line, out of sight.
std::vector<Step> war_ended() {
    auto steps = entered();
    steps.push_back(
        {kPointerAway, [](WarRoomSession& session) {
             OA_CHECK(session.enter_crusades({}) == oa::boneyards::ServiceResult::pending);
         }}
    );
    return steps;
}

/// Returns the bytes of whole rows of the last frame.
std::string_view rows_of(const Run& run, int32_t first_row, int32_t past_row) {
    const auto at = [](int32_t row) { return static_cast<std::size_t>(row) * kColumns * 3; };
    return std::string_view(run.picture).substr(at(first_row), at(past_row) - at(first_row));
}

/// While "The War is Over" shows, the screen holds that line alone on black.
void check_end_of_war(const std::filesystem::path& folder, const std::string& session) {
    auto steps = war_ended();
    wait(steps, 125);
    const Run run = play(folder, steps, session, kFetched, movie_clock);
    check_told(
        run,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bymetamovie\n"
    );
    const auto black = [](char level) { return level == '\0'; };
    OA_CHECK(run.requests.empty());
    OA_CHECK(std::ranges::all_of(rows_of(run, 0, 180), black));
    // The line's middle row shows it, and nothing where the pointer is.
    OA_CHECK(!std::ranges::all_of(rows_of(run, 205, 206).substr(100 * 3), black));
    for (int32_t row = 205; row < 225; ++row)
        OA_CHECK(std::ranges::all_of(rows_of(run, row, row + 1).substr(0, 40 * 3), black));
    OA_CHECK(std::ranges::all_of(rows_of(run, 260, kRows), black));
}

/// The war's replay follows, downloads from the war's address and plays to its
/// end with its map in the viewer. Ok opens the Crusades' map.
void check_replay(const std::filesystem::path& folder, const std::string& session) {
    struct Piece {
        const char* control{};
        int32_t x{};
        int32_t y{};
        int32_t width{};
        std::vector<uint16_t> samples{};
    };

    // The installed viewer stands at 10,10 in its file. Its map and buttons
    // move with the panel to the middle of the screen.
    constexpr int32_t dx = (kColumns - 486) / 2 - 10;
    constexpr int32_t dy = (kRows - 415) / 2 - 10;
    std::vector<Piece> pieces{
        {"LargeMap0", 69, 63, 0, {}},
        {"LargeMap1", 325, 63, 0, {}},
        {"LargeMap2", 69, 191, 0, {}},
        {"LargeMap3", 325, 191, 0, {}}
    };
    oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll{};
    auto steps = war_ended();
    wait(steps, 400);
    steps.push_back(
        {"", [&](WarRoomSession& played) {
             scroll = played.movies().scroll();
             for (const auto& picture : played.movies().pictures())
                 for (Piece& piece : pieces)
                     if (picture.control == piece.control) {
                         piece.width = picture.width;
                         piece.samples.assign(picture.samples.begin(), picture.samples.end());
                     }
         }}
    );
    const Run viewer = play(folder, steps, session, kFetched, movie_clock);
    check_told(viewer, kToViewer);
    // War 7's first file, whose last line ends the series.
    OA_CHECK((viewer.requests == std::vector<std::string>{"70.frd"}));
    OA_CHECK(scroll.position == 3 && scroll.last == 3);

    // Each opaque sample of the map is the pixel the player sees.
    std::size_t shown = 0;
    std::size_t wrong = 0;
    for (const Piece& piece : pieces)
        for (std::size_t i = 0; i < piece.samples.size(); ++i) {
            if (piece.samples[i] == oa::kingdoms::ui::screens_multiplayer::dialogue_clear_sample)
                continue;
            const int32_t row = dy + piece.y + static_cast<int32_t>(i) / piece.width;
            const int32_t column = dx + piece.x + static_cast<int32_t>(i) % piece.width;
            const auto at = static_cast<std::size_t>(row * kColumns + column) * 3;
            const auto level = [&](std::size_t channel) {
                return static_cast<unsigned char>(viewer.picture[at + channel]) >> 3;
            };
            ++shown;
            wrong += level(0) != (piece.samples[i] >> 10 & 31) ||
                             level(1) != (piece.samples[i] >> 5 & 31) ||
                             level(2) != (piece.samples[i] & 31)
                         ? 1
                         : 0;
        }
    OA_CHECK(shown == std::size_t{367} * 240 && wrong == 0);

    steps.push_back({click(dx + 434, dy + 388)});
    steps.push_back({kPointerAway});
    wait(steps, 2);
    const Run after = play(folder, steps, session, kFetched, movie_clock);
    // The test entered the Crusades without their map, so the first console shows for a frame.
    check_told(
        after, kToViewer + "Multiplayer screen bywarconsole\nMultiplayer screen bymetaconsole\n"
    );

    // Around the viewer stands an empty console, in the original game's own colours there.
    struct Place {
        std::size_t x, y;
        std::array<int, 3> levels;
    };

    for (const Place& place : std::initializer_list<Place>{
             {20, 20, {5, 4, 3}},
             {600, 30, {5, 5, 3}},
             {610, 240, {3, 2, 2}},
             {40, 460, {8, 7, 6}},
             {620, 470, {9, 9, 7}}
         }) {
        std::size_t at = (place.y * kColumns + place.x) * 3;
        for (const int level : place.levels)
            OA_CHECK(static_cast<unsigned char>(viewer.picture[at++]) >> 3 == level);
    }
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the Crusades' movie screens");
    const auto scratch = oa::test::make_scratch_directory("oa-kingdoms-war-movies");
    const std::string session = session_beside_replay(scratch);
    check_end_of_war(folder, session);
    check_replay(folder, session);
    std::filesystem::remove_all(scratch);
    return oa::test::check_exit_status();
}
