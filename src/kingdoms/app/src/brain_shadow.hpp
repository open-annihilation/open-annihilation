// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A brain beside the built-in player. Before each of the player's turns the
// brain plays the same turn on the same match, everything it changed is put
// back, and what both did is compared section by section.
#pragma once

#include "oa/kingdoms/app/brain_play.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <ostream>
#include <span>
#include <string>

namespace oa::kingdoms::app {

namespace match_calls {
struct Setup;
} // namespace match_calls

/// The brain a run seats beside every computer player, and what it compares.
struct BrainShadowChoice {
    /// An installed brain's id, or a brain folder. Empty seats none.
    std::string brain{};
    /// The sections to compare, separated by commas. Empty compares them all.
    std::string sections{};
    /// Where the logs of the first tick that differs are written, or empty.
    std::filesystem::path logs{};
};

/// The shadows of one match.
struct BrainShadows;

/// Frees the shadows of a match.
void destroy_brain_shadows(BrainShadows* shadows);

/// Deleter of the shadows. The type is complete only in the source file.
struct BrainShadowsDelete {
    /// @param shadows the shadows
    void operator()(BrainShadows* shadows) const { destroy_brain_shadows(shadows); }
};

/// Runs something that may change a running match, and puts the match back.
/// Loading a save tries its brains this way: a brain's start may write its
/// seat's tables, and the player may still keep the battle.
///
/// @param[in,out] match the running match
/// @param trial what to run
void try_in_match(match_calls::Setup& match, const std::function<void()>& trial);

/// Seats the chosen brain beside every built-in computer player.
///
/// @param[in,out] match the match, with its own brains already seated
/// @param sources what the match hands a brain
/// @param choice the brain and what to compare
/// @param out where a brain that could not be seated is named
void open_brain_shadows(
    match_calls::Setup& match,
    BrainMatchSources sources,
    const BrainShadowChoice& choice,
    std::ostream& out
);

/// Plays the shadow's turn for a seat whose built-in player is about to play,
/// and starts the log of that player. Does nothing for another seat, nor for a
/// passive seat of a mission, which the built-in player does not play.
///
/// @param[in,out] match the match
/// @param seat the seat
void shadow_turn_begins(match_calls::Setup& match, uint8_t seat);

/// Notes where a section begins, for the player whose turn it is.
///
/// @param[in,out] match the match
/// @param name the section, up to 15 characters
void shadow_section(match_calls::Setup& match, const char* name);

/// Logs something the turn hands on rather than keeps, for the player whose
/// turn it is.
///
/// @param[in,out] match the match
/// @param name what it is, up to 15 characters
/// @param unit the unit's position in the unit list, from 1, or 0
/// @param bytes what is handed on
void shadow_note(
    match_calls::Setup& match, const char* name, oa_ref32 unit, std::span<const uint8_t> bytes
);

/// Logs a unit script that the turn starts.
///
/// @param[in,out] match the match
/// @param unit the unit's position in the unit list, from 1
/// @param script the script's name
/// @param arguments what it is started with
void shadow_note_script(
    match_calls::Setup& match, oa_ref32 unit, const char* script, std::span<const int32_t> arguments
);

/// Compares both logs once the built-in player's turn is over.
///
/// @param[in,out] match the match
/// @param seat the seat
void shadow_turn_ends(match_calls::Setup& match, uint8_t seat);

/// Prints a line for each shadowed seat, and writes the logs the run asked for.
///
/// @param match the match
/// @param out where the lines go
void report_brain_shadows(const match_calls::Setup& match, std::ostream& out);

} // namespace oa::kingdoms::app
