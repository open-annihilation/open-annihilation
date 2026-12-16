// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script/machine.hpp"

#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/script.hpp"

static_assert(oa::kingdoms::sim::script::machine::thread_count == 16);
static_assert(oa::kingdoms::sim::script::machine::not_implemented_routines().empty());
static_assert(oa::kingdoms::sim::script::machine::piece_flag == 0x10009000U);
static_assert(oa::kingdoms::sim::script::machine::shift_left == 0x10039000U);
static_assert(oa::kingdoms::sim::script::machine::signed_remainder == 0x1003b000U);

namespace oa::kingdoms::sim::script::machine {

namespace vm = oa::sim::script_vm;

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
