// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The leader board the scorecard key shows over a battle.
#pragma once

#include "menu_controls.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace oa::kingdoms::app {

struct MatchSoftware;

/// The installed leader board screen and the rows it listed last.
struct LeaderBoardScreen {
    /// The screen as the game files hold it, read at the first fill.
    std::optional<formats::gui::Widget> file{};
    /// The rows and the previous leader, kept from one fill to the next.
    ui::ingame_menus::LeaderBoard board{};
    /// The description of the board last shown.
    std::string described{};
    /// A description of a change not yet reported; the caller takes it.
    std::string news{};
    /// Rows from the picture's top that the board reaches; 0 while hidden.
    int32_t bottom{};
    /// The board's other edges in the picture, the right one outside it.
    int32_t left{}, top{}, right{};

    /// @return whether a point of the picture is on the shown board
    [[nodiscard]] bool covers(int32_t x, int32_t y) const noexcept {
        return x >= left && x < right && y >= top && y < bottom;
    }
};

/// Fills the installed leader board from the match and draws it while it is shown.
///
/// Each call fills a fresh copy of the installed screen through
/// `ui_fill_leaderboard`. A control that names no font draws in the
/// text handler's default font, and a dark band lies behind the rows. A
/// change in what is shown leaves its description in `news`.
///
/// @param[in,out] screen installed screen, rows, last description and news
/// @param game scorecard switch, mission, sides and seats
/// @param clock_shown whether the game clock is displayed at the top
/// @param hooks player references, translations and the message list; `load_frame` is ignored
/// @param store the installation's files
/// @param[in,out] software the battle's display, whose frame is drawn into
/// @param[in,out] cache pictures and fonts read so far
/// @return empty on success or what could not be read or drawn
[[nodiscard]] std::string draw_leader_board(
    LeaderBoardScreen& screen,
    const KingdomsGame& game,
    bool clock_shown,
    const ui::ingame_menus::LeaderBoardHooks& hooks,
    AssetStore& store,
    MatchSoftware& software,
    PictureCache& cache
);

} // namespace oa::kingdoms::app
