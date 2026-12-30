// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' part of the run loop.
#pragma once

#include "oa/app/startup/run_games.hpp"

namespace oa::app {

/// Returns Kingdoms' menus, folder and start, as the run loop calls them.
///
/// @return the row
[[nodiscard]] RunRow kingdoms_row() noexcept;

} // namespace oa::app
