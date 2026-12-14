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

/// How wide a floating-point result this game asks for.
enum class FloatMode : uint8_t {
    double_result,   ///< a double's 53-bit significand, which Total Annihilation
                     ///< plays at
    extended_result, ///< the wider significand Kingdoms plays at, on the older
                     ///< unit only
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

/// The floating-point mode `game` plays at.
///
/// @param game the game
/// @return a double's significand for Total Annihilation, and the wider one for
/// Kingdoms
[[nodiscard]] FloatMode float_mode_of(GameId game) noexcept;

/// Sets the calling thread's floating-point mode to the one `game` plays at.
///
/// Total Annihilation asks for a double's significand. Kingdoms asks for the
/// wider significand on x86's older floating-point unit, and records
/// that request everywhere else, where each operation already rounds to its
/// own width. The game this records as active becomes `game`.
///
/// @param game the game becoming active
void apply_float_mode(GameId game) noexcept;

/// Reports whether the calling thread is in the mode `game` plays at.
///
/// @param game the game
/// @return true when the last request was that game's mode and the thread is in
/// it
[[nodiscard]] bool float_mode_is_active(GameId game) noexcept;

/// The game the current precision was selected for. A process starts on Total
/// Annihilation.
///
/// @return the active game
[[nodiscard]] GameId active_game() noexcept;

/// Sets the calling thread's result precision. A mode outside FloatMode
/// leaves the precision alone.
///
/// @param mode the width to use
/// @return true when the requested width is in effect
[[nodiscard]] bool settle_float_mode(FloatMode mode) noexcept;

} // namespace oa::app
