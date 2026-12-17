// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "input_script.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/screens_endgame.hpp"

#include <string>
#include <vector>

namespace oa::kingdoms::data::defs_sides {
struct SideTable;
}

namespace oa::kingdoms::app {

/// Carries the lobby's populated controls and settings back to skirmish setup.
/// No window on the old battle desktop is needed after the handoff.
class ResultRoom {
  public:

    /// Retains the selected map for the setup list.
    ResultRoom(const AssetStore& files, std::string map, std::vector<std::string>& reports);

    /// Fills the lobby's panel from the match before its player store goes away.
    void fill(
        netgame::lobby::BattleRoomMenu& menu,
        formats::gui::Widget& root,
        const KingdomsGame& game,
        const KingdomsMatchSettings& rules,
        const ui::screens_endgame::ResultHooks& hooks,
        MenuInput& input
    );

    /// The installed room, with the completed match's names, colours and rules.
    formats::gui::Widget panel{};
    KingdomsMatchSettings settings{};
    std::string map;

    /// Updates the lobby's map, side names and team symbols from setup.
    void show_choices(
        formats::gui::Widget& shown,
        const std::string& selected,
        const SkirmishSides& seats,
        const data::defs_sides::SideTable& sides
    );

  private:

    const AssetStore& files;
    std::vector<std::string>& reports;
};

} // namespace oa::kingdoms::app
