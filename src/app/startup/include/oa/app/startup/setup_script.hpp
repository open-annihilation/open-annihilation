// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The input an --input-events file names for the picker and the setup's
// window, in place of a player's.
#pragma once

#include "input_events.hpp"

#include "oa/formats/json.hpp"

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::app {

/// What a script does in the setup's window.
struct SetupScript {
    std::vector<automation::InputEvent> events{};  ///< the presses, in order
    std::vector<automation::InputEvent> copying{}; ///< the presses while a copy is under way
    std::vector<std::filesystem::path> locate{};   ///< what each Locate is answered with, in order
    std::filesystem::path snapshot{}; ///< takes the last step's picture; empty for none
};

/// Reads one member of an --input-events file.
///
/// @param path the file; empty for none
/// @param name the member
/// @return the member, or nothing when the file or the member is not there
[[nodiscard]] std::optional<oa::formats::json::Json>
events_member(const std::filesystem::path& path, std::string_view name);

/// Reads the optional choice in the picker that precedes the game's own list
/// of scripted steps.
///
/// @param path the --input-events file; empty for none
/// @return the presses; empty without a choice
[[nodiscard]] std::vector<automation::InputEvent> choice_events(const std::filesystem::path& path);

/// The presses a script gives the setup's window, what each Locate finds and
/// where the last step's picture goes.
///
/// @param path the --input-events file; empty for none
/// @return the script, with no events when the file has none for the setup
[[nodiscard]] SetupScript setup_script(const std::filesystem::path& path);

} // namespace oa::app
