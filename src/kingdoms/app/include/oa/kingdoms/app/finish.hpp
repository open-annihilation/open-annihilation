// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <memory>
#include <string>

namespace oa {
class AssetStore;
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
/// References belong to the running game. The picture is its own, and excludes the pointer.
struct MatchFinish {
    KingdomsGame& game;
    const sim::scenario::mission_state::Mission& mission;
    const KingdomsMatchSettings& rules;
    void* players{};
    const KingdomsPlayerInfo& (*resolve)(void*, oa_ref32){};
    std::shared_ptr<MenuInput> desktop{};
    present::surface::Frame picture{0, 0};
    std::string map{};
    bool victory{};
    /// True for a battle the War Room launched, whose scores lead back there.
    bool launched_online{};
};

} // namespace oa::kingdoms::app
