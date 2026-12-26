// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The input an --input-events file names for the setup's window, in place
// of a player's.
#pragma once

#include "input_events.hpp"

#include <filesystem>
#include <vector>

namespace oa::app {

/// What a script does in the setup's window.
struct SetupScript {
    std::vector<automation::InputEvent> events{};  ///< the presses, in order
    std::vector<automation::InputEvent> copying{}; ///< the presses while a copy is under way
    std::vector<std::filesystem::path> locate{};   ///< what each Locate is answered with, in order
    std::filesystem::path snapshot{}; ///< takes the last step's picture; empty for none
};

} // namespace oa::app
