// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/match_brains/detail/match_seat_hooks.hpp"
#include "oa/sim/match_brains/detail/match_internal.hpp"
#include "oa/sim/brains/detail/lua_game.hpp"
#include "oa/sim/brains/detail/profile_lines.hpp"
#include "oa/data/limits.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/match_runtime.hpp"

namespace oa::sim::brains {
namespace {
bool downloads_allowed(match_runtime::Match& match) noexcept {
    const std::shared_ptr<void>& slot = match.computer_player_state();
    if (!slot)
        return true;
    const auto* players = static_cast<const sim::ai::ComputerPlayers*>(slot.get());
    return players->downloadables_restricted == 0;
}

BuildOptions build_options(void* context, uint16_t type) {
    const auto& seat = *static_cast<Seat*>(context);
    BuildOptions out;
    if (!seat.match) {
        const auto& calls = seat.binding->calls;
        const auto* world = calls.host.world;
        out.cap = calls.build_kept;
        out.list = {calls.build_runs, calls.build_run_length};
        out.menu = {calls.build_menu_runs, calls.build_menu_run_length};
        out.types = world->unit_def_count;
        out.builder = world->unit_defs && type < out.types &&
                      (world->unit_defs[type].flags & OA_UNIT_DEF_FLAG_BUILDER) != 0;
        return out;
    }
    out.cap = data::limits::build_list_kept(seat.match->limits().build_lists) + 1;
    out.downloads_allowed = downloads_allowed(*seat.match);
    const auto* players = sim::ai::match_computer_players(*seat.match);
    if (players) {
        out.types = players->type_count;
        if (players->build_list_runs)
            out.list = {players->build_list_runs, players->build_list_run_length};
        if (players->build_menu_runs)
            out.menu = {players->build_menu_runs, players->build_menu_run_length};
        out.builder = players->types && type < out.types &&
                      (players->types[type].flags & OA_UNIT_DEF_FLAG_BUILDER) != 0;
    }
    return out;
}

const uint8_t* strengths(void* context, uint16_t type) {
    const auto& seat = *static_cast<Seat*>(context);
    const auto& host = seat.binding->calls.host;
    if (host.strengths) {
        try {
            return host.strengths(host.context, seat.player, type);
        } catch (...) {
            return nullptr;
        }
    }
    if (!seat.match)
        return nullptr;
    const auto& table = seat.match->strategic_state(seat.player).strengths;
    return type < table.size() ? table[type].data() : nullptr;
}
} // namespace

void bind_match_profile(SeatHooks& hooks, const Seat& seat) noexcept {
    hooks.has_build_list = seat.match || seat.binding->calls.build_runs;
    hooks.has_menu = seat.match || seat.binding->calls.build_menu_runs;
    hooks.has_strengths = seat.match || seat.binding->calls.host.strengths;
    hooks.strengths = strengths;
    hooks.build_options = build_options;
}

void refresh_ai_profile(lua_State* state, Seat& seat) {
    if (state == nullptr || seat.match == nullptr)
        return;
    const oa::sim::ai::ComputerPlayers* players = oa::sim::ai::match_computer_players(*seat.match);
    if (players == nullptr || players->profile_text == nullptr)
        return;
    static const oa::data::brain_facts::GameFacts fallback{};
    const oa::data::brain_facts::GameFacts* facts = seat.facts != nullptr ? seat.facts : &fallback;
    const std::string_view text(players->profile_text, players->profile_length);
    push_profile(state, seat, facts->ai_profile.path, text, true, facts->ai_profile_report_path);
    set_game_field(state, seat, "ai_profile");
}

} // namespace oa::sim::brains
