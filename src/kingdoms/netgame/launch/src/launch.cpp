// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live settings of a Kingdoms network game.

#include "oa/kingdoms/netgame/launch.hpp"

namespace oa::kingdoms::netgame::launch {
namespace {

ui::frontend::FrontendMissionSetup launch_block{};

} // namespace

ui::frontend::FrontendMissionSetup* net_get_online_launch_block() noexcept {
    return &launch_block;
}

} // namespace oa::kingdoms::netgame::launch
