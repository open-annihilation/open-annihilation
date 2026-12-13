// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer-player steps both games share. The caller supplies the records,
// the bonuses and bases that differ, and any draw. Nothing here names one
// game's record layout or one game's bonus.
#pragma once

#include "oa/base/game_math.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::sim::ai_shared {

/// Which shared step a counting run is tallying.
enum class Step : uint32_t {
    threat = 0,
    classification,
    priority,
    weight,
    limit,
    download_weights,
    download_limits,
    profile,
    clear,
    count,
    settle,
    tick,
    count_steps
};

/// The counting totals, one per step. All zero until a counting run starts.
///
/// @return the totals, process-wide
inline uint32_t* step_totals() noexcept {
    static uint32_t totals[static_cast<uint32_t>(Step::count_steps)]{};
    return totals;
}

/// Counts one entry to a shared step when OA_AI_SHARED_COUNT is set.
///
/// Unset, or set to 0, this does nothing. Set, the process prints the totals
/// once, as it exits.
///
/// @param step which shared step was entered
inline void count_step(Step step) noexcept {
    static const bool enabled = [] {
        const char* value = std::getenv("OA_AI_SHARED_COUNT");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    if (!enabled)
        return;
    static const int armed = [] {
        std::atexit([] {
            static const char* const names[] = {
                "threat",
                "class",
                "priority",
                "weight",
                "limit",
                "download-weights",
                "download-limits",
                "profile",
                "clear",
                "count",
                "settle",
                "tick"
            };
            const uint32_t* totals = step_totals();
            std::fprintf(stderr, "ai shared steps:");
            for (uint32_t index = 0; index < static_cast<uint32_t>(Step::count_steps); ++index)
                std::fprintf(stderr, " %s %u", names[index], totals[index]);
            std::fprintf(stderr, "\n");
        });
        return 1;
    }();
    (void)armed;
    const auto index = static_cast<uint32_t>(step);
    if (index < static_cast<uint32_t>(Step::count_steps))
        ++step_totals()[index];
}

/// Scores a definition from the weapons the caller reports.
///
/// Starts at 11 when the definition can attack, otherwise 1. Each weapon the
/// caller says is present adds its range divided by 100, plus 5, plus its
/// damage divided by 40. The divisions truncate toward zero. The result is
/// clamped to [-100, 100].
///
/// @tparam Def the caller's definition record
/// @tparam Access static can_attack, weapon_present, range and damage
/// @param def definition to score
/// @return the clamped score
template <class Def, class Access>
[[nodiscard]] int threat_score(const Def& def) noexcept {
    count_step(Step::threat);
    int score = Access::can_attack(def) ? 11 : 1;
    for (int slot = 0; slot < 3; ++slot) {
        if (!Access::weapon_present(def, slot))
            continue;
        score += Access::range(def, slot) / 100 + 5 + Access::damage(def, slot) / 40;
    }
    if (score > 100)
        return 100;
    if (score < -100)
        return -100;
    return score;
}

/// Adds a weapon score's low byte, read as signed, to a caller-supplied base.
///
/// The base is the caller's: one game passes the economy total it has already
/// built, another passes the constant it starts from. The sum is clamped to
/// [-100, 100].
///
/// @param base value the weapon byte is added to
/// @param weapon_score score whose low eight bits are read as signed
/// @return the clamped sum
[[nodiscard]] inline int32_t classification(int32_t base, int32_t weapon_score) noexcept {
    count_step(Step::classification);
    const auto low = static_cast<uint8_t>(static_cast<uint32_t>(weapon_score));
    const auto sum = base + static_cast<int32_t>(static_cast<int8_t>(low));
    if (sum > 100)
        return 100;
    if (sum < -100)
        return -100;
    return sum;
}

/// The terms of one type's build priority that the two games do not share.
struct PriorityTerms {
    bool can_attack{}; ///< starts at 21 when set, otherwise 1
    int32_t bonus{};   ///< added before the owned-count factors
    double energy{};   ///< added in double, then truncated toward zero
    int32_t owned{};   ///< none owned multiplies by 4; one owned multiplies by 2
    bool in_water{};   ///< a non-negative minimum water depth multiplies by 3
    int32_t after{};   ///< added after those factors
    bool suppress{};   ///< the priority becomes 0
};

/// Build priority of one type, as a byte.
///
/// Starts at 21 or 1, adds the caller's bonus, then truncates the sum of that
/// and `energy` toward zero. None owned shifts the bits left by 2, one owned
/// shifts them left by 1, and water multiplies by 3, each on the unsigned
/// bits. The caller's `after` is added, a suppressed type becomes 0, and a
/// result above 99 becomes 100. The stored value is the low byte.
///
/// @param terms this type's priority terms
/// @return the priority byte
[[nodiscard]] inline uint8_t build_priority(const PriorityTerms& terms) noexcept {
    count_step(Step::priority);
    int32_t priority = terms.can_attack ? 21 : 1;
    priority += terms.bonus;
    priority = base::game_math::truncate_low32(static_cast<double>(priority) + terms.energy);
    if (terms.owned == 0)
        priority = std::bit_cast<int32_t>(static_cast<uint32_t>(priority) << 2U);
    if (terms.owned == 1)
        priority = std::bit_cast<int32_t>(static_cast<uint32_t>(priority) << 1U);
    if (terms.in_water)
        priority = std::bit_cast<int32_t>(static_cast<uint32_t>(priority) * 3U);
    priority += terms.after;
    if (terms.suppress)
        priority = 0;
    if (priority > 99)
        priority = 100;
    return static_cast<uint8_t>(static_cast<uint32_t>(priority));
}

/// Truncates toward zero to a signed 32-bit value.
///
/// A value that is not finite, or is outside [-2^31, 2^31), becomes the
/// low word of that range's bottom.
///
/// @param value value to convert
/// @return the truncated value
[[nodiscard]] inline int32_t trunc_to_int32(double value) noexcept {
    if (!std::isfinite(value) || value >= 2147483648.0 || value < -2147483648.0)
        return static_cast<int32_t>(0x80000000u);
    return static_cast<int32_t>(value);
}

/// Scales a weight byte by a factor and clamps it to 0..100.
///
/// The product is truncated toward zero. A result below 1 becomes 0, and a
/// result of 100 or more becomes 100.
///
/// @param current weight byte before the factor
/// @param factor factor from the profile line
/// @return the clamped byte
[[nodiscard]] inline uint8_t scaled_percent(uint8_t current, float factor) noexcept {
    const auto scaled = trunc_to_int32(static_cast<double>(current) * static_cast<double>(factor));
    if (scaled < 1)
        return 0;
    if (scaled < 100)
        return static_cast<uint8_t>(scaled);
    return 100;
}

/// Scales the weight of each selected unlocked type.
///
/// Types are visited from index 1. A type the caller does not select, or whose
/// lock is not 0, is left alone. A selected type is scaled, then locked when
/// `lock_after` is set.
///
/// @tparam Table the caller's per-seat weight table
/// @tparam Access static locked, percent, set_percent and lock
/// @tparam Selected returns true when this type index is selected
/// @param[in,out] table weight table
/// @param type_count types in the table, including the unused index 0
/// @param lock_after lock each type this call changes
/// @param factor factor applied to the weight byte
/// @param selected whether this type index is selected
template <class Table, class Access, class Selected>
void scale_weights(
    Table& table, uint32_t type_count, bool lock_after, float factor, Selected selected
) noexcept {
    count_step(Step::weight);
    for (uint32_t index = 1; index < type_count; ++index) {
        if (!selected(index) || Access::locked(table, index) != 0)
            continue;
        Access::set_percent(table, index, scaled_percent(Access::percent(table, index), factor));
        if (lock_after)
            Access::lock(table, index);
    }
}

/// Stores a limit on each selected unlocked type.
///
/// Types are visited from index 1. A type the caller does not select, or whose
/// lock is not 0, is left alone. A selected type stores `limit`, then is
/// locked when `lock_after` is set.
///
/// @tparam Table the caller's per-seat limit table
/// @tparam Access static locked, set_limit and lock
/// @tparam Selected returns true when this type index is selected
/// @param[in,out] table limit table
/// @param type_count types in the table, including the unused index 0
/// @param lock_after lock each type this call changes
/// @param limit limit stored on each selected type
/// @param selected whether this type index is selected
template <class Table, class Access, class Selected>
void store_limits(
    Table& table, uint32_t type_count, bool lock_after, int32_t limit, Selected selected
) noexcept {
    count_step(Step::limit);
    for (uint32_t index = 1; index < type_count; ++index) {
        if (!selected(index) || Access::locked(table, index) != 0)
            continue;
        Access::set_limit(table, index, limit);
        if (lock_after)
            Access::lock(table, index);
    }
}

/// Runs one downloadable type's own text for every unlocked downloadable type.
///
/// Sets `plan` first. Types are visited from index 1. A type that is not
/// downloadable, whose lock is set, or whose text is empty, is skipped. The
/// caller decides what the text does, and may draw while it does.
///
/// @tparam Walk the caller's definitions and lock words
/// @tparam Access static downloadable, locked and text
/// @tparam Run called with the text, its length and `plan`
/// @param walk definitions and locks
/// @param type_count definitions, including the unused index 0
/// @param[in,out] plan set before the walk; the run may change it
/// @param run what to do with one type's text
template <class Walk, class Access, class Run>
void apply_downloadable(const Walk& walk, uint32_t type_count, bool& plan, Run run) noexcept {
    plan = true;
    for (uint32_t index = 1; index < type_count; ++index) {
        if (!Access::downloadable(walk, index) || Access::locked(walk, index))
            continue;
        const char* text = Access::text(walk, index);
        if (text == nullptr)
            continue;
        const auto length = std::strlen(text);
        if (length != 0)
            run(text, length, plan);
    }
}

/// The weight pass over downloadable types: the shared walk, counted on its own.
///
/// @tparam Walk the caller's definitions and lock words
/// @tparam Access static downloadable, locked and text
/// @tparam Run called with the text, its length and `plan`
/// @param walk definitions and the weight locks
/// @param type_count definitions, including the unused index 0
/// @param[in,out] plan set before the walk
/// @param run what to do with one type's text
template <class Walk, class Access, class Run>
void apply_downloadable_weights(
    const Walk& walk, uint32_t type_count, bool& plan, Run run
) noexcept {
    count_step(Step::download_weights);
    apply_downloadable<Walk, Access>(walk, type_count, plan, run);
}

/// The limit pass over downloadable types: the same walk, counted on its own.
///
/// @tparam Walk the caller's definitions and lock words
/// @tparam Access static downloadable, locked and text
/// @tparam Run called with the text, its length and `plan`
/// @param walk definitions and the limit locks
/// @param type_count definitions, including the unused index 0
/// @param[in,out] plan set before the walk
/// @param run what to do with one type's text
template <class Walk, class Access, class Run>
void apply_downloadable_limits(
    const Walk& walk, uint32_t type_count, bool& plan, Run run
) noexcept {
    count_step(Step::download_limits);
    apply_downloadable<Walk, Access>(walk, type_count, plan, run);
}

/// Applies a profile, then each present seat's two downloadable passes.
///
/// The profile callback runs first, and it performs any draw that callback
/// needs. Each seat the caller says is present then gets its passes, weights
/// before limits, from the passes callback. A seat the caller skips is left
/// alone. Anything after this order, such as a second pass at another
/// difficulty, stays with the caller.
///
/// @tparam Seat the caller's per-seat record
/// @tparam RunProfile runs the profile text
/// @tparam Present returns true when this seat takes the passes
/// @tparam Passes runs the weight pass and then the limit pass
/// @param seats per-seat records
/// @param seat_count records in `seats`
/// @param run_profile the profile text
/// @param present whether this seat takes the passes
/// @param passes the two downloadable passes for one seat
template <class Seat, class RunProfile, class Present, class Passes>
void profile_order(
    Seat* seats, uint32_t seat_count, RunProfile run_profile, Present present, Passes passes
) noexcept {
    count_step(Step::profile);
    run_profile();
    if (seats == nullptr)
        return;
    for (uint32_t index = 0; index < seat_count; ++index) {
        if (!present(seats[index]))
            continue;
        passes(seats[index], index);
    }
}

/// Clears the per-type counts a knowledge rebuild starts from.
///
/// The caller says what else is cleared (a builder total, a live total) and
/// which words of each type go to 0. Every index from 0 is cleared.
///
/// @tparam Counts the caller's count tables
/// @tparam Access static clear_extras and clear_type
/// @param[in,out] counts count tables
/// @param type_count types to clear, including index 0
template <class Counts, class Access>
void clear_counts(Counts& counts, uint32_t type_count) noexcept {
    count_step(Step::clear);
    Access::clear_extras(counts);
    for (uint32_t index = 0; index < type_count; ++index)
        Access::clear_type(counts, index);
}

/// Adds one unit's weighted position into a running centre.
///
/// Each coordinate is multiplied by 1/65536 and by the weight, in that order,
/// and the weight is added to the running total. The sums are kept as float.
///
/// @tparam Sums a record with sum_x, sum_y, sum_z and weights
/// @tparam Unit the caller's unit record
/// @tparam Access static x, y and z, each a signed 16.16 coordinate
/// @param[in,out] sums running sums
/// @param unit unit whose position is added
/// @param weight weight already converted for the multiply
template <class Sums, class Unit, class Access>
void add_to_centre(Sums& sums, const Unit& unit, double weight) noexcept {
    constexpr float position_scale = 1.52587890625e-05F;
    sums.sum_x = static_cast<float>(
        sums.sum_x + static_cast<double>(Access::x(unit)) * position_scale * weight
    );
    sums.sum_y = static_cast<float>(
        sums.sum_y + static_cast<double>(Access::y(unit)) * position_scale * weight
    );
    sums.sum_z = static_cast<float>(
        sums.sum_z + static_cast<double>(Access::z(unit)) * position_scale * weight
    );
    sums.weights = static_cast<float>(sums.weights + weight);
}

/// Counts one owned unit and, when asked, adds it to the centre.
///
/// The caller has already decided the unit counts. This increments its type
/// and, when `as_builder` is set, the builder total. The centre uses the
/// weight the caller stores for that type.
///
/// @tparam Unit the caller's unit record
/// @tparam UnitAccess static type_index, x, y and z
/// @tparam Counts the caller's count tables
/// @tparam CountAccess static add_owned, add_builders and weight
/// @tparam Sums a record with sum_x, sum_y, sum_z and weights
/// @param unit unit to count
/// @param[in,out] counts count tables
/// @param[in,out] sums running centre; unchanged when `to_centre` is false
/// @param as_builder also count the unit as a builder
/// @param to_centre add the weighted position
template <class Unit, class UnitAccess, class Counts, class CountAccess, class Sums>
void count_owned(
    const Unit& unit, Counts& counts, Sums& sums, bool as_builder, bool to_centre
) noexcept {
    count_step(Step::count);
    const auto type = UnitAccess::type_index(unit);
    CountAccess::add_owned(counts, type);
    if (as_builder)
        CountAccess::add_builders(counts);
    if (!to_centre)
        return;
    const auto weight = static_cast<double>(CountAccess::weight(counts, type));
    add_to_centre<Sums, Unit, UnitAccess>(sums, unit, weight);
}

/// Turns weighted position sums into the three 16.16 centre coordinates.
///
/// A weight total other than 0 divides each sum. Either way each sum is
/// multiplied by 65536 and truncated toward zero. A sum that is not finite,
/// or is outside the signed 32-bit range, becomes the low word of that
/// range's bottom.
///
/// @tparam Sums a record with sum_x, sum_y, sum_z and weights
/// @param[out] x centre x
/// @param[out] y centre y
/// @param[out] z centre z
/// @param sums weighted sums; zero weight keeps them unscaled
template <class Sums>
void settle_centre(int32_t& x, int32_t& y, int32_t& z, const Sums& sums) noexcept {
    count_step(Step::settle);
    auto sx = sums.sum_x;
    auto sy = sums.sum_y;
    auto sz = sums.sum_z;
    if (sums.weights != 0.0F) {
        sx /= sums.weights;
        sy /= sums.weights;
        sz /= sums.weights;
    }
    x = trunc_to_int32(static_cast<double>(sx) * 65536.0);
    y = trunc_to_int32(static_cast<double>(sy) * 65536.0);
    z = trunc_to_int32(static_cast<double>(sz) * 65536.0);
}

/// One order tick: the countdown, then each due task.
///
/// The countdown is decremented first. When the result is below 1 the reset
/// callback runs, and that callback stores the next countdown and performs
/// any draw. The task walk then runs each task the caller says is due. The
/// task record's size is the stride. This step draws nothing itself.
///
/// @tparam Seat the caller's per-seat record
/// @tparam Task one task record
/// @tparam Due returns true when this task runs
/// @tparam Reset stores the next countdown and does the reset work
/// @tparam Run runs one due task
/// @param seat per-seat record
/// @param tasks task records
/// @param task_count tasks to visit
/// @param[in,out] countdown ticks remaining; decremented
/// @param due whether this task runs
/// @param reset the countdown ran out
/// @param run one due task
template <class Seat, class Task, class Due, class Reset, class Run>
void tick_orders(
    Seat& seat, Task* tasks, uint32_t task_count, int32_t& countdown, Due due, Reset reset, Run run
) noexcept {
    count_step(Step::tick);
    if (--countdown < 1)
        reset(seat);
    if (tasks == nullptr)
        return;
    for (uint32_t index = 0; index < task_count; ++index)
        if (due(tasks[index]))
            run(seat, tasks[index]);
}

} // namespace oa::sim::ai_shared
