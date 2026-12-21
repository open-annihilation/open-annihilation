// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle on screen: its desktop, each step and frame of it, the camera of a
// snapshot, and what it reports when it stops.

#include "match_setup.hpp"

namespace oa::kingdoms::app {

namespace match_calls {

void focus_snapshot(Setup& active) {
    if (active.focused || !active.picture || !active.picture->view_unit ||
        active.sampled != active.snapshot_tick)
        return;
    const auto slot = *active.picture->view_unit;
    if (slot >= active.slots.size())
        return;
    const auto& unit = active.slots[slot];
    if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || unit.slot_index != slot)
        return;
    ui::console::CommandLine line{};
    const auto command = "View " + std::to_string(unit.seat_byte);
    ui::console::console_tokenize_line(line, command.c_str());
    const auto previous = active.game.periodic_seat;
    ui::console::console_set_view_seat(active.commands.state, line);
    if (active.game.periodic_seat != previous) {
        if (auto problem = load_battle_panels(active); !problem.empty())
            throw std::runtime_error(problem);
    }
    if (active.battle_map) {
        auto& blink = active.battle_map->blink;
        blink.mark = 1;
        active.sight.arm_object(&active, blink);
    }
    present::view::render_center_view_on_point(
        active.game, {unit.pos_x, unit.pos_y, unit.pos_z}, 0, active.view_radar
    );
    *active.report << "Viewing seat " << +active.game.periodic_seat << ", slot " << slot
                   << ", build remaining " << unit.build_remaining << ".\n";
    active.focused = true;
}

std::optional<bool> match_result(const KingdomsGame& game) {
    if (game.finish_clock < 0)
        return std::nullopt;
    return (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0;
}

void report_move(const Setup& state, std::ostream& out) {
    if (const auto* unit = state.ordered_unit) {
        out << "MOVE slot " << unit->slot_index << " final XYZ " << unit->pos_x << ','
            << unit->pos_y << ',' << unit->pos_z;
        if (state.arrived)
            out << " arrived at tick " << *state.arrived;
        else
            out << " has not reached the goal";
        out << '\n';
    }
    if (state.search.worked_count > 0 || state.search.seed_count > 0 ||
        state.search.expand_total > 0) {
        out << "SEARCH worked " << state.search.worked_count << " seeds " << state.search.seed_count
            << " expansions " << state.search.expand_total << '\n';
    }
}

std::string open_battle_desktop(Setup& state, AssetStore& store) {
    auto& game = state.game;
    constexpr const char* names[] = {nullptr,          "cursorattack",   "cursorairstrike",
                                     "cursortoofar",   "cursorcapture",  "cursordefend",
                                     "cursorrepair",   "cursorpatrol",   "cursorpickup",
                                     "cursorteleport", "cursorrevive",   "cursorreclamate",
                                     "cursorload",     "cursorunload",   "cursormove",
                                     "cursorselect",   "cursorfindsite", "cursorred",
                                     "cursorgrn",      "cursornormal",   "cursorhourglass"};
    static_assert(std::size(names) == std::tuple_size_v<decltype(state.cursors)>);
    // The pointer is drawn by name; the cursor pictures the order marks draw use the cursor palette.
    const auto cursors = state.animations.open_gaf(store, "cursors", game.cursors_pcx);
    for (size_t i = 1; i < state.cursors.size(); ++i)
        state.cursors[i] = state.animations.find(cursors, names[i]);
    // The marks of queued orders show these cursors at their targets, the path
    // pips between them and the radiance rings of the ranges units show.
    constexpr oa_ref32 KingdomsGame::* order_cursors[] = {
        nullptr,
        &KingdomsGame::cursor_attack,
        &KingdomsGame::cursor_airstrike,
        &KingdomsGame::cursor_toofar,
        &KingdomsGame::cursor_capture,
        &KingdomsGame::cursor_defend,
        &KingdomsGame::cursor_repair,
        &KingdomsGame::cursor_patrol,
        &KingdomsGame::cursor_pickup,
        &KingdomsGame::cursor_teleport,
        &KingdomsGame::cursor_revive,
        &KingdomsGame::cursor_reclaim,
        &KingdomsGame::cursor_load,
        &KingdomsGame::cursor_unload,
        &KingdomsGame::cursor_move,
        &KingdomsGame::cursor_select,
        &KingdomsGame::cursor_findsite,
        &KingdomsGame::cursor_red,
        &KingdomsGame::cursor_grn,
        &KingdomsGame::cursor_normal,
        &KingdomsGame::cursor_hourglass,
    };
    static_assert(std::size(order_cursors) == std::size(names));
    for (size_t i = 1; i < std::size(order_cursors); ++i)
        game.*order_cursors[i] = state.cursors[i];
    game.cursor_path = state.animations.find(cursors, "pathicon");
    const auto radiance = state.animations.open_gaf(store, "radiated", game.fx_pcx);
    game.fx_radiance02 = state.animations.find(radiance, "radiance02");
    game.fx_radiance03 = state.animations.find(radiance, "radiance03");
    game.fx_radiance04 = state.animations.find(radiance, "radiance04");
    const auto archive = state.animations.open_gaf(store, "nobuild", game.fx_pcx);
    game.fx_nobuild = state.animations.find(archive, "nobuildx");
    if (!game.fx_nobuild)
        return "Could not load the building placement marker.";
    state.presenting = true;
    game.last_clock = display_clock(state);
    return {};
}

} // namespace match_calls

std::string watched_units(const LiveBattle& battle) {
    auto& state = *battle.state;
    std::ostringstream lines;
    lines << "Stopped at tick " << state.game.sim_tick << ".\n";
    (void)report_units(state, "WATCH", lines);
    auto text = lines.str();
    text.pop_back();
    return text;
}

std::optional<bool> battle_result(const LiveBattle& battle) {
    return match_result(battle.state->game);
}

std::string step_battle(
    LiveBattle& battle,
    std::optional<bool>& victory,
    AssetStore& store,
    present::surface::Frame& frame,
    bool fixed,
    std::vector<std::string>& messages
) {
    auto& state = *battle.state;
    auto& game = state.game;
    state.display_clock = !fixed;
    if (fixed) {
        auto& clock = state.status.finish.clock;
        clock.context = &battle;
        clock.seconds = [](void* context) {
            const auto& live = *static_cast<LiveBattle*>(context);
            return static_cast<double>(live.display_frames) / normal_clock_scale;
        };
        ++battle.display_frames;
    }
    const bool decided = game.finish_clock >= 0;
    // A live network match plays on under its result, so the other machines keep
    // hearing this one. Its own status pass closes it once the deadline has gone.
    const bool plays_on = decided && state.room && !fixed;
    if (decided) {
        // Keep presenting the final image while the display clock runs on.
        if (!plays_on)
            netgame::match_status::net_check_finish_clock(game, state.status.finish);
        const bool closed = (game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) != 0;
        if (closed)
            victory = match_result(game);
        else if (!plays_on)
            frame = state.software->frame;
        if (closed || !plays_on)
            return {};
    }
    if (state.battle_controls)
        state.battle_controls->pulse_cards(
            fixed ? battle.display_frames : display_clock(state), battle_cursor(battle)
        );
    // Choose before the world walk so capture and presentation use the same settings.
    const auto path =
        battle.ground ? battle.ground->presenter.path() : oa::app::GroundPath::automatic;
    const bool changed = path != battle.path;
    battle.path = path;
    state.picture = path == oa::app::GroundPath::layered ? battle.ground : nullptr;
    const bool first = !state.presenting;
    const bool had_arrived = state.arrived.has_value();
    if (first) {
        if (auto problem = open_battle_desktop(state, store); !problem.empty())
            return problem;
        // Only this machine's player is told: nothing about a recording is sent.
        if (const auto note = state.room ? state.room->take_recording_note() : std::string{};
            !note.empty())
            leader_board_hooks(state).announce(&state, note.c_str());
    }
    pick_resting_cursor(state);
    const bool paused = (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
    if (fixed && paused && !state.room) {
        state.hooks.list_units(&state);
        state.hooks.refresh_desktop(&state, 1, 1);
    } else if (fixed && !paused) {
        if (!advance_match(state, 1, tick::ReplayOutput::desktop))
            return "The battle clock stopped.";
    } else {
        const tick::TickRecords records{&state.env, &state.walk, &state.queue, &state.sight};
        tick::InputHold input{};
        tick::sim_pump_frame(game, state.clock, state.speed, input, records, state.hooks);
    }
    if (!state.load_failure.empty())
        return "Battle stopped at tick " + std::to_string(game.sim_tick) + ": " +
               std::string(state.load_failure) + ".";
    if (!had_arrived && state.arrived) {
        std::ostringstream movement;
        report_move(state, movement);
        messages.push_back(movement.str());
    }
    const bool finished = !decided && game.finish_clock >= 0;
    if (first || finished)
        messages.push_back(
            std::string(
                state.chapter    ? "Campaign"
                : state.room     ? "Network"
                : state.recorded ? "Recorded"
                                 : "Skirmish"
            ) +
            " battle at tick " + std::to_string(game.sim_tick) + ", visible units " +
            std::to_string(game.hot_index) + "."
        );
    auto* output = path == oa::app::GroundPath::texture ? battle.ground : state.picture;
    const bool report_picture = finished || ((first || changed) && output);
    if (!report_picture && !battle.report.view().empty())
        messages.push_back(battle.report.str());
    if (auto problem = draw_battle_panels(state, store, state.picture); !problem.empty())
        return problem;
    if (!state.leader_board.news.empty())
        messages.push_back(std::exchange(state.leader_board.news, {}));
    if (output) {
        state.software->present(*output, state.battle, battle.terrain, battle.report);
        // Live snapshots use the final window frame, including its colour expansion.
        output->pixels.clear();
    }
    frame = state.software->frame;
    if (path == oa::app::GroundPath::software && (first || changed || finished))
        messages.emplace_back("Renderer: software (packed desktop)");
    if (report_picture)
        messages.push_back(battle.report.str());
    battle.report.str({});
    return {};
}

} // namespace oa::kingdoms::app
