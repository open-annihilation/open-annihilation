// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The launcher of a burst: a shot that stays put and sends out copies.
#pragma once

#include "oa/base/game_math.hpp"

#include <cstdint>

namespace oa::sim::projectiles_shared {

inline constexpr uint32_t slow_burst = 5;         ///< Ticks between rounds that aim every round.
inline constexpr uint32_t burst_reach = 0x100000; ///< 16 world units past the target, 16.16.

/// What a weapon says about its bursts.
struct BurstWeapon {
    uint16_t rate{};    ///< Ticks between rounds.
    uint16_t timer{};   ///< Ticks a round lives, or zero to fly its distance.
    uint16_t decay{};   ///< Width of the random change to that, in ticks.
    uint16_t spray{};   ///< Width of the random turn between rounds.
    int32_t velocity{}; ///< Speed of a turned round, 16.16 per tick.
};

/// How a launcher sends out its rounds.
struct Aim {
    uint32_t distance{}; ///< Distance to the target, 16.16.
    uint32_t speed{};    ///< Speed, 16.16 per tick.
    uint16_t heading{};
    uint16_t pitch{};
};

/// The rounds a launcher has left, and the tick of its last one.
struct BurstClock {
    uint16_t left{};
    uint32_t tick{};
};

/// One round's expiry, and the launcher's direction for the next one.
struct BurstRound {
    uint32_t expiry{};
    bool turned{}; ///< The weapon sprays, and `x` and `z` are set.
    int32_t x{};
    int32_t z{};
};

/// Times one round and turns the launcher for the next.
///
/// Without a timer the round flies (distance + 16 units) / speed ticks. Decay
/// changes that by [-decay/2, decay/2). Decay draws before spray.
///
/// @param weapon the weapon's burst
/// @param aim the launcher's aim. A speed of zero ends the round at once
/// @param now current tick
/// @param random called with a bound, draws from the match's stream
/// @return the round's expiry and the launcher's next direction
template <class Random>
[[nodiscard]] BurstRound
burst_round(const BurstWeapon& weapon, const Aim& aim, uint32_t now, Random&& random) {
    BurstRound round;
    round.expiry = now;
    if (weapon.timer != 0)
        round.expiry += weapon.timer;
    else if (aim.speed != 0)
        round.expiry += (aim.distance + burst_reach) / aim.speed;
    if (weapon.decay != 0)
        round.expiry += random(uint32_t{weapon.decay}) - (uint32_t{weapon.decay} >> 1U);
    if (weapon.spray != 0) {
        const uint32_t turn = random(uint32_t{weapon.spray}) - (uint32_t{weapon.spray} >> 1U);
        const auto heading = static_cast<uint16_t>(aim.heading + turn);
        const int32_t level = base::game_math::cosine_scaled(aim.pitch, weapon.velocity);
        const auto opposite = [](int32_t value) {
            return static_cast<int32_t>(0U - static_cast<uint32_t>(value));
        };
        round.turned = true;
        round.x = opposite(base::game_math::sine_scaled(heading, level));
        round.z = opposite(base::game_math::cosine_scaled(heading, level));
    }
    return round;
}

/// Sends out a launcher's next round once it is due.
///
/// The round is a copy of the launcher with no rounds of its own. It is spent
/// even when the pool has no room for it. A weapon with fewer than five ticks
/// between rounds finds its muzzle again for every second round only. The
/// launcher retires with its last round.
///
/// `Launcher` reads and writes the game's own record of one launcher:
/// - `clock()`, `set_clock(clock)`: its rounds and its tick.
/// - `aim()`: its aim.
/// - `find_muzzle()`: moves it to the weapon's piece.
/// - `claim()`: a new record, or null. `Shot` is its type.
/// - `copy(round, now)`: copies the launcher there, with no rounds left and
///   the current tick.
/// - `sound()`: plays the weapon's launch sound, when it has one for each round.
/// - `random(bound)`: draws from the match's stream.
/// - `turn(x, z)`: its velocity for the next round.
/// - `launched(round, expiry)`: gives the round its last tick. It is ready.
/// - `retire()`: retires the launcher.
///
/// @param launcher the launcher, with rounds left
/// @param weapon its weapon's burst
/// @param now current tick
template <class Launcher>
void step_burst(Launcher& launcher, const BurstWeapon& weapon, uint32_t now) {
    BurstClock clock = launcher.clock();
    if (weapon.rate + clock.tick > now)
        return;
    if (weapon.rate >= slow_burst || (clock.left & 1U) != 0)
        launcher.find_muzzle();
    --clock.left;
    clock.tick += weapon.rate;
    launcher.set_clock(clock);
    if (typename Launcher::Shot* shot = launcher.claim()) {
        launcher.copy(*shot, now);
        launcher.sound();
        const BurstRound round =
            burst_round(weapon, launcher.aim(), now, [&launcher](uint32_t bound) {
                return launcher.random(bound);
            });
        if (round.turned)
            launcher.turn(round.x, round.z);
        launcher.launched(*shot, round.expiry);
    }
    if (clock.left == 0)
        launcher.retire();
}

} // namespace oa::sim::projectiles_shared
