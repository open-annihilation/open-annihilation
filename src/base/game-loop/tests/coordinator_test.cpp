// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/base/game_loop.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace oa::base::game_loop;

namespace {
// Markers the trace records for host callbacks other than Step calls, which
// record their own enumerator value.
enum Event : uint32_t {
    clock_read = 0x1000,
    sample_window,
    share,
    send_all,
    expire_coverage,
    slot_order,
    slot_id,
    notice,
    hud_overlay,
    frame_capture
};

constexpr uint32_t call(Step step) {
    return static_cast<uint32_t>(step);
}

void require(bool yes, const char* message) {
    if (!yes)
        throw std::runtime_error(message);
}

// Checks that a step of the loop ran to the end.
void ran(LoopError error) {
    require(error == LoopError::none, "loop step stopped");
}

struct Trace final : Host, ModeHost {
    std::vector<uint32_t> events;
    std::vector<uint32_t> clocks{0};
    std::size_t clock_index{};
    std::vector<uint32_t> observed_ticks;
    ExitHandler input{};
    ModeState* mode_observer{};
    bool mutate_pending{}, clear_multiplayer{}, deferred_result{};

    uint32_t current_tick(State&) override {
        events.push_back(clock_read);
        require(clock_index < clocks.size(), "unexpected clock call");
        return clocks[clock_index++];
    }

    void step(Step value, State& s) override {
        const auto v = static_cast<uint32_t>(value);
        events.push_back(v);
        if (value == Step::tick_unit_movement) {
            observed_ticks.push_back(s.timing.tick);
            if (mutate_pending)
                s.timing.pending_steps = 0;
            if (clear_multiplayer)
                s.multiplayer_active = false;
        }
    }

    void begin_sample_window(State&) override { events.push_back(sample_window); }

    void accumulate_timing(State&, uint8_t n) override { events.push_back(0xf0000000u + n); }

    void share_resources(State&, uint8_t p) override {
        require(p == 9, "local player identity");
        events.push_back(share);
    }

    void send_all_channels(State&, int32_t force_flush) override {
        require(force_flush == 0, "send without forcing a flush");
        events.push_back(send_all);
    }

    void expire_area_coverage(State&, bool force) override {
        require(force, "coverage expiry is forced");
        events.push_back(expire_coverage);
    }

    bool assign_slot_order(State&) override {
        events.push_back(slot_order);
        return deferred_result;
    }

    int32_t primary_slot_player_id(State&) override {
        events.push_back(slot_id);
        return -27;
    }

    void dispatch_message(State&, int32_t sender_id, int32_t target_id) override {
        require(sender_id == -27 && target_id == 0, "notification arguments");
        events.push_back(notice);
    }

    void draw_hud_overlay(State&, int32_t show_extended_hud, int32_t present_frame) override {
        require(show_extended_hud == 1 && present_frame == 1, "present arguments");
        events.push_back(hud_overlay);
    }

    void capture_frame(State&, std::string_view path, std::string_view prefix) override {
        require(path == "movie" && prefix == "FRAM", "capture identity");
        events.push_back(frame_capture);
    }

    void set_idle_callback(ExitHandler cb, int32_t handler_context) override {
        require(handler_context == 0, "close handler installed with context 0");
        require(mode_observer != nullptr, "mode observer");
        require(mode_observer->mode != 1234567, "mode must be stored before install");
        input = cb;
    }
};

Timing timing() {
    Timing t;
    t.actual_rate = 10;
    t.requested_rate = 10;
    return t;
}

void test_timing() {
    auto t = timing();
    t.remainder = 0.25f;
    ran(update_timing(t, 2));
    require(
        t.pending_steps == 2 && t.remainder == 0.25f && t.adaptation == -1,
        "fractional accumulation"
    );
    t = timing();
    t.previous_clock = 0xfffffffau;
    ran(update_timing(t, 4));
    require(t.elapsed_bits == 10 && t.pending_steps == 5, "clock wraps before signed conversion");
    t = timing();
    t.previous_clock = 1;
    ran(update_timing(t, 0));
    require(
        t.elapsed_bits == 0xffffffffu && t.pending_steps == 0, "negative clock delta clamps count"
    );
    t = timing();
    t.flags = 1;
    t.adaptation = 7;
    t.remainder = 0.25f;
    ran(update_timing(t, 1));
    require(
        t.pending_steps == 0 && t.adaptation == 7 && t.remainder == 0.25f,
        "pause still updates fraction but skips adaptation"
    );
    t = timing();
    t.adaptation = 9;
    ran(update_timing(t, 20));
    require(
        t.pending_steps == 5 && t.actual_rate == 10 && t.adaptation == 10,
        "overload threshold inclusive10"
    );
    ran(update_timing(t, 40));
    require(
        t.actual_rate == 9 && t.adaptation == 0 && (t.flags & 4) == 0,
        "overload11 lowers rate, flag uses old rate"
    );
    t = timing();
    t.actual_rate = 9;
    t.adaptation = -99;
    ran(update_timing(t, 0));
    require(
        t.adaptation == -100 && t.actual_rate == 9 && (t.flags & 4) != 0,
        "spare threshold inclusive-100"
    );
    ran(update_timing(t, 0));
    require(t.adaptation == 0 && t.actual_rate == 10, "spare-101 restores rate");
    // Speed 0, which a mod's speed range allows: the clock runs no tick, keeps
    // its fraction and does not count as paused.
    t = timing();
    t.actual_rate = 0;
    t.requested_rate = 0;
    t.remainder = 0.5f;
    ran(update_timing(t, 300));
    require(
        t.pending_steps == 0 && t.remainder == 0.5f && t.actual_rate == 0 && (t.flags & 4) == 0,
        "speed 0 runs no tick"
    );
    t = timing();
    t.adaptation = 32767;
    ran(update_timing(t, 20));
    require(t.adaptation == -32768 && t.actual_rate == 10, "signed16 increment wraps");
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 2, 1, 0};
    t.players[1] = {true, 3, 0, 0};
    t.players[2] = {true, 3, 0x8000, 4000};
    t.players[3] = {true, 3, 1, 4000};
    ran(update_timing(t, 1));
    require(
        t.slowest_player == 2 && t.lag_bits == 1000 && (t.flags & 2) != 0,
        "player eligibility unsigned, first tie wins"
    );
    require(
        t.pending_steps == 0 && t.remainder > 0.962f && t.remainder < 0.964f, "lag slowdown factor"
    );
    t = timing();
    t.tick = 5000;
    t.players[9] = {true, 3, 1, 0};
    ran(update_timing(t, 100));
    require(t.lag_bits == 5000 && t.pending_steps == 1, "lag floor and clamp");
    t = timing();
    t.flags = 2;
    t.tick = 1000;
    t.players[0] = {true, 3, 1, 101};
    ran(update_timing(t, 1));
    require((t.flags & 2) == 0, "lag899 clears throttle flag");
    t = timing();
    t.remainder = std::numeric_limits<float>::quiet_NaN();
    const auto previous = t.previous_clock;
    require(
        update_timing(t, 1) == LoopError::nonfinite_remainder && t.previous_clock == previous,
        "corrupt remainder rejected before any change"
    );
    t = timing();
    t.precision = static_cast<Precision>(32);
    t.pending_steps = 4;
    require(
        update_timing(t, 30) == LoopError::unsupported_precision && t.previous_clock == 30 &&
            t.pending_steps == 4,
        "unsupported precision rejected with the pending steps kept"
    );
    require(scaled_clock(0xffffffffu, 1000) == 4294966u, "clock product wraps before divide");
}

void test_timing_kingdoms_rules() {
    // The second game's pacing values: a lag threshold of 120, a heavy-lag
    // flag at 450, the below-rate bit at 8 and a speed floor of 0. Its lag
    // multiplier falls from 1 at no lag by the stored per-tick value.
    TimingRules rules;
    rules.lag_threshold = 120;
    rules.lag_cap = 3600;
    rules.lag_base = 1.0;
    rules.lag_origin = 0;
    rules.lag_slowdown = std::bit_cast<double>(0x3f32d50a012d50a0ull);
    rules.lag_minimum_at = 3446;
    rules.lag_minimum = 0.01;
    rules.heavy_lag_threshold = 450;
    rules.lag_flag = 2u;
    rules.heavy_flag = 4u;
    rules.below_rate_flag = 8u;
    rules.speed_floor = 0u;

    auto t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 119};
    ran(update_timing(t, 1, rules));
    require((t.flags & 2) == 0 && (t.flags & 4) == 0, "kingdoms lag119 sets no flag");
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 120};
    ran(update_timing(t, 5, rules));
    require(
        (t.flags & 2) != 0 && (t.flags & 4) == 0 && t.pending_steps == 4 && t.remainder > 0.82f &&
            t.remainder < 0.83f,
        "kingdoms lag120 slows from full speed"
    );
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 449};
    ran(update_timing(t, 1, rules));
    require((t.flags & 4) == 0, "kingdoms lag449 is not heavy");
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 450};
    ran(update_timing(t, 1, rules));
    require((t.flags & 4) != 0, "kingdoms lag450 is heavy");
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 0};
    ran(update_timing(t, 100, rules));
    require(t.pending_steps == 1, "kingdoms lag floor and clamp");
    t = timing();
    t.actual_rate = 9;
    ran(update_timing(t, 0, rules));
    require((t.flags & 8) != 0 && (t.flags & 4) == 0, "kingdoms below-rate bit is 8");
    // The speed floor: an overloaded streak lowers a rate of 1 to 0 with
    // these rules, where the default rules keep it at 1.
    t = timing();
    t.actual_rate = 1;
    t.requested_rate = 1;
    t.adaptation = 10;
    ran(update_timing(t, 200, rules));
    require(t.actual_rate == 0 && t.adaptation == 0, "kingdoms overload lowers to the floor");
    t = timing();
    t.actual_rate = 1;
    t.requested_rate = 1;
    t.adaptation = 10;
    ran(update_timing(t, 200));
    require(t.actual_rate == 1 && t.adaptation == 0, "default overload keeps the floor of 1");
    require(raised_game_speed(-1, 0) == 0 && raised_game_speed(9, 7) == 9, "raise speed bounds");
    require(
        raised_game_speed(5, 5) == 5 && lowered_game_speed(1, 0) == 0 &&
            lowered_game_speed(-1, 0) == -1,
        "speed steps stop at their bounds"
    );
}

void test_timing_rule_boundaries() {
    // The default rules at their own boundaries: a lag of exactly 900 sets
    // the lag flag, and a lag of 1000 slows the steps.
    auto t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 900};
    ran(update_timing(t, 1));
    require((t.flags & 2) != 0, "default lag900 sets the lag flag");
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 1000};
    ran(update_timing(t, 10));
    require(
        t.pending_steps == 5 && t.remainder > 0.628f && t.remainder < 0.631f,
        "default lag1000 slowdown fraction"
    );
    // The multiplier is measured back from the cap. At a lag of 1440 five clock
    // units come to just under four steps, so three run and the fraction rounds
    // up to a whole one; measured from a lag of 900 they would come to four.
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 1440};
    ran(update_timing(t, 5));
    require(t.pending_steps == 3 && t.remainder == 1.0f, "default lag1440 rounding");
    // The minimum multiplier: at a lag of 3572 the falling multiplier still
    // applies, so a thousand clock units leave its fraction.
    t = timing();
    t.tick = 5000;
    t.players[0] = {true, 3, 1, 5000 - 3572};
    ran(update_timing(t, 1000));
    require(t.remainder > 0.36f && t.remainder < 0.38f, "default lag3572 above the minimum");
    // The default speed floor: an overloaded streak lowers a rate of 2 to 1.
    t = timing();
    t.actual_rate = 2;
    t.requested_rate = 2;
    t.adaptation = 10;
    ran(update_timing(t, 100));
    require(t.actual_rate == 1 && t.adaptation == 0, "default overload lowers to the floor of 1");
    // A spare streak leaves a rate above its target where it is.
    t = timing();
    t.actual_rate = 10;
    t.requested_rate = 5;
    t.adaptation = -100;
    ran(update_timing(t, 1));
    require(t.actual_rate == 10 && t.adaptation == 0, "spare streak keeps a rate above target");
}

void test_clock_turn() {
    // At 30 units a second the reading turns over to 0 past 2^32 / 30
    // milliseconds, and again with the milliseconds at 2^32.
    require(scaled_clock(0xffffffffu, 1) == scaled_clock_turn, "the largest reading");
    require(scaled_clock(143'165'576u, 30) == scaled_clock_turn, "the reading before a turn");
    require(scaled_clock(143'165'577u, 30) == 0, "the reading after a turn");
    require(scaled_clock(0xffffffffu, 30) > scaled_clock_turn - 2, "the reading before 2^32 ms");
    // Before, at and after another reading; a reading turned over to 0 lies after.
    require(scaled_clock_before(1000, 1003), "a smaller reading lies before");
    require(!scaled_clock_before(1003, 1003), "an equal reading does not");
    require(!scaled_clock_before(1004, 1003), "a larger reading lies after");
    require(!scaled_clock_before(5, scaled_clock_turn - 2), "a turned reading lies after");
    require(!scaled_clock_before(scaled_clock_turn, 4), "a larger reading lies after, however far");
    // A wait past the largest reading is due after the turn.
    require(scaled_clock_before(scaled_clock_turn, scaled_clock_turn + 6), "before a wait");
    require(!scaled_clock_before(3, scaled_clock_turn + 6), "after a wait across the turn");
    // Half a turn is as far as a reading lies before another.
    require(scaled_clock_before(0, scaled_clock_turn / 2 - 1), "within half a turn");
    require(!scaled_clock_before(0, scaled_clock_turn / 2), "half a turn back has turned");
    // Units between readings, across the turn as well.
    require(scaled_clock_elapsed(1030, 1000) == 30, "units between readings");
    require(scaled_clock_elapsed(7, 7) == 0, "no units");
    require(scaled_clock_elapsed(20, scaled_clock_turn - 10) == 30, "units across the turn");
    require(
        scaled_clock_elapsed(scaled_clock(1000u, 30), scaled_clock(0xffffffffu - 1000u, 30)) == 60,
        "two seconds across 2^32 ms"
    );
}

void test_ticks() {
    State s;
    s.timing.pending_steps = 1;
    s.multiplayer_active = true;
    s.local_player_index = 9;
    Trace h;
    ran(run_ticks(s, h, true));
    const std::vector<uint32_t> want = {
        call(Step::process_player_commands),
        0xf0000000,
        call(Step::tick_unit_movement),
        0xf0000001,
        call(Step::tick_projectiles),
        0xf0000007,
        call(Step::tick_explosion_pieces),
        0xf0000008,
        call(Step::tick_players),
        0xf0000002,
        call(Step::tick_features),
        call(Step::step_spans),
        call(Step::schedule_random_event),
        call(Step::step_meteor_strike),
        call(Step::tick_camera),
        0xf0000008,
        call(Step::flush_fx_lists),
        0xf0000006,
        call(Step::tick_blink_counter),
        0xf0000008,
        share,
        send_all,
        0xf0000000,
        call(Step::noop),
        call(Step::noop),
        call(Step::noop),
        call(Step::advance_event_index),
        expire_coverage,
        0xf0000008
    };
    require(
        h.events == want && s.timing.tick == 1 && s.timing.pending_steps == 1,
        "live tick exact call ordering and unconsumed count"
    );
    s = {};
    s.timing.pending_steps = 2;
    s.timing.tick = 0xffffffffu;
    Trace mutation;
    mutation.mutate_pending = true;
    ran(run_ticks(s, mutation, false));
    require(mutation.observed_ticks == std::vector<uint32_t>{0, 1}, "count snapshot and tick wrap");
    s = {};
    Trace zero;
    ran(run_ticks(s, zero, false));
    require(
        zero.events == std::vector<uint32_t>(
                           {call(Step::noop),
                            call(Step::noop),
                            call(Step::noop),
                            call(Step::advance_event_index),
                            expire_coverage,
                            0xf0000008}
                       ),
        "zero count still runs trailer"
    );
    s = {};
    s.timing.pending_steps = 1;
    s.multiplayer_active = true;
    Trace clear;
    clear.clear_multiplayer = true;
    ran(run_ticks(s, clear, true));
    require(
        std::find(clear.events.begin(), clear.events.end(), share) == clear.events.end(),
        "multiplayer flag read after callbacks"
    );
    s = {};
    s.timing.pending_steps = -1;
    Trace negative;
    require(
        run_ticks(s, negative, false) == LoopError::negative_pending_steps &&
            negative.events.empty(),
        "negative count rejected before any call"
    );
}

void test_frames() {
    State s;
    s.session_flags = 1;
    s.timing = timing();
    s.timing.flags = 1;
    s.multiplayer_active = true;
    s.paused_deadline = 50;
    Trace h;
    h.clocks = {100, 101, 102};
    ran(run_frame(s, h));
    require(s.paused_deadline == 162 && h.clock_index == 3, "paused deadline samples clock twice");
    const std::vector<uint32_t> paused = {
        sample_window,
        clock_read,
        send_all,
        call(Step::process_player_commands),
        clock_read,
        clock_read,
        slot_id,
        notice,
        0xf0000000,
        call(Step::dispatch_debug_hotkeys),
        call(Step::update_talk_scroll),
        call(Step::collect_visible_units),
        hud_overlay,
        0xf0000008,
        call(Step::noop),
        call(Step::noop)
    };
    require(h.events == paused, "paused branch call ordering");
    s = {};
    s.frame_flags = 0x11;
    s.panel_unit_id = 19;
    Trace skip;
    ran(run_frame(s, skip));
    require(
        skip.clock_index == 0 && s.panel_unit_id == 0 && s.frame_flags == 0x11,
        "nonlive suspended path skips timing and clears field"
    );
    s = {};
    s.frame_flags = 0x10;
    s.timing.flags = 1;
    Trace resume;
    ran(run_frame(s, resume));
    require(
        s.frame_flags == 0 && resume.events[3] == call(Step::collect_visible_units) &&
            resume.events[4] == call(Step::update_order_panel),
        "resume transition clears flag before callback"
    );
    s = {};
    s.timing.flags = 1;
    s.capture_enabled = 1;
    s.capture_rate = 7;
    s.next_capture_tick = 10;
    s.timing.tick = 10;
    const std::string name = "movie";
    std::copy(name.begin(), name.end(), s.capture_path.begin());
    Trace capture;
    capture.clocks = {123};
    ran(run_frame(s, capture));
    require(
        s.next_capture_tick == 14 && s.timing.previous_clock == 123,
        "capture uses integer30/rate and resets clock"
    );
    s = {};
    s.session_flags = 1;
    s.timing = timing();
    s.deferred_flags = 0x14;
    Trace live;
    live.clocks = {1};
    live.deferred_result = true;
    ran(run_frame(s, live));
    require(
        s.timing.tick == 1 && s.deferred_flags == 0x10, "live deferred bit cleared on success only"
    );
    s = {};
    s.timing.flags = 1;
    s.capture_enabled = 1;
    s.capture_rate = 7;
    s.capture_path.fill('m');
    Trace unterminated;
    require(
        run_frame(s, unterminated) == LoopError::unterminated_capture_path &&
            std::find(unterminated.events.begin(), unterminated.events.end(), frame_capture) ==
                unterminated.events.end(),
        "unterminated capture path rejected before the frame is saved"
    );
    s = {};
    s.timing.flags = 1;
    s.capture_enabled = 1;
    std::copy(name.begin(), name.end(), s.capture_path.begin());
    Trace zero_rate;
    require(
        run_frame(s, zero_rate) == LoopError::zero_capture_rate &&
            zero_rate.events.back() == frame_capture,
        "zero capture rate rejected once the frame is saved"
    );
}

void test_modes() {
    ModeState s;
    ModeEnvironment env;
    Trace h;
    h.mode_observer = &s;
    const std::array<ModeCallback, 8> target = {
        ModeCallback::enter_frontend,
        ModeCallback::reset_to_frontend,
        ModeCallback::frontend,
        ModeCallback::idle_stats,
        ModeCallback::skirmish_setup,
        ModeCallback::game_load,
        ModeCallback::game,
        ModeCallback::end_game
    };
    for (int32_t i = 0; i < 8; ++i) {
        s.mode = 1234567;
        set_mode(s, i, env, h);
        require(
            s.callback && *s.callback == target[static_cast<std::size_t>(i)],
            "mode pointer identity"
        );
        require(
            h.input == (i == 6 ? ExitHandler::confirm_exit : ExitHandler::leave_game),
            "leave_game input selection"
        );
    }
    set_mode(s, -1, env, h);
    require(!s.callback && s.mode == -1, "negative mode preserves value, null callback");
    set_mode(s, 8, env, h);
    require(!s.callback, "out of range mode");
    env = {true, 1, 2, 0};
    set_mode(s, 6, env, h);
    require(
        h.input == ExitHandler::exit_to_windows_prompt,
        "exit_to_windows_prompt overrides confirm_exit"
    );
    env.game_launched = 1;
    set_mode(s, 6, env, h);
    require(
        h.input == ExitHandler::confirm_exit,
        "exit_to_windows_prompt disabled while a launched battle runs"
    );
}
} // namespace

// A multiplayer session restarts the requested and actual speed at the normal
// speed, 10; a single player one keeps its speeds, except that it never starts
// at 0, where no tick runs. Every session clears the tick remainder.
void test_mode_timing_reset() {
    Timing t{};
    t.requested_rate = 17;
    t.actual_rate = 15;
    t.remainder = 0.5f;
    reset_mode_timing(t, false);
    require(
        t.requested_rate == 17 && t.actual_rate == 15 && t.remainder == 0.0f,
        "single player keeps speeds"
    );
    t.remainder = 0.75f;
    reset_mode_timing(t, true);
    require(
        t.requested_rate == 10 && t.actual_rate == 10 && t.remainder == 0.0f,
        "multiplayer normal speed"
    );
    t.requested_rate = 0;
    t.actual_rate = 0;
    reset_mode_timing(t, false);
    require(t.requested_rate == 10 && t.actual_rate == 10, "a saved speed of 0 starts at normal");
    t.requested_rate = 0;
    t.actual_rate = 5;
    reset_mode_timing(t, false);
    require(t.requested_rate == 10 && t.actual_rate == 10, "a requested 0 starts both at normal");
    t.requested_rate = 7;
    t.actual_rate = 0;
    reset_mode_timing(t, false);
    require(
        t.requested_rate == 7 && t.actual_rate == 7, "an actual 0 starts at the requested speed"
    );
    t.requested_rate = 1;
    t.actual_rate = 1;
    reset_mode_timing(t, false);
    require(t.requested_rate == 1 && t.actual_rate == 1, "a saved speed of 1 is kept");
}

// The lag guard lets steps run while a remote player was heard within the
// period; once all have been silent for it, one step runs per period, and a
// player heard again opens it at once.
void test_lag_guard() {
    using namespace oa::base::game_loop;
    LagGuard guard{};
    require(lag_guard_step(guard, 0, 0, 100000) == LagGuardStep::run, "a period of 0 is off");
    require(lag_guard_step(guard, 500, 1000, 499) == LagGuardStep::run, "heard within the period");
    require(lag_guard_step(guard, 500, 1000, 500) == LagGuardStep::closing, "silent: it closes");
    require(guard.closed && guard.closed_at_ms == 1000, "closed at 1000");
    require(lag_guard_step(guard, 500, 1016, 516) == LagGuardStep::held, "held within the period");
    require(lag_guard_step(guard, 500, 1499, 999) == LagGuardStep::held, "still held");
    require(lag_guard_step(guard, 500, 1500, 1000) == LagGuardStep::run, "one step per period");
    require(lag_guard_step(guard, 500, 1516, 1016) == LagGuardStep::held, "then held again");
    require(lag_guard_step(guard, 500, 1600, 20) == LagGuardStep::opening, "heard: it opens");
    require(!guard.closed, "open");
    require(lag_guard_step(guard, 500, 1616, 36) == LagGuardStep::run, "and runs freely");
}

int main() {
    try {
        test_lag_guard();
        test_mode_timing_reset();
        test_timing();
        test_timing_kingdoms_rules();
        test_timing_rule_boundaries();
        test_clock_turn();
        test_ticks();
        test_frames();
        test_modes();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
    std::cout << "game-loop coordinator cases passed\n";
}
