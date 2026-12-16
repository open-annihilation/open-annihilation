// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana and cloak for one unit, a heading's horizontal vector, the object-cache
// scale, veteran levels for the current selection, the wind command, a unit
// definition's key, and the live game speed.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/health.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::core::commands {
namespace {

/// Sign bit of a binary32 value.
constexpr uint32_t float_sign_bit = 0x80000000u;

/// Magnitude of an infinity. A larger magnitude is not a number.
constexpr uint32_t float_infinity_magnitude = 0x7f800000u;

/// Alive unit. Cloak and recharge run only then.
constexpr uint32_t unit_alive = OA_KINGDOMS_UNIT_ALIVE;

/// The unit is cloaked.
constexpr uint32_t unit_cloaked = OA_KINGDOMS_UNIT_CLOAKED;

/// While this bit is set, a cloaked unit does not spend cloak mana.
constexpr uint32_t cloak_spend_held = 0x400u;

/// Either of these flag bits selects the moving cloak cost.
constexpr uint32_t cloak_moving = 0xcu;

/// Activity bit set while cloak mana is being spent, and cleared otherwise.
constexpr uint8_t cloak_activity_bit = 4;

/// Mode that sets the activity bit.
constexpr int32_t activity_set = 1;

/// Mode that clears the activity bit.
constexpr int32_t activity_clear = 0;

/// Ticks added to the simulation tick when a cloak spend cannot be paid.
constexpr uint32_t cloak_retry_ticks = 0x5au;

/// Mission kind that opens the game speed at 10.
constexpr int32_t multiplayer_mission_kind = 3;

/// Target stored for that mission kind.
constexpr int32_t multiplayer_game_speed = 10;

/// Token count that parses a scale. Any other count stores 1.
constexpr int32_t scale_token_count = 2;

/// Index of the scale token. Token 0 is the command name.
constexpr int32_t scale_token_index = 1;

/// Parsed scale below this, or not a number, is stored as this value.
constexpr double scale_floor = 0.5;

/// Scale stored when the token count is not two.
constexpr float scale_default = 1.0f;

/// Token count that parses a veteran level. Fewer tokens use the cap.
constexpr int32_t experience_token_count = 2;

/// Index of the level token.
constexpr int32_t experience_token_index = 1;

/// Level below this becomes this value, before the cap is applied.
constexpr int32_t experience_floor = 0;

/// Token count that stores a wind speed and direction.
constexpr int32_t wind_token_count = 3;

/// Index of the wind speed.
constexpr int32_t wind_speed_index = 1;

/// Index of the wind direction.
constexpr int32_t wind_direction_index = 2;

/// Fallback parsed when a token index is outside the count.
constexpr int32_t token_fallback = 0;

/// Numbers passed with the wind usage line.
constexpr int32_t wind_usage_second = 2;
constexpr int32_t wind_usage_third = 0;
constexpr int32_t wind_usage_fourth = 10;

/// Text of the wind usage line.
constexpr char wind_usage[] = "usage : wind speed direction";

/// Generator step. The state becomes state times this, plus the addend.
constexpr uint32_t generator_multiplier = 0x343fdu;

/// Added after the generator multiplies.
constexpr uint32_t generator_addend = 0x269ec3u;

/// Low bits of the generator's high half. The draw is this mask wide.
constexpr uint32_t generator_mask = 0x7fffu;

/// Divisor of the wind draw. The quotient truncates toward zero.
constexpr int32_t wind_draw_divisor = 0x8000;

/// Draw multiplier when the absolute wind_y is at most wind_x.
constexpr int32_t wind_long_span = 10;

/// Added to that quotient.
constexpr int32_t wind_long_extra = 5;

/// Draw multiplier when the absolute wind_y is greater than wind_x.
constexpr int32_t wind_short_span = 6;

/// Added to that quotient.
constexpr int32_t wind_short_extra = 3;

/// Ticks in one step of the wind gap.
constexpr int32_t wind_gap_ticks = 30;

/// Bytes copied from a unit definition's key.
constexpr std::size_t name_copy_bytes = 32;

/// Last stored byte, always 0.
constexpr std::size_t name_terminator = 31;

/// High half of a definition index, which is ignored.
constexpr uint32_t name_index_mask = 0xffffu;

/// Name of the selection list a full store reports.
constexpr char selected_units[] = "selected units";

[[noreturn]] void missing(std::string_view name) noexcept {
    oa::kingdoms::sim::core::not_implemented(name);
}

/// Names `name` and ends the program.
///
/// Nothing is written past the list.
[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Hook>
void require_hook(Hook hook, std::string_view name) noexcept {
    if (hook == nullptr)
        missing(name);
}

/// True for zero of either sign and for a value that is not a number.
[[nodiscard]] bool zero_or_not_a_number(float value) noexcept {
    const uint32_t magnitude = std::bit_cast<uint32_t>(value) & ~float_sign_bit;
    return magnitude == 0u || magnitude > float_infinity_magnitude;
}

/// Rounds the new balance. A non-number keeps the larger payload, preferring
/// the positive sign on a tie. Invalid arithmetic on infinities has no payload.
float stored_balance(double result, float current, float amount) noexcept {
    if (result == result)
        return static_cast<float>(result);
    constexpr uint32_t quiet_bit = 0x00400000u;
    const auto left = std::bit_cast<uint32_t>(current);
    const auto right = std::bit_cast<uint32_t>(amount);
    const auto a = left & ~float_sign_bit;
    const auto b = right & ~float_sign_bit;
    if (std::max(a, b) <= float_infinity_magnitude)
        return std::bit_cast<float>(float_sign_bit | float_infinity_magnitude | quiet_bit);
    const auto chosen = a == b ? std::min(left, right) : (a > b ? left : right);
    return std::bit_cast<float>(chosen | quiet_bit);
}

/// Absolute value. The most negative integer stays the most negative integer.
[[nodiscard]] int32_t signed_abs(int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t mask = static_cast<uint32_t>(value >> 31);
    return static_cast<int32_t>((bits ^ mask) - mask);
}

/// Negation. The most negative integer stays the most negative integer.
[[nodiscard]] int32_t wrapping_neg(int32_t value) noexcept {
    return static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

/// One draw. The state wraps as a 32-bit sum, and the draw is non-negative.
[[nodiscard]] int32_t next_draw(uint32_t& generator) noexcept {
    generator = generator * generator_multiplier + generator_addend;
    return static_cast<int32_t>((generator >> 16) & generator_mask);
}

void send_activity(const ActivityHooks& activity, KingdomsUnit& unit, int32_t mode) noexcept {
    require_hook(activity.send, "net_send_unit_activity");
    activity.send(activity.context, unit, cloak_activity_bit, mode);
}

} // namespace

void util_add_clamped_to_cap(KingdomsUnit& unit, float amount) noexcept {
    const float current = unit.mana_current;
    const double sum = static_cast<double>(current) + static_cast<double>(amount);
    unit.mana_current = sum > static_cast<double>(unit.mana_max)
                            ? unit.mana_max
                            : stored_balance(sum, current, amount);
}

uint8_t util_spend_if_covered(KingdomsUnit& unit, float cost) noexcept {
    const float current = unit.mana_current;
    if (cost > current)
        return 0;
    const double left = static_cast<double>(current) - static_cast<double>(cost);
    unit.mana_current = stored_balance(left, current, cost);
    return 1;
}

void sim_tick_mana_and_cloak(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsGame& game,
    const ActivityHooks& activity
) noexcept {
    if ((unit.flags & unit_alive) == 0)
        return;
    if (zero_or_not_a_number(unit.build_remaining))
        util_add_clamped_to_cap(unit, definition.mana_recharge);
    const uint32_t flags = unit.flags;
    if ((flags & unit_cloaked) != 0 && (flags & cloak_spend_held) == 0 &&
        unit.callback_cleared <= game.sim_tick) {
        const float cost =
            (flags & cloak_moving) == 0 ? definition.cloak_cost : definition.cloak_cost_moving;
        if (util_spend_if_covered(unit, cost)) {
            send_activity(activity, unit, activity_set);
            return;
        }
        const uint32_t updated = game.sim_tick + cloak_retry_ticks;
        if (updated > unit.callback_cleared)
            unit.callback_cleared = updated;
    }
    send_activity(activity, unit, activity_clear);
}

HeadingVector sim_heading_vector_negated(uint16_t heading, int32_t magnitude) noexcept {
    const int32_t along = oa::base::game_math::sine_scaled(heading, magnitude);
    const int32_t across = oa::base::game_math::cosine_scaled(heading, magnitude);
    return HeadingVector{wrapping_neg(along), 0, wrapping_neg(across)};
}

void sim_set_object_cache_scale(
    const ConsoleCommand& command,
    float& scale,
    cache::ObjectCache& object_cache,
    const ConsoleHooks& console,
    const CacheHooks& cache
) noexcept {
    if (command.count == scale_token_count) {
        require_hook(console.token_float, "console_get_token_float");
        const double parsed =
            console.token_float(console.context, command, scale_token_index, token_fallback);
        scale = static_cast<float>(parsed);
        if (!(parsed >= scale_floor))
            scale = static_cast<float>(scale_floor);
    } else {
        scale = scale_default;
    }
    require_hook(cache.report_cache_size, "object cache size");
    cache.report_cache_size(cache.context);
    cache::sim_rebuild_object_cache(object_cache);
}

void sim_set_selected_experience(
    const ConsoleCommand& command,
    int32_t experience_cap,
    std::span<SelectedUnit> store,
    std::size_t& stored,
    const ConsoleHooks& console,
    const SelectionHooks& selection
) noexcept {
    int32_t level = experience_cap;
    if (command.count >= experience_token_count) {
        require_hook(console.token_int, "console_get_token_int");
        level = console.token_int(console.context, command, experience_token_index, token_fallback);
    }
    if (level < experience_floor)
        level = experience_floor;
    if (level > experience_cap)
        level = experience_cap;

    require_hook(selection.next_selected, "ui_hud_append_selected_units");
    std::size_t count = 0;
    SelectedUnit next{};
    while (selection.next_selected(selection.context, next)) {
        if (count >= store.size())
            end_list_full(selected_units);
        store[count] = next;
        ++count;
    }
    stored = count;
    for (std::size_t index = 0; index < count; ++index) {
        oa::kingdoms::sim::health::set_veteran_level(
            *store[index].unit, *store[index].definition, level
        );
    }
}

void sim_command_set_wind(
    const ConsoleCommand& command,
    KingdomsGame& game,
    uint32_t& generator,
    const ConsoleHooks& console,
    const UsageHooks& usage
) noexcept {
    if (command.count < wind_token_count) {
        require_hook(usage.print_line, "net_handle_chat");
        usage.print_line(
            usage.context, wind_usage, wind_usage_second, wind_usage_third, wind_usage_fourth
        );
        return;
    }
    require_hook(console.token_int, "console_get_token_int");
    game.wind_speed = console.token_int(console.context, command, wind_speed_index, token_fallback);
    const int32_t direction =
        console.token_int(console.context, command, wind_direction_index, token_fallback);
    game.wind_dir = static_cast<int16_t>(direction);
    const uint16_t heading = static_cast<uint16_t>(game.wind_dir);
    game.wind_x = oa::base::game_math::sine_scaled(heading, game.wind_speed);
    game.wind_y = oa::base::game_math::cosine_scaled(heading, game.wind_speed);

    int32_t span = wind_long_span;
    int32_t extra = wind_long_extra;
    if (signed_abs(game.wind_y) > game.wind_x) {
        span = wind_short_span;
        extra = wind_short_extra;
    }
    const int32_t scaled = static_cast<int32_t>(
        (static_cast<int64_t>(next_draw(generator)) * span) / wind_draw_divisor
    );
    const uint32_t gap =
        static_cast<uint32_t>(scaled + extra) * static_cast<uint32_t>(wind_gap_ticks);
    game.wind_next = game.sim_tick + gap;
    game.wind_changed = static_cast<uint16_t>(game.wind_changed | OA_KINGDOMS_WIND_CHANGED_BIT);
}

void sim_copy_unit_def_name(
    char (&destination)[32], const KingdomsUnitDef* table, uint32_t index
) noexcept {
    const char* source = table[index & name_index_mask].unitname;
    std::size_t copied = 0;
    for (; copied < name_copy_bytes && source[copied] != '\0'; ++copied)
        destination[copied] = source[copied];
    for (; copied < name_copy_bytes; ++copied)
        destination[copied] = '\0';
    destination[name_terminator] = '\0';
}

void sim_snap_game_speed(GameSpeed& speed, KingdomsGame& game, int32_t mission_kind) noexcept {
    if (mission_kind == multiplayer_mission_kind)
        speed.target = multiplayer_game_speed;
    speed.live = speed.target;
    game.clock_accum = 0.0f;
}

void sim_raise_game_speed(GameSpeed& speed) noexcept {
    if (speed.live < speed.target)
        speed.live += 1;
}

void sim_lower_game_speed(GameSpeed& speed) noexcept {
    if (speed.live > 0)
        speed.live -= 1;
}

} // namespace oa::kingdoms::sim::core::commands

static_assert(oa::kingdoms::sim::core::commands::commands_not_implemented.empty());
