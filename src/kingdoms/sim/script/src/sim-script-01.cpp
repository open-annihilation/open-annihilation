// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Blood and a clamped turn. Both are named and neither has a body yet.

#include "oa/kingdoms/sim/script/calls.hpp"

namespace oa::kingdoms::sim::script::calls {
namespace {

constexpr std::string_view names[] = {
    "sim_query_unit_blood",
    "sim_script_turn_direction",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return names;
}

} // namespace oa::kingdoms::sim::script::calls
