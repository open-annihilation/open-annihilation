// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match clock: the autostop switch, one tick, and match start.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::tick {

/// Value the shared seeder takes when the autostop switch is set.
///
/// The tick, the frame pump, and match start pass it. The match holds the
/// generator state.
inline constexpr uint32_t autostop_seed = 0x4d2;

/// Names the clock routines that have no body yet.
///
/// sim_read_autostop reads the autostop switch.
/// sim_prepare_tick turns the frame clock into an iteration count.
/// sim_tick advances one simulation tick.
/// sim_pump_frame prepares and runs the ticks for one frame.
/// sim_start_match starts a match.
/// sim_time_match_load times match start when the autostop switch is set.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::core::tick
