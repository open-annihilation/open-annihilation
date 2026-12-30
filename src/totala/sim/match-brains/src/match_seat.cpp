// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seats one brain: the package's bytes are copied, every network's digest is
// checked, each network is built, then the entry, fits and start run. A
// failure removes the seat and installs no hooks. A reload saves the running
// brain's state, closes its seat and seats new code the same way.

#include "oa/sim/match_brains/detail/match_internal.hpp"
#include "oa/sim/match_brains/detail/match_seat_hooks.hpp"

#include "oa/sim/brains/detail/lua_game.hpp"
#include "oa/sim/brains/detail/orders.hpp"

#include "oa/sim/brains/shadow.hpp"

#include "oa/core/game_state.h"
#include "oa/core/player.h"
#include "oa/core/player_setup.h"
#include "oa/core/world.h"
#include "oa/data/neural/network.hpp"
#include "oa/data/script_host/plain_data.hpp"
#include "oa/data/unit_definitions.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/seat_hooks.hpp"

#include "lua.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::sim::brains {
namespace {
/// Tells whether a player may take a seat: a computer player for a seat that
/// plays, a mirrored player for a replay seat during playback.
bool player_ready(
    match_runtime::Match& match, const SeatSpec& spec, SeatOutcome& outcome, bool replay
) {
    if (spec.player >= OA_PLAYER_COUNT)
        return refuse(outcome, "the player is outside 0 to 9");
    const oa::Player& record = match.state().game.players[spec.player];
    if (record.in_use == 0)
        return refuse(outcome, "the player is not in the game");
    if (!replay && record.status != OA_PLAYER_STATUS_COMPUTER)
        return refuse(outcome, "the player is not a computer");
    if (replay && record.status != OA_PLAYER_STATUS_MIRRORED)
        return refuse(outcome, "the player is not a recorded player");
    if (match.seat_hooks(spec.player).play != nullptr)
        return refuse(outcome, "the seat already has a brain");
    return true;
}

void close_seat(Brains& brains, uint8_t player) {
    brains.seats[player].reset();
}

void fail_host(
    SeatOutcome& outcome, Brains& brains, uint8_t player, const script_host::ScriptError& error
) {
    outcome.result = SeatResult::failed;
    outcome.error = error;
    if (Seat* sitting = brains.seats[player].get())
        note_prints(*sitting);
    close_seat(brains, player);
}

Brains* brains_from(match_runtime::Match& match, SeatOutcome& outcome) {
    auto& state = match.seat_state();
    if (!state) {
        Brains* created = nullptr;
        try {
            created = new Brains;
        } catch (const std::bad_alloc&) {
            outcome.result = SeatResult::failed;
            write_reason(outcome.reason, "the seat could not be stored");
            return nullptr;
        }
        state.reset(created, [](void* pointer) { delete static_cast<Brains*>(pointer); });
    }
    return static_cast<Brains*>(state.get());
}

bool play_turn(void* context, match_runtime::Match& match, uint8_t player) {
    return deliver_turn(context, match, player);
}

/// One second of recorded play, in ticks. The same span a settlement covers.
constexpr uint32_t replay_ticks_per_second = 30;

float per_second(double later, double earlier, float seconds) noexcept {
    return static_cast<float>((later - earlier) / static_cast<double>(seconds));
}

/// Fills a replay seat's spent rates from the recording's running totals.
///
/// Produced and requested stay on the player, where playback put them. The
/// first sample only remembers the totals. A later sample, once any total or
/// store has changed, sets spent from how far produced grew, less wasted,
/// less the change in the store. A negative spent is 0. The player's own
/// per-second fields are left as playback set them.
///
/// @param seat the replay seat
/// @param match the match
void sample_replay_economy(Seat& seat, match_runtime::Match& match) {
    if (!seat.replay_seat || seat.player >= OA_PLAYER_COUNT)
        return;
    const oa::Player& record = match.state().game.players[seat.player];
    const uint32_t tick = match.state().game.tick;
    ReplayEconomy& rates = seat.replay_economy;
    if (!rates.sampled) {
        rates.sampled = true;
        rates.tick = tick;
        rates.energy_produced_total = record.energy_produced_total;
        rates.energy_requested_total = record.energy_requested_total;
        rates.energy_wasted_total = record.energy_wasted_total;
        rates.metal_produced_total = record.metal_produced_total;
        rates.metal_requested_total = record.metal_requested_total;
        rates.metal_wasted_total = record.metal_wasted_total;
        rates.energy = record.energy;
        rates.metal = record.metal;
        return;
    }
    const bool same = rates.energy_produced_total == record.energy_produced_total &&
                      rates.energy_requested_total == record.energy_requested_total &&
                      rates.energy_wasted_total == record.energy_wasted_total &&
                      rates.metal_produced_total == record.metal_produced_total &&
                      rates.metal_requested_total == record.metal_requested_total &&
                      rates.metal_wasted_total == record.metal_wasted_total &&
                      rates.energy == record.energy && rates.metal == record.metal;
    if (same || tick <= rates.tick)
        return;
    const float seconds =
        static_cast<float>(tick - rates.tick) / static_cast<float>(replay_ticks_per_second);
    if (!(seconds > 0.0F))
        return;
    const float energy_produced =
        per_second(record.energy_produced_total, rates.energy_produced_total, seconds);
    const float energy_wasted =
        per_second(record.energy_wasted_total, rates.energy_wasted_total, seconds);
    const float energy_store = (record.energy - rates.energy) / seconds;
    float energy_spent = energy_produced - energy_wasted - energy_store;
    if (!(energy_spent > 0.0F))
        energy_spent = 0.0F;
    rates.energy_spent = energy_spent;
    const float metal_produced =
        per_second(record.metal_produced_total, rates.metal_produced_total, seconds);
    const float metal_wasted =
        per_second(record.metal_wasted_total, rates.metal_wasted_total, seconds);
    const float metal_store = (record.metal - rates.metal) / seconds;
    float metal_spent = metal_produced - metal_wasted - metal_store;
    if (!(metal_spent > 0.0F))
        metal_spent = 0.0F;
    rates.metal_spent = metal_spent;
    rates.tick = tick;
    rates.energy_produced_total = record.energy_produced_total;
    rates.energy_requested_total = record.energy_requested_total;
    rates.energy_wasted_total = record.energy_wasted_total;
    rates.metal_produced_total = record.metal_produced_total;
    rates.metal_requested_total = record.metal_requested_total;
    rates.metal_wasted_total = record.metal_wasted_total;
    rates.energy = record.energy;
    rates.metal = record.metal;
}

/// A replay seat's turn: the same delivery as a computer seat's. The match does
/// not read what it returns. The economy rates are taken first, from the totals
/// this tick's records have already stored.
bool watch_turn(void* context, match_runtime::Match& match, uint8_t player) {
    if (context != nullptr)
        sample_replay_economy(*static_cast<Seat*>(context), match);
    return deliver_turn(context, match, player);
}

} // namespace

void copy_sections(char* out, std::string_view text) noexcept {
    const std::size_t count = text.size() < 255 ? text.size() : 255;
    for (std::size_t index = 0; index < count; ++index)
        out[index] = text[index];
    out[count] = '\0';
}

bool brain_seated(const match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return false;
    return match.seat_hooks(player).play == play_turn;
}

bool replay_brain_seated(const match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return false;
    return match.seat_hooks(player).play == watch_turn;
}

uint64_t seat_instructions(const match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return 0;
    const auto& state = match.seat_state();
    if (!state)
        return 0;
    const auto* brains = static_cast<const Brains*>(state.get());
    return brains->instructions[player];
}

SeatDebt seat_debt(const match_runtime::Match& match, uint8_t player) noexcept {
    SeatDebt debt;
    if (player >= OA_PLAYER_COUNT)
        return debt;
    const auto& state = match.seat_state();
    if (!state)
        return debt;
    const auto* brains = static_cast<const Brains*>(state.get());
    const Seat* seat = brains->seats[player].get();
    if (seat == nullptr || !seat->sandbox.has_value())
        return debt;
    debt.instructions = seat->sandbox->bank_debt();
    debt.time = seat->sandbox->bank_time_debt();
    debt.resting = seat->sandbox->bank_resting();
    debt.cut_turns = seat->cut_turns;
    debt.rested_turns = seat->rested_turns;
    return debt;
}

SeatOrders seat_orders(const match_runtime::Match& match, uint8_t player) noexcept {
    SeatOrders orders;
    if (player >= OA_PLAYER_COUNT)
        return orders;
    const auto& state = match.seat_state();
    if (!state)
        return orders;
    const auto* brains = static_cast<const Brains*>(state.get());
    const Seat* seat = brains->seats[player].get();
    if (seat == nullptr || seat->shadow)
        return orders;
    const OrderTally& tally = seat->match_orders;
    orders.given = tally.given;
    orders.not_own = tally.not_own;
    orders.dead = tally.dead;
    orders.not_seen = tally.not_seen;
    orders.not_buildable = tally.not_buildable;
    orders.over_limit = tally.over_limit;
    orders.by_engine = tally.by_engine;
    orders.replay = tally.replay;
    return orders;
}

void note_call_instructions(Seat& seat) noexcept {
    if (seat.match == nullptr || !seat.sandbox.has_value() || seat.player >= OA_PLAYER_COUNT)
        return;
    const auto& state = seat.match->seat_state();
    if (!state)
        return;
    auto* brains = static_cast<Brains*>(state.get());
    const uint64_t used = seat.sandbox->instructions_used();
    uint64_t& total = brains->instructions[seat.player];
    if (used > UINT64_MAX - total)
        total = UINT64_MAX;
    else
        total += used;
}

script_host::Sandbox* seat_sandbox(match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return nullptr;
    auto& state = match.seat_state();
    if (!state)
        return nullptr;
    auto* brains = static_cast<Brains*>(state.get());
    Seat* seat = brains->seats[player].get();
    if (seat == nullptr || !seat->sandbox.has_value())
        return nullptr;
    return &seat->sandbox.value();
}

namespace {

/// What a reloaded seat keeps of the seat it replaces.
struct KeptSeat {
    OrderTally orders{};                ///< its orders and refusals over the match
    match_runtime::SetUpRecord setup{}; ///< the built-in player's set-up draws
    bool setup_ready{};                 ///< `setup` holds the seat's record
    uint32_t setup_copy{};              ///< the stream at the set-up record
    bool handed_over{};                 ///< made after the built-in set-up
};

/// Seats a brain, as seat_brain does, logging its load at a tick and
/// keeping what a reload keeps of the seat before it.
///
/// @param match the match
/// @param spec the package, the level and the options
/// @param tick the tick its fits and start are logged at
/// @param kept what the seat before it keeps; null for a new seat
/// @param replay true for a replay seat beside a recorded player, which needs a
///     mirrored player, keeps nothing and is never a comparison shadow
/// @return seated, refused, failed or does not fit
SeatOutcome seat_brain_at(
    match_runtime::Match& match,
    const SeatSpec& spec,
    uint32_t tick,
    const KeptSeat* kept,
    bool replay
);

} // namespace

SeatOutcome seat_brain(match_runtime::Match& match, const SeatSpec& spec) {
    return seat_brain_at(match, spec, 0, nullptr, false);
}

SeatOutcome seat_replay_brain(match_runtime::Match& match, const SeatSpec& spec) {
    // Opening the sandbox keeps the player's radar picture, and seating
    // starts the match's watch. A replay seat that is not seated leaves the
    // picture as it found it and the player unwatched.
    const bool watched = spec.player < OA_PLAYER_COUNT && match.player_watched(spec.player);
    const bool kept_before =
        spec.player < OA_PLAYER_COUNT && match.player_contacts_kept(spec.player);
    SeatOutcome outcome = seat_brain_at(match, spec, 0, nullptr, true);
    if (outcome.result != SeatResult::seated && spec.player < OA_PLAYER_COUNT) {
        if (!kept_before)
            match.keep_player_contacts(spec.player, false);
        if (!watched)
            match.watch_player(spec.player, false);
    }
    return outcome;
}

ReloadOutcome reload_brain(match_runtime::Match& match, const SeatSpec& spec) {
    ReloadOutcome outcome;
    outcome.seated.result = SeatResult::failed;
    if (spec.player >= OA_PLAYER_COUNT) {
        refuse(outcome.seated, "the player is outside 0 to 9");
        return outcome;
    }
    auto& state = match.seat_state();
    Brains* brains = state ? static_cast<Brains*>(state.get()) : nullptr;
    Seat* old = brains != nullptr ? brains->seats[spec.player].get() : nullptr;
    if (spec.shadow || (old != nullptr && old->shadow)) {
        refuse(outcome.seated, "a shadow seat is not reloaded");
        return outcome;
    }
    if (old != nullptr && old->replay_seat) {
        refuse(outcome.seated, "a replay seat is not reloaded");
        return outcome;
    }
    // The running code's state, as a saved game would keep it.
    script_host::PlainData saved;
    if (old != nullptr && old->sandbox.has_value() && brain_seated(match, spec.player)) {
        SaveHooks hooks;
        hooks.context = &saved;
        hooks.accept = [](void* context, std::span<const uint8_t> bytes) {
            std::ignore = static_cast<script_host::PlainData*>(context)->assign(bytes);
        };
        outcome.saved = save_brain_state(match, spec.player, hooks);
        if (outcome.saved != SaveOutcome::stored)
            saved.clear();
    }
    KeptSeat kept;
    const bool keeps = old != nullptr;
    if (keeps) {
        kept.orders = old->match_orders;
        kept.setup = old->binding->setup;
        kept.setup_ready = old->setup_ready;
        kept.setup_copy = old->setup_copy;
        kept.handed_over = old->handed_over;
        // The old seat goes: its hooks first, so the turn after this one is
        // the new code's or the built-in player's.
        match.set_seat_hooks(spec.player, {});
        note_prints(*old);
        close_seat(*brains, spec.player);
    } else if (match.seat_hooks(spec.player).play != nullptr) {
        refuse(outcome.seated, "the seat already has a brain");
        return outcome;
    }
    SeatSpec fresh = spec;
    fresh.saved = saved.bytes();
    outcome.saved_bytes = fresh.saved.size();
    outcome.seated =
        seat_brain_at(match, fresh, match.state().game.tick, keeps ? &kept : nullptr, false);
    return outcome;
}

namespace {

SeatOutcome seat_brain_at(
    match_runtime::Match& match,
    const SeatSpec& spec,
    uint32_t tick,
    const KeptSeat* kept,
    bool replay
) {
    SeatOutcome outcome;
    outcome.result = SeatResult::failed;
    if (!player_ready(match, spec, outcome, replay) || !package_acceptable(spec, outcome))
        return outcome;
    // A replay seat is never a comparison shadow and
    // starts with no saved state.
    const bool compare = spec.shadow && !replay;

    Brains* brains = brains_from(match, outcome);
    if (brains == nullptr)
        return outcome;

    std::unique_ptr<Seat> created;
    try {
        created = std::make_unique<Seat>();
        created->binding = std::make_shared<MatchBinding>();
    } catch (const std::bad_alloc&) {
        write_reason(outcome.reason, "the seat could not be stored");
        return outcome;
    }
    if (!copy_spec_into(*created, spec)) {
        write_reason(outcome.reason, "the seat could not be stored");
        return outcome;
    }
    const uint8_t player = spec.player;
    created->match = &match;
    created->facts = &brains->facts;
    created->shadow = compare;
    created->replay_seat = replay;
    if (compare)
        copy_sections(created->shadow_sections, spec.shadow_sections);
    brains->seats[player] = std::move(created);
    Seat& seat = *brains->seats[player];
    seat.match = &match;
    seat.hooks = match_seat_hooks(seat);
    const auto& computer_slot = match.computer_player_state();
    if (computer_slot && !replay) {
        const auto* computer_players =
            static_cast<const sim::ai::ComputerPlayers*>(computer_slot.get());
        seat.handed_over = computer_players->initialized != 0;
    }
    seat.opening_tick = tick;
    if (kept != nullptr) {
        seat.match_orders = kept->orders;
        seat.binding->setup = kept->setup;
        seat.setup_ready = kept->setup_ready;
        seat.setup_copy = kept->setup_copy;
        seat.handed_over = kept->handed_over;
    }
    if (compare)
        shadow_attach(seat, shadow_section_mask(seat.shadow_sections));
    else
        seat.binding->calls = seat_calls_for_match(match);
    if (compare && seat.shadow_body == nullptr) {
        write_reason(outcome.reason, "the seat could not be stored");
        close_seat(*brains, player);
        return outcome;
    }
    log_arm_seat(seat);

    // The match keeps a replay seat's player's sight and sightings from
    // before the load, so `fits` and `start` read them too.
    if (replay) {
        try {
            match.watch_player(player, true);
        } catch (const std::exception&) {
            write_reason(outcome.reason, "the seat could not be stored");
            close_seat(*brains, player);
            return outcome;
        }
    }

    if (!build_networks(seat, spec, outcome)) {
        close_seat(*brains, player);
        return outcome;
    }

    if (!open_and_fit(seat, spec, outcome)) {
        close_seat(*brains, player);
        return outcome;
    }

    try {
        script_host::ScriptError error;
        if (seat.has_start && !seat.shadow) {
            log_begin_turn(seat, seat.opening_tick, true);
            log_call(seat, "start", nullptr, 0);

            struct EndLog {
                Seat* held;

                ~EndLog() {
                    if (held != nullptr)
                        log_end_turn(*held);
                }
            } end_log{&seat};

            SeatStart starting;
            starting.seat = &seat;
            if (!replay) {
                starting.saved = spec.saved.data();
                starting.saved_count = spec.saved.size();
            }
            script_host::CallHooks start_hooks;
            start_hooks.context = &starting;
            start_hooks.push = push_seat_start;
            outcome.start_ran = true;
            if (!seat.sandbox->call("start", start_hooks, error)) {
                outcome.start_instructions = seat.sandbox->instructions_used();
                note_call_instructions(seat);
                // Failing closes the seat, so its prints and its log turn
                // are handed over first.
                note_prints(seat);
                log_end_turn(seat);
                end_log.held = nullptr;
                fail_host(outcome, *brains, player, error);
                return outcome;
            }
            outcome.start_instructions = seat.sandbox->instructions_used();
            note_call_instructions(seat);
            note_prints(seat);
        }

        if (!seat.shadow && !seat.replay_seat) {
            const auto host = sim::ai::match_computer_host(match);
            sim::ai::computer_players_set_difficulty(
                sim::ai::match_computer_players(match), player, spec.difficulty, &host
            );
        }
    } catch (const std::exception&) {
        write_reason(outcome.reason, "the seat could not be stored");
        outcome.result = SeatResult::failed;
        note_prints(seat);
        close_seat(*brains, player);
        return outcome;
    }

    match_runtime::SeatHooks hooks;
    hooks.context = brains->seats[player].get();
    if (seat.replay_seat) {
        hooks.play = watch_turn;
    } else if (seat.shadow) {
        hooks.play = shadow_play;
        hooks.set_up = shadow_set_up;
    } else {
        hooks.play = play_turn;
        hooks.set_up = playing_set_up;
    }
    match.set_seat_hooks(player, hooks);
    ensure_listener(*brains, match);
    outcome.result = SeatResult::seated;
    return outcome;
}

} // namespace

void set_match_game_facts(match_runtime::Match& match, oa::data::brain_facts::GameFacts facts) {
    SeatOutcome outcome;
    outcome.result = SeatResult::failed;
    Brains* brains = brains_from(match, outcome);
    if (brains == nullptr)
        return;
    brains->facts = std::move(facts);
}

void publish_match_starts(
    match_runtime::Match& match,
    oa::data::brain_facts::StartRule rule,
    std::span<const oa::data::brain_facts::MapStart> starts,
    const std::array<int16_t, OA_PLAYER_COUNT>& player_start
) {
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    if (brains == nullptr)
        return;
    brains->facts.starts = rule;
    brains->facts.map_starts.assign(starts.begin(), starts.end());
    brains->facts.player_start = player_start;
    if (rule == oa::data::brain_facts::StartRule::unknown)
        return;
    const char* text = rule == oa::data::brain_facts::StartRule::fixed ? "fixed" : "random";
    for (const std::unique_ptr<Seat>& seat : brains->seats) {
        if (seat == nullptr || !seat->sandbox.has_value())
            continue;
        lua_State* state = seat->sandbox->state();
        if (state == nullptr)
            continue;
        lua_pushlstring(state, text, std::strlen(text));
        set_game_field(state, *seat, "starts");
    }
}

void note_replay_birth(match_runtime::Match& match, uint16_t slot, bool complete) {
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    if (brains == nullptr)
        return;
    if (!complete && !brains->born_complete)
        return;
    try {
        if (!brains->born_complete) {
            uint32_t count = match.state().unit_slot_count;
            if (count <= slot)
                count = static_cast<uint32_t>(slot) + 1U;
            brains->born_complete = std::make_unique<uint8_t[]>(count);
            brains->born_complete_count = count;
        }
        if (slot < brains->born_complete_count)
            brains->born_complete[slot] =
                complete ? static_cast<uint8_t>(1) : static_cast<uint8_t>(0);
    } catch (const std::exception&) {
    }
}

void note_replay_commander_start(
    match_runtime::Match& match, uint8_t player, int32_t x, int32_t z
) {
    if (player >= OA_PLAYER_COUNT)
        return;
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    // A live match publishes its own starts and never sets this. Noting a
    // commander there would fill a start the live rules left empty.
    if (brains == nullptr || !brains->replay_starts || brains->facts.map_starts.empty())
        return;
    int32_t best_index = -1;
    uint64_t best_distance = ~uint64_t{0};
    const int64_t across = static_cast<int64_t>(x) >> 16;
    const int64_t down = static_cast<int64_t>(z) >> 16;
    for (const oa::data::brain_facts::MapStart& marker : brains->facts.map_starts) {
        const int64_t dx = static_cast<int64_t>(marker.x) - across;
        const int64_t dz = static_cast<int64_t>(marker.z) - down;
        const uint64_t distance = static_cast<uint64_t>(dx * dx) + static_cast<uint64_t>(dz * dz);
        if (best_index < 0 || distance < best_distance ||
            (distance == best_distance && marker.index < best_index)) {
            best_distance = distance;
            best_index = marker.index;
        }
    }
    if (best_index < 0 || best_index > 32767)
        return;
    const auto nearest = static_cast<int16_t>(best_index);
    // Only the first create is read. A start published before it is checked,
    // and a commander on another start replaces that one. A later commander
    // does not move it or count again.
    if (brains->commander_noted[player] != 0)
        return;
    brains->commander_noted[player] = 1;
    if (brains->facts.player_start[player] >= 0) {
        if (brains->facts.player_start[player] != nearest) {
            ++brains->start_disagreements;
            brains->facts.player_start[player] = nearest;
        }
        return;
    }
    brains->facts.player_start[player] = nearest;
}

uint32_t replay_start_disagreements(const match_runtime::Match& match) noexcept {
    const auto& held = match.seat_state();
    if (!held)
        return 0;
    const auto* brains = static_cast<const Brains*>(held.get());
    if (brains == nullptr)
        return 0;
    return brains->start_disagreements;
}

void publish_replay_start_list(
    match_runtime::Match& match,
    oa::data::brain_facts::StartRule rule,
    std::span<const oa::data::brain_facts::MapStart> starts,
    const std::array<int16_t, OA_PLAYER_COUNT>& dealt
) {
    const auto& held = match.seat_state();
    if (!held)
        return;
    auto* brains = static_cast<Brains*>(held.get());
    if (brains == nullptr || !brains->facts.map_starts.empty() || starts.empty())
        return;
    brains->replay_starts = true;
    std::array<int16_t, OA_PLAYER_COUNT> placed{};
    placed.fill(-1);
    if (rule == oa::data::brain_facts::StartRule::fixed) {
        for (std::size_t player = 0; player < placed.size(); ++player) {
            const int16_t index = dealt[player];
            if (index >= 0)
                placed[player] = index;
        }
    }
    publish_match_starts(match, rule, starts, placed);
}

bool replay_slot_born_complete(const match_runtime::Match& match, uint16_t slot) noexcept {
    const auto& held = match.seat_state();
    if (!held)
        return false;
    const auto* brains = static_cast<const Brains*>(held.get());
    if (brains == nullptr || slot >= brains->born_complete_count || !brains->born_complete)
        return false;
    return brains->born_complete[slot] != 0;
}

} // namespace oa::sim::brains
