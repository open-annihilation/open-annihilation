// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Victory, defeat and the next screen after a battle.
#include "oa/kingdoms/ui/screens_endgame.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/scenario/mission_files.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <algorithm>
#include <cstdio>
#include <new>
#include <string>

namespace oa::kingdoms::ui::screens_endgame {
namespace {
namespace screens = frontend::screens;
namespace video = media::video;
namespace scenario = sim::scenario;
constexpr int32_t campaign = 1;
constexpr int32_t skirmish = 2;
constexpr int32_t multiplayer = 3;
constexpr uint8_t direct_launch = 1;
constexpr uint32_t hold_cursor = 1;
constexpr int score_seats = 8;

/// Requires a bound service or a control present in the screen file.
template <class T>
T need(T value, const char* name) {
    if (!value)
        frontend::not_implemented(name);
    return value;
}

/// Checks the outcome bit independently of the reason for leaving.
bool won(const KingdomsGame& game) {
    return (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0;
}

/// Returns the player's side prefix for pictures and screen files.
std::string prefix(const Results& state, const KingdomsPlayerInfo& info) {
    if (info.side >= std::size(state.game.sides))
        frontend::not_implemented("result side");
    return name_of(state.game.sides[info.side].nameprefix);
}

/// Resolves the player information kept by the match.
const KingdomsPlayerInfo& player_info(const Results& state, const KingdomsPlayer& seat) {
    return need(state.hooks.player_info, "player information")(
        state.hooks.context, seat.player_info
    );
}

/// Writes a progress file only when this chapter can advance or confirm the mark.
void record_progress(ResultPanel& result, Results& state) {
    const auto& h = state.hooks;
    result.mission = scenario::mission_files::map_get_mission_file_size(state.mission);
    const int32_t reached = static_cast<int32_t>(static_cast<uint32_t>(result.mission) + 1u);
    if (reached == need(h.mission_count, "mission count")(h.context, state.game.mission)) {
        if (won(state.game))
            result.final_win = 1;
        else
            result.final_loss = 1;
        return;
    }
    auto& book = need(h.book, "campaign book")(h.context);
    if (result.mission < book.mission_total && !(reached == book.mission_total && won(state.game)))
        return;
    book.mission_total = reached;
    std::string directory = "SavedGames\\";
    if (state.player_name)
        directory += state.player_name;
    need(h.make_directory, "create save directory")(h.context, directory.c_str());
    const auto& screens = state.screens;
    const char* title = need(screens.text_of, "book title")(screens.context, book.node.book.name);
    const std::string name = title ? title : "";
    const std::string file =
        oa::formats::tdf::compare_nocase(name.c_str(), "book of darien.tdf") == 0
            ? "highwater.tak"
            : "highwaterEXP" + name + ".tak";
    need(h.save_summary, "save scenario summary")(
        h.context, directory.c_str(), file.c_str(), "No Description", 0
    );
}

/// Populates one visible group. Names are literal text, even when they match a language key.
void show_row(
    KingdomsWindow& row,
    const KingdomsPlayer& seat,
    const Results& state,
    const gui::ToolkitAccess& access
) {
    constexpr int32_t first_colour = 2;
    constexpr int32_t image_flags = 18;
    constexpr int32_t normal_face = 1;
    constexpr uint32_t ticks_per_second = 30;
    constexpr uint32_t ticks_per_minute = 1800;
    constexpr uint32_t ticks_per_hour = 108000;
    constexpr int32_t literal = 1;
    auto field = [&](const char* name) {
        return need(gui::toolkit_ops::window_find_named(&row, name, "Static", access), name);
    };
    row.enabled = 1;
    const auto& info = player_info(state, seat);
    const std::string sequence = prefix(state, info) + "team";
    auto* logo = field("Logo");
    if (sim::core::phases::unowned_seat(state.game.sides[info.side], info)) {
        logo->enabled = 0;
    } else {
        const auto image = need(state.hooks.image, "team logo")(
            state.hooks.context,
            "teamlogos.gaf",
            sequence.c_str(),
            info.colour + first_colour,
            image_flags
        );
        gui::toolkit_ops::window_set_state_image(logo, normal_face, image, access);
    }
    access.static_set_caption(field("PlayerName"), name_of(seat.name).c_str(), literal);
    auto number = [&](const char* name, int32_t value) {
        access.static_set_caption(field(name), std::to_string(value).c_str(), 0);
    };
    number("UnitsBuilt", static_cast<int32_t>(seat.units_built));
    number("Kills", static_cast<int16_t>(seat.kills));
    number("Losses", static_cast<int16_t>(seat.losses));
    const uint32_t ticks = static_cast<uint32_t>(seat.pos_tick);
    const uint32_t within_hour = ticks % ticks_per_hour;
    char time[32]{};
    std::snprintf(
        time,
        sizeof time,
        "%02u:%02u:%02u",
        ticks / ticks_per_hour,
        within_hour / ticks_per_minute,
        (within_hour % ticks_per_minute) / ticks_per_second
    );
    access.static_set_caption(field("Time"), time, 0);
    number("Score", static_cast<int32_t>(seat.score));
}

/// Selects the help line shown over Proceed and hides MainMenu for a launcher.
void proceed_help(ResultPanel& result, Results& state, const gui::ToolkitAccess& access) {
    auto& window = result.panel.window;
    auto* button =
        need(gui::toolkit_ops::window_find_named(&window, "Proceed", "Button", access), "Proceed");
    const char* key{};
    bool hide_menu = false;
    switch (state.mission.header.kind) {
    case campaign:
        key = result.final_win  ? "PLAY_VICTORY_MOVIE"
              : won(state.game) ? "PLAY_NEXT_MISSION"
                                : "REPLAY_MISSION";
        break;
    case skirmish:
        key = "SKIRMISH_BATTLE_ROOM";
        break;
    case multiplayer:
        hide_menu =
            need(state.screens.launched_online, "online launch")(state.screens.context) != 0 ||
            (state.launch_flags & direct_launch) != 0;
        key = hide_menu
                  ? (state.launch_text && *state.launch_text ? state.launch_text : "GAME_LAUNCH")
                  : "MULTI_GAME_SELECT";
        break;
    default:
        return;
    }
    gui::gui_set_widget_text(*button, key, state.desktop);
    if (hide_menu)
        if (auto* menu = gui::toolkit_ops::window_find_named(&window, "MainMenu", "Button", access))
            menu->enabled = 0;
}

/// Returns a multiplayer match to its launcher or the game list.
void return_multiplayer(Results& state) {
    frontend::ui_clear_leave_match(state.scratch);
    const auto& h = state.screens;
    if (need(h.launched_online, "online launch")(h.context) != 0) {
        auto& session = need(h.session, "online session")(h.context, state.menu.service);
        screens::post_match_identity(session, h);
        (void)screens::open_session_screen(session, state.menu.service_flags, h);
    } else if ((state.launch_flags & direct_launch) != 0) {
        need(state.hooks.leave_session, "leave session")(state.hooks.context, state.game);
    } else {
        frontend::open_game_list(state.lobby);
    }
}

/// Plays the ending, advances the book or replays the current chapter.
void return_campaign(const ResultPanel& result, Results& state) {
    const auto& h = state.screens;
    if (result.final_win) {
        const auto& movies = *need(state.movies.campaign, "campaign movies");
        auto play = need(movies.play, "play movie");
        if (play(movies.context, "Movies\\Victory.bik") != OA_KINGDOMS_MOVIE_INTERRUPTED) {
            play(movies.context, "Movies\\Credits.bik");
            play(movies.context, "Movies\\PostTakCredits.bik");
        }
        screens::build_main_menu(state.menu, state.screens);
    } else if (won(state.game)) {
        constexpr uint32_t book_bytes = 0x9e;
        if (const auto book = need(h.take_bytes, "campaign book")(h.context, book_bytes))
            need(state.hooks.open_book, "open book")(state.hooks.context, book, 1);
    } else {
        video::SideMovieButton replay{};
        replay.mission_number = result.mission;
        video::video_start_side_movie(state.game, replay, 0, state.movies);
    }
}
} // namespace

ResultPanel& tdf_load_campaign_outcome(ResultPanel& result, Results& state) {
    constexpr int32_t result_phase = 0;
    constexpr int32_t victory_movie = 8;
    screens::build_empty_panel(result.panel, state.screens);
    result.mission = 0;
    result.final_win = 0;
    result.final_loss = 0;
    result.panel.window.calls = state.panel_calls;
    const auto& movies = *need(state.movies.campaign, "campaign movies");
    video::video_play_named_movie(state.game, result_phase, movies);
    std::string file = "Defeat.gui";
    if (won(state.game)) {
        if (state.mission.header.kind == campaign)
            need(movies.play, "play movie")(
                movies.context,
                scenario::mission_units::sim_mission_string(state.mission, victory_movie)
            );
        if (state.game.periodic_seat >= std::size(state.game.players))
            frontend::not_implemented("result seat");
        file = "Victory" +
               prefix(state, player_info(state, state.game.players[state.game.periodic_seat])) +
               ".gui";
    }
    screens::ui_submit_help_line(
        result.panel, file.c_str(), hold_cursor, state.menu, state.screens
    );
    if (state.mission.header.kind == campaign)
        record_progress(result, state);
    ui_fill_replay_score(result, state);
    return result;
}

void ui_fill_replay_score(ResultPanel& result, Results& state) {
    const auto& h = state.screens;
    const auto lock = need(h.text_lock, "text lock");
    need(h.text_acquire, "acquire text")(h.context, lock(h.context));
    const gui::ToolkitAccess access(
        state.desktop.store, state.desktop.hooks, state.desktop.desktop
    );
    int row = 0;
    for (int index = 0; index < score_seats; ++index) {
        auto* group = gui::toolkit_ops::window_find_named(
            &result.panel.window, std::to_string(row).c_str(), "GroupBox", access
        );
        const auto& seat = state.game.players[index];
        if (seat.units_built != 0 &&
            (state.mission.header.kind != campaign || index == state.game.local_seat)) {
            show_row(*need(group, "score row"), seat, state, access);
            ++row;
        }
    }
    proceed_help(result, state, access);
    need(h.text_release, "release text")(h.context, lock(h.context));
}

void video_play_end_movie(ResultPanel& result, const gui::WindowNotify& event, Results& state) {
    const gui::ToolkitAccess access(
        state.desktop.store, state.desktop.hooks, state.desktop.desktop
    );
    auto* source = need(access.notify_source(&event), "result control");
    if (gui::toolkit_ops::window_is_named(source, "MainMenu", access)) {
        frontend::ui_clear_leave_match(state.scratch);
        screens::build_main_menu(state.menu, state.screens);
    } else if (gui::toolkit_ops::window_is_named(source, "Proceed", access)) {
        using netgame::lobby::BattleRoomMenu;
        switch (state.mission.header.kind) {
        case campaign:
            return_campaign(result, state);
            break;
        case skirmish:
            if (const auto room = need(state.screens.take_bytes, "battle room")(
                    state.screens.context, sizeof(BattleRoomMenu)
                )) {
                auto* menu = need(access.resolve<BattleRoomMenu>(room), "battle room storage");
                new (menu) BattleRoomMenu{};
                netgame::lobby::boneyards_open_battlemenumulti(
                    *menu, 0, 0, state.room, state.room_hooks
                );
            }
            break;
        case multiplayer:
            return_multiplayer(state);
            break;
        }
    } else {
        return;
    }
    result.panel.window.close = 1;
}
} // namespace oa::kingdoms::ui::screens_endgame
