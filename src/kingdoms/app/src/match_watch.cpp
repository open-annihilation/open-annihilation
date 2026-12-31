// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The end of a battle for one player. Others may still play a network battle: a
// beaten player is asked whether to watch it, and one whose machine runs computer
// players is told to stay. With network.host-stays-as-watcher so is the host.

#include "match_setup.hpp"

#include "battle_message.hpp"

#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/ingame_menus/menu_actions.hpp"
#include "oa/kingdoms/ui/language.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

namespace oa::kingdoms::app {

namespace {

namespace session = sim::core::session;

/// Tells the other players that this one watches, or no longer does.
void send_own_setup(void* owner) {
    records::net_send_player_setup(match(owner).room->session());
}

/// Tells whether a beaten player here stays because this machine hosts the battle
/// (network.host-stays-as-watcher).
bool host_stays(Setup& state) {
    return state.host_stays_watching &&
           netgame::lobby::net_find_host_seat(state.room->session()) == state.game.local_seat;
}

/// Opens the question whether to watch, or the notice that this player must.
/// @param stays whether this machine's computer players still play
void open_watch_question(Setup& state, bool stays) {
    ui::frontend::DialogHooks dialogs{};
    dialogs.context = &state;
    dialogs.lookup = [](void*, const char* id) { return ui::language::wording(nullptr, id); };
    // The message is a screen of its own, which gives take_question_input() the answer.
    dialogs.watch_answer = [](int32_t) {};
    dialogs.prepare_box = [](void*, ui::frontend::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
    dialogs.fill_box = [](void* owner,
                          ui::frontend::KingdomsMesgBox*,
                          const char* text,
                          int32_t form,
                          void (*)(int32_t)) {
        auto& active = match(owner);
        const auto& frame = active.software->frame;
        // The game's own notice speaks of the computer players this machine runs.
        if (form == BattleMessage::ok &&
            netgame::match_status::net_count_own_computers(active.game) == 0)
            text = "You have been defeated. You stay in the game as a watcher so that it goes on "
                   "for the other players.";
        active.watch.question = std::make_unique<BattleMessage>(
            *active.catalogue.files,
            text,
            form,
            frame.width(),
            frame.height(),
            active.sound_device,
            match_calls::screen_sounds(active)
        );
        if (active.pointer_seen)
            (void)active.watch.question->take(
                {MenuEvent::Kind::move, active.pointer.sample.x, active.pointer.sample.y}
            );
    };
    ui::frontend::WatchPrompt prompt{};
    uint8_t open = 0;
    ui::frontend::ui_construct_watch_game(prompt, stays ? 1 : 0, open, dialogs);
    state.active_cursor = state.cursors[Setup::normal_cursor];
    *state.report << "Watch question opened at tick " << state.game.sim_tick << ':';
    state.watch.question->describe(*state.report, "says");
    *state.report << ".\n";
}

/// Does what the pressed button of the watch question stands for.
void answer_watch_question(Setup& state, int32_t choice) {
    ui::gui::ToolkitHooks toolkit{};
    ui::gui::WidgetHooks widgets{};
    widgets.store.context = &state;
    widgets.store.bytes = [](void* owner, oa_ref32 ref) {
        return reinterpret_cast<uint8_t*>(player_info(owner, ref));
    };
    widgets.toolkit = &toolkit;
    ui::frontend::screens::ScreenHooks screens{};
    ui::frontend::screens::ScreenMenuState menu{};
    ui::frontend::DialogHooks dialogs{};
    ui::ingame_menus::ActionHooks actions{&state, widgets, screens, menu, dialogs};
    actions.refill_sight = [](void* owner) { refill_match_sight(match(owner)); };
    actions.close_defeat = [](void* owner) { match(owner).watch.watching = true; };
    actions.send_setup = send_own_setup;
    ui::ingame_menus::ui_apply_watch_game_result(choice, state.game, state.rules, actions);
}

} // namespace

namespace match_calls {

bool result_shown(const Setup& state) noexcept {
    return state.game.finish_clock >= 0 && !state.watch.watching;
}

std::vector<std::string> screen_sounds(const Setup& state) {
    const auto* front = state.pause_menu ? state.pause_menu.get() : state.battle_controls.get();
    return front ? front->open_sounds() : std::vector<std::string>{};
}

bool result_asked(const KingdomsGame& game) noexcept {
    return (game.link_flags & session::link_drop_noted) != 0;
}

void report_sight(Setup& state, std::ostream& out) {
    const auto& viewer = state.game.players[state.game.local_seat];
    const auto lives = [](const auto& unit) { return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0; };
    const auto seen = [&](const auto& unit) {
        return lives(unit) && unit_in_sight(&state, viewer, unit);
    };
    out << "Units in sight: " << std::ranges::count_if(state.slots, seen) << " of "
        << std::ranges::count_if(state.slots, lives) << '.';
}

bool end_match(Setup& state, bool fixed) {
    struct Ending {
        Setup& state;
        bool fixed;
        bool left;
    } ending{state, fixed, false};

    static constexpr uint32_t alone = 0, network = 3;
    session::PumpHooks hooks{};
    hooks.context = &ending;
    // A recorded battle has other players' seats and nobody to wait for.
    hooks.session_kind = [](void* owner, uint32_t) {
        return static_cast<Ending*>(owner)->state.room ? network : alone;
    };
    hooks.leave_match = [](void*) {};
    hooks.open_end_match = [](void* owner) -> uint32_t {
        static_cast<Ending*>(owner)->left = true;
        return 0;
    };
    // A live network match stays open until every other machine has this player's
    // last scores and has sent its own.
    hooks.host_still_connected = [](void* owner) -> uint32_t {
        auto& end = *static_cast<Ending*>(owner);
        return end.fixed || end.state.room->scores_settled() ? 1 : 0;
    };
    hooks.prepare_drop = [](void* owner) { send_own_setup(&static_cast<Ending*>(owner)->state); };
    hooks.drop_count = [](void* owner) {
        auto& active = static_cast<Ending*>(owner)->state;
        return netgame::match_status::net_count_playing_people(active.game, victory_seats(active));
    };
    hooks.pending_drop = [](void* owner) {
        auto& active = static_cast<Ending*>(owner)->state;
        const auto computers = netgame::match_status::net_count_own_computers(active.game);
        return computers == 0 && host_stays(active) ? 1 : computers;
    };
    hooks.drop_seat = [](void* owner) -> uint32_t {
        return netgame::lobby::net_find_host_seat(
            static_cast<Ending*>(owner)->state.room->session()
        );
    };
    hooks.open_drop = [](void* owner, uint32_t stays) -> uint32_t {
        open_watch_question(static_cast<Ending*>(owner)->state, stays != 0);
        return 0;
    };
    hooks.seat_id = [](void* owner, uint32_t seat) -> uint32_t {
        return static_cast<Ending*>(owner)->state.game.players[seat].directplay_id;
    };
    hooks.reject_seat = [](void* owner, uint32_t id, uint32_t reason) {
        (void)records::net_send_reject(
            static_cast<Ending*>(owner)->state.room->session(), id, static_cast<uint8_t>(reason)
        );
    };
    // The War Room reads the scores of a battle it launched when that battle returns to it.
    hooks.notify_drop = [](void*, uint32_t, uint32_t) {};
    (void)session::sim_end_lost_match(state.game, victory_seats(state), hooks);
    return ending.left;
}

} // namespace match_calls

bool battle_question_open(const LiveBattle& battle) {
    return battle.state->watch.question != nullptr;
}

void take_question_input(
    LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages
) {
    auto& state = *battle.state;
    const auto choice = state.watch.question->take(event);
    if (!choice)
        return;
    state.watch.question.reset();
    answer_watch_question(state, *choice);
    if (state.pointer_seen)
        update_playfield_pointer(state);
    std::ostringstream line;
    line << "Watch question answered " << BattleMessage::button_name(*choice) << " at tick "
         << state.game.sim_tick << ". ";
    report_sight(state, line);
    messages.push_back(line.str());
}

} // namespace oa::kingdoms::app
