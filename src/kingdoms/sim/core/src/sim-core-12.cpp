// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit pool, a line of sight over the ground, and what a kill does to a
// live unit.

#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>

namespace oa::kingdoms::sim::core::pool {
namespace {

/// World units in one cell. A coordinate shifts down by this.
constexpr int32_t cell_shift = 20;

/// Added to a negative world coordinate before the cell shift.
constexpr int32_t cell_bias = 0xfffff;

/// Samples taken on top of the step count. Both ends are included.
constexpr int32_t line_end_samples = 2;

/// Added to the step count to name the divisor between the samples.
constexpr int32_t line_intervals = 1;

/// Orders seats by directplay_id.
constexpr int32_t order_by_id = 3;

/// A pool needs at least one slot in a window.
constexpr int32_t min_units_each = 1;

/// Bytes between one unit's reference and the next.
constexpr uint32_t unit_stride = 0x138;

/// One spare slot sits outside the ten windows.
constexpr int32_t spare_slots = 1;

/// The inclusive end is this many slots before the count.
constexpr int32_t end_slot_back = 1;

/// Spare slot's seat byte. It belongs to no seat.
constexpr uint8_t spare_seat_byte = 0xff;

/// squad_index on every window slot. All bits set.
constexpr int32_t callback_mark = -1;

/// Alive bit.
constexpr uint32_t unit_alive = OA_KINGDOMS_UNIT_ALIVE;

/// Set while the unit is dying.
constexpr uint32_t unit_dying = OA_KINGDOMS_UNIT_DYING;

/// Set with the dying bit so the player walk leaves the unit out.
constexpr uint32_t unit_held = 0x00001000u;

/// Cleared when the unit starts dying.
constexpr uint32_t unit_drop = 0x20000000u;

/// High nibble that removes the unit without starting Dying.
constexpr uint8_t wreck_immediate = 0xa0;

/// Mask of one wreck nibble.
constexpr uint8_t wreck_nibble = 0x0f;

/// Shift from the low wreck nibble to the high one.
constexpr uint8_t wreck_nibble_shift = 4;

/// Wreck byte stored on that carried record.
constexpr uint8_t carried_wreck = 0x80;

/// already_local passed for a carried unit. Killed does not run again.
constexpr int32_t carried_already_local = 1;

/// Squad a kill assigns. It clears the squad.
constexpr int32_t squad_none = -1;

/// Limit passed when a carried unit is detached.
constexpr int32_t detach_limit = 30000;

/// Kind passed when a carried unit is detached.
constexpr int32_t detach_kind = 8;

/// Trailing zero passed when a carried unit is detached.
constexpr int32_t detach_rest = 0;

/// Arguments passed when a carried unit is reparented.
constexpr int32_t reparent_first = 0;
constexpr int32_t reparent_second = -1;
constexpr int32_t reparent_third = 1;
constexpr int32_t reparent_fourth = 0;

/// Which value a death note and an order stop pass.
constexpr int32_t death_note = 1;
constexpr int32_t orders_on_kill = 0;
constexpr int32_t orders_on_clear = 1;

/// Kind a pool clear announces.
constexpr int32_t announce_kind = 10;

/// Argument of the motion stop.
constexpr int32_t motion_stop = 0;

/// Severity must be greater than this to start Killed or Dying.
constexpr int32_t severity_present = 0;

/// Script call shared by Killed and Dying.
constexpr int32_t script_callback = 0;
constexpr int32_t script_now = 1;
constexpr int32_t killed_argc = 3;
constexpr int32_t killed_tail = 0;
constexpr int32_t dying_argc = 1;
constexpr int32_t dying_pad = 0;

/// Seat statuses a playing-seat clear kills.
constexpr uint8_t playing_status_a = 1;
constexpr uint8_t playing_status_b = 2;

/// Ticks in one scheduled second.
constexpr uint32_t ticks_per_appearance = 30;

/// Bytes of the god schedule. A seat byte at or past this is not a mark.
constexpr int schedule_bytes = 12;

/// Killed callback name.
constexpr const char* killed_name = "Killed";

/// Dying callback name.
constexpr const char* dying_name = "Dying";

static_assert(OA_KINGDOMS_CELL == (1 << cell_shift));
static_assert(cell_bias == OA_KINGDOMS_CELL - 1);

static_assert(sizeof(KingdomsGame::block_after_units_per_player) == sizeof(uint16_t));
static_assert(sizeof(KingdomsGame::block_after_plot_count) == sizeof(uint16_t));
static_assert(sizeof(KingdomsPlayer::block_after_units_end) == sizeof(uint16_t) * 2);
static_assert(schedule_bytes == static_cast<int>(sizeof(GodSchedule)));
static_assert(unit_stride == sizeof(KingdomsUnit));

/// Names `name` and ends the program. The list is not grown.
[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Cell of a world coordinate, divided toward zero.
///
/// A negative coordinate adds the bias with 32-bit wrap, then shifts.
[[nodiscard]] int32_t cell_of(int32_t world) noexcept {
    // The sign, spread over every bit, keeps the bias only for a negative coordinate.
    constexpr int sign_shift = std::numeric_limits<int32_t>::digits;
    const uint32_t bias =
        static_cast<uint32_t>(world >> sign_shift) & static_cast<uint32_t>(cell_bias);
    return static_cast<int32_t>(static_cast<uint32_t>(world) + bias) >> cell_shift;
}

/// Absolute value with wrap. A minimum signed value stays that bit pattern.
[[nodiscard]] int32_t wrapped_abs(int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t mask = static_cast<uint32_t>(value >> 31);
    return static_cast<int32_t>((bits ^ mask) - mask);
}

/// Difference that wraps the way a 32-bit subtraction does.
[[nodiscard]] int32_t wrapped_diff(int32_t end, int32_t start) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(end) - static_cast<uint32_t>(start));
}

/// Sum that wraps the way a 32-bit addition does.
[[nodiscard]] int32_t wrapped_add(int32_t value, int32_t step) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) + static_cast<uint32_t>(step));
}

/// The hook, or the end of the program naming it when it is not set.
template <typename Function>
[[nodiscard]] Function need(Function function, const char* name) noexcept {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

[[nodiscard]] bool is_alive(const KingdomsUnit& unit) noexcept {
    return (unit.flags & unit_alive) != 0;
}

[[nodiscard]] KingdomsGame& match_of(const units::UnitEnv& env) noexcept {
    if (env.game == nullptr) {
        not_implemented("game");
    }
    return *env.game;
}

/// Slots in the pool: 0 when it is closed.
[[nodiscard]] uint32_t slots_of(const units::UnitEnv& env) noexcept {
    if (env.units == nullptr) {
        return 0;
    }
    return static_cast<uint32_t>(env.unit_count);
}

/// Unit a 1-based reference names, or null for 0. A reference past the pool
/// ends the program and names `name`.
[[nodiscard]] KingdomsUnit*
unit_by_ref(const units::UnitEnv& env, oa_ref32 ref, const char* name) noexcept {
    if (ref == 0) {
        return nullptr;
    }
    if (ref > slots_of(env)) {
        not_implemented(name);
    }
    return &env.units[ref - 1];
}

void write_slot_count(KingdomsGame& game, uint16_t count) noexcept {
    std::memcpy(game.block_after_units_per_player, &count, sizeof count);
}

void write_window_slots(KingdomsPlayer& player, uint16_t first, uint16_t last) noexcept {
    const uint16_t slots[2] = {first, last};
    std::memcpy(player.block_after_units_end, slots, sizeof slots);
}

void clear_plot_pad(KingdomsGame& game) noexcept {
    const uint16_t zero = 0;
    std::memcpy(game.block_after_plot_count, &zero, sizeof zero);
}

void write_activity_bytes(KingdomsUnit& unit, int8_t severity, uint8_t wreck) noexcept {
    unit.activity_gate = severity;
    unit.step_code = wreck;
}

[[nodiscard]] int8_t activity_severity(const KingdomsUnit& unit) noexcept {
    return unit.activity_gate;
}

/// Slot count stored from the per-player count: the signed short times 10, plus 1.
[[nodiscard]] uint16_t slots_for(int32_t units_each) noexcept {
    const int32_t shortened = static_cast<int16_t>(units_each);
    return static_cast<uint16_t>(shortened * seat_windows + spare_slots);
}

/// Motion record of a unit whose object is set, or null.
[[nodiscard]] units::UnitMotion* motion_object(units::UnitEnv& env, const KingdomsUnit& unit) {
    if (unit.motion == 0) {
        return nullptr;
    }
    if (env.motion.blocks == nullptr || unit.motion > static_cast<oa_ref32>(env.motion.capacity)) {
        not_implemented("unit motion");
    }
    units::UnitMotion& block = env.motion.blocks[unit.motion - 1];
    return block.navigator == 0 ? nullptr : &block;
}

void kill_one(units::UnitEnv& env, KingdomsUnit& unit, const DeathHooks& hooks) {
    need(hooks.stop_orders, "stop_orders")(hooks.context, unit, orders_on_clear);
    if ((unit.flags & unit_dying) == 0) {
        need(hooks.announce_death, "announce_death")(hooks.context, unit, announce_kind);
        return;
    }
    units::sim_remove_unit(env, unit);
}

/// Insertion order of the seat pointers.
///
/// An element that belongs before the first seat is shifted all the way to
/// the front. Any other element walks back while it still belongs before the
/// previous seat. The compare looks two seats back because the shift has not
/// moved the cursor yet.
void sort_seats(
    const KingdomsGame& game,
    KingdomsPlayer** first,
    KingdomsPlayer** last,
    const SeatOrderHooks& hooks
) {
    if (first == last) {
        return;
    }
    for (KingdomsPlayer** cursor = first + 1; cursor != last; ++cursor) {
        KingdomsPlayer* const value = *cursor;
        KingdomsPlayer** place = cursor;
        if (!sim_compare_seat_for_pool(game, *value, **first, hooks)) {
            bool less = sim_compare_seat_for_pool(game, *value, **(cursor - 1), hooks);
            while (less) {
                *place = *(place - 1);
                less = sim_compare_seat_for_pool(game, *value, **(place - 2), hooks);
                --place;
            }
            *place = value;
        } else {
            while (place != first) {
                *place = *(place - 1);
                --place;
            }
            *first = value;
        }
    }
}

/// Row of `player` in `game.players`. A seat outside the array ends the program.
[[nodiscard]] std::ptrdiff_t seat_row(const KingdomsGame& game, const KingdomsPlayer& player) {
    for (const KingdomsPlayer& row : game.players) {
        if (&row == &player) {
            return &row - std::begin(game.players);
        }
    }
    not_implemented("seat");
}

} // namespace

int32_t sim_max_height_along_line(
    const units::UnitEnv& env,
    std::span<const oa::kingdoms::sim::map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    int32_t x0,
    int32_t z0,
    int32_t x1,
    int32_t z1
) {
    const KingdomsGame& game = match_of(env);
    const uint32_t slot_count = slots_of(env);
    const int32_t dx = wrapped_diff(x1, x0);
    const int32_t dz = wrapped_diff(z1, z0);
    const int32_t span = std::max(wrapped_abs(dx), wrapped_abs(dz));
    const int32_t steps = cell_of(span);
    const int32_t intervals = steps + line_intervals;
    int16_t best = 0;
    // A span that wraps to the most negative value gives a negative count: no samples.
    int32_t x = x0;
    int32_t z = z0;
    for (int32_t left = steps + line_end_samples; left > 0; --left) {
        const oa::kingdoms::sim::map::MapPlot* const plot =
            oa::kingdoms::sim::map::map_plot_cell(game, plots, cell_of(x), cell_of(z));
        if (plot != nullptr) {
            if (plot->feature >= features.size()) {
                not_implemented("feature_defs");
            }
            const int32_t feature_height = static_cast<int32_t>(features[plot->feature].height) +
                                           static_cast<int32_t>(plot->height);
            best = std::max(best, static_cast<int16_t>(feature_height));
            if (plot->ground_unit != 0 && plot->ground_unit < slot_count) {
                const KingdomsUnit& unit = env.units[plot->ground_unit];
                if (is_alive(unit)) {
                    if (env.defs == nullptr || unit.def >= static_cast<oa_ref32>(env.def_count)) {
                        not_implemented("unit_def");
                    }
                    const KingdomsUnitDef& def = env.defs[unit.def];
                    const uint32_t sum = static_cast<uint32_t>(def.extent_or_model) +
                                         static_cast<uint32_t>(unit.pos_y);
                    const int32_t high = static_cast<int32_t>(sum) >> 16;
                    best = std::max(best, static_cast<int16_t>(high));
                }
            }
        }
        x = wrapped_add(x, dx / intervals);
        z = wrapped_add(z, dz / intervals);
    }
    return best;
}

bool sim_compare_seat_for_pool(
    const KingdomsGame& game,
    const KingdomsPlayer& left,
    const KingdomsPlayer& right,
    const SeatOrderHooks& hooks
) {
    if (need(hooks.order_mode, "order_mode")(hooks.context) == order_by_id) {
        return left.directplay_id < right.directplay_id;
    }
    return seat_row(game, left) < seat_row(game, right);
}

void sim_allocate_unit_pool(
    units::UnitEnv& env, int32_t units_each, const PoolStorage& storage, const SeatOrderHooks& hooks
) {
    KingdomsGame& game = match_of(env);
    clear_plot_pad(game);
    game.refresh_gate = static_cast<uint8_t>(
        game.refresh_gate & static_cast<uint8_t>(~OA_KINGDOMS_REFRESH_GATE_BIT)
    );
    if (units_each < min_units_each) {
        end_list_full("units");
    }
    const uint16_t slot_count = slots_for(units_each);
    game.units_per_player = static_cast<int16_t>(units_each);
    write_slot_count(game, slot_count);
    if (storage.units.size() < slot_count) {
        end_list_full("units");
    }
    const uint64_t hot_bytes =
        static_cast<uint64_t>(static_cast<uint32_t>(units_each)) * hot_unit_bytes;
    const uint64_t radar_bytes =
        static_cast<uint64_t>(static_cast<uint32_t>(units_each)) * hot_radar_bytes;
    if (hot_bytes > storage.hot_units.size()) {
        end_list_full("hot_units");
    }
    if (radar_bytes > storage.hot_radar.size()) {
        end_list_full("hot_radar");
    }

    const std::span<KingdomsUnit> units = storage.units;
    for (uint16_t slot = 0; slot < slot_count; ++slot) {
        units[slot] = KingdomsUnit{};
        units[slot].slot_index = slot;
    }
    game.unit_array_begin = storage.units_ref;
    game.hot_ids = storage.hot_units_ref;
    game.plot_buffer = storage.hot_radar_ref;
    game.unit_array_end =
        storage.units_ref + static_cast<uint32_t>(slot_count - end_slot_back) * unit_stride;

    KingdomsPlayer* ordered[seat_windows];
    for (KingdomsPlayer*& place : ordered) {
        place = &game.players[&place - std::begin(ordered)];
    }
    sort_seats(game, ordered, ordered + seat_windows, hooks);

    units[0].seat_byte = spare_seat_byte;

    for (int rank = 0; rank < seat_windows; ++rank) {
        KingdomsPlayer& player = *ordered[rank];
        const int64_t first = static_cast<int64_t>(units_each) * rank + 1;
        const int64_t last = first + units_each - 1;
        if (last >= slot_count) {
            end_list_full("units");
        }
        const auto first_slot = static_cast<uint16_t>(first);
        const auto last_slot = static_cast<uint16_t>(last);
        player.units_begin = first_slot;
        player.units_end = last_slot;
        write_window_slots(player, first_slot, last_slot);
        const auto seat_index = static_cast<uint32_t>(&player - game.players);
        for (uint16_t slot = first_slot; slot <= last_slot; ++slot) {
            KingdomsUnit& unit = units[slot];
            unit.seat = seat_index + 1;
            unit.seat_byte = player.index;
            unit.squad_index = static_cast<uint32_t>(callback_mark);
        }
    }

    env.units = units.data();
    env.unit_count = slot_count;
}

void net_handle_unit_death(
    units::UnitEnv& env, const KillRecord& record, int32_t already_local, const DeathHooks& hooks
) {
    const uint32_t slot_count = slots_of(env);
    if (record.slot == 0 || record.slot >= slot_count) {
        return;
    }
    KingdomsUnit& unit = env.units[record.slot];
    if (!is_alive(unit)) {
        return;
    }

    if (record.killer_slot != 0 && record.killer_slot < slot_count &&
        is_alive(env.units[record.killer_slot])) {
        unit.credit_unit = static_cast<oa_ref32>(record.killer_slot) + 1;
    } else {
        unit.credit_unit = 0;
    }
    unit.credit_seat = need(hooks.credit_seat, "credit_seat")(hooks.context, record.credit_word);
    need(hooks.mark_death, "mark_death")(hooks.context, unit, death_note);

    // A carrier links its passengers by pool address. Re-read the head after
    // each death because removal can already have detached that passenger.
    const auto first_passenger = [&]() -> KingdomsUnit* {
        if (!unit.chain)
            return nullptr;
        const auto slot = map::carried_unit_slot(match_of(env).unit_array_begin, unit.chain);
        if (!slot || slot >= slot_count)
            not_implemented("chain");
        return &env.units[slot];
    };
    KingdomsUnit* carried = first_passenger();
    while (carried != nullptr) {
        need(hooks.clear_hold, "clear_hold")(hooks.context, *carried);
        KillRecord child{};
        child.slot = carried->slot_index;
        child.credit_word = record.credit_word;
        child.killer_slot = record.killer_slot;
        child.wreck = carried_wreck;
        net_handle_unit_death(env, child, carried_already_local, hooks);
        if (first_passenger() == carried) {
            hooks.detach_carried(
                hooks.context,
                unit_by_ref(env, unit.credit_unit, "credit unit"),
                *carried,
                detach_limit,
                detach_kind,
                detach_rest
            );
            hooks.reparent(
                hooks.context,
                first_passenger(),
                reparent_first,
                reparent_second,
                reparent_third,
                reparent_fourth
            );
        }
        carried = first_passenger();
    }

    need(hooks.assign_squad, "assign_squad")(hooks.context, unit, squad_none);
    need(hooks.stop_orders, "stop_orders")(hooks.context, unit, orders_on_kill);
    if (units::UnitMotion* const block = motion_object(env, unit)) {
        need(hooks.stop_motion, "stop_motion")(hooks.context, unit, *block, motion_stop);
    }
    if (already_local == 0 && record.severity > severity_present) {
        hooks.run_killed(
            hooks.context,
            unit,
            killed_name,
            script_callback,
            script_now,
            killed_argc,
            record.severity,
            static_cast<uint8_t>(record.wreck & wreck_nibble),
            static_cast<uint8_t>(record.wreck >> wreck_nibble_shift),
            killed_tail
        );
    }
    need(hooks.clear_callbacks, "clear_callbacks")(hooks.context, unit);
    write_activity_bytes(unit, record.severity, record.wreck);

    const int8_t severity = activity_severity(unit);
    bool remove = false;
    if (severity <= severity_present) {
        remove = need(hooks.hold, "hold")(hooks.context, unit) == 0;
    } else {
        const int32_t dying = need(hooks.find_dying, "find_dying")(hooks.context, unit, dying_name);
        if (dying < 0) {
            remove = need(hooks.hold, "hold")(hooks.context, unit) == 0;
        }
    }
    if (!remove && static_cast<uint8_t>(record.wreck & static_cast<uint8_t>(~wreck_nibble)) ==
                       wreck_immediate) {
        remove = true;
    }
    if (!remove) {
        unit.flags = (unit.flags & ~unit_drop) | unit_dying | unit_held;
        if (severity > severity_present) {
            const int32_t dying =
                need(hooks.find_dying, "find_dying")(hooks.context, unit, dying_name);
            if (dying >= 0) {
                if (need(hooks.hold, "hold")(hooks.context, unit) == 0) {
                    const int32_t started = hooks.run_dying(
                        hooks.context,
                        unit,
                        dying_name,
                        script_callback,
                        script_now,
                        dying_argc,
                        static_cast<uint8_t>(record.wreck >> wreck_nibble_shift),
                        dying_pad,
                        dying_pad,
                        dying_pad
                    );
                    remove = started == 0;
                }
            }
        }
    }
    if (remove) {
        units::sim_remove_unit(env, unit);
    }
}

void sim_kill_live_units_of_type(units::UnitEnv& env, int16_t type_index, const DeathHooks& hooks) {
    const uint32_t slot_count = slots_of(env);
    if (type_index == 0 || slot_count == 0) {
        return;
    }
    const auto wanted = static_cast<uint16_t>(type_index);
    for (uint32_t slot = 0; slot < slot_count; ++slot) {
        KingdomsUnit& unit = env.units[slot];
        if (is_alive(unit) && unit.type_index == wanted) {
            kill_one(env, unit, hooks);
        }
    }
}

void sim_kill_every_live_unit(units::UnitEnv& env, const DeathHooks& hooks) {
    const uint32_t slot_count = slots_of(env);
    if (slot_count == 0) {
        return;
    }
    for (uint32_t slot = 0; slot < slot_count; ++slot) {
        KingdomsUnit& unit = env.units[slot];
        if (is_alive(unit)) {
            kill_one(env, unit, hooks);
        }
    }
}

void sim_kill_units_on_playing_seats(units::UnitEnv& env, const DeathHooks& hooks) {
    const uint32_t slot_count = slots_of(env);
    if (slot_count == 0) {
        return;
    }
    const KingdomsGame& game = match_of(env);
    for (uint32_t slot = 0; slot < slot_count; ++slot) {
        KingdomsUnit& unit = env.units[slot];
        if (!is_alive(unit)) {
            continue;
        }
        if (unit.seat == 0 || unit.seat > OA_KINGDOMS_PLAYER_RECORD_COUNT) {
            not_implemented("seat");
        }
        const KingdomsPlayer& player = game.players[unit.seat - 1];
        if (player.occupied != 0 &&
            (player.status == playing_status_a || player.status == playing_status_b)) {
            kill_one(env, unit, hooks);
        }
    }
}

void sim_free_unit_pool(units::UnitEnv& env, const DeathHooks& hooks) {
    sim_kill_every_live_unit(env, hooks);
    KingdomsGame& game = match_of(env);
    game.plot_buffer = 0;
    game.hot_ids = 0;
    game.hot_index = 0;
    game.unit_array_begin = 0;
    env.units = nullptr;
    env.unit_count = 0;
}

uint8_t
sim_once_at_marked_tick(const KingdomsGame& game, GodSchedule& schedule, uint8_t seat) noexcept {
    if (schedule.second == 0) {
        return 0;
    }
    if (seat >= schedule_bytes) {
        not_implemented("god_marks");
    }
    uint8_t marks[schedule_bytes];
    std::memcpy(marks, &schedule, sizeof marks);
    if (marks[seat] != 0) {
        return 0;
    }
    if (game.sim_tick != static_cast<uint32_t>(schedule.second) * ticks_per_appearance) {
        return 0;
    }
    marks[seat] = 1;
    std::memcpy(&schedule, marks, sizeof marks);
    return 1;
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::core::pool
