// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match clock. One frame becomes an iteration count, and each iteration
// steps the match. Match start seeds both generators and waits until the
// loaded gate opens.

#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/core/mission_init.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"

#include "oa/base/game_math.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace oa::kingdoms::sim::core::tick {
namespace {

constexpr int k_seat_count = 10;
constexpr int k_switch_length = 9;
constexpr uint32_t k_autostop_count = 60;
constexpr int32_t k_lag_slow = 0x78;
constexpr int32_t k_lag_cap = 0xe10;
constexpr int32_t k_lag_heavy = 0x1c2;
constexpr int32_t k_iteration_limit = 5;
// The startup lock. The sight pass runs once after these steps, not after each one.
constexpr int32_t k_startup_steps = 2;
constexpr int16_t k_streak_high = 10;
constexpr int16_t k_streak_low = -100;
constexpr uint16_t k_unit_limit_floor = 0;
constexpr int32_t k_wind_turn = 0x4000;
constexpr int32_t k_wind_half = 0x2000;
constexpr int32_t k_wind_wide = 10;
constexpr int32_t k_wind_narrow = 6;
constexpr int32_t k_wind_wide_gap = 5;
constexpr int32_t k_wind_narrow_gap = 3;
constexpr int32_t k_wind_multiple = 30;
constexpr int32_t k_rand_divisor = 0x8000;
constexpr uint32_t k_crt_multiplier = 0x343fd;
constexpr uint32_t k_crt_increment = 0x269ec3;
constexpr uint64_t k_lag_unit_bits = 0x3f32d50a012d50a0ull;
constexpr int32_t k_resend_gap = 60;
constexpr uint32_t k_download_wait = 0x3e8;
constexpr uint32_t k_ready_wait = 0x32;
constexpr int32_t k_session_campaign = 1;
constexpr int32_t k_session_seats = 2;
constexpr int32_t k_session_download = 3;
constexpr int k_path_bytes = 260;
constexpr int32_t k_movie_dividend = 30;
constexpr uint8_t k_loaded_ack_bit = 4;
constexpr int32_t k_effect_reload = 7;
constexpr char k_timing_file[] = "c:\\TAKTimings.txt";
constexpr char k_timing_mode[] = "a+";

[[noreturn]] void missing(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <class Function>
Function need(Function function, const char* name) noexcept {
    if (function == nullptr)
        missing(name);
    return function;
}

uint32_t& runtime_seed(MatchClock& clock) noexcept {
    if (clock.runtime_seed == nullptr)
        missing("runtime generator");
    return *clock.runtime_seed;
}

void reseed(MatchClock& clock) noexcept {
    oa::base::game_math::seed_random(clock.generator, autostop_seed);
    runtime_seed(clock) = autostop_seed;
}

uint32_t runtime_draw(uint32_t& seed) noexcept {
    seed = seed * k_crt_multiplier + k_crt_increment;
    return (seed >> 16) & 0x7fffu;
}

int32_t absolute(int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t sign = static_cast<uint32_t>(value >> 31);
    return static_cast<int32_t>((bits ^ sign) - sign);
}

oa_ref32 seat_offset(const KingdomsGame& game, const KingdomsPlayer& player) noexcept {
    const auto* base = reinterpret_cast<const char*>(&game);
    const auto* at = reinterpret_cast<const char*>(&player);
    return static_cast<oa_ref32>(at - base);
}

phases::PhaseClock& phase_clock(KingdomsGame& game) noexcept {
    return game.phase_timer;
}

// The sample returns at once when sampling is zero. The call is still made
// whenever phase marks are on.
void mark_if(KingdomsGame& game, const TickHooks& hooks, int32_t index) noexcept {
    if (game.phase_timer.phase_marks == 0)
        return;
    phases::sim_accumulate_phase_cycles(phase_clock(game), index, hooks.phase);
}

EffectSlot& effect(const TickHooks& hooks) noexcept {
    EffectSlot* slot = need(hooks.effect_slot, "render_effect_singleton")(hooks.context);
    if (slot == nullptr)
        missing("render_effect_singleton");
    return *slot;
}

template <class Record>
Record& record(Record* pointer, const char* name) noexcept {
    if (pointer == nullptr)
        missing(name);
    return *pointer;
}

// Counts the effect down, or reloads it and flips the toggle once it is not
// positive.
void step_effect(EffectSlot& slot) noexcept {
    if (slot.countdown > 0) {
        slot.countdown -= 1;
        return;
    }
    slot.countdown = k_effect_reload;
    slot.toggle = static_cast<uint8_t>(slot.toggle == 0 ? 1 : 0);
}

void one_iteration(
    KingdomsGame& game,
    MatchClock& clock,
    int32_t network,
    int32_t original,
    int32_t remaining,
    const TickRecords& records,
    const TickHooks& hooks
) noexcept {
    if (sim_read_autostop(clock) != 0)
        reseed(clock);
    game.sim_tick += 1u;
    if (network != 0) {
        need(hooks.dispatch_records, "net_dispatch_records")(hooks.context);
        mark_if(game, hooks, 0);
    }
    if (hooks.sample_tick)
        hooks.sample_tick(hooks.context);
    need(hooks.scan_units, "sim_scan_live_units")(hooks.context);
    mark_if(game, hooks, 0x1f);
    walk::sim_step_units_and_send_state(
        game, record(records.walk, "sim_step_units_and_send_state")
    );
    mark_if(game, hooks, 1);
    need(hooks.step_shots, "sim_step_shot_records")(hooks.context);
    mark_if(game, hooks, 0x13);
    need(hooks.destroy_fixed, "cpp_destroy_object")(hooks.context);
    mark_if(game, hooks, 0x14);
    need(hooks.tick_player_status, "net_tick_player_status")(hooks.context, original, remaining);
    mark_if(game, hooks, 2);
    need(hooks.tick_map_features, "net_tick_map_features")(hooks.context);
    need(hooks.tick_anim_plays, "render_tick_anim_plays")(hooks.context);
    sim_step_wind(game, clock);
    need(hooks.chase_focus, "render_chase_focus")(hooks.context);
    mark_if(game, hooks, 0x15);
    need(hooks.prune_effects, "render_forward_effect_prune")(hooks.context);
    need(hooks.step_smoke, "render_step_smoke_emitter")(hooks.context);
    need(hooks.advance_effects, "render_advance_effect_nodes")(hooks.context);
    mark_if(game, hooks, 0x12);
    step_effect(effect(hooks));
    mark_if(game, hooks, 0x18);
    need(hooks.virtual_slot, "cpp_noop_virt")(hooks.context);
    mark_if(game, hooks, 0x15);
    if (network != 0 && clock.sync_gate != 0) {
        need(hooks.sync_object, "sync_object")(hooks.context, 0);
        mark_if(game, hooks, 0);
    }
}

void after_iterations(
    KingdomsGame& game, const TickRecords& records, const TickHooks& hooks
) noexcept {
    mark_if(game, hooks, 0x15);
    units::walk_occupied_seats(record(records.units, "walk_occupied_seats"));
    const auto& sight = record(records.sight_hooks, "expire_sight_queue");
    need(sight.expire, "expire_sight_queue")(
        record(records.sight_queue, "expire_sight_queue"), game, sight
    );
    mark_if(game, hooks, 0x1b);
    need(hooks.advance_messages, "net_advance_message_ring")(hooks.context);
    mark_if(game, hooks, 0x15);
    EffectSlot& slot = effect(hooks);
    need(hooks.plot_visible, "match_plot_visible_units")(hooks.context, slot);
    mark_if(game, hooks, 0x18);
}

void stalled_send(KingdomsGame& game, MatchClock& clock, const TickHooks& hooks) noexcept {
    if (clock.sync_gate != 0)
        need(hooks.sync_object, "sync_object")(hooks.context, 0);
    need(hooks.dispatch_records, "net_dispatch_records")(hooks.context);
    int32_t now = need(hooks.milliseconds, "video_scale_display_clock")(hooks.context);
    if (now > clock.resend_due) {
        now = need(hooks.milliseconds, "video_scale_display_clock")(hooks.context);
        clock.resend_due =
            static_cast<int32_t>(static_cast<uint32_t>(now) + static_cast<uint32_t>(k_resend_gap));
        need(hooks.send_ping, "net_send_ping")(hooks.context);
        need(hooks.step_countdown, "core_step_countdown_timer")(hooks.context);
    }
    mark_if(game, hooks, 0);
}

/// Finishes the input and visibility updates shared by both replay outputs.
void update_view(const InputHold& input, const TickHooks& hooks) noexcept {
    if (input.quiet == 0) {
        need(hooks.dispatch_keys, "console_dispatch_key")(hooks.context);
        need(hooks.edge_scroll, "render_edge_scroll_view")(hooks.context);
    }
    need(hooks.list_units, "render_list_playfield_units")(hooks.context);
}

/// Draws and records the desktop after the match and the visible list are current.
void draw_frame(KingdomsGame& game, const TickHooks& hooks) noexcept {
    need(hooks.refresh_desktop, "ui_hud_refresh_ingame_desktop")(hooks.context, 1, 1);
    if (game.movie_index > 0 && game.movie_due <= game.sim_tick) {
        need(hooks.write_picture, "write_picture")(hooks.context, game.movie_dir, "FRAM");
        if (game.movie_rate == 0)
            missing("movie rate");
        const int32_t span = k_movie_dividend / game.movie_rate;
        game.movie_due += static_cast<uint32_t>(span);
        const int32_t now = need(hooks.milliseconds, "video_scale_display_clock")(hooks.context);
        game.last_clock = static_cast<uint32_t>(now);
    }
    mark_if(game, hooks, 0x15);
}

void refill(KingdomsGame& game, const MatchStartArgs& start) noexcept {
    if (start.settings == nullptr || start.sight == nullptr || start.sight_queue == nullptr ||
        start.sight_hooks == nullptr) {
        missing("refill_sight");
    }
    const auto& units = record(start.units, "refill_sight");
    visibility::refill_sight(
        game,
        *start.settings,
        units.units,
        units.units + units.unit_count - 1,
        *start.sight,
        *start.sight_queue,
        *start.sight_hooks
    );
}

void refresh_classes(const MatchStartArgs& start) noexcept {
    if (start.classes == nullptr || start.path_hooks == nullptr)
        missing("sim_refresh_movement_classes");
    const std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count>
        classes(start.classes, data::defs_movement::move_class_count);
    movement::sim_refresh_movement_classes(classes, *start.path_hooks);
}

bool white_space(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

// White space, an optional sign, then decimal digits gathered in 32 bits that
// wrap. The count is kept when no digit follows.
void read_count(const char* text, uint32_t& count) noexcept {
    while (white_space(*text))
        ++text;
    bool negative = false;
    if (*text == '-' || *text == '+') {
        negative = *text == '-';
        ++text;
    }
    if (*text < '0' || *text > '9')
        return;
    uint32_t value = 0;
    while (*text >= '0' && *text <= '9') {
        value = value * 10u + static_cast<uint32_t>(*text - '0');
        ++text;
    }
    count = negative ? 0u - value : value;
}

bool paused(const KingdomsGame& game) noexcept {
    return (game.pause_bit & 1u) != 0;
}

} // namespace

uint32_t sim_read_autostop(MatchClock& clock) noexcept {
    if (clock.autostop_seen == 0) {
        if (clock.command_line == nullptr)
            missing("command line");
        const char* found = std::strstr(clock.command_line, "-AutoStop");
        if (found != nullptr) {
            clock.autostop_count = k_autostop_count;
            const char* after = found + k_switch_length;
            if (*after == '=')
                read_count(after + 1, clock.autostop_count);
        }
        clock.autostop_seen = 1;
    }
    return clock.autostop_count;
}

void sim_step_wind(KingdomsGame& game, MatchClock& clock) noexcept {
    if (game.wind_next >= game.sim_tick) {
        game.wind_changed = static_cast<uint16_t>(game.wind_changed & 0xfffeu);
        return;
    }
    const uint32_t span = static_cast<uint32_t>(game.max_wind - game.min_wind);
    const uint32_t drawn = oa::base::game_math::random_bounded(clock.generator, span);
    game.wind_speed = game.min_wind + static_cast<int32_t>(drawn);
    if (game.wind_speed != 0) {
        const uint32_t turn = oa::base::game_math::random_bounded(
            clock.generator, static_cast<uint32_t>(k_wind_turn)
        );
        const int16_t delta = static_cast<int16_t>(static_cast<int32_t>(turn) - k_wind_half);
        game.wind_dir = static_cast<int16_t>(game.wind_dir + delta);
    }
    const uint16_t heading = static_cast<uint16_t>(game.wind_dir);
    game.wind_x = oa::base::game_math::sine_scaled(heading, game.wind_speed);
    game.wind_y = oa::base::game_math::cosine_scaled(heading, game.wind_speed);
    const int32_t abs_y = absolute(game.wind_y);
    const int32_t scale = abs_y <= game.wind_x ? k_wind_wide : k_wind_narrow;
    const int32_t gap = abs_y <= game.wind_x ? k_wind_wide_gap : k_wind_narrow_gap;
    const int32_t roll = static_cast<int32_t>(runtime_draw(runtime_seed(clock)));
    const int32_t quot =
        static_cast<int32_t>((static_cast<int64_t>(roll) * scale) / k_rand_divisor);
    const int32_t grown = (quot + gap) * k_wind_multiple;
    game.wind_next = game.sim_tick + static_cast<uint32_t>(grown);
    const uint16_t high = static_cast<uint16_t>(game.wind_changed & 0xff00u);
    const uint16_t low = static_cast<uint16_t>((game.wind_changed | 1u) & 0xffu);
    game.wind_changed = static_cast<uint16_t>(high | low);
}

void sim_prepare_tick(
    KingdomsGame& game, MatchClock& clock, commands::GameSpeed& speed, const TickHooks& hooks
) noexcept {
    const int32_t now = need(hooks.milliseconds, "video_scale_display_clock")(hooks.context);
    const auto sample = static_cast<uint32_t>(now);
    game.clock_step = static_cast<int32_t>(sample - game.last_clock);
    if (clock.lock_step != 0 && clock.lock_ratio != 0)
        game.clock_step = clock.lock_ratio;
    game.last_clock = sample;

    uint16_t pace_bits =
        static_cast<uint16_t>(game.pause_bit & static_cast<uint16_t>(~pause_pace_bit));
    if (speed.live < speed.target)
        pace_bits = static_cast<uint16_t>(pace_bits | pause_pace_bit);
    game.pause_bit = pace_bits;

    double product = static_cast<double>(speed.live) * 0.1;
    int32_t smallest = static_cast<int32_t>(game.sim_tick);
    game.behind_seat = 0;
    for (int seat = 0; seat < k_seat_count; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (player.occupied == 0)
            continue;
        if (player.status != behind_seat_status)
            continue;
        if (player.unit_limit <= k_unit_limit_floor)
            continue;
        const int32_t body = static_cast<int32_t>(player.body_tick);
        if (body >= smallest)
            continue;
        game.behind_seat = seat_offset(game, player);
        smallest = body;
    }
    game.tick_lag = static_cast<int32_t>(game.sim_tick) - smallest;

    const int32_t lag = game.tick_lag;
    if (lag < k_lag_slow) {
        game.pause_bit =
            static_cast<uint16_t>(game.pause_bit & static_cast<uint16_t>(~pause_lag_bit));
        game.pause_bit =
            static_cast<uint16_t>(game.pause_bit & static_cast<uint16_t>(~pause_heavy_bit));
    } else {
        int32_t capped = lag;
        if (capped > k_lag_cap)
            capped = k_lag_cap;
        const double lag_unit = std::bit_cast<double>(k_lag_unit_bits);
        double factor = 1.0 - static_cast<double>(capped) * lag_unit;
        if (factor < 0.01)
            factor = 0.01;
        game.pause_bit = static_cast<uint16_t>(game.pause_bit | pause_lag_bit);
        product *= factor;
        if (capped < k_lag_heavy) {
            game.pause_bit =
                static_cast<uint16_t>(game.pause_bit & static_cast<uint16_t>(~pause_heavy_bit));
        } else {
            game.pause_bit = static_cast<uint16_t>(game.pause_bit | pause_heavy_bit);
        }
    }

    const double sum =
        static_cast<double>(game.clock_step) * product + static_cast<double>(game.clock_accum);
    const double whole = std::floor(sum);
    game.tick_iterations = oa::base::game_math::truncate_low32(whole);
    game.clock_accum = static_cast<float>(sum - whole);
    if (game.tick_iterations < 0)
        game.tick_iterations = 0;
    if (paused(game)) {
        game.tick_iterations = 0;
        return;
    }
    if (game.tick_iterations > k_iteration_limit) {
        game.tick_iterations = k_iteration_limit;
        game.frame_streak = static_cast<int16_t>(game.frame_streak + 1);
        if (game.frame_streak > k_streak_high) {
            game.frame_streak = 0;
            commands::sim_lower_game_speed(speed);
        }
        return;
    }
    game.frame_streak = static_cast<int16_t>(game.frame_streak - 1);
    if (game.frame_streak < k_streak_low) {
        game.frame_streak = 0;
        commands::sim_raise_game_speed(speed);
    }
}

void sim_tick(
    KingdomsGame& game,
    MatchClock& clock,
    int32_t network,
    const TickRecords& records,
    const TickHooks& hooks
) noexcept {
    int32_t countdown = game.tick_iterations;
    const int32_t original = countdown;
    if (countdown != 0) {
        for (;;) {
            countdown -= 1;
            one_iteration(game, clock, network, original, countdown, records, hooks);
            if (countdown == 0)
                break;
        }
    }
    after_iterations(game, records, hooks);
}

namespace {

/// Advances the match through the visible unit list before presentation.
void update_frame(
    KingdomsGame& game,
    MatchClock& clock,
    commands::GameSpeed& speed,
    const InputHold& input,
    const TickRecords& records,
    const TickHooks& hooks
) noexcept {
    if (sim_read_autostop(clock) != 0)
        reseed(clock);
    mark_if(game, hooks, 0x15);
    const bool sending = (game.send_enable & 1u) != 0;
    if (sending) {
        sim_prepare_tick(game, clock, speed, hooks);
        mark_if(game, hooks, 0x15);
        if (game.tick_iterations != 0) {
            sim_tick(game, clock, 1, records, hooks);
            mark_if(game, hooks, 0x15);
        } else if (paused(game)) {
            stalled_send(game, clock, hooks);
        }
    } else {
        sim_prepare_tick(game, clock, speed, hooks);
        if (!paused(game) && game.tick_iterations != 0) {
            sim_tick(game, clock, 0, records, hooks);
            mark_if(game, hooks, 0x15);
        }
    }
    update_view(input, hooks);
}

} // namespace

void sim_pump_frame(
    KingdomsGame& game,
    MatchClock& clock,
    commands::GameSpeed& speed,
    const InputHold& input,
    const TickRecords& records,
    const TickHooks& hooks
) noexcept {
    update_frame(game, clock, speed, input, records, hooks);
    draw_frame(game, hooks);
}

std::size_t pump_match_ticks(
    KingdomsGame& game,
    MatchClock& clock,
    commands::GameSpeed& speed,
    const TickRecords& records,
    const TickHooks& hooks,
    std::size_t count,
    ReplayOutput output,
    ReplaySession session,
    InputHold input
) noexcept {
    constexpr int32_t normal_speed = 10;
    const auto locked = clock.lock_step;
    const auto ratio = clock.lock_ratio;
    clock.lock_step = 1;
    std::size_t completed = 0;
    while (completed < count && (game.loaded_gate & loaded_gate_open_bit) &&
           ((game.send_enable & OA_KINGDOMS_SEND_ENABLE) != 0) ==
               (session == ReplaySession::network) &&
           !paused(game) && speed.live == normal_speed && speed.target == normal_speed &&
           game.clock_accum == 0.0f) {
        const auto before = game.sim_tick;
        const auto room = count - completed;
        clock.lock_ratio = static_cast<int32_t>(
            room < static_cast<std::size_t>(k_startup_steps)
                ? room
                : static_cast<std::size_t>(k_startup_steps)
        );
        if (output == ReplayOutput::desktop || game.movie_index > 0)
            sim_pump_frame(game, clock, speed, input, records, hooks);
        else
            update_frame(game, clock, speed, input, records, hooks);
        if (game.sim_tick == before)
            break;
        completed += static_cast<std::size_t>(game.sim_tick - before);
    }
    clock.lock_step = locked;
    clock.lock_ratio = ratio;
    return completed;
}

void sim_apply_seat_modes(KingdomsGame& game, const TickHooks& hooks) noexcept {
    for (int seat = 0; seat < k_seat_count; ++seat) {
        const uint8_t status = game.players[seat].status;
        int32_t mode = 0;
        if (status == seat_mode_local)
            mode = seat_mode_local;
        else if (status == seat_mode_remote)
            mode = seat_mode_remote;
        need(hooks.init_seat, "net_init_named_seat")(hooks.context, seat, mode, -1, 0);
        if (status == seat_mode_local) {
            game.periodic_seat = static_cast<uint8_t>(seat);
            game.local_seat = static_cast<uint8_t>(seat);
        }
    }
}

void sim_start_match(
    KingdomsGame& game,
    MatchClock& clock,
    int32_t forwarded,
    const MatchStartArgs& start,
    const TickHooks& hooks
) noexcept {
    (void)forwarded;
    CounterParts parts{};
    need(hooks.counter, "performance counter")(hooks.context, parts);
    clock.match_seed = start.seed.value_or(parts.low + parts.high);
    oa::base::game_math::seed_random(clock.generator, clock.match_seed);
    runtime_seed(clock) = start.seed ? *start.seed : static_cast<uint32_t>(std::time(nullptr));
    if (sim_read_autostop(clock) != 0)
        reseed(clock);
    game.sim_tick = 0;
    auto& setup = record(start.mission, "mission setup");
    auto& definitions = setup.definitions;
    definitions.filter.settings = start.settings;
    data::defs_units::defs_reload_unit_fbi(game, definitions);

    const oa_ref32 script = game.mission_script;
    if (script != 0) {
        need(hooks.open_account, "open_account")(hooks.context, script, "summary");
        const int32_t between = need(hooks.section_has_key, "section_has_key")(
            hooks.context, script, "BetweenMissions"
        );
        if (between == 0) {
            need(hooks.load_controllers, "net_load_seat_controllers")(hooks.context, script);
            const int32_t kind =
                need(hooks.session_kind, "sim_mission_first_dword")(hooks.context, game.mission);
            if (kind == k_session_seats)
                sim_apply_seat_modes(game, hooks);
        }
    }

    const int32_t kind =
        need(hooks.session_kind, "sim_mission_first_dword")(hooks.context, game.mission);
    if (kind == k_session_download) {
        const char* name = need(hooks.mission_name, "mission_name")(hooks.context, game.mission);
        const uint32_t ready =
            need(hooks.mission_ready, "mission_ready")(hooks.context, game.mission, name);
        if ((ready & 0xffu) == 0) {
            const char* named =
                need(hooks.mission_name, "mission_name")(hooks.context, game.mission);
            char path[k_path_bytes] = {};
            need(hooks.build_path, "vfs_build_variant_path")(
                hooks.context, 0, path, "MAPS", named, "KMP"
            );
            const uint32_t host =
                need(hooks.host_seat, "net_find_host_seat")(hooks.context) & 0xffu;
            if (host >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
                missing("net_find_host_seat");
            need(hooks.request_file, "net_alloc_file_request_slot")(
                hooks.context, path, game.players[host]
            );
            while ((need(hooks.file_pending, "net_any_file_slot_pending")(hooks.context) & 0xffu) ==
                   1u) {
                need(hooks.sleep, "sleep")(hooks.context, k_download_wait);
                const uint32_t progress =
                    need(hooks.file_progress, "net_lowest_file_slot_progress")(hooks.context);
                game.start_percent = static_cast<uint8_t>(progress);
            }
        }
        const char* named = need(hooks.mission_name, "mission_name")(hooks.context, game.mission);
        const int32_t resolved =
            need(hooks.resolve_mission, "defs_resolve_mission")(hooks.context, game.mission, named);
        if (resolved == 0) {
            const char* text =
                need(hooks.lookup_text, "lookup_text")(hooks.context, "FAILED_DOWNLOAD");
            need(hooks.report_failure, "report_failure")(hooks.context, text);
            std::abort();
        }
    }

    game.start_percent = 100;
    constexpr int32_t unit_list_slot = 5;
    data::defs_units::defs_select_mission_units(
        game,
        definitions,
        scenario::mission_units::sim_mission_string(setup.mission, unit_list_slot)
    );
    core_init_mission_state(game, clock, start, hooks);
    if (start.missing_service && !start.missing_service->empty())
        return;
    refill(game, start);
    const auto place = [&] {
        return start.run(hooks.spawn_units, hooks.context, "sim_spawn_mission_units") &&
               start.run(hooks.camera_start, hooks.context, "render_set_camera_to_start_entry");
    };

    if (game.mission_script != 0) {
        const oa_ref32 current = game.mission_script;
        need(hooks.open_account, "open_account")(hooks.context, current, "summary");
        const int32_t between = need(hooks.section_has_key, "section_has_key")(
            hooks.context, current, "BetweenMissions"
        );
        if (between == 0) {
            need(hooks.load_campaign, "campaign_load_session_state")(hooks.context, current);
            refresh_classes(start);
        } else if (!place()) {
            return;
        }
    } else {
        const int32_t alone =
            need(hooks.session_kind, "sim_mission_first_dword")(hooks.context, game.mission);
        if (alone == k_session_campaign && !place())
            return;
    }

    need(hooks.tick_player_status, "net_tick_player_status")(hooks.context, 1, 0);
    if (start.missing_service && !start.missing_service->empty())
        return;
    units::walk_occupied_seats(record(start.units, "walk_occupied_seats"));
    if (game.mission_script != 0) {
        const oa_ref32 current = game.mission_script;
        need(hooks.free_account, "defs_free_hapibank")(hooks.context, current);
        need(hooks.release_script, "release_script")(hooks.context, current);
        game.mission_script = 0;
    }
    game.loaded_gate = static_cast<uint8_t>(game.loaded_gate | k_loaded_ack_bit);
    while ((game.loaded_gate & loaded_gate_ready_bit) == 0) {
        const int32_t waiting =
            need(hooks.session_kind, "sim_mission_first_dword")(hooks.context, game.mission);
        if (waiting == k_session_download && need(hooks.host_id, "host_id")(hooks.context) == -1) {
            break;
        }
        need(hooks.sleep, "sleep")(hooks.context, k_ready_wait);
    }
    game.loaded_gate = static_cast<uint8_t>(game.loaded_gate | loaded_gate_open_bit);
}

void sim_time_match_load(
    KingdomsGame& game,
    MatchClock& clock,
    int32_t forwarded,
    const MatchStartArgs& start,
    const TickHooks& hooks
) noexcept {
    const double started = need(hooks.seconds, "win_get_high_res_time")(hooks.context);
    sim_start_match(game, clock, forwarded, start, hooks);
    const double elapsed = need(hooks.seconds, "win_get_high_res_time")(hooks.context) - started;
    if ((start.missing_service && !start.missing_service->empty()) || sim_read_autostop(clock) == 0)
        return;
    char text[1000];
    const int wrote =
        std::snprintf(text, sizeof text, "\n\nTook %f seconds to load game in new TAK.\n", elapsed);
    if (wrote < 0 || wrote >= static_cast<int>(sizeof text))
        missing("timing text");
    const auto count = static_cast<uint32_t>(wrote);
    (void)need(hooks.append_timing, "timing file")(
        hooks.context, k_timing_file, k_timing_mode, text, count
    );
}

} // namespace oa::kingdoms::sim::core::tick
