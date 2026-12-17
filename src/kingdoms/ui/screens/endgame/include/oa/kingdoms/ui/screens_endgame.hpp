// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The result panel shared by all sides.
#pragma once

#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/media/video/show.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/options.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include <algorithm>
#include <string>

namespace oa::kingdoms::ui::screens_endgame {

#pragma pack(push, 1)

/// The two last-chapter outcomes are independent of the saved chapter number.
struct ResultPanel {
    frontend::screens::HelpPrefix panel{};
    int32_t mission{};
    uint8_t final_win{};
    uint8_t final_loss{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ResultPanel, 0x9f);
OA_ASSERT_OFFSET(ResultPanel, panel, 0);
OA_ASSERT_OFFSET(ResultPanel, mission, 0x99);
OA_ASSERT_OFFSET(ResultPanel, final_win, 0x9d);
OA_ASSERT_OFFSET(ResultPanel, final_loss, 0x9e);

/// Reads a fixed-width name, including one that fills the field.
template <size_t N>
std::string name_of(const char (&field)[N]) {
    return {field, std::find(field, field + N, '\0')};
}

/// Services of the running match. An unset service stops the game on use.
struct ResultHooks {
    void* context{};
    /// Resolves one seat's player information in the match store.
    const KingdomsPlayerInfo& (*player_info)(void*, oa_ref32 ref){};
    /// Returns the image handle for the given file, sequence, frame and flags.
    int32_t (*image)(void*, const char* file, const char* sequence, int32_t frame, int32_t flags){};
    /// Counts consecutive missions in the current campaign document.
    int32_t (*mission_count)(void*, oa_ref32 mission){};
    /// Returns the selected book of the current player.
    frontend::LobbyBookNode& (*book)(void*){};
    /// Creates the player's save directory.
    void (*make_directory)(void*, const char* path){};
    /// Writes a scenario summary under the player's directory with the book's new mark.
    void (*save_summary)(
        void*, const char* directory, const char* file, const char* description, int32_t game_id
    ){};
    /// Opens the campaign book on the allocated panel with the next chapter selected.
    void (*open_book)(void*, oa_ref32 panel, int32_t advance){};
    /// Disconnects the current network session.
    void (*leave_session)(void*, KingdomsGame& game){};
};

/// The host supplies the current mission and the match's launch settings.
/// The video services and screen services use the same player and desktop as the battle.
struct Results {
    KingdomsGame& game;
    const sim::scenario::mission_state::Mission& mission;
    gui::DesktopRecords& desktop;
    frontend::screens::ScreenMenuState& menu;
    const frontend::screens::ScreenHooks& screens;
    frontend::LeaveMatchScratch& scratch;
    const frontend::BattleLeaveHooks& lobby;
    const media::video::SideMovieHooks& movies;
    netgame::lobby::BattleMenuState& room;
    const netgame::lobby::BattleMenuHooks& room_hooks;
    ResultHooks hooks{};
    oa_ref32 panel_calls{};
    const char* player_name{};
    const char* launch_text{};
    uint8_t launch_flags{};
};

/// Opens the result screen for the selected side, records campaign progress and fills the scores.
/// @param[out] panel storage for the screen
/// @param[in,out] state match, campaign and desktop services
/// @return the opened panel
ResultPanel& tdf_load_campaign_outcome(ResultPanel& panel, Results& state);

/// Fills the numbered rows in seat order and sets Proceed's help text.
/// @param[in,out] panel open result screen
/// @param[in,out] state match and desktop services
void ui_fill_replay_score(ResultPanel& panel, Results& state);

/// Handles a result control's notification, closing the panel on MainMenu or Proceed.
/// @param[in,out] panel open result screen
/// @param event notification from a child
/// @param[in,out] state match and screen services
void video_play_end_movie(ResultPanel& panel, const gui::WindowNotify& event, Results& state);

} // namespace oa::kingdoms::ui::screens_endgame
