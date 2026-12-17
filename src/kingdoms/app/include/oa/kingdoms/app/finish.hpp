// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.hpp"

#include <memory>
#include <string>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::present::surface {
class Frame;
}

namespace oa::kingdoms::sim::scenario::mission_state {
struct Mission;
}

namespace oa::kingdoms::app {
class MenuInput;

/// Opens the installed in-game desktop for a side's file prefix.
/// @param files the mounted game data
/// @param side the selected side's prefix
/// @return the desktop retained through the finish wait
[[nodiscard]] std::shared_ptr<MenuInput>
open_battle_desktop(const AssetStore& files, const std::string& side);

/// The match owner's handoff when play stops, before the finish wait begins.
/// References belong to the running game. The picture excludes the pointer.
struct MatchFinish {
    KingdomsGame& game;
    const sim::scenario::mission_state::Mission& mission;
    const KingdomsMatchSettings& rules;
    void* players{};
    const KingdomsPlayerInfo& (*resolve)(void*, oa_ref32){};
    std::shared_ptr<MenuInput> desktop{};
    const present::surface::Frame& picture;
    std::string map{};
    bool victory{};
};

} // namespace oa::kingdoms::app
