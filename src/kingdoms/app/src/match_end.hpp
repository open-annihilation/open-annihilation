// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/app/finish.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/kingdoms/ui/screens_endgame.hpp"

#include <exception>
#include <filesystem>
#include <functional>
#include <string>

namespace oa::kingdoms::app {

struct Campaign;

/// Uses the battle desktop through the finish wait and the score panel.
class MatchEnd {
  public:

    /// Binds the running match to the mounted files, input desktop and game report.
    /// A campaign binds the endgame progress hooks before the result screen opens.
    /// @param campaign selected book, null for a skirmish
    /// @param player_root folder with one folder for each player
    /// @param player plays a campaign film to its end and returns how it ended
    MatchEnd(
        const MatchFinish& battle,
        const AssetStore& files,
        std::vector<std::string>& reports,
        Campaign* campaign,
        const std::filesystem::path& player_root,
        std::function<int32_t(const char*)> player
    );
    /// Advances the finish clock and delivers the frame pump's end event.
    bool advance(std::size_t frame);
    /// Routes a desktop event, including the resulting button notification.
    bool handle(const MenuEvent& event);
    /// The displayed panel, with current scores and button faces.
    [[nodiscard]] formats::gui::Widget view();

    /// The result panel's file under guis, without its folder and extension,
    /// such as Defeat. Empty until the panel opens.
    [[nodiscard]] std::string panel_name() const;

    /// True when Proceed has closed a skirmish's result panel, which goes back to its room.
    [[nodiscard]] bool room_asked() const { return room.current && result_closed(); }

    /// True when Proceed has closed a network battle's result panel, which goes back to the list of games.
    [[nodiscard]] bool games_asked() const { return games_listed && result_closed(); }

    /// True for a battle the War Room launched.
    [[nodiscard]] bool launched_online() const { return launched; }

    /// True when Proceed has closed a launched battle's result panel, which goes back to the War Room.
    [[nodiscard]] bool war_room_asked() const { return war_room_opened && result_closed(); }

    /// The cursor for the pointer: an hourglass under "Victory" and "Defeat", then the arrow.
    [[nodiscard]] std::string_view cursor() const;

    /// True when the main menu has replaced this desktop.
    [[nodiscard]] bool finished() const { return main_menu; }

    /// True after Proceed has closed the result panel.
    [[nodiscard]] bool result_closed() const {
        if (!panel)
            return false;
        const uint8_t closed = panel->panel.window.close;
        return closed != 0;
    }

    /// True when Proceed asked to play the current chapter again.
    /// Chapter 0 is a real mission, so a number alone cannot say the request happened.
    [[nodiscard]] bool replaying_chapter() const { return replay_selected; }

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
    /// Binds the book, its mark, the saved-game writer and the mission movies.
    void bind_campaign();
    /// Writes the between-missions progress file for the current chapter.
    void write_progress(
        const char* directory, const char* file, const char* description, int32_t game_id
    );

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
    std::function<int32_t(const char*)> play_film;
    media::video::SideMovieHooks replay{};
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
    bool games_listed{};
    bool launched{};        ///< the War Room launched the battle
    bool war_room_opened{}; ///< Proceed has chosen the War Room
    ui::frontend::screens::SessionView launcher{};
    Campaign* story{};
    std::filesystem::path player_folders{};
    std::string progress_player{};
    ui::frontend::LobbyBookNode progress_book{};
    bool progress_named{};
    bool replay_selected{};
    int32_t replay_mission{};
};
} // namespace oa::kingdoms::app
