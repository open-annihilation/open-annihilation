// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Game speed: the 1..20 simulation rate the +/- keys step (10 runs at 30
// ticks a second) and the message-log line that announces a change. A mod's
// rules may narrow or widen the range, down to 0 (the simulation stands still
// without being paused).
#pragma once

#include "oa/core/world.h"
#include "oa/sim/messages.hpp"
#include "oa/sim/speed_range.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::sim::speed {

inline constexpr size_t message_bytes = 100;

inline constexpr const char* text_normal = "Game Speed Normal";
inline constexpr const char* text_prefix = "Game Speed";

/// Formats the message-log line announcing a game speed.
///
/// "Game Speed Normal" at 10; otherwise "Game Speed", two spaces, a sign column that is
/// '+' when faster and a space when slower (the number then carries its own '-'), the
/// offset from 10 and a newline.
///
/// @param[out] out receives the line
/// @param speed game speed 0..20
/// @param hooks message formatting services
void format_message(
    char (&out)[message_bytes], int32_t speed, const messages::Hooks& hooks
) noexcept;

/// Sets the game speed.
///
/// Clamps to the range (first to its fastest, then to its slowest), posts the line
/// when that differs from the requested speed, and stores it as both the requested
/// and the current speed. Telling the other players of the change is left to the
/// caller.
///
/// @param[in,out] world game speed fields and message log
/// @param speed requested speed
/// @param hooks message services
/// @param range the speeds allowed; 1..20 in 3.1c
/// @return the stored speed
uint16_t set_speed(World& world, int32_t speed, const messages::Hooks& hooks, Range range = {});

/// Steps the game speed one faster while below the range's fastest.
///
/// @param[in,out] world game speed fields and message log
/// @param hooks message services
/// @param range the speeds allowed; 1..20 in 3.1c
/// @return the requested speed
uint16_t raise_speed(World& world, const messages::Hooks& hooks, Range range = {});

/// Steps the game speed one slower while above the range's slowest.
///
/// @param[in,out] world game speed fields and message log
/// @param hooks message services
/// @param range the speeds allowed; 1..20 in 3.1c
/// @return the requested speed
uint16_t lower_speed(World& world, const messages::Hooks& hooks, Range range = {});

} // namespace oa::sim::speed
