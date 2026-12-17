// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "result_room.hpp"
#include "oa/kingdoms/app/finish.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/kingdoms/ui/screens_endgame.hpp"

#include <exception>

namespace oa::kingdoms::app {

/// Uses the battle desktop through the finish wait and the score panel.
class MatchEnd {
  public:

    /// Binds the running match to the mounted files, input desktop and game report.
    MatchEnd(const MatchFinish& battle, const AssetStore& files, std::vector<std::string>& reports);
    /// Advances the finish clock and delivers the frame pump's end event.
    bool advance(std::size_t frame);
    /// Routes a desktop event, including the resulting button notification.
    bool handle(const MenuEvent& event);
    /// The displayed panel, with current scores and button faces.
    [[nodiscard]] formats::gui::Widget view();

    /// Transfers the installed battle room, including the lobby's live lists.
    std::unique_ptr<ResultRoom> take_room();

    /// True when the main menu has replaced this desktop.
    [[nodiscard]] bool finished() const { return main_menu; }

  private:

    /// Recovers the screen owner passed to a callback.
    static MatchEnd& from(void* context);
    /// Connects panel loading, text, cursor and placement services to this desktop.
    void bind_screens();
    /// Decodes the open screen stream and selects its first window.
    void decode();
    /// Reserves storage for the lifetime of this desktop.
    oa_ref32 allocate(uint32_t size);
    /// Resolves a reference in the menu store.
    uint8_t* bytes(oa_ref32 ref);
    /// Constructs the result panel and returns its desktop reference.
    oa_ref32 open_results();

    const AssetStore& files;
    MenuInput& input;
    std::vector<std::string>& reports;
    const sim::scenario::mission_state::Mission& mission;
    const KingdomsMatchSettings& rules;
    void* players;
    const KingdomsPlayerInfo& (*resolve)(void*, oa_ref32);
    ui::frontend::profiles::ViewSize view_size;
    KingdomsGame& game;
    ui::hud::BattleDisplay display{};
    ui::frontend::LeaveMatchScratch scratch{};
    ui::frontend::BattleLeaveHooks lobby{};
    media::video::CampaignMovieHooks movies{};
    media::video::SideMovieHooks replay{};
    std::unique_ptr<ResultRoom> destination;
    netgame::lobby::BattleMenuState room{};
    netgame::lobby::BattleMenuHooks room_hooks{};
    ui::screens_endgame::Results results{
        game,
        mission,
        display.records,
        room.screens,
        display.screens,
        scratch,
        lobby,
        replay,
        room,
        room_hooks
    };
    ui::screens_endgame::ResultPanel* panel{};
    KingdomsUi interface_record{};
    KingdomsDrawPrefix drawing{};
    std::array<oa_ref32, 21> cursors{};
    KingdomsWindow* playfield{};
    KingdomsWindow* banner{};
    formats::gui::Widget root{};
    std::vector<formats::gui::Frame> images{};
    std::string path{};
    std::string data{};
    std::string_view stream{};
    media::video::DisplayTables clock_scale{};
    netgame::match_status::FinishHooks finish{};
    sim::core::session::FrameClock clock{};
    sim::core::tick::MatchClock ticks{};
    sim::core::commands::GameSpeed speed{};
    std::exception_ptr problem{};
    bool main_menu{};
};
} // namespace oa::kingdoms::app
