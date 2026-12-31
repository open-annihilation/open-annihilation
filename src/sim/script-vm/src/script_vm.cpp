// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "hardened.hpp"
#include "oa/base/game_math/wrap.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <limits>
#include <utility>

namespace oa::sim::script_vm {
namespace {
constexpr uint32_t opcode_dispatch_mask = 0x100ff000U;
// The turn revisions one VM may count through before its revision could reach
// the next VM's first one.
constexpr uint64_t turn_revisions_per_vm = uint64_t{1} << 32;
// The first turn revision of the next VM made. Only readers of the rates use
// the revisions; the simulation never reads them.
std::atomic<uint64_t> next_turn_revision{turn_revisions_per_vm};
// The PUSH and POP families, whose low bits name the operand's kind.
constexpr uint32_t push_family = opcode::push_constant & opcode_dispatch_mask;
constexpr uint32_t pop_family = opcode::pop_local & opcode_dispatch_mask;
// The EXPLODE type bit of an explosion that throws no debris.
constexpr uint32_t explode_without_debris = 0x20;

Error make_error(
    ErrorCode code, std::size_t context, uint32_t pc, uint32_t raw_opcode, std::string message
) {
    return {code, context, pc, raw_opcode, std::move(message)};
}

// What one instruction does to a context's stack: the words it takes in
// the code, the values it pops and the values it pushes.
struct StackEffect {
    uint32_t words{};
    uint32_t pops{};
    uint32_t pushes{};
};

// The stack effect of the instruction at pc, as execute_context carries it
// out; an instruction the VM does not support takes one word and nothing
// from the stack.
StackEffect stack_effect(const Program& program, uint32_t pc) {
    const auto raw = program.code[pc];
    const auto op = raw & opcode_dispatch_mask;
    auto word = [&](uint32_t offset) -> uint32_t {
        return pc + offset < program.code.size() ? program.code[pc + offset] : 0;
    };
    for (const auto& binding : program.opcodes) {
        if (binding.word == 0 || binding.effect == OpcodeEffect::none)
            continue;
        if ((binding.word & opcode_dispatch_mask) != op)
            continue;
        switch (binding.effect) {
        case OpcodeEffect::set_shadow:
        case OpcodeEffect::clear_shadow:
            return {2, 0, 0};
        case OpcodeEffect::shift_left:
        case OpcodeEffect::shift_right:
        case OpcodeEffect::signed_remainder:
            return {1, 2, 1};
        case OpcodeEffect::play_sound:
            return {2, 1, 1};
        case OpcodeEffect::mission_command:
            return {3, word(2), 1};
        case OpcodeEffect::piece_and_string:
            return {3, 0, 0};
        case OpcodeEffect::piece_query:
            return {2, 0, 0};
        case OpcodeEffect::none:
            break;
        }
        break;
    }
    switch (op) {
    case opcode::ignored_piece_op:
        return {2, 2, 0};
    case opcode::dont_shadow:
    case opcode::show:
    case opcode::hide:
    case opcode::cache:
    case opcode::dont_cache:
    case opcode::shade:
    case opcode::dont_shade:
    case opcode::jump:
        return {2, 0, 0};
    case opcode::is_carrying_unit:
    case opcode::get_unit_value:
        return {1, 1, 1};
    case opcode::carrier_unit_id:
    case opcode::stack_alloc:
        return {1, 0, 1};
    case opcode::move:
    case opcode::turn:
    case opcode::spin:
        return {3, 2, 0};
    case opcode::stop_spin:
    case opcode::move_now:
    case opcode::turn_now:
        return {3, 1, 0};
    case opcode::wait_turn:
    case opcode::wait_move:
        return {3, 0, 0};
    case opcode::emit_sfx:
    case opcode::explode:
    case opcode::jump_if_false:
    case pop_family:
        return {2, 1, 0};
    case opcode::get:
        return {1, 5, 1};
    case opcode::set_unit_value:
    case opcode::random:
        return {1, 2, op == opcode::random ? 1U : 0U};
    case opcode::attach_unit:
        return {1, 3, 0};
    case opcode::drop_unit:
    case opcode::pop_stack:
    case opcode::sleep:
    case opcode::set_signal_mask:
    case opcode::signal:
        return {1, 1, 0};
    case push_family:
        return {2, 0, 1};
    case opcode::bit_not:
    case opcode::logical_not:
        return {1, 1, 1};
    case opcode::add:
    case opcode::subtract:
    case opcode::multiply:
    case opcode::divide:
    case opcode::bit_and:
    case opcode::bit_or:
    case opcode::bit_xor:
    case opcode::less:
    case opcode::less_equal:
    case opcode::greater:
    case opcode::greater_equal:
    case opcode::equal:
    case opcode::not_equal:
    case opcode::logical_and:
    case opcode::logical_or:
    case opcode::logical_xor:
        return {1, 2, 1};
    case opcode::start_script:
    case opcode::call_script:
    case opcode::discard_call:
        return {3, word(2), 0};
    case opcode::return_:
        return {1, 0, 0};
    default:
        return {1, 0, 0};
    }
}

// The stack slots the program's deepest script needs: the slots a script
// is entered with (four, or the most arguments a launch in the code gives)
// plus the deepest its own code stacks, the code walked once with the depth
// starting over at each entry point. A compiled script's stack is the same
// whichever way a branch went, so the walk's depth is the running depth. At
// least the record's 32 slots, at most limit::stack_slots.
std::size_t deepest_stack(const Program& program) {
    constexpr int64_t engine_entry_slots = 4;
    const auto scripts = program.entry_points.size();
    const auto code_words = static_cast<uint32_t>(program.code.size());
    auto sorted_entries = std::make_unique<uint32_t[]>(scripts);
    std::copy(program.entry_points.begin(), program.entry_points.end(), sorted_entries.get());
    std::sort(sorted_entries.get(), sorted_entries.get() + scripts);
    int64_t entry_slots = engine_entry_slots;
    for (uint32_t pc = 0; pc < code_words;) {
        const auto op = program.code[pc] & opcode_dispatch_mask;
        if ((op == opcode::start_script || op == opcode::call_script) && pc + 2 < code_words)
            entry_slots = std::max(
                entry_slots,
                std::min<int64_t>(program.code[pc + 2], static_cast<int64_t>(limit::stack_slots))
            );
        pc += stack_effect(program, pc).words;
    }
    int64_t deepest = static_cast<int64_t>(stack_capacity);
    int64_t depth = entry_slots;
    std::size_t next_entry = 0;
    for (uint32_t pc = 0; pc < code_words;) {
        while (next_entry < scripts && sorted_entries[next_entry] <= pc) {
            if (sorted_entries[next_entry] == pc)
                depth = entry_slots;
            ++next_entry;
        }
        const auto effect = stack_effect(program, pc);
        depth = std::max<int64_t>(0, depth - effect.pops) + effect.pushes;
        deepest = std::max(deepest, depth);
        pc += effect.words;
    }
    return static_cast<std::size_t>(
        std::min<int64_t>(deepest, static_cast<int64_t>(limit::stack_slots))
    );
}

// Validates once. A refusal clears the code so nothing runs it, and records
// the same stack a VM used to give an empty program.
void prepare_in_place(Program& program) {
    if (program.prepared)
        return;
    const char* refusal = nullptr;
    if (program.code.empty() || program.code.size() > limit::code_words ||
        program.entry_points.size() > limit::scripts || program.static_count > limit::statics ||
        program.piece_count > limit::pieces)
        refusal = "script VM program exceeds its bounded representation";
    for (const auto entry : program.entry_points)
        if (refusal == nullptr && entry >= program.code.size())
            refusal = "script VM entry point is outside code";
    if (refusal != nullptr) {
        program = {};
        program.refusal = refusal;
        program.stack_slots = stack_capacity;
        program.prepared = true;
        return;
    }
    if (program.hardened)
        hardened::prepare(program);
    else
        program.stack_slots = deepest_stack(program);
    program.prepared = true;
}

std::size_t accepted_threads(std::size_t requested) noexcept {
    if (requested == 0 || requested > thread_limit)
        return context_count;
    return requested;
}

bool profile_binds_opcode(const MachineProfile& profile) noexcept {
    for (const auto& binding : profile.opcodes) {
        if (binding.word != 0 && binding.effect != OpcodeEffect::none)
            return true;
    }
    return false;
}

// A detached machine has no entries to start. All such machines share this
// empty view so releasing a script needs no allocation.
const std::shared_ptr<const Program>& detached_program() {
    static const auto empty =
        std::make_shared<const Program>(Program{.stack_slots = stack_capacity, .prepared = true});
    return empty;
}

std::shared_ptr<const Program>
adopt_profile(std::shared_ptr<const Program> program, const MachineProfile& profile) {
    if (program && program->prepared)
        return program;
    Program copy = program ? Program{*program} : Program{};
    if (profile_binds_opcode(profile))
        copy.opcodes = profile.opcodes;
    return prepare_program(std::move(copy));
}
} // namespace

std::shared_ptr<const Program>
prepare_program(Program program, std::span<const OpcodeBinding> opcodes) {
    if (!program.prepared && !opcodes.empty()) {
        const auto count = std::min(opcodes.size(), program.opcodes.size());
        for (std::size_t index = 0; index < count; ++index)
            program.opcodes[index] = opcodes[index];
        for (std::size_t index = count; index < program.opcodes.size(); ++index)
            program.opcodes[index] = {};
    }
    prepare_in_place(program);
    return std::make_shared<const Program>(std::move(program));
}

Vm::Vm(std::shared_ptr<const Program> program, const MachineProfile& profile)
    : program_(adopt_profile(std::move(program), profile)), time_scale_(profile.time_scale),
      thread_count_(accepted_threads(profile.thread_count)), opcodes_(profile.opcodes),
      hooks_(profile.hooks), last_unit_value_(profile.last_unit_value),
      turn_revision_(
          next_turn_revision.fetch_add(turn_revisions_per_vm, std::memory_order_relaxed)
      ) {
    contexts_ = std::make_unique<StoredContext[]>(thread_count_);
    invalid_thread_count_ = profile.thread_count != thread_count_;
    size_program_storage();
}

Vm::Vm(Host& host, const MachineProfile& profile) : Vm(detached_program(), host, profile) {
}

void Vm::detach_program() {
    program_ = detached_program();
}

void Vm::bind_program(Program program, uint32_t identity) {
    program_ = prepare_program(std::move(program), opcodes_);
    identity_ = identity;
    size_program_storage();
    count_turn_change();
}

void Vm::size_program_storage() {
    if (program_->refusal != nullptr) {
        program_error_ =
            make_error(ErrorCode::invalid_program, thread_count_, 0, 0, program_->refusal);
    } else if (invalid_thread_count_) {
        program_error_ = make_error(
            ErrorCode::invalid_state,
            thread_count_,
            0,
            0,
            "script thread count is outside the machine limit"
        );
    } else {
        program_error_.reset();
    }
    statics_.resize(program_->static_count);
    motions_.assign(program_->piece_count * piece_axis_count, AxisMotion{});
    piece_active_.assign(program_->piece_count, 0);
    motions_active_ = false;
    if (stack_block_ && stack_slots_ == program_->stack_slots)
        return;
    stack_slots_ = program_->stack_slots;
    stack_block_ = std::make_unique<uint32_t[]>(stack_slots_ * thread_count_);
    for (std::size_t index = 0; index < thread_count_; ++index)
        contexts_[index].slots = {stack_block_.get() + index * stack_slots_, stack_slots_};
}

Vm::Vm(std::shared_ptr<const Program> program, int32_t time_scale)
    : Vm(std::move(program), MachineProfile{.time_scale = time_scale}) {
}

Vm::Vm(Program program, int32_t time_scale) : Vm(prepare_program(std::move(program)), time_scale) {
}

Vm::Vm(Program program, const MachineProfile& profile)
    : Vm(std::make_shared<const Program>(std::move(program)), profile) {
}

Vm::Vm(std::shared_ptr<const Program> program, Host& host, const MachineProfile& profile)
    : Vm(std::move(program), profile) {
    host_ = &host;
}

Vm::Vm(Program program, Host& host, const MachineProfile& profile)
    : Vm(std::make_shared<const Program>(std::move(program)), host, profile) {
}

Vm::Vm(std::shared_ptr<const Program> program, Host& host, int32_t time_scale)
    : Vm(std::move(program), host, MachineProfile{.time_scale = time_scale}) {
}

Vm::Vm(Program program, Host& host, int32_t time_scale)
    : Vm(prepare_program(std::move(program)), host, time_scale) {
}

std::optional<std::size_t> Vm::allocate_context(uint32_t script_index) {
    if (script_index >= program_->entry_points.size())
        return std::nullopt;
    for (std::size_t i = 0; i < thread_count_; ++i) {
        auto& context = contexts_[i];
        if (context.state != ContextState::stopped)
            continue;
        context.state = ContextState::active;
        context.pc = program_->entry_points[script_index];
        context.sp = -1;
        context.signal_mask = 1;
        context.return_callback = {};
        context.completion_written = false;
        ++active_count_;
        return i;
    }
    return std::nullopt;
}

StartResult Vm::start(
    uint32_t script_index, std::span<const int32_t> arguments, ReturnCallback return_callback
) {
    if (script_index >= program_->entry_points.size()) {
        return {
            thread_count_,
            make_error(
                ErrorCode::invalid_script,
                thread_count_,
                0,
                0,
                "script index is outside the entry-point table"
            )
        };
    }
    if (arguments.size() > stack_capacity) {
        return {
            thread_count_,
            make_error(
                ErrorCode::stack_overflow,
                thread_count_,
                0,
                0,
                "initial arguments exceed the 32-slot context stack"
            )
        };
    }
    const auto allocated = allocate_context(script_index);
    if (!allocated) {
        return {
            thread_count_,
            make_error(
                ErrorCode::no_free_context,
                thread_count_,
                0,
                0,
                thread_count_ == context_count ? "all eight VM contexts are active"
                                               : "every script thread is active"
            )
        };
    }
    auto& context = contexts_[*allocated];
    for (std::size_t i = 0; i < arguments.size(); ++i)
        context.slots[i] = as_unsigned(arguments[i]);
    context.sp = static_cast<int32_t>(arguments.size()) - 1;
    context.return_callback = std::move(return_callback);
    return {*allocated, std::nullopt};
}

StartResult Vm::start_parameterized(
    uint32_t script_index,
    const std::array<int32_t, 4>& locals,
    std::size_t argument_count,
    ReturnCallback callback
) {
    if (argument_count > locals.size())
        return {
            thread_count_,
            make_error(
                ErrorCode::invalid_argument_count,
                thread_count_,
                0,
                0,
                "parameterized engine call accepts at most four arguments"
            )
        };
    auto result = start(script_index, locals, std::move(callback));
    if (result.ok())
        contexts_[result.context].sp = static_cast<int32_t>(argument_count) - 1;
    return result;
}

QueryResult Vm::query(
    uint32_t script_index, const std::array<int32_t*, 4>& arguments, std::size_t instruction_budget
) {
    if (script_index >= program_->entry_points.size()) {
        return {
            false,
            make_error(
                ErrorCode::invalid_script,
                thread_count_,
                0,
                0,
                "script index is outside the entry-point table"
            )
        };
    }
    const auto allocated = allocate_context(script_index);
    if (!allocated) {
        return {
            false,
            make_error(
                ErrorCode::no_free_context,
                thread_count_,
                0,
                0,
                thread_count_ == context_count ? "all eight VM contexts are active"
                                               : "every script thread is active"
            )
        };
    }
    auto& context = contexts_[*allocated];
    context.return_callback = {};
    for (const int32_t* argument : arguments) {
        const auto value = argument == nullptr ? 0 : *argument;
        context.slots[static_cast<std::size_t>(++context.sp)] = as_unsigned(value);
    }
    context.sp = 3;
    auto executed = tick_context(*allocated, 0, instruction_budget);
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        if (arguments[i] != nullptr)
            *arguments[i] = as_signed(context.slots[i]);
    }
    return {true, std::move(executed.error), executed.instructions};
}

void Vm::wake_callers(std::size_t child) {
    // A hardened script may have written the low bits of a state word.
    constexpr uint32_t state_bits = 0xfff00000U;
    for (std::size_t index = 0; index < thread_count_; ++index) {
        auto& context = contexts_[index];
        if ((static_cast<uint32_t>(context.state) & state_bits) ==
                static_cast<uint32_t>(ContextState::waiting_for_child) &&
            context.child == child)
            context.state = ContextState::active;
    }
}

void Vm::stop_context(std::size_t index) {
    auto& context = contexts_[index];
    if (context.state == ContextState::stopped)
        return;
    context.state = ContextState::stopped;
    --active_count_;
    wake_callers(index);
}

namespace {
struct LiveAxis {
    int32_t move_target = 0;
    int32_t move_speed = 0;
    uint32_t turn_target = 0;
    int32_t turn_speed = 0;
    int32_t spin_target_speed = 0;
    int32_t spin_acceleration = 0;
    int32_t position = 0;
    uint32_t angle = 0;
};

constexpr MotionMembers<LiveAxis> live_axis_fields{
    &LiveAxis::move_target,
    &LiveAxis::move_speed,
    &LiveAxis::turn_target,
    &LiveAxis::turn_speed,
    &LiveAxis::spin_target_speed,
    &LiveAxis::spin_acceleration,
    &LiveAxis::position,
    &LiveAxis::angle,
};
} // namespace

void Vm::advance_motions(uint32_t elapsed) {
    if (!host_ || !motions_active_ || elapsed == 0)
        return;
    bool any_active = false;
    for (std::size_t piece = 0; piece < program_->piece_count; ++piece) {
        if (piece_active_[piece] == 0)
            continue;
        piece_active_[piece] = 0;
        const bool arrives = program_->hardened && piece >= host_->model_piece_count();
        for (std::size_t axis = 0; axis < piece_axis_count; ++axis) {
            auto& motion = motions_[piece * piece_axis_count + axis];
            if (arrives) {
                motion.move_speed = 0;
                motion.spin_acceleration = 0;
                set_turn_speed(motion, 0);
                continue;
            }
            if (motion.move_speed != 0) {
                LiveAxis live;
                live.move_target = motion.move_target;
                live.move_speed = motion.move_speed;
                live.position = host_->piece_position(
                    static_cast<uint32_t>(piece), static_cast<uint32_t>(axis)
                );
                if (step_move(live, live_axis_fields, elapsed))
                    piece_active_[piece] = 1;
                motion.move_speed = live.move_speed;
                host_->set_piece_position(
                    static_cast<uint32_t>(piece), static_cast<uint32_t>(axis), live.position
                );
            }

            if (motion.spin_acceleration != 0) {
                LiveAxis live;
                live.turn_speed = motion.turn_speed;
                live.spin_target_speed = motion.spin_target_speed;
                live.spin_acceleration = motion.spin_acceleration;
                step_spin(live, live_axis_fields);
                motion.spin_acceleration = live.spin_acceleration;
                set_turn_speed(motion, live.turn_speed);
            }

            if (motion.turn_speed != 0) {
                LiveAxis live;
                live.turn_target = motion.turn_target;
                live.turn_speed = motion.turn_speed;
                live.angle = as_unsigned(
                    host_->piece_angle(static_cast<uint32_t>(piece), static_cast<uint32_t>(axis))
                );
                if (step_turn(live, live_axis_fields, elapsed))
                    piece_active_[piece] = 1;
                set_turn_speed(motion, live.turn_speed);
                host_->set_piece_angle(
                    static_cast<uint32_t>(piece), static_cast<uint32_t>(axis), live.angle
                );
            }
        }
        if (piece_active_[piece] != 0)
            any_active = true;
    }
    motions_active_ = any_active;
}

std::optional<Error>
Vm::execute_context(std::size_t index, std::size_t& instructions, std::size_t instruction_budget) {
    auto& context = contexts_[index];
    // The instruction this run last carried out, which names where a script
    // that goes past its code went from.
    std::optional<uint32_t> previous;
    // A hardened thread runs until it waits or ends, whatever it writes to its
    // own state word, and is bounded by its jumps back.
    const bool is_hardened = program_->hardened;
    BorrowedWords borrowed;
    uint32_t jumps_back = 0;
    while (is_hardened || context.state == ContextState::active) {
        if (is_hardened) {
            const auto checked_pc = context.pc;
            const auto step = check_instruction(index, borrowed);
            if (step != CheckedStep::runs) {
                previous = checked_pc;
                ++instructions;
                if (step == CheckedStep::left)
                    return std::nullopt;
                continue;
            }
        } else if (instructions >= instruction_budget) {
            return make_error(
                ErrorCode::instruction_limit, index, context.pc, 0, "instruction budget exhausted"
            );
        }
        if (context.pc >= program_->code.size()) {
            // 3.1c reads on into the entry-point table that follows the code,
            // whose words are no instruction, and ends the script there.
            const uint32_t from = previous.value_or(context.pc);
            const uint32_t sent_by = previous ? program_->code[from] & opcode_dispatch_mask : 0U;
            note_script_fault(
                {ErrorCode::program_counter_out_of_range,
                 index,
                 from,
                 sent_by,
                 0,
                 0,
                 0,
                 0,
                 context.pc}
            );
            if (is_hardened && context.pc == program_->code.size() && program_->zero_after_code)
                release_context(index);
            else
                end_script(index);
            return std::nullopt;
        }

        const uint32_t pc = context.pc;
        previous = pc;
        const uint32_t raw = program_->code[pc];
        const uint32_t op = raw & opcode_dispatch_mask;
        if (const auto* binding = binding_for(op)) {
            if (auto error = execute_binding(index, binding->effect))
                return error;
            ++instructions;
            continue;
        }
        auto fail = [&](ErrorCode code, std::string message) -> std::optional<Error> {
            return make_error(code, index, pc, raw, std::move(message));
        };
        auto need_words = [&](std::size_t count) { return count <= program_->code.size() - pc; };
        auto need_stack = [&](int32_t count) { return context.sp + 1 >= count; };
        auto has_push_room = [&] {
            return context.sp + 1 < static_cast<int32_t>(context.slots.size());
        };
        auto valid_slot = [&](uint32_t slot) { return slot < context.slots.size(); };
        auto valid_static = [&](uint32_t slot) { return slot < statics_.size(); };
        auto valid_piece = [&](uint32_t piece) { return piece < program_->piece_count; };
        auto valid_axis = [](uint32_t axis) { return axis < piece_axis_count; };
        // A hardened script shows, flags and places effects at any piece the model has.
        auto shown_piece = [&](uint32_t piece) {
            return is_hardened ? piece < host_->model_piece_count() : valid_piece(piece);
        };
        // A speed a script gives in units a second, for each tick.
        auto per_tick = [&](uint32_t value) {
            return is_hardened ? hardened::divide(as_signed(value), time_scale_)
                               : as_signed(value) / time_scale_;
        };
        auto motion_at = [&](uint32_t piece, uint32_t axis) -> AxisMotion& {
            return motions_[static_cast<std::size_t>(piece) * piece_axis_count + axis];
        };
        auto top = [&](int32_t depth = 0) -> uint32_t& {
            return context.slots[static_cast<std::size_t>(context.sp - depth)];
        };
        // A value below the top that the stack may lack, which then reads 0.
        auto stack_operand = [&](int32_t depth) -> uint32_t {
            return depth <= context.sp ? top(depth) : 0U;
        };
        auto note_piece =
            [&](ErrorCode code, uint32_t piece, uint32_t axis, int32_t takes, int32_t held) {
                note_script_fault(
                    {code,
                     index,
                     pc,
                     op,
                     piece,
                     axis,
                     static_cast<uint32_t>(takes),
                     static_cast<uint32_t>(held),
                     0}
                );
            };

        // Whether a hardened thread waits after this instruction, or ended itself.
        bool leaves = op == opcode::sleep || op == opcode::wait_turn || op == opcode::wait_move;

        switch (op) {
        case opcode::ignored_piece_op: {
            if (!host_)
                return fail(ErrorCode::missing_host, "opcode 0x10009000 requires a Host");
            if (!need_words(2))
                return fail(
                    ErrorCode::truncated_instruction, "opcode 0x10009000 lacks its inline operand"
                );
            if (!need_stack(2))
                return fail(ErrorCode::stack_underflow, "opcode 0x10009000 requires two values");
            const auto second = top();
            const auto first = top(1);
            context.sp -= 2;
            host_->ignored_piece_op(program_->code[pc + 1], first, second);
            context.pc += 2;
            break;
        }
        case opcode::dont_shadow: {
            if (!host_)
                return fail(ErrorCode::missing_host, "opcode 0x1000A000 requires a Host");
            if (!need_words(2))
                return fail(
                    ErrorCode::truncated_instruction, "opcode 0x1000A000 lacks its inline operand"
                );
            host_->dont_shadow(program_->code[pc + 1]);
            context.pc += 2;
            break;
        }
        case opcode::is_carrying_unit: {
            if (!host_)
                return fail(ErrorCode::missing_host, "opcode 0x10044000 requires a Host");
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "opcode 0x10044000 requires one value");
            const auto input = top();
            --context.sp;
            const auto output = host_->is_carrying_unit(input);
            context.slots[static_cast<std::size_t>(++context.sp)] = output;
            ++context.pc;
            break;
        }
        case opcode::carrier_unit_id: {
            if (!host_)
                return fail(ErrorCode::missing_host, "opcode 0x10045000 requires a Host");
            if (!has_push_room())
                return fail(
                    ErrorCode::stack_overflow, "opcode 0x10045000 result exceeds the stack"
                );
            const auto value = host_->carrier_unit_id();
            context.slots[static_cast<std::size_t>(++context.sp)] = value;
            ++context.pc;
            break;
        }
        case opcode::move:
        case opcode::turn:
        case opcode::spin:
        case opcode::stop_spin:
        case opcode::move_now:
        case opcode::turn_now: {
            if (!host_)
                return fail(ErrorCode::missing_host, "piece transform opcode requires a Host");
            if (!need_words(3))
                return fail(
                    ErrorCode::truncated_instruction, "piece transform lacks piece/axis operands"
                );
            const auto piece = program_->code[pc + 1];
            const auto axis = program_->code[pc + 2];
            const int32_t pop_count =
                (op == opcode::move || op == opcode::turn || op == opcode::spin) ? 2 : 1;
            const int32_t held = std::min(pop_count, context.sp + 1);
            // A piece or axis outside the script skips the transform, and the
            // script goes on (ScriptFault).
            if (!valid_piece(piece) || !valid_axis(axis)) {
                note_piece(
                    valid_piece(piece) ? ErrorCode::invalid_axis : ErrorCode::invalid_piece,
                    piece,
                    axis,
                    pop_count,
                    held
                );
                context.sp -= held;
                context.pc += 3;
                break;
            }
            if (!is_hardened && time_scale_ == 0 && op != opcode::move_now &&
                op != opcode::turn_now)
                return fail(
                    ErrorCode::invalid_time_scale, "piece transform divides by a zero time scale"
                );
            // The values the transform takes, the top one first; one the
            // stack lacks reads 0.
            const uint32_t first = stack_operand(0);
            const uint32_t second = pop_count == 2 ? stack_operand(1) : 0U;
            auto unsafe_scale = [&](uint32_t value) {
                return !is_hardened && time_scale_ == -1 &&
                       as_signed(value) == std::numeric_limits<int32_t>::min();
            };
            if ((op == opcode::move || op == opcode::turn) && unsafe_scale(second))
                return fail(
                    ErrorCode::signed_divide_overflow, "piece speed scaling would overflow"
                );
            if (op == opcode::spin && (unsafe_scale(first) || unsafe_scale(second)))
                return fail(ErrorCode::signed_divide_overflow, "spin scaling would overflow");
            if (op == opcode::stop_spin && unsafe_scale(first))
                return fail(
                    ErrorCode::signed_divide_overflow, "spin deceleration scaling would overflow"
                );
            if (held < pop_count)
                note_piece(ErrorCode::stack_underflow, piece, axis, pop_count, held);
            using oa::base::game_math::wrap_neg;

            auto& motion = motion_at(piece, axis);
            context.sp -= held;
            if (op == opcode::move) {
                const auto target = as_signed(first);
                auto speed = per_tick(second);
                motion.move_target = target;
                motion.move_speed = speed;
                const auto current = host_->piece_position(piece, axis);
                if (target < current)
                    speed = wrap_neg(speed);
                motion.move_speed = speed;
                piece_active_[piece] = 1;
                motions_active_ = true;
            } else if (op == opcode::turn) {
                const auto target = first & unit::angle_mask;
                auto speed = per_tick(second);
                motion.turn_target = target;
                set_turn_speed(motion, speed);
                motion.spin_acceleration = 0;
                const auto current = host_->piece_angle(piece, axis);
                const auto difference = as_signed(target - as_unsigned(current));
                if (difference == 0) {
                    speed = 0;
                } else {
                    const auto magnitude = base::game_math::wrap_abs(difference);
                    if ((magnitude > static_cast<int32_t>(unit::angle_units_per_revolution / 2U)) !=
                        (difference < 0)) {
                        speed = wrap_neg(speed);
                    }
                }
                set_turn_speed(motion, speed);
                piece_active_[piece] = 1;
                motions_active_ = true;
            } else if (op == opcode::spin) {
                motion.turn_target = unit::continuous_spin_target;
                motion.spin_target_speed = per_tick(first);
                motion.spin_acceleration = per_tick(second);
                if (motion.spin_acceleration == 0)
                    set_turn_speed(motion, motion.spin_target_speed);
                piece_active_[piece] = 1;
                motions_active_ = true;
            } else if (op == opcode::stop_spin) {
                motion.spin_target_speed = 0;
                motion.spin_acceleration = wrap_neg(per_tick(first));
                if (motion.spin_acceleration == 0)
                    set_turn_speed(motion, 0);
            } else if (op == opcode::move_now) {
                const auto value = as_signed(first);
                motion.move_target = value;
                motion.move_speed = 0;
                host_->set_piece_position(piece, axis, value);
            } else {
                const auto value = first & unit::angle_mask;
                motion.turn_target = value;
                set_turn_speed(motion, 0);
                motion.spin_acceleration = 0;
                host_->set_piece_angle(piece, axis, value);
            }
            context.pc += 3;
            break;
        }
        case opcode::wait_turn:
        case opcode::wait_move: {
            if (!need_words(3))
                return fail(ErrorCode::truncated_instruction, "WAIT lacks piece/axis operands");
            const auto piece = program_->code[pc + 1];
            const auto axis = program_->code[pc + 2];
            context.pc += 3;
            // A wait on a piece or axis outside the script waits on nothing.
            if (!valid_piece(piece) || !valid_axis(axis)) {
                note_piece(
                    valid_piece(piece) ? ErrorCode::invalid_axis : ErrorCode::invalid_piece,
                    piece,
                    axis,
                    0,
                    0
                );
                break;
            }
            context.wait_piece = piece;
            context.wait_axis = axis;
            context.state = op == opcode::wait_turn ? ContextState::waiting_for_turn
                                                    : ContextState::waiting_for_move;
            break;
        }
        case opcode::show:
        case opcode::hide:
        case opcode::cache:
        case opcode::dont_cache:
        case opcode::shade:
        case opcode::dont_shade: {
            if (!host_)
                return fail(ErrorCode::missing_host, "piece flag opcode requires a Host");
            if (!need_words(2))
                return fail(
                    ErrorCode::truncated_instruction, "piece flag opcode lacks a piece operand"
                );
            const auto piece = program_->code[pc + 1];
            context.pc += 2;
            if (!shown_piece(piece))
                note_piece(ErrorCode::invalid_piece, piece, 0, 0, 0);
            else if (op == opcode::show || op == opcode::hide)
                host_->set_piece_visible(piece, op == opcode::show);
            else if (op == opcode::cache || op == opcode::dont_cache)
                host_->set_piece_cached(piece, op == opcode::cache);
            else
                host_->set_piece_shaded(piece, op == opcode::shade);
            break;
        }
        case opcode::emit_sfx:
        case opcode::explode: {
            if (!host_)
                return fail(ErrorCode::missing_host, "piece effect opcode requires a Host");
            if (!need_words(2))
                return fail(ErrorCode::truncated_instruction, "piece effect lacks a piece operand");
            const auto piece = program_->code[pc + 1];
            const int32_t held = std::min(1, context.sp + 1);
            const auto value = as_signed(stack_operand(0));
            context.sp -= held;
            context.pc += 2;
            // An explosion with no debris is made at the unit when the model
            // lacks the piece.
            const bool at_unit = is_hardened && op == opcode::explode &&
                                 (as_unsigned(value) & explode_without_debris) != 0 &&
                                 host_->model_piece_count() != 0;
            if (!shown_piece(piece) && !at_unit) {
                note_piece(ErrorCode::invalid_piece, piece, 0, 1, held);
                break;
            }
            if (held < 1)
                note_piece(ErrorCode::stack_underflow, piece, 0, 1, held);
            if (op == opcode::emit_sfx)
                host_->emit_sfx(piece, value);
            else
                host_->explode(piece, value);
            break;
        }
        case opcode::get_unit_value:
        case opcode::get: {
            const int32_t argument_count = op == opcode::get_unit_value ? 1 : 5;
            // A machine with no unit-value hook still asks the host before it
            // looks at the stack, so a missing host is reported first.
            if (hooks_.get_unit_value == nullptr && !host_)
                return fail(ErrorCode::missing_host, "unit query opcode requires a Host");
            if (!need_stack(argument_count))
                return fail(ErrorCode::stack_underflow, "unit query lacks stack arguments");
            const auto selector = as_signed(top(argument_count - 1));
            const bool extension =
                hooks_.get_unit_value != nullptr &&
                (hooks_.query_common_values || selector > common_unit_value_last);
            if (!extension && !host_)
                return fail(ErrorCode::missing_host, "unit query opcode requires a Host");
            std::array<int32_t, 5> arguments{};
            for (int32_t argument = argument_count - 1; argument >= 0; --argument)
                arguments[static_cast<std::size_t>(argument)] =
                    as_signed(top(argument_count - 1 - argument));
            context.sp -= argument_count;
            int32_t value = 0;
            if (extension) {
                if (selector <= last_unit_value_) {
                    value = hooks_.get_unit_value(
                        hooks_.context,
                        arguments[0],
                        arguments[1],
                        arguments[2],
                        arguments[3],
                        arguments[4]
                    );
                }
            } else {
                value = host_->get_unit_value(
                    arguments[0], arguments[1], arguments[2], arguments[3], arguments[4]
                );
            }
            context.slots[static_cast<std::size_t>(++context.sp)] = as_unsigned(value);
            ++context.pc;
            break;
        }
        case opcode::set_unit_value: {
            if (hooks_.set_unit_value == nullptr && !host_)
                return fail(ErrorCode::missing_host, "SET_VALUE requires a Host");
            if (!need_stack(2))
                return fail(ErrorCode::stack_underflow, "SET_VALUE requires two values");
            const auto value = as_signed(top());
            const auto selector = as_signed(top(1));
            const bool extension =
                hooks_.set_unit_value != nullptr &&
                (hooks_.query_common_values || selector > common_unit_value_last);
            if (!extension && !host_)
                return fail(ErrorCode::missing_host, "SET_VALUE requires a Host");
            context.sp -= 2;
            if (extension) {
                if (selector <= last_unit_value_)
                    hooks_.set_unit_value(hooks_.context, selector, value);
            } else {
                host_->set_unit_value(selector, value);
            }
            ++context.pc;
            break;
        }
        case opcode::attach_unit: {
            if (!host_)
                return fail(ErrorCode::missing_host, "ATTACH_UNIT requires a Host");
            if (!need_stack(3))
                return fail(ErrorCode::stack_underflow, "ATTACH_UNIT requires three values");
            const auto third = as_signed(top());
            const auto second = as_signed(top(1));
            const auto first = as_signed(top(2));
            context.sp -= 3;
            // The carried unit keeps the piece as a signed byte, and -1 carries it
            // out of sight. A hardened script attaches to no other piece the model
            // lacks.
            const auto piece = static_cast<int8_t>(second);
            const auto pieces = is_hardened ? host_->model_piece_count() : 0U;
            if (!is_hardened ||
                (pieces != 0 && (piece == -1 || (piece >= 0 && as_unsigned(piece) < pieces))))
                host_->attach_unit(first, second, third);
            ++context.pc;
            break;
        }
        case opcode::drop_unit: {
            if (!host_)
                return fail(ErrorCode::missing_host, "DROP_UNIT requires a Host");
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "DROP_UNIT requires one value");
            const auto unit = as_signed(top());
            --context.sp;
            host_->drop_unit(unit);
            ++context.pc;
            break;
        }
        case 0x10021000U: {
            if (!need_words(2))
                return fail(ErrorCode::truncated_instruction, "PUSH lacks its operand");
            if (!has_push_room())
                return fail(ErrorCode::stack_overflow, "PUSH exceeds the context's stack");
            const auto flag = raw & 7U;
            const auto operand = program_->code[pc + 1];
            uint32_t value = 0;
            if (flag == 1U)
                value = operand;
            else if (flag == 2U) {
                if (!valid_slot(operand))
                    return fail(
                        ErrorCode::invalid_local, "PUSH_LOCAL index is past the context's stack"
                    );
                value = context.slots[operand];
            } else if (flag == 4U) {
                if (!valid_static(operand))
                    return fail(ErrorCode::invalid_static, "PUSH_STATIC index is out of range");
                value = statics_[operand];
            } else {
                return fail(ErrorCode::unsupported_opcode, "unsupported PUSH flag combination");
            }
            context.slots[static_cast<std::size_t>(++context.sp)] = value;
            context.pc += 2;
            break;
        }
        case opcode::stack_alloc: {
            if (!has_push_room())
                return fail(ErrorCode::stack_overflow, "STACK_ALLOC exceeds the context's stack");
            ++context.sp;
            ++context.pc;
            break;
        }
        case 0x10023000U: {
            if (!need_words(2))
                return fail(ErrorCode::truncated_instruction, "POP lacks its destination");
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "POP requires one value");
            const auto flag = raw & 7U;
            const auto destination = program_->code[pc + 1];
            if (flag == 2U) {
                if (!valid_slot(destination))
                    return fail(
                        ErrorCode::invalid_local, "POP_LOCAL index is past the context's stack"
                    );
            } else if (flag == 4U) {
                if (!valid_static(destination))
                    return fail(ErrorCode::invalid_static, "POP_STATIC index is out of range");
            } else {
                return fail(ErrorCode::unsupported_opcode, "unsupported POP flag combination");
            }
            const auto value = top();
            if (flag == 2U)
                context.slots[destination] = value;
            else
                statics_[destination] = value;
            --context.sp;
            context.pc += 2;
            break;
        }
        case opcode::pop_stack: {
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "POP_STACK requires one value");
            --context.sp;
            ++context.pc;
            break;
        }
        case opcode::bit_not:
        case opcode::logical_not: {
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "unary operation requires one value");
            top() = op == opcode::bit_not ? ~top() : static_cast<uint32_t>(top() == 0);
            ++context.pc;
            break;
        }
        case opcode::random: {
            if (!host_ && !hooks_.random_bounded)
                return fail(ErrorCode::missing_host, "RANDOM requires shared Host RNG state");
            if (!need_stack(2))
                return fail(ErrorCode::stack_underflow, "RANDOM requires lower and upper bounds");
            const auto upper = top();
            const auto lower = top(1);
            const auto bound = upper - lower + 1U;
            context.sp -= 2;
            const auto draw =
                host_ ? host_->random_bounded(bound) : hooks_.random_bounded(hooks_.context, bound);
            context.slots[static_cast<std::size_t>(++context.sp)] = draw + lower;
            ++context.pc;
            break;
        }
        case opcode::add:
        case opcode::subtract:
        case opcode::multiply:
        case opcode::divide:
        case opcode::bit_and:
        case opcode::bit_or:
        case opcode::bit_xor:
        case opcode::less:
        case opcode::less_equal:
        case opcode::greater:
        case opcode::greater_equal:
        case opcode::equal:
        case opcode::not_equal:
        case opcode::logical_and:
        case opcode::logical_or:
        case opcode::logical_xor: {
            if (!need_stack(2))
                return fail(ErrorCode::stack_underflow, "binary operation requires two values");
            const auto lhs = top(1);
            const auto rhs = top();
            uint32_t result = 0;
            if (op == opcode::add)
                result = lhs + rhs;
            else if (op == opcode::subtract)
                result = lhs - rhs;
            else if (op == opcode::multiply)
                result = lhs * rhs;
            else if (op == opcode::divide && is_hardened) {
                result = as_unsigned(hardened::divide(as_signed(lhs), as_signed(rhs)));
            } else if (op == opcode::divide) {
                if (rhs == 0)
                    return fail(ErrorCode::divide_by_zero, "signed DIV divisor is zero");
                if (as_signed(lhs) == std::numeric_limits<int32_t>::min() && as_signed(rhs) == -1)
                    return fail(ErrorCode::signed_divide_overflow, "signed DIV would overflow");
                result = as_unsigned(as_signed(lhs) / as_signed(rhs));
            } else if (op == opcode::bit_and)
                result = lhs & rhs;
            else if (op == opcode::bit_or)
                result = lhs | rhs;
            else if (op == opcode::bit_xor || op == opcode::logical_xor)
                result = lhs ^ rhs;
            else if (op == opcode::less)
                result = as_signed(lhs) < as_signed(rhs);
            else if (op == opcode::less_equal)
                result = as_signed(lhs) <= as_signed(rhs);
            else if (op == opcode::greater)
                result = as_signed(lhs) > as_signed(rhs);
            else if (op == opcode::greater_equal)
                result = as_signed(lhs) >= as_signed(rhs);
            else if (op == opcode::equal)
                result = lhs == rhs;
            else if (op == opcode::not_equal)
                result = lhs != rhs;
            else if (op == opcode::logical_and)
                result = lhs != 0 && rhs != 0;
            else if (op == opcode::logical_or)
                result = lhs != 0 || rhs != 0;
            top(1) = result;
            --context.sp;
            ++context.pc;
            break;
        }
        case opcode::sleep: {
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "SLEEP requires a duration");
            const auto product = as_unsigned(time_scale_) * top();
            context.sleep_remaining = as_signed(product) / unit::milliseconds_per_second;
            --context.sp;
            ++context.pc;
            context.state = ContextState::sleeping;
            break;
        }
        // A jump past the code ends the script there, as in 3.1c, when the
        // next instruction is fetched.
        case opcode::jump: {
            if (!need_words(2))
                return fail(ErrorCode::truncated_instruction, "JUMP lacks its target");
            context.pc = program_->code[pc + 1];
            break;
        }
        case opcode::jump_if_false: {
            if (!need_words(2))
                return fail(ErrorCode::truncated_instruction, "JUMP_IF_FALSE lacks its target");
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "JUMP_IF_FALSE requires a condition");
            const auto condition = top();
            --context.sp;
            context.pc = condition == 0 ? program_->code[pc + 1] : pc + 2;
            break;
        }
        case opcode::start_script:
        case opcode::call_script: {
            if (!need_words(3))
                return fail(
                    ErrorCode::truncated_instruction, "script launch lacks index/count operands"
                );
            const auto script = program_->code[pc + 1];
            const auto argument_count = program_->code[pc + 2];
            // An invalid index or a full pool claims no context: the arguments
            // stay on the caller's stack and CALL_SCRIPT waits on no child.
            const auto child = allocate_context(script);
            if (child) {
                // The caller's stack must hold the arguments.
                if (argument_count > stack_capacity ||
                    !need_stack(static_cast<int32_t>(argument_count))) {
                    stop_context(*child);
                    return fail(
                        ErrorCode::stack_underflow, "script launch arguments are unavailable"
                    );
                }
                auto& child_context = contexts_[*child];
                for (std::size_t destination = argument_count; destination > 0; --destination) {
                    child_context.slots[destination - 1] = top();
                    --context.sp;
                }
                child_context.signal_mask = context.signal_mask;
            }
            context.pc += 3;
            if (op == opcode::call_script) {
                context.state = ContextState::waiting_for_child;
                context.child = child ? *child : no_child_context;
            }
            break;
        }
        case opcode::discard_call: {
            if (!need_words(3))
                return fail(
                    ErrorCode::truncated_instruction, "opcode 0x10063000 lacks inline operands"
                );
            const auto argument_count = program_->code[pc + 2];
            if (argument_count > 4)
                return fail(
                    ErrorCode::invalid_argument_count,
                    "opcode 0x10063000 exceeds its four-word local buffer"
                );
            if (!need_stack(static_cast<int32_t>(argument_count)))
                return fail(
                    ErrorCode::stack_underflow, "opcode 0x10063000 arguments are unavailable"
                );
            context.sp -= static_cast<int32_t>(argument_count);
            context.pc += 3;
            break;
        }
        case opcode::return_: {
            if (context.return_callback) {
                if (!need_stack(1))
                    return fail(ErrorCode::stack_underflow, "callback RETURN requires one value");
                const auto value = as_signed(top());
                --context.sp;
                context.return_callback(value);
            }
            stop_context(index);
            break;
        }
        case opcode::set_signal_mask: {
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "SET_SIGNAL_MASK requires a mask");
            context.signal_mask = top();
            --context.sp;
            ++context.pc;
            break;
        }
        case opcode::signal: {
            if (!need_stack(1))
                return fail(ErrorCode::stack_underflow, "SIGNAL requires a mask");
            const auto signal_mask = top();
            --context.sp;
            for (std::size_t target = 0; target < thread_count_; ++target) {
                if (contexts_[target].state != ContextState::stopped &&
                    (contexts_[target].signal_mask & signal_mask) != 0) {
                    leaves = leaves || target == index;
                    stop_context(target);
                }
            }
            ++context.pc;
            break;
        }
        default:
            // 3.1c's interpreter has no case for the word: the script ends
            // here, its context keeping its words, and the tick goes on.
            note_script_fault({ErrorCode::unsupported_opcode, index, pc, raw, 0, 0, 0, 0, 0});
            if (is_hardened)
                release_context(index);
            else
                end_script(index);
            return std::nullopt;
        }
        ++instructions;
        if (!is_hardened)
            continue;
        if (borrowed.lent)
            give_back(index, borrowed);
        if (leaves)
            return std::nullopt;
        if (context.pc <= pc && ++jumps_back == hardened::jumps_back_limit) {
            (void)stop_reaching_out(index, ErrorCode::instruction_limit);
            return std::nullopt;
        }
    }
    return std::nullopt;
}

TickResult Vm::tick(uint32_t elapsed, std::size_t instruction_budget) {
    TickResult result;
    if (instruction_budget == 0) {
        result.error = make_error(
            ErrorCode::instruction_limit, thread_count_, 0, 0, "instruction budget is zero"
        );
        return result;
    }
    // The thread pass visits the machine's threads in ascending order. A
    // hardened script may have written the active count, which 3.1c tests first.
    const bool any_thread = !program_->hardened || static_cast<uint32_t>(active_count_) != 0;
    for (std::size_t i = 0; any_thread && i < thread_count_; ++i) {
        if (contexts_[i].state == ContextState::stopped)
            continue;
        auto step = tick_context(i, elapsed, instruction_budget - result.instructions);
        result.instructions += step.instructions;
        if (!step.error)
            continue;
        // A PUSH or POP with an operand kind the machine lacks stops its
        // context, and the tick goes on with the other contexts and the
        // pieces' motion; the tick still reports it.
        if (step.error->code == ErrorCode::unsupported_opcode) {
            stop_context(i);
            if (!result.error)
                result.error = std::move(step.error);
            continue;
        }
        result.error = std::move(step.error);
        return result;
    }
    advance_motions(elapsed);
    return result;
}

TickResult Vm::tick_context(std::size_t index, uint32_t elapsed, std::size_t instruction_budget) {
    TickResult result;
    if (index >= thread_count_) {
        result.error = make_error(
            ErrorCode::invalid_state,
            index,
            0,
            0,
            thread_count_ == context_count ? "context index is outside the eight-context array"
                                           : "context index is outside the script thread array"
        );
        return result;
    }
    if (program_->hardened)
        return turn_checked(index, elapsed);
    auto& context = contexts_[index];
    if (context.state == ContextState::waiting_for_turn ||
        context.state == ContextState::waiting_for_move) {
        const auto& motion = motions_
            [static_cast<std::size_t>(context.wait_piece) * piece_axis_count + context.wait_axis];
        const bool complete = context.state == ContextState::waiting_for_turn
                                  ? motion.turn_speed == 0
                                  : motion.move_speed == 0;
        if (complete)
            context.state = ContextState::active;
    }
    if (context.state == ContextState::sleeping) {
        context.sleep_remaining = as_signed(as_unsigned(context.sleep_remaining) - elapsed);
        if (context.sleep_remaining <= 0)
            context.state = ContextState::active;
    }
    if (context.state != ContextState::active)
        return result;
    result.error = execute_context(index, result.instructions, instruction_budget);
    return result;
}

std::size_t Vm::active_count() const noexcept {
    return active_count_;
}

StateResult Vm::export_state(std::optional<uint32_t> script_identity_token) const {
    if (!piece_active_.empty() && host_ == nullptr) {
        return {
            std::nullopt,
            make_error(
                ErrorCode::missing_host,
                thread_count_,
                0,
                0,
                "exporting piece state requires a Host"
            )
        };
    }

    sim::script_state::State state;
    state.contexts.resize(thread_count_);
    state.script_identity_token = script_identity_token.value_or(identity_);
    state.active_context_count = static_cast<uint32_t>(active_count_);
    for (std::size_t index = 0; index < thread_count_; ++index) {
        const auto& source = contexts_[index];
        auto& destination = state.contexts[index];
        destination.execution_state = static_cast<uint32_t>(source.state);
        destination.program_counter = source.pc;
        destination.stack_pointer = source.sp;
        destination.sleep_remaining = source.sleep_remaining;
        destination.wait_piece = source.wait_piece;
        destination.wait_axis = source.wait_axis;
        destination.child_context = static_cast<uint32_t>(source.child);
        destination.signal_mask = source.signal_mask;
        // The record keeps the first 32 slots; a context saved while an
        // expression holds more loses the rest.
        for (std::size_t slot = 0; slot < destination.slots.size(); ++slot) {
            destination.slots[slot] = as_signed(source.slots[slot]);
        }
    }

    state.statics.resize(statics_.size());
    for (std::size_t index = 0; index < statics_.size(); ++index) {
        state.statics[index] = as_signed(statics_[index]);
    }

    state.pieces.resize(piece_active_.size());
    for (std::size_t piece = 0; piece < state.pieces.size(); ++piece) {
        auto& destination = state.pieces[piece];
        // The three piece flags are read before the per-axis transforms;
        // hosts see the calls in that order.
        destination.visible = host_->piece_visible(static_cast<uint32_t>(piece));
        destination.cached = host_->piece_cached(static_cast<uint32_t>(piece));
        destination.shaded = host_->piece_shaded(static_cast<uint32_t>(piece));
        for (std::size_t axis = 0; axis < piece_axis_count; ++axis) {
            const auto& source = motions_[piece * piece_axis_count + axis];
            auto& destination_axis = destination.axes[axis];
            destination_axis.move_target = source.move_target;
            destination_axis.move_speed_per_tick = source.move_speed;
            destination_axis.turn_target = source.turn_target;
            destination_axis.turn_speed_per_tick = source.turn_speed;
            destination_axis.spin_target_speed_per_tick = source.spin_target_speed;
            destination_axis.spin_acceleration_per_update = source.spin_acceleration;
            destination_axis.position =
                host_->piece_position(static_cast<uint32_t>(piece), static_cast<uint32_t>(axis));
            destination_axis.angle = as_unsigned(
                host_->piece_angle(static_cast<uint32_t>(piece), static_cast<uint32_t>(axis))
            );
        }
    }
    return {std::move(state), std::nullopt};
}

std::optional<Error> Vm::check_state(const sim::script_state::State& state) const {
    if (state.contexts.size() != thread_count_) {
        return make_error(
            ErrorCode::invalid_state,
            thread_count_,
            0,
            0,
            "saved thread count does not match the machine"
        );
    }
    if (state.statics.size() != statics_.size() || state.pieces.size() != program_->piece_count) {
        return make_error(
            ErrorCode::invalid_state,
            thread_count_,
            0,
            0,
            "saved static or piece count does not match the loaded program"
        );
    }

    // A hardened program checks each word where it uses it, and its scripts may
    // have written any of them.
    std::size_t counted_active = 0;
    for (std::size_t index = 0; index < state.contexts.size(); ++index) {
        const auto& context = state.contexts[index];
        const auto execution_state = static_cast<ContextState>(context.execution_state);
        const bool known_state = execution_state == ContextState::stopped ||
                                 execution_state == ContextState::active ||
                                 execution_state == ContextState::sleeping ||
                                 execution_state == ContextState::waiting_for_child ||
                                 execution_state == ContextState::waiting_for_turn ||
                                 execution_state == ContextState::waiting_for_move;
        if (!known_state && !program_->hardened) {
            return make_error(
                ErrorCode::invalid_state,
                index,
                context.program_counter,
                0,
                "saved context has an unknown execution-state word"
            );
        }
        // A stopped thread can retain an unused stack word. Preserve it for
        // saving. allocate_context resets the stack before the slot runs again.
        if (execution_state != ContextState::stopped && !program_->hardened &&
            (context.stack_pointer < -1 ||
             context.stack_pointer >= static_cast<int32_t>(stack_slots_))) {
            return make_error(
                ErrorCode::invalid_state,
                index,
                context.program_counter,
                0,
                "saved context stack pointer is past the context's stack"
            );
        }
        if ((execution_state == ContextState::waiting_for_turn ||
             execution_state == ContextState::waiting_for_move) &&
            !program_->hardened &&
            (context.wait_piece >= program_->piece_count ||
             context.wait_axis >= piece_axis_count)) {
            return make_error(
                ErrorCode::invalid_state,
                index,
                context.program_counter,
                0,
                "saved wait target is outside the loaded piece table"
            );
        }
        if (execution_state != ContextState::stopped) {
            ++counted_active;
        }
    }
    if (state.active_context_count != counted_active && !program_->hardened) {
        return make_error(
            ErrorCode::invalid_state,
            thread_count_,
            0,
            0,
            "saved active count does not match its context states"
        );
    }
    return std::nullopt;
}

std::optional<Error> Vm::import_state(const sim::script_state::State& state) {
    if (auto error = check_state(state))
        return error;
    if (program_->piece_count != 0 && host_ == nullptr) {
        return make_error(
            ErrorCode::missing_host, thread_count_, 0, 0, "restoring piece state requires a Host"
        );
    }

    for (std::size_t index = 0; index < thread_count_; ++index) {
        const auto& source = state.contexts[index];
        auto& destination = contexts_[index];
        destination.state = static_cast<ContextState>(source.execution_state);
        destination.pc = source.program_counter;
        destination.sp = source.stack_pointer;
        destination.sleep_remaining = source.sleep_remaining;
        destination.wait_piece = source.wait_piece;
        destination.wait_axis = source.wait_axis;
        destination.child = source.child_context;
        destination.signal_mask = source.signal_mask;
        destination.return_callback = {};
        destination.completion_written = false;
        // A stack saved deeper than the record's 32 slots is zero past them.
        for (std::size_t slot = 0; slot < destination.slots.size(); ++slot) {
            destination.slots[slot] =
                slot < source.slots.size() ? as_unsigned(source.slots[slot]) : 0U;
        }
    }
    active_count_ = state.active_context_count;
    for (std::size_t index = 0; index < statics_.size(); ++index) {
        statics_[index] = as_unsigned(state.statics[index]);
    }

    for (std::size_t piece = 0; piece < state.pieces.size(); ++piece) {
        const auto& source = state.pieces[piece];
        piece_active_[piece] = 1;
        // Flags are restored before motion arrays and transforms.
        host_->set_piece_visible(static_cast<uint32_t>(piece), source.visible);
        host_->set_piece_cached(static_cast<uint32_t>(piece), source.cached);
        host_->set_piece_shaded(static_cast<uint32_t>(piece), source.shaded);
        for (std::size_t axis = 0; axis < piece_axis_count; ++axis) {
            const auto& source_axis = source.axes[axis];
            auto& destination = motions_[piece * piece_axis_count + axis];
            destination.move_target = source_axis.move_target;
            destination.move_speed = source_axis.move_speed_per_tick;
            destination.turn_target = source_axis.turn_target;
            destination.turn_speed = source_axis.turn_speed_per_tick;
            destination.spin_target_speed = source_axis.spin_target_speed_per_tick;
            destination.spin_acceleration = source_axis.spin_acceleration_per_update;
            host_->set_piece_position(
                static_cast<uint32_t>(piece), static_cast<uint32_t>(axis), source_axis.position
            );
            host_->set_piece_angle(
                static_cast<uint32_t>(piece), static_cast<uint32_t>(axis), source_axis.angle
            );
        }
    }
    // Motion scheduling is on even when no restored motion is active.
    motions_active_ = true;
    // The rates came from the state, whatever they were before.
    count_turn_change();
    return std::nullopt;
}

ContextSnapshot Vm::context(std::size_t index) const {
    if (index >= thread_count_)
        return {};
    const auto& source = contexts_[index];
    ContextSnapshot result;
    result.state = source.state;
    result.pc = source.pc;
    result.stack_pointer = source.sp;
    result.sleep_remaining = source.sleep_remaining;
    result.signal_mask = source.signal_mask;
    result.child = source.child;
    result.wait_piece = source.wait_piece;
    result.wait_axis = source.wait_axis;
    for (std::size_t i = 0; i < result.slots.size(); ++i)
        result.slots[i] = as_signed(source.slots[i]);
    return result;
}

std::optional<int32_t> Vm::static_value(std::size_t index) const noexcept {
    if (index >= statics_.size())
        return std::nullopt;
    return as_signed(statics_[index]);
}

bool Vm::set_static(std::size_t index, int32_t value) noexcept {
    if (index >= statics_.size())
        return false;
    statics_[index] = as_unsigned(value);
    return true;
}

void Vm::note_script_fault(const ScriptFault& fault) {
    if (script_faults_noted_ == script_faults_.size())
        return;
    for (std::size_t index = 0; index < script_faults_noted_; ++index)
        if (script_faults_[index].pc == fault.pc)
            return;
    script_faults_[script_faults_noted_++] = fault;
}

void Vm::end_script(std::size_t index) {
    auto& context = contexts_[index];
    if (context.state == ContextState::stopped)
        return;
    context.state = ContextState::stopped;
    --active_count_;
}

void Vm::set_turn_speed(AxisMotion& motion, int32_t speed) noexcept {
    if (motion.turn_speed == speed)
        return;
    motion.turn_speed = speed;
    count_turn_change();
}

void Vm::count_turn_change() noexcept {
    // A VM whose revisions run out starts on another VM's worth.
    if (++turn_revision_ % turn_revisions_per_vm == 0)
        turn_revision_ =
            next_turn_revision.fetch_add(turn_revisions_per_vm, std::memory_order_relaxed);
}

int32_t Vm::turn_speed(uint32_t piece, uint32_t axis) const noexcept {
    if (axis >= piece_axis_count || static_cast<std::size_t>(piece) >= piece_active_.size())
        return 0;
    return motions_[static_cast<std::size_t>(piece) * piece_axis_count + axis].turn_speed;
}

std::array<int32_t, piece_axis_count> Vm::turn_speeds(uint32_t piece) const noexcept {
    std::array<int32_t, piece_axis_count> rates{};
    if (static_cast<std::size_t>(piece) >= piece_active_.size())
        return rates;
    const auto first = static_cast<std::size_t>(piece) * piece_axis_count;
    for (std::size_t axis = 0; axis < rates.size(); ++axis)
        rates[axis] = motions_[first + axis].turn_speed;
    return rates;
}

const OpcodeBinding* Vm::binding_for(uint32_t masked_op) const noexcept {
    for (const auto& binding : opcodes_) {
        if (binding.word == 0 || binding.effect == OpcodeEffect::none)
            continue;
        if ((binding.word & opcode_dispatch_mask) == masked_op)
            return &binding;
    }
    return nullptr;
}

std::optional<Error> Vm::execute_binding(std::size_t index, OpcodeEffect effect) {
    auto& context = contexts_[index];
    const uint32_t pc = context.pc;
    const uint32_t raw = program_->code[pc];
    auto fail = [&](ErrorCode code, const char* message) {
        return make_error(code, index, pc, raw, message);
    };
    auto need_words = [&](std::size_t count) { return count <= program_->code.size() - pc; };
    auto need_stack = [&](int32_t count) { return context.sp + 1 >= count; };
    auto has_push_room = [&] {
        return context.sp + 1 < static_cast<int32_t>(context.slots.size());
    };
    auto top = [&](int32_t depth = 0) -> uint32_t& {
        return context.slots[static_cast<std::size_t>(context.sp - depth)];
    };

    switch (effect) {
    case OpcodeEffect::set_shadow:
    case OpcodeEffect::clear_shadow: {
        if (hooks_.set_piece_flag == nullptr)
            return fail(ErrorCode::missing_host, "piece shadow opcode requires a hook");
        if (!need_words(2))
            return fail(ErrorCode::truncated_instruction, "piece shadow opcode lacks its piece");
        hooks_.set_piece_flag(
            hooks_.context, program_->code[pc + 1], effect == OpcodeEffect::set_shadow ? 1 : 0
        );
        context.pc += 2;
        return std::nullopt;
    }
    case OpcodeEffect::shift_left:
    case OpcodeEffect::shift_right:
    case OpcodeEffect::signed_remainder: {
        if (!need_stack(2))
            return fail(ErrorCode::stack_underflow, "shift or remainder requires two values");
        const auto lhs = top(1);
        const auto rhs = top();
        uint32_t result = 0;
        if (effect == OpcodeEffect::shift_left) {
            result = lhs << (rhs & 31U);
        } else if (effect == OpcodeEffect::shift_right) {
            result = as_unsigned(as_signed(lhs) >> static_cast<int>(rhs & 31U));
        } else {
            if (rhs == 0)
                return fail(ErrorCode::divide_by_zero, "signed remainder divisor is zero");
            if (as_signed(lhs) == std::numeric_limits<int32_t>::min() && as_signed(rhs) == -1) {
                return fail(ErrorCode::signed_divide_overflow, "signed remainder would overflow");
            }
            result = as_unsigned(as_signed(lhs) % as_signed(rhs));
        }
        top(1) = result;
        --context.sp;
        ++context.pc;
        return std::nullopt;
    }
    case OpcodeEffect::play_sound: {
        if (hooks_.play_sound == nullptr)
            return fail(ErrorCode::missing_host, "play-sound opcode requires a hook");
        if (!need_words(2))
            return fail(ErrorCode::truncated_instruction, "play-sound opcode lacks its string");
        if (!need_stack(1))
            return fail(ErrorCode::stack_underflow, "play-sound opcode requires a volume");
        const auto volume = as_signed(top());
        const auto sound = hooks_.play_sound(hooks_.context, program_->code[pc + 1], volume);
        top() = as_unsigned(sound);
        context.pc += 2;
        return std::nullopt;
    }
    case OpcodeEffect::mission_command: {
        if (hooks_.mission_command == nullptr)
            return fail(ErrorCode::missing_host, "mission-command opcode requires a hook");
        if (!need_words(3)) {
            return fail(
                ErrorCode::truncated_instruction, "mission-command opcode lacks its operands"
            );
        }
        const auto argc = program_->code[pc + 2];
        if (argc > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
            (argc != 0 && !need_stack(static_cast<int32_t>(argc)))) {
            return fail(ErrorCode::stack_underflow, "mission-command arguments are unavailable");
        }
        if (argc == 0 && !has_push_room())
            return fail(ErrorCode::stack_overflow, "mission-command result exceeds the stack");
        const uint32_t* args = nullptr;
        if (argc != 0) {
            const auto first =
                static_cast<std::size_t>(context.sp - static_cast<int32_t>(argc) + 1);
            args = context.slots.data() + first;
        }
        const auto result =
            hooks_.mission_command(hooks_.context, program_->code[pc + 1], args, argc);
        if (hooks_.mission_error && *hooks_.mission_error)
            return fail(ErrorCode::missing_host, *hooks_.mission_error);
        context.sp -= static_cast<int32_t>(argc);
        context.slots[static_cast<std::size_t>(++context.sp)] = as_unsigned(result);
        context.pc += 3;
        return std::nullopt;
    }
    case OpcodeEffect::piece_and_string: {
        if (hooks_.piece_and_string == nullptr)
            return fail(ErrorCode::missing_host, "piece-and-string opcode requires a hook");
        if (!need_words(3)) {
            return fail(
                ErrorCode::truncated_instruction, "piece-and-string opcode lacks its operands"
            );
        }
        hooks_.piece_and_string(hooks_.context, program_->code[pc + 1], program_->code[pc + 2]);
        context.pc += 3;
        return std::nullopt;
    }
    case OpcodeEffect::piece_query: {
        if (hooks_.piece_query == nullptr)
            return fail(ErrorCode::missing_host, "piece-query opcode requires a hook");
        if (!need_words(2))
            return fail(ErrorCode::truncated_instruction, "piece-query opcode lacks its piece");
        static_cast<void>(hooks_.piece_query(hooks_.context, program_->code[pc + 1]));
        context.pc += 2;
        return std::nullopt;
    }
    case OpcodeEffect::none:
        break;
    }
    note_script_fault({ErrorCode::unsupported_opcode, index, pc, raw, 0, 0, 0, 0, 0});
    end_script(index);
    return std::nullopt;
}

int32_t find_script(std::span<const char* const> script_names, const char* name) noexcept {
    if (name == nullptr)
        return -1;
    for (std::size_t index = 0; index < script_names.size(); ++index) {
        const char* entry = script_names[index];
        if (entry == nullptr)
            return -1;
        if (std::strcmp(name, entry) == 0)
            return static_cast<int32_t>(index);
    }
    return -1;
}

} // namespace oa::sim::script_vm
