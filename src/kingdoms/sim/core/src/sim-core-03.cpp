// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match clock. The autostop reseed is the shared seeder's input.

#include "oa/kingdoms/sim/core/tick.hpp"

namespace oa::kingdoms::sim::core::tick {
namespace {

constexpr std::string_view k_tick_names[] = {
    "sim_read_autostop",
    "sim_prepare_tick",
    "sim_tick",
    "sim_pump_frame",
    "sim_start_match",
    "sim_time_match_load",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_tick_names;
}

} // namespace oa::kingdoms::sim::core::tick
