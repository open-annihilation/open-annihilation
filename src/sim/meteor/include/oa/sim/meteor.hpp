// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Mission meteor showers over a record the caller supplies.
//
// The fields are member pointers, so each caller keeps its own record size
// and its own placement of every field. Turning storms on or off needs only
// the enabled member. The weapon lookup, the acceptance of a meteor weapon,
// the reference stored when a weapon is missing, the tick, the map size, the
// rand() draws and the projectile spawn are all supplied by the caller.

#include "oa/base/game_math.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::sim::meteor {

/// Ticks in one second of meteor time.
inline constexpr float ticks_per_second = 30.0f;
/// Downward speed of a falling meteor, 15 world units per tick, 16.16 fixed point.
inline constexpr int32_t fall_speed = static_cast<int32_t>(0xfff10000u);
/// Ticks a meteor takes to fall from its launch height.
inline constexpr int32_t fall_ticks = 0x5a;
/// Weight of the origin cell in the aim product.
inline constexpr int32_t origin_weight = 0xfff;
/// Bytes of a meteor weapon name, the terminating NUL included.
inline constexpr std::size_t weapon_name_bytes = 0x20;

/// Position or velocity of one falling meteor, in 16.16 world units.
struct MeteorVec3 {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// What the caller supplies around the storm record.
struct MeteorServices {
    void* context{};
    /// Draws one rand() value, 0 to 32767; null draws 0.
    int32_t (*random)(void* context){};
    /// Weapon reference for a weapon name, or 0 when the name is unknown; null stores 0.
    uint32_t (*find_weapon)(void* context, const char* name){};
    /// True when the weapon is a meteor weapon; null means it is not.
    bool (*weapon_is_meteor)(void* context, uint32_t weapon){};
    /// Weapon reference stored when the looked-up weapon is missing or not a meteor weapon.
    uint32_t missing_weapon{};
    /// Spawns one projectile; null skips the spawn.
    void (*spawn)(
        void* context, uint32_t weapon, const MeteorVec3* position, const MeteorVec3* velocity
    ){};
};

/// Members of one meteor-storm record.
///
/// Each pointer names that member in the caller's record. The record may be
/// any size, and the members may sit at any offset.
template <class State>
struct StormFields {
    uint32_t State::* next_strike_tick{};
    char (State::*weapon_name)[weapon_name_bytes]{};
    int32_t State::* radius{};
    int32_t State::* hit_interval{};
    uint32_t State::* active{};
    uint32_t State::* strike_end_tick{};
    int16_t State::* origin_x{};
    int16_t State::* origin_z{};
    int32_t State::* duration{};
    uint32_t State::* weapon{};
    uint32_t State::* enabled{};
    uint32_t State::* next_hit_tick{};
    int16_t State::* target_x{};
    int16_t State::* target_z{};
    int32_t State::* strike_interval{};
};

/// Members of one meteor-settings record.
///
/// Weapon name, radius, hits per second, seconds per strike and seconds
/// between strikes. The record may be any size.
template <class Settings>
struct StormSettings {
    char (Settings::*weapon)[weapon_name_bytes]{};
    int32_t Settings::* radius{};
    float Settings::* density{};
    float Settings::* duration{};
    float Settings::* interval{};
};

namespace detail {

/// Values rand() returns, inclusive of 0 and exclusive of this limit.
inline constexpr int64_t lcg_rand_range = 0x8000;
/// Bits a map cell is shifted to reach 16.16 world units.
inline constexpr int32_t cell_shift = 20;
/// Width of the rand() range drawn for the origin's east-west offset.
inline constexpr int32_t origin_spread_x = 30;
/// Width of the rand() range drawn for the origin's north-south offset.
inline constexpr int32_t origin_spread_z = 10;
/// Cells subtracted from an origin draw, so the origin sits within 15 cells of the target.
inline constexpr int32_t origin_offset = 15;
/// One full turn of the launch angle, in heading units.
inline constexpr int32_t full_turn = 0x10000;

/// Draws rand() * range / 32768 with a 64-bit product, truncated toward zero.
///
/// A null random callback draws 0.
///
/// @param services caller callbacks
/// @param range span of the result
/// @return the truncated product
inline int32_t scaled_rand(const MeteorServices& services, int64_t range) noexcept {
    const int32_t draw = services.random != nullptr ? services.random(services.context) : 0;
    return static_cast<int32_t>(static_cast<int64_t>(draw) * range / lcg_rand_range);
}

/// Converts seconds to ticks at 30 per second, truncated toward zero.
///
/// @param seconds duration in seconds
/// @return the truncated tick count
inline int32_t ticks_from_seconds(float seconds) noexcept {
    const double product = static_cast<double>(seconds) * ticks_per_second;
    return base::game_math::truncate_low32(product);
}

/// Shifts a map cell into 16.16 world units, keeping the low 32 bits.
///
/// @param cell map cell
/// @return the cell shifted up by 20 bits
inline int32_t shifted_cell(int32_t cell) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(cell) << cell_shift);
}

} // namespace detail

/// Turns meteor storms on.
///
/// Stores 1 in the enabled member and changes nothing else. The record needs
/// no other storm field.
///
/// @param[in,out] state meteor state
/// @param enabled member that holds the storm switch
template <class State>
void enable_meteors(State& state, uint32_t State::* enabled) noexcept {
    state.*enabled = 1;
}

/// Turns meteor storms off.
///
/// Stores 0 in the enabled member and changes nothing else. A strike that
/// later falls due is dropped by the step, which reads this member.
///
/// @param[in,out] state meteor state
/// @param enabled member that holds the storm switch
template <class State>
void disable_meteors(State& state, uint32_t State::* enabled) noexcept {
    state.*enabled = 0;
}

/// Applies meteor settings to a storm record.
///
/// Copies the weapon name and radius and converts density, duration and
/// interval to ticks at 30 per second, truncating toward zero.
///
/// @param[out] state meteor state to configure
/// @param fields members of the storm record
/// @param settings meteor settings
/// @param keys members of the settings record
/// @quirk A density of 0 makes an infinite hit quotient, which truncates to 0.
template <class State, class Settings>
void configure_meteors(
    State& state,
    const StormFields<State>& fields,
    const Settings& settings,
    const StormSettings<Settings>& keys
) noexcept {
    std::memcpy(state.*fields.weapon_name, settings.*keys.weapon, weapon_name_bytes);
    (state.*fields.weapon_name)[weapon_name_bytes - 1] = '\0';
    state.*fields.radius = settings.*keys.radius;
    const double hits_per_tick = static_cast<double>(ticks_per_second) / (settings.*keys.density);
    state.*fields.hit_interval = base::game_math::truncate_low32(hits_per_tick);
    state.*fields.duration = detail::ticks_from_seconds(settings.*keys.duration);
    state.*fields.strike_interval = detail::ticks_from_seconds(settings.*keys.interval);
}

/// Stops any strike and resolves the weapon.
///
/// The first strike falls due after one hit interval.
///
/// @param[in,out] state meteor state
/// @param fields members of the storm record
/// @param services weapon lookup and the reference used when it does not resolve
/// @quirk A missing weapon, or one the caller does not accept as a meteor weapon,
///        is replaced by services.missing_weapon.
template <class State>
void reset_meteors(
    State& state, const StormFields<State>& fields, const MeteorServices& services
) noexcept {
    state.*fields.active = 0;
    state.*fields.next_strike_tick = static_cast<uint32_t>(state.*fields.hit_interval);
    uint32_t weapon = 0;
    if (services.find_weapon != nullptr)
        weapon = services.find_weapon(services.context, state.*fields.weapon_name);
    const bool accepted =
        services.weapon_is_meteor != nullptr && services.weapon_is_meteor(services.context, weapon);
    state.*fields.weapon = accepted ? weapon : services.missing_weapon;
}

/// Starts a meteor strike around a random target cell.
///
/// Draws the target (north-south, then east-west) and an origin up to 15
/// cells away from the rand() stream, and schedules the strike's end and the
/// next strike.
///
/// @param[in,out] state meteor state
/// @param fields members of the storm record
/// @param tick current match tick
/// @param map_width map width in cells
/// @param map_height map height in cells
/// @param services rand() stream
template <class State>
void start_meteor_strike(
    State& state,
    const StormFields<State>& fields,
    uint32_t tick,
    int32_t map_width,
    int32_t map_height,
    const MeteorServices& services
) noexcept {
    state.*fields.active = 1;
    state.*fields.strike_end_tick = static_cast<uint32_t>(state.*fields.duration) + tick;
    state.*fields.next_strike_tick =
        static_cast<uint32_t>(state.*fields.strike_interval) + (state.*fields.strike_end_tick);
    state.*fields.next_hit_tick = tick;
    state.*fields.target_z = static_cast<int16_t>(detail::scaled_rand(services, map_height));
    state.*fields.target_x = static_cast<int16_t>(detail::scaled_rand(services, map_width));
    const auto north =
        detail::scaled_rand(services, detail::origin_spread_z) - detail::origin_offset;
    const auto east =
        detail::scaled_rand(services, detail::origin_spread_x) - detail::origin_offset;
    state.*fields.origin_x = static_cast<int16_t>((state.*fields.target_x) + east);
    state.*fields.origin_z = static_cast<int16_t>((state.*fields.target_z) + north);
}

/// Runs the meteor schedule for one tick.
///
/// Starts a strike when one falls due, dropping it while storms are off, and
/// during a strike launches a projectile each hit interval from above the
/// origin towards a random point within the radius.
///
/// @param[in,out] state meteor state
/// @param fields members of the storm record
/// @param tick current match tick
/// @param map_width map width in cells
/// @param map_height map height in cells
/// @param services rand() stream and projectile spawner
/// @quirk The velocity's origin * 0xfff + target product wraps in the 20-bit
///        shift to (target - origin) cells over 90 ticks.
template <class State>
void step_meteors(
    State& state,
    const StormFields<State>& fields,
    uint32_t tick,
    int32_t map_width,
    int32_t map_height,
    const MeteorServices& services
) noexcept {
    if ((state.*fields.next_strike_tick) <= tick) {
        start_meteor_strike(state, fields, tick, map_width, map_height, services);
        if ((state.*fields.enabled) == 0)
            state.*fields.active = 0;
    }
    if ((state.*fields.active) == 0)
        return;
    if ((state.*fields.next_hit_tick) <= tick) {
        state.*fields.next_hit_tick = static_cast<uint32_t>(state.*fields.hit_interval) + tick;
        MeteorVec3 velocity{};
        velocity.x = detail::shifted_cell(
                         (state.*fields.origin_x) * origin_weight + (state.*fields.target_x)
                     ) /
                     fall_ticks;
        velocity.y = fall_speed;
        velocity.z = detail::shifted_cell(
                         (state.*fields.origin_z) * origin_weight + (state.*fields.target_z)
                     ) /
                     fall_ticks;
        const auto distance = static_cast<int32_t>(
            static_cast<uint32_t>(detail::scaled_rand(services, state.*fields.radius)) << 16
        );
        const auto angle = static_cast<uint16_t>(detail::scaled_rand(services, detail::full_turn));
        MeteorVec3 position{};
        position.x = static_cast<int32_t>(
            static_cast<uint32_t>(detail::shifted_cell(state.*fields.origin_x)) -
            static_cast<uint32_t>(base::game_math::sine_scaled(angle, distance))
        );
        position.y = -fall_speed * fall_ticks;
        position.z = static_cast<int32_t>(
            static_cast<uint32_t>(detail::shifted_cell(state.*fields.origin_z)) -
            static_cast<uint32_t>(base::game_math::cosine_scaled(angle, distance))
        );
        if (services.spawn != nullptr)
            services.spawn(services.context, state.*fields.weapon, &position, &velocity);
    }
    if ((state.*fields.strike_end_tick) <= tick)
        state.*fields.active = 0;
}

} // namespace oa::sim::meteor
