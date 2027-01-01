// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle on screen: its desktop, each step and frame of it, the camera of a
// snapshot, and what it reports when it stops.

#include "match_setup.hpp"

#include "match_card.hpp"
#include "skirmish.hpp"

#include "oa/base/geometry/camera.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/netgame/match_records/score_report.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

static_assert(
    war_room_score_seats == OA_KINGDOMS_PLAYER_COUNT, "a launched battle reports every seat"
);

namespace {

void centre_on_unit(Setup& active, const KingdomsUnit& unit) {
    if (active.camera) {
        active.camera->centre_on(
            oa::base::geometry::view_pixel(unit.pos_x) << 16,
            oa::base::geometry::view_row(unit.pos_y, unit.pos_z) << 16
        );
    } else {
        present::view::render_center_view_on_point(
            active.game, {unit.pos_x, unit.pos_y, unit.pos_z}, 0, active.view_radar
        );
    }
}

} // namespace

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
    refresh_radar_picture(active);
    centre_on_unit(active, unit);
    *active.report << "Viewing seat " << +active.game.periodic_seat << ", slot " << slot
                   << ", build remaining " << unit.build_remaining << ".\n";
    active.focused = true;
}

std::string show_seat_view(Setup& active, uint8_t seat) {
    auto& game = active.game;
    game.periodic_seat = seat;
    if (auto problem = load_battle_panels(active); !problem.empty())
        return problem;
    refresh_radar_picture(active);
    return {};
}

void centre_on_seat(Setup& active, uint8_t seat) {
    const auto live = std::ranges::find_if(active.slots, [&](const KingdomsUnit& unit) {
        return unit.seat_byte == seat && (unit.flags & OA_KINGDOMS_UNIT_ALIVE) &&
               !(unit.flags & OA_KINGDOMS_UNIT_DYING);
    });
    if (live != active.slots.end())
        centre_on_unit(active, *live);
}

std::optional<bool> match_result(const KingdomsGame& game) {
    if (game.finish_clock < 0)
        return std::nullopt;
    return (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0;
}

double frame_middle(std::size_t frame) noexcept {
    constexpr double half = 0.5;
    return (static_cast<double>(frame) + half) / normal_clock_scale;
}

bool result_opens(const KingdomsGame& game) noexcept {
    return game.finish_clock >= 0 && (game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) != 0;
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

int32_t copy_score_seats(
    const Setup& state,
    WarRoomScoreSeat* seats,
    int32_t capacity,
    uint8_t* local_seat,
    uint16_t* link_flags,
    int32_t* finish_clock
) {
    if (seats == nullptr || capacity <= 0)
        return 0;
    const KingdomsGame& game = state.game;
    const uint8_t local = game.local_seat;
    const uint16_t flags = game.link_flags;
    if (local_seat != nullptr)
        *local_seat = local;
    if (link_flags != nullptr)
        *link_flags = flags;
    if (finish_clock != nullptr)
        *finish_clock = game.finish_clock;
    int32_t count = 0;
    for (int32_t index = 0; index < OA_KINGDOMS_PLAYER_COUNT && count < capacity; ++index) {
        const KingdomsPlayer player = game.players[index];
        if (!oa::netgame::match_records::score_seat_listed(
                player,
                [](const KingdomsPlayer& row) { return row.occupied != 0; },
                [](const KingdomsPlayer& row) { return row.units_built; }
            ))
            continue;
        WarRoomScoreSeat row{};
        uint32_t dpid = player.directplay_id;
        if (dpid == static_cast<uint32_t>(OA_KINGDOMS_NET_NO_ID))
            dpid = state.reports.seats[index].player.net_id;
        const int32_t kills = static_cast<int16_t>(player.kills);
        const int32_t losses = static_cast<int16_t>(player.losses);
        const uint32_t total_score = player.score;
        const int32_t pos_tick = player.pos_tick;
        const uint32_t peak_units = player.units_built;
        const uint32_t current_units = player.unit_limit;
        const uint32_t pool_slot = player.float_object;
        row.dpid = dpid;
        row.seat = index;
        row.kills = kills;
        row.losses = losses;
        row.total_score = total_score;
        row.pos_tick = pos_tick;
        row.peak_units = peak_units;
        row.current_units = current_units;
        row.occupied = player.occupied != 0 ? 1 : 0;
        if (pool_slot >= 1 && pool_slot <= static_cast<uint32_t>(OA_KINGDOMS_PLAYER_COUNT)) {
            const KingdomsPlayerPool pool = state.pools[pool_slot - 1];
            const double total = pool.total;
            const double wasted = pool.wasted;
            row.has_pool = 1;
            row.mana_total = total;
            row.mana_wasted = wasted;
        }
        seats[count] = row;
        ++count;
    }
    return count;
}

} // namespace match_calls

bool battle_has_watcher(const LiveBattle& battle) {
    return battle.watcher.has_value();
}

std::optional<WatchedPlace> watched_place(const LiveBattle& battle) {
    if (!battle.state || !battle.state->recorded)
        return {};
    if (battle.run_ahead_to)
        return WatchedPlace{*battle.run_ahead_to, false};
    return WatchedPlace{battle.state->game.sim_tick, battle.state->recorded->ended()};
}

void watch_battle_from(LiveBattle& battle, uint32_t tick) {
    battle.run_ahead_to = tick;
}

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

int32_t read_war_room_scores(
    const LiveBattle& battle,
    WarRoomScoreSeat* seats,
    int32_t capacity,
    uint8_t* local_seat,
    uint16_t* link_flags,
    int32_t* finish_clock
) {
    if (battle.state == nullptr)
        return 0;
    return copy_score_seats(*battle.state, seats, capacity, local_seat, link_flags, finish_clock);
}

namespace match_calls {

bool draw_battle_picture(LiveBattle& battle, oa::ui::engine_settings::Renderer drawn, bool told) {
    auto& state = *battle.state;
    auto* const ground = battle.ground;
    battle.shown = BattleShown{.drawn = drawn};
    if (state.picture) {
        if (!draw_turned_view(state, *ground)) {
            battle.drawn.reset();
            return false;
        }
        const auto result =
            state.software->draw_on_card(*ground, state.game, told ? &battle.report : nullptr);
        battle.shown = ground->shown;
        if (result.stop != CardStop::none) {
            battle.drawn.reset();
            return false;
        }
    } else if (told) {
        battle.report << "Renderer: " << oa::ui::engine_settings::renderer_text(drawn)
                      << " (packed desktop)\n";
    }
    if (ground)
        ground->shown = battle.shown;
    return true;
}

std::string stopped_battle(const Setup& state) {
    return "Battle stopped at tick " + std::to_string(state.game.sim_tick) + ": " +
           std::string(state.load_failure) + ".";
}

} // namespace match_calls

namespace {

/// @return the renderer that draws a frame, of the one asked for and the card's answer
oa::ui::engine_settings::Renderer
drawn_with(const Setup& state, std::optional<oa::ui::engine_settings::Renderer> asked) {
    using oa::ui::engine_settings::Renderer;
    if (state.picture)
        return Renderer::full_3d;
    return asked == Renderer::hardware_2d ? Renderer::hardware_2d : Renderer::software;
}

} // namespace

std::string
draw_behind_message(LiveBattle& battle, AssetStore& store, present::surface::Frame& frame) {
    using oa::ui::engine_settings::Renderer;
    auto& state = *battle.state;
    formats::gui::Widget panels{};
    state.behind_message = true;
    auto problem = prepare_battle_panels(state, store, panels);
    if (problem.empty()) {
        state.hooks.list_units(&state);
        state.hooks.refresh_desktop(&state, 1, 1);
        problem = draw_battle_panels(state, store, state.picture, panels);
    }
    state.behind_message = false;
    if (problem.empty() &&
        draw_battle_picture(battle, battle.drawn.value_or(Renderer::software), false))
        frame = state.software->frame;
    return problem;
}

namespace {

/// Spend the viewer's clock in whole ticks. Only the last needs a picture.
/// A fixed frame lasts one normal tick. A window ignores long stalls, including
/// the time it spent behind the playback menu or loading a seek.
bool step_recording(LiveBattle& battle, bool fixed) {
    auto& state = *battle.state;
    auto& clock = *battle.viewer;
    auto& game = state.game;
    constexpr double max_frame = 0.1;
    constexpr double one_speed = 1000.0;
    const double now = elapsed(nullptr);
    const double span =
        fixed ? 1.0
        : clock.last_frame == 0.0
            ? 0.0
            : std::clamp(now - clock.last_frame, 0.0, max_frame) * normal_clock_scale;
    clock.last_frame = now;
    const bool held = clock.paused || state.recorded->ended();
    if (!held && !clock.seeking)
        clock.fraction += span * clock.milli / one_speed;
    clock.seeking = false;
    const auto count = static_cast<std::size_t>(clock.fraction);
    clock.fraction -= static_cast<double>(count);
    if (!held && count > 1)
        (void)advance_match(state, count - 1, tick::ReplayOutput::simulation);
    if (state.recorded->ended())
        clock.paused = true;
    if (clock.paused)
        game.pause_bit |= OA_KINGDOMS_PAUSE_BIT;
    if (clock.paused || count == 0) {
        state.hooks.list_units(&state);
        state.hooks.refresh_desktop(&state, 1, 1);
        return true;
    }
    return advance_match(state, 1, tick::ReplayOutput::desktop) != 0;
}

} // namespace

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
    state.display_clock = !fixed && !battle.viewer && !battle.watcher;
    if (battle.viewer) {
        if (!state.recorded->ended())
            game.pause_bit &= static_cast<uint16_t>(~OA_KINGDOMS_PAUSE_BIT);
        if (game.periodic_seat != battle.viewer->seat) {
            if (auto problem = show_seat_view(state, battle.viewer->seat); !problem.empty())
                return problem;
            if (game.periodic_seat != game.local_seat)
                centre_on_seat(state, game.periodic_seat);
        }
    }
    if (fixed) {
        auto& clock = state.status.finish.clock;
        clock.context = &battle;
        clock.seconds = [](void* context) {
            const auto& live = *static_cast<LiveBattle*>(context);
            return frame_middle(live.display_frames);
        };
        ++battle.display_frames;
    }
    // The loading picture stays up while the recording runs to its place.
    if (battle.run_ahead_to) {
        run_recording_ahead(battle, fixed);
        if (!state.load_failure.empty())
            return stopped_battle(state);
        if (battle.run_ahead_to)
            return {};
    }
    const bool decided = game.finish_clock >= 0;
    // The battle plays on under "Victory" or "Defeat". Its own status pass closes it once the
    // deadline has gone.
    if (end_match(state, fixed)) {
        victory = match_result(game);
        return {};
    }
    sim::core::phases::sim_calibrate_and_roll_phases(
        game.phase_timer, state.snapshots, state.env.phase
    );
    if (state.battle_controls)
        state.battle_controls->pulse_cards(
            fixed ? battle.display_frames : display_clock(state), battle_cursor(battle)
        );
    // The world walk records for the card or draws for Software, so the card
    // is asked before it.
    using oa::ui::engine_settings::Renderer;
    auto* const ground = battle.ground;
    std::optional<Renderer> asked;
    if (ground)
        asked = ground->renderer();
    // The window's renderer is settled first: the card opens on it.
    if (ground && ground->card.follow)
        ground->card.follow(ground->card.context, follows_card(state, *ground));
    const bool card = asked == Renderer::full_3d && ground->card.ready &&
                      ground->card.ready(ground->card.context);
    state.picture = card ? ground : nullptr;
    state.card_alone = card;
    if (state.camera)
        state.camera->set_turned_drawable(card && turns_on_card(*ground));
    if (state.photo) {
        const bool was_smooth = state.software && state.software->smooth;
        if (state.software) {
            if (state.photo->shutter) {
                // The shutter draws between two ticks even when Smooth motion is off.
                state.software->smooth = true;
                const float fraction = static_cast<float>(state.photo->between) * (1.0F / 65536.0F);
                set_smooth_fraction(*state.software, fraction, true);
            } else {
                state.software->between = 0x10000;
                state.software->motion_alpha = 1.F;
                state.software->motion_hold = true;
            }
        }
        const auto problem = step_battle_photo(battle, drawn_with(state, asked), fixed, frame);
        if (state.software)
            state.software->smooth = was_smooth;
        return problem;
    }
    const bool first = !state.presenting;
    const bool had_arrived = state.arrived.has_value();
    if (first) {
        if (auto problem = open_battle_desktop(state, store); !problem.empty())
            return problem;
        // Only this machine's player is told: nothing about a recording is sent.
        if (const auto note = state.room ? state.room->take_recording_note() : state.recording_note;
            !note.empty())
            leader_board_hooks(state).announce(&state, note.c_str());
        if (auto problem = open_aims(state, store); !problem.empty())
            return problem;
    }
    select_opening_monarch(state);
    exchange_views(state);
    // Shift may have been let go in a dialog, which had the keyboard.
    if (!dialog_open(state))
        end_released_order(state);
    pick_resting_cursor(state);
    constexpr uint64_t milliseconds = 1000;
    tick_battle_keys(
        state,
        fixed ? battle.display_frames * milliseconds / normal_clock_scale
              : static_cast<uint64_t>(elapsed(nullptr) * milliseconds)
    );
    // The bar and resource figures describe the start of the frame. The
    // battlefield underneath them is drawn after its simulation steps. The
    // typed line leaves the resource figures in sight.
    formats::gui::Widget panels{};
    if (!dialog_open(state) || console_line_open(state)) {
        if (auto problem = prepare_battle_panels(state, store, panels); !problem.empty())
            return problem;
    }
    const bool paused = (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
    const uint32_t tick_before = game.sim_tick;
    if (battle.viewer) {
        if (!step_recording(battle, fixed))
            return "The recording clock stopped.";
    } else if (battle.watcher) {
        if (!battle.watcher->step(battle.watcher->context, battle, fixed))
            return "The battle clock stopped.";
    } else if (fixed && paused && !state.room) {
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
        return stopped_battle(state);
    if (state.software) {
        const int32_t live = state.speed.live;
        const uint16_t pause = game.pause_bit;
        SmoothClock clock{};
        clock.last_clock = game.last_clock;
        clock.remainder = game.clock_accum;
        clock.tick = game.sim_tick;
        clock.owed = game.tick_iterations;
        clock.live_speed = live;
        clock.ran = game.sim_tick - tick_before;
        clock.fixed = fixed;
        clock.paused = (pause & OA_KINGDOMS_PAUSE_BIT) != 0;
        clock.replay = battle.viewer || battle.watcher;
        if (clock.replay)
            clock.replay_fraction = static_cast<float>(
                battle.viewer ? battle.viewer->fraction : battle.watcher->fraction
            );
        // A picture can be held at a chosen part of the tick. Not a setting.
        if (const char* part = SDL_getenv("OA_KINGDOMS_SMOOTH_PART")) {
            char* end = nullptr;
            const float value = std::strtof(part, &end);
            if (end != part)
                set_smooth_fraction(*state.software, value, true);
        }
        note_smooth_fraction(*state.software, clock);
    }
    if (!had_arrived && state.arrived) {
        std::ostringstream movement;
        report_move(state, movement);
        messages.push_back(movement.str());
    }
    // A player may have left in this frame's records. The next press on an open
    // box must find the rows of those who are still here.
    if (auto* box = state.network_box(); box && box->follow_players())
        *state.report << box->title() << " filled again at tick " << game.sim_tick << ". "
                      << box->describe() << '\n';
    const bool finished = !decided && game.finish_clock >= 0;
    if (first || finished)
        messages.push_back(
            std::string(
                state.chapter    ? "Campaign"
                : state.room     ? "Network"
                : state.recorded ? "Recorded"
                : state.watched  ? "Watched"
                                 : "Skirmish"
            ) +
            " battle at tick " + std::to_string(game.sim_tick) + ", visible units " +
            std::to_string(game.hot_index) + "."
        );
    const auto drawn = drawn_with(state, asked);
    const bool changed = battle.drawn != drawn;
    battle.drawn = drawn;
    if (state.frame_stats)
        state.frame_stats->drawn = drawn;
    if (!battle.report.view().empty()) {
        messages.push_back(battle.report.str());
        battle.report.str({});
    }
    if (auto problem = draw_battle_panels(state, store, state.picture, panels); !problem.empty())
        return problem;
    if (!state.leader_board.news.empty())
        messages.push_back(std::exchange(state.leader_board.news, {}));
    if (!state.build_card_news.empty())
        messages.push_back(std::exchange(state.build_card_news, {}));
    if (state.frame_stats && !state.frame_stats->news.empty())
        messages.push_back(std::exchange(state.frame_stats->news, {}));
    // A zoom or a turn is named with its picture once it has come to rest.
    const bool moved = state.picture && state.camera && state.camera->came_to_rest();
    const bool report_picture = asked && (changed || finished || moved);
    if (!draw_battle_picture(battle, drawn, report_picture))
        return {};
    frame = state.software->frame;
    // The panels name what the last picture shows, the result over it too.
    if (report_picture || finished)
        messages.push_back(battle.report.str());
    battle.report.str({});
    if (ground && ground->view_places && state.camera) {
        const auto middle = state.camera->shown_map_middle();
        std::ostringstream place;
        place << "Map middle drawn at " << middle[0] << ',' << middle[1] << " zoom "
              << state.camera->zoom() << '.';
        messages.push_back(place.str());
    }
    return {};
}

} // namespace oa::kingdoms::app
