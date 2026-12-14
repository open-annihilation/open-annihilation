// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The choices on the Kingdoms demo's main menu.
#pragma once

#include "oa/formats/hpi.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

/// Opens the data behind a demo button and returns the notice for the help line.
///
/// @param store the mounted demo
/// @param name the activated control
/// @param[out] reports the lines to show with the next frame
/// @return the notice, or empty for a control the demo does not handle
[[nodiscard]] std::string
demo_choice(const oa::AssetStore& store, std::string_view name, std::vector<std::string>& reports);

} // namespace oa::kingdoms::app
