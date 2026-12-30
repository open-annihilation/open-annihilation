// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The run of the games: which game a launch plays, the first set-up and the
// picker before it, and one game after another in one process.
#pragma once

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/game_files/kingdoms_start.hpp"
#include "oa/app/shell/battle_renderer.hpp"
#include "oa/app/shell/frame_policy.hpp"
#include "oa/app/shell/game_starts.hpp"
#include "oa/app/shell/start_options.hpp"
#include "oa/app/startup/game_library.hpp"
#include "oa/app/startup/game_locate.hpp"
#include "oa/app/startup/opened_files.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>

namespace oa::app {

struct GameTurn;

/// How a game's start ended.
struct TurnEnd {
    /// What the loop does next.
    enum class Kind : uint8_t {
        played, ///< the game ran and closed with `status`
        other,  ///< its own screen chose `other`, which plays in its place
        left,   ///< nothing more runs, and the program ends with `status`
    };
    Kind kind{Kind::played};
    int status{};
    GameId other{};
};

/// One game, as the run loop sees it. What differs between the games' turns
/// is data and functions here, so the loop asks no game which it is.
struct RunRow {
    /// Fills what its menus and Settings read of the services: the profile, the
    /// player's folder, the other game's folder and the settings. Null for a
    /// game whose own shell keeps them.
    void (*bind_menu)(GameTurn& turn){};
    /// Settles the folder and the words its start is given.
    void (*place)(GameTurn& turn){};
    /// Starts it, and returns when it closes or gives the turn up.
    TurnEnd (*start)(GameTurn& turn){};
};

/// The renderer a start draws its battle with, kept while the game plays.
class StartBattle {
  public:

    StartBattle() = default;
    virtual ~StartBattle() = default;
    StartBattle(const StartBattle&) = delete;
    StartBattle& operator=(const StartBattle&) = delete;

    /// Returns the renderer the start is given.
    ///
    /// @return the renderer, or null for a run that draws no battle
    [[nodiscard]] virtual BattleRendererChoice* renderer() noexcept = 0;
};

/// What the program gives the run of its games: the command line, and what
/// only the program can say or make.
struct RunRequest {
    StartOptions& parsed;              ///< the command line; each turn plays a copy
    std::span<const GameStart> starts; ///< the games this build can start
    const FramePolicy& frames;         ///< how a window opened before a game is sized
    int argc{};
    char** argv{};
    bool lists_content{}; ///< the run lists the content of a game and sets nothing up
    /// The usual game, whose own shell is the program's.
    RunRow usual{};
    void* program{}; ///< passed to the functions below, and read by `usual`
    /// Puts away what belongs to the usual game alone while another plays.
    void (*set_usual_aside)(void* program){};
    /// Reads the renderer a start draws its battle with, and takes the
    /// command line's words for it out of those the game checks.
    std::unique_ptr<StartBattle> (*battle)(void* program, StartOptions& options){};
    /// Returns what network play's options say of a start.
    game_files::NamedStartRoom (*room)(){};
};

/// What every turn of the run loop shares: the launch, and what outlives a game.
struct RunLoop {
    const RunRequest& request;
    GameLibrary& games;
    OpenedFiles& opened;
    std::array<RunRow, game_count> rows{}; ///< each game's part, indexed by GameId
    bool forced{};                         ///< the command line named the game
    bool profile{};                        ///< the launch reads and writes the player's preferences
    bool attended{};                       ///< someone is there to answer
    bool ask{};                            ///< the picker was shown
    bool demo{};                           ///< the launch plays a demo
    bool scripted_choice{};                ///< a script answered the picker
};

/// One turn of the run loop: a game, started and played until it closes.
struct GameTurn {
    const RunLoop& loop;
    StartOptions options; ///< this start's copy of the command line
    bool switched{};      ///< the player came here from another game
    bool taken_over{};    ///< it plays in place of the game the turn began with
    std::optional<std::filesystem::path> player_files{}; ///< the player's folder its menus name
};

/// Returns a run's exit status: under --check-game-files, the Game files
/// check's verdict on it.
///
/// @param options the parsed command line
/// @param status the run's status so far
/// @return the status the process ends with
[[nodiscard]] int game_files_status(const StartOptions& options, int status);

/// Plays the games of one launch, one after another, until the player quits.
///
/// @param request the command line and what the program gives
/// @return the program's exit status
/// @throws std::runtime_error when a game cannot be started or played
[[nodiscard]] int run_games(const RunRequest& request);

} // namespace oa::app
