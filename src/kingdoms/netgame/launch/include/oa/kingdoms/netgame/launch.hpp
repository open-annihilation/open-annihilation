// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live settings of a Kingdoms network game.
#pragma once

#include "oa/kingdoms/ui/frontend/lobby.hpp"

namespace oa::kingdoms::netgame::launch {

/// Returns the live network launch settings. The same block for the life of the process.
///
/// The match report reads the name stored here. A battle launched from the War
/// Room fills the block when it starts and clears it when it ends.
///
/// @return the settings block
[[nodiscard]] ui::frontend::FrontendMissionSetup* net_get_online_launch_block() noexcept;

} // namespace oa::kingdoms::netgame::launch
