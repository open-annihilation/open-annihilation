// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab over a Kingdoms run: the run's answers to the questions of
// oa/app/brain_lab_desk/hooks.hpp, the ticks a watched battle spends, and
// what the run's screens and its input ask of the lab. A build without the
// platform layer has no lab: every function here then does nothing.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::kingdoms::app {

struct Runtime;

/// Said when Save or Load is pressed in a lab battle's menu.
inline constexpr std::string_view brain_lab_no_saves =
    "A Brain Lab battle cannot be saved or loaded. Use replay in its panels to go back to a "
    "moment.";

namespace runtime_calls {

/// Tells whether the battle on screen is Brain Lab's.
///
/// @param runtime the run
[[nodiscard]] bool brain_lab_running(const Runtime& runtime);

/// Runs the lab once a frame: a match that is due, the reloads, the run to a
/// tick and the match's end. Call it while no dialog or results show.
///
/// @param[in,out] runtime the run
void advance_brain_lab(Runtime& runtime);

/// Opens the lab's setup over the Library.
///
/// @param[in,out] runtime the run, at its main menu
/// @param first_brain the first seat's brain, or empty for the game's own
///     computer player
/// @return false when it cannot open
bool open_brain_lab(Runtime& runtime, std::string_view first_brain);

/// Notes that the battle on screen goes. The battle's teardown calls it.
///
/// @param[in,out] runtime the run
void forget_brain_lab(Runtime& runtime);

/// Plays the lab's battle again from its start.
///
/// @param[in,out] runtime the run, with a lab battle on screen
void restart_brain_lab(Runtime& runtime);

/// Takes one of the lab's own keys.
///
/// @param[in,out] runtime the run
/// @param action the action's id
/// @return true when a lab battle runs and the action is the lab's
bool take_brain_lab_action(Runtime& runtime, std::string_view action);

/// Tells whether the lab's setup shows, which the map browser opens over.
///
/// @param runtime the run
[[nodiscard]] bool brain_lab_setup_open(const Runtime& runtime);

/// Returns the map the lab's setup plays.
///
/// @param runtime the run
/// @return the map, or empty without a setup
[[nodiscard]] std::string brain_lab_map(const Runtime& runtime);

/// Hands the lab's setup the map the browser chose.
///
/// @param[in,out] runtime the run
/// @param map the map, as the skirmish map list names it
void choose_brain_lab_map(Runtime& runtime, const std::string& map);

/// Returns the slot of the unit the lab's inspector shows.
///
/// @param runtime the run
/// @return the slot, or 0 for none
[[nodiscard]] uint16_t brain_lab_inspected(const Runtime& runtime);

} // namespace runtime_calls

} // namespace oa::kingdoms::app
