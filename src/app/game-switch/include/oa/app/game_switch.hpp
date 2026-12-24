// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing a game, and what a switch from one game to the other is allowed
// to do. The switch stays in this process: it never starts another program.
// Each game's floating-point mode is set when that game becomes active.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace oa::app {

/// Which game is running, or is about to run.
enum class GameId : uint8_t {
    totala,   ///< Total Annihilation
    kingdoms, ///< Total Annihilation: Kingdoms
};

/// How a start picks its game.
enum class StartChoice : uint8_t {
    totala,   ///< play Total Annihilation
    kingdoms, ///< play Total Annihilation: Kingdoms
    ask,      ///< both installs are present and nobody has chosen yet
};

/// Picks the game a start plays.
///
/// The command line wins when it names totala or kingdoms. Otherwise the
/// remembered game wins. When neither is set, both installs are present and
/// someone is there to answer, the start asks. A run nobody is watching
/// does not ask, and plays Total Annihilation.
///
/// @param command_line the word `--game` was given; empty when it was not
/// @param remembered the game played last, or nullopt when none is stored
/// @param both_installed both games have a usable folder
/// @param attended someone is there to answer a question
/// @return the game to play, or `ask`
[[nodiscard]] StartChoice choose_start(
    std::string_view command_line,
    std::optional<GameId> remembered,
    bool both_installed,
    bool attended
) noexcept;

/// Sets the calling thread's floating-point mode to the one `game` plays at.
///
/// Both games round every double operation to a 53-bit significand, so a
/// battle ends the same on every processor. On x86's older floating-point
/// unit that is a setting, which this makes again; elsewhere each operation
/// already rounds to its own width. The game this records as active becomes
/// `game`.
///
/// @param game the game becoming active
void apply_float_mode(GameId game) noexcept;

/// Reports whether the calling thread is in the mode `game` plays at.
///
/// @param game the game
/// @return true when `game` is the active one and the thread rounds double
/// operations to a 53-bit significand
[[nodiscard]] bool float_mode_is_active(GameId game) noexcept;

/// The game the floating-point mode was last set for. A process starts on
/// Total Annihilation.
///
/// @return the active game
[[nodiscard]] GameId active_game() noexcept;

} // namespace oa::app
