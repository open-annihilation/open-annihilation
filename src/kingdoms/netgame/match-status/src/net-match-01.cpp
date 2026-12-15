// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/match_status.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::netgame::match_status {
namespace {

constexpr uint8_t local = 1;
constexpr uint8_t computer = 2;
constexpr uint8_t remote = 3;
constexpr int32_t mission_victory_first = 1;
constexpr int32_t network_match = 3;
constexpr int32_t waiting_for_result = -1;
constexpr int32_t search_phase = 23;
constexpr int32_t seat_phase = 2;
constexpr int32_t radar_phase = 24;
constexpr uint32_t status_period = 4;
constexpr float minimum_capacity = 1.0f;
constexpr float reserve = 0.5f;
constexpr float share_rate = 0.01f;

constexpr const char* pending[] = {
    "net_send_speed",
    "net_drop_stalled_player",
    "refresh_radar_map",
    "match_plot_visible_units",
    "add_unit_to_radar",
    "remove_unit_from_radar",
    "net_mark_units_to_draw",
    "net_apply_unit_state",
    "net_update_session_info",
};

/// Stops at a missing match service before continuing with incomplete state.
template <class T>
T need(T service, const char* name) {
    if (!service) {
        std::fprintf(stderr, "not implemented: %s\n", name);
        std::abort();
    }
    return service;
}

/// Samples the display clock in match ticks.
uint32_t now(const FinishHooks& hooks) {
    return media::video::video_scale_display_clock(*need(hooks.display, "display"), hooks.clock);
}

/// Polls the local result in the order chosen by the mission.
void check_result(KingdomsGame& game, uint8_t seat, const StatusState& state) {
    const auto& finish = state.finish;
    if (game.finish_clock != waiting_for_result ||
        need(finish.sweep_enabled, "sweep_enabled")(finish.context)) {
        net_check_finish_clock(game, finish);
        return;
    }

    const auto& h = state.hooks;
    const auto won = [&] {
        return need(h.won, "sim_handle_game_end_check")(h.context, game.mission_end) != 0;
    };
    const auto lost = [&] {
        return need(h.lost, "sim_poll_mission_end")(h.context, game.mission_end) != 0;
    };
    if (need(h.mission_kind, "sim_mission_first_dword")(h.context, game.mission) ==
        mission_victory_first) {
        if (won())
            net_mark_respawn_wait(game, seat, finish);
        else if (lost())
            net_clear_respawn_wait(game, seat, finish);
        return;
    }

    const auto& player = game.players[seat];
    if ((!player.occupied || !(need(h.info, "info")(h.context, player.player_info).flags_hi &
                               OA_KINGDOMS_INFO_HI_OPEN)) &&
        lost())
        net_clear_respawn_wait(game, seat, finish);
    else if (won())
        net_mark_respawn_wait(game, seat, finish);
}

/// Samples the phase clock only while the match asks for marks.
void sample(KingdomsGame& game, int32_t slot, const StatusState& state) {
    if (game.phase_timer.phase_marks)
        sim::core::phases::sim_accumulate_phase_cycles(game.phase_timer, slot, state.clock);
}

/// Refreshes the viewing seat's radar before sending its periodic placement.
void update_view(KingdomsGame& game, KingdomsPlayer& player, StatusState& state) {
    const auto& h = state.hooks;
    sample(game, seat_phase, state);
    const auto radar = need(h.radar, "radar");
    const auto units = radar(h.context);
    need(h.mark_units, "net_mark_units_to_draw")(h.context, units);
    const auto surface = radar(h.context);
    need(h.refresh_map, "refresh_radar_map")(h.context, surface);
    sample(game, radar_phase, state);
    if (need(h.mission_kind, "sim_mission_first_dword")(h.context, game.mission) == network_match) {
        if (++state.status_count % status_period == 0)
            need(h.send_status, "net_send_player_status")(h.context, player, 0, 0);
        need(h.step_countdown, "core_step_countdown_timer")(h.context);
    }
}

/// Divides one percent of the surplus evenly, rounding once to float before the first transfer.
void share_mogrium(KingdomsGame& game, uint8_t seat, const StatusHooks& h) {
    auto& player = game.players[seat];
    const auto& pool = need(h.pool, "pool")(h.context, player.float_object);
    const float capacity = pool.cap;
    const double ratio =
        capacity > minimum_capacity ? static_cast<double>(pool.level) / capacity : 0.0;
    if (!(ratio > reserve))
        return;

    int32_t recipients = 0;
    for (uint8_t other = 0; other < OA_KINGDOMS_PLAYER_COUNT; ++other)
        if (player.share_with[other] && other != seat)
            ++recipients;
    if (recipients == 0)
        return;

    const float amount = static_cast<float>((ratio - reserve) * share_rate * capacity / recipients);
    for (uint8_t other = 0; other < OA_KINGDOMS_PLAYER_COUNT; ++other)
        if (player.share_with[other] && other != seat)
            need(h.give, "sim_transfer_seat_resource")(
                h.context, player, game.players[other], amount
            );
}

} // namespace

std::span<const char* const> not_implemented_routines() noexcept {
    return pending;
}

void net_check_finish_clock(KingdomsGame& game, const FinishHooks& hooks) {
    if (game.finish_clock > 0) {
        const auto clock = static_cast<int32_t>(now(hooks));
        if (game.finish_clock < clock)
            game.link_flags |= OA_KINGDOMS_LINK_LOCAL_LOST;
    }
}

void net_mark_respawn_wait(KingdomsGame& game, uint8_t seat, const FinishHooks& hooks) {
    if (seat == game.local_seat && game.finish_clock < 0) {
        need(hooks.victory, "ui_hud_show_victory_text")(hooks.context, game.finish_clock);
        game.link_flags |= OA_KINGDOMS_LINK_CLEARED;
        game.finish_clock = static_cast<int32_t>(now(hooks) + OA_KINGDOMS_FINISH_DELAY);
    }
}

void net_clear_respawn_wait(KingdomsGame& game, uint8_t seat, const FinishHooks& hooks) {
    if (seat == game.local_seat && game.finish_clock < 0) {
        need(hooks.defeat, "ui_hud_show_defeat_text")(hooks.context, game.finish_clock);
        game.link_flags &= static_cast<uint16_t>(~OA_KINGDOMS_LINK_CLEARED);
        game.finish_clock = static_cast<int32_t>(now(hooks) + OA_KINGDOMS_FINISH_DELAY);
    }
    if (need(hooks.sweep_enabled, "sweep_enabled")(hooks.context)) {
        sim::combat::sim_destroy_player_units(
            *need(hooks.announcements, "sim_destroy_player_units"), seat
        );
        need(hooks.store_defeat, "store_defeat")(hooks.context, game.players[seat], 1);
    }
}

void net_tick_player_status(
    KingdomsGame& game, int32_t iterations, int32_t steps_left, StatusState& state
) {
    auto& search = state.search;
    const auto advance = [&](int32_t divisor) {
        state.caller.game = &game;
        sim::movement::path_advance_seat_searches(
            search, state.stores, divisor, state.caller, state.terrain
        );
    };
    if (!search.end_a) {
        if (!search.end_b)
            advance(1);
        else if (iterations > 0)
            advance(iterations);
    } else if (
        iterations > 0 &&
        static_cast<uint32_t>(steps_left) + 1u == static_cast<uint32_t>(iterations)
    ) {
        advance(1);
    }

    sample(game, search_phase, state);
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        auto& player = game.players[seat];
        if (!player.occupied ||
            (player.status != local && player.status != computer && player.status != remote) ||
            player.index == OA_KINGDOMS_PLAYER_COUNT)
            continue;
        if (player.unit_limit || !player.pos_d)
            player.pos_tick = static_cast<int32_t>(game.sim_tick);
        sample(game, seat_phase, state);
        if (player.squad_group) {
            auto step = need(state.hooks.squads, "squads")(state.hooks.context, player.squad_group);
            sim::ai::knowledge::sim_step_ai_seat(
                step.roster, game, step.units, step.random_state, step.hooks
            );
        }
        sim::orders::refresh_picture_counts(seat, state.pictures, state.nearby);
        sample(game, seat_phase, state);
        if (player.schedule_tick > game.sim_tick)
            continue;
        player.schedule_tick += OA_KINGDOMS_SCHEDULE_STEP;
        if (seat == game.local_seat)
            check_result(game, seat, state);
        if (seat == game.periodic_seat)
            update_view(game, player, state);
        if (player.occupied && (player.status == local || player.status == computer))
            share_mogrium(game, seat, state.hooks);
    }
}

} // namespace oa::kingdoms::netgame::match_status
