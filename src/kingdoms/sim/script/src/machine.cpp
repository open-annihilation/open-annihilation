// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script/machine.hpp"

#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/script.hpp"

#include <algorithm>
#include <optional>

static_assert(oa::kingdoms::sim::script::machine::thread_count == 16);
static_assert(oa::kingdoms::sim::script::machine::piece_flag == 0x10009000U);
static_assert(oa::kingdoms::sim::script::machine::shift_left == 0x10039000U);
static_assert(oa::kingdoms::sim::script::machine::signed_remainder == 0x1003b000U);

namespace oa::kingdoms::sim::script::machine {

namespace vm = oa::sim::script_vm;

namespace {

/// Instructions the next step may run.
std::size_t budget(const Allowance& allowance) noexcept {
    const auto left = tick_instructions - std::min(tick_instructions, allowance.used);
    return std::clamp(left, least_instructions, step_instructions);
}

/// Counts what ran, and ends the script an error names.
void settle(
    vm::Vm& machine,
    std::size_t instructions,
    const std::optional<vm::Error>& error,
    Allowance& allowance
) {
    allowance.used += instructions;
    if (error && error->context < machine.thread_count())
        machine.stop_context(error->context);
}

} // namespace

void step_scripts(vm::Vm& machine, uint32_t elapsed, Allowance& allowance) {
    const auto step = machine.tick(elapsed, budget(allowance));
    settle(machine, step.instructions, step.error, allowance);
}

bool query_script(
    vm::Vm& machine, int32_t index, const std::array<int32_t*, 4>& values, Allowance& allowance
) {
    if (index < 0)
        return false;
    const auto run = machine.query(static_cast<uint32_t>(index), values, budget(allowance));
    settle(machine, run.instructions, run.error, allowance);
    return run.accepted;
}

vm::MachineProfile profile(int32_t time_scale, vm::MachineHooks hooks) noexcept {
    using Effect = vm::OpcodeEffect;
    vm::MachineProfile settings;
    settings.thread_count = thread_count;
    settings.time_scale = time_scale;
    settings.last_unit_value = values::last_unit_value;
    settings.opcodes = {{
        {piece_flag, Effect::set_shadow},
        {shift_left, Effect::shift_left},
        {arithmetic_shift_right, Effect::shift_right},
        {signed_remainder, Effect::signed_remainder},
        {play_sound, Effect::play_sound},
        {mission_command, Effect::mission_command},
        {piece_string, Effect::piece_and_string},
        {piece_query, Effect::piece_query},
    }};
    settings.hooks = hooks;
    return settings;
}

void post_script_event(
    oa_ref32 actor,
    std::span<const char* const> names,
    const char* name,
    const orders::OrderQueueHooks& hooks
) {
    const auto index = vm::find_script(names, name);
    if (!hooks.send_script_call)
        not_implemented("send_script_call");
    hooks.send_script_call(hooks.context, actor, index, 0, 0, 0, 0, 0);
}

} // namespace oa::kingdoms::sim::script::machine
