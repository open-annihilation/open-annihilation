// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of the VM only a hardened program uses: the check each instruction
// passes before it runs, and the stack words outside a thread's own.
//
// A 3.1c script reaches its stack words by address, so an index below zero or
// past the 32 a thread's record holds lands on the thread's own header, on
// another thread's record or on the unit's other script fields, and scripts in
// use depend on it. A hardened program reaches the same words, laid out as
// 3.1c lays them out, and a thread that would go further stops.
#include "hardened.hpp"

#include <algorithm>

namespace oa::sim::script_vm {
namespace {
/// Words of a unit's script fields before the thread records.
constexpr uint32_t unit_header_words = 7;
/// Words of a thread record before its stack.
constexpr uint32_t record_header_words = 9;
constexpr uint32_t record_words = record_header_words + uint32_t{stack_capacity};
/// The word after the records holds the active thread count, the last one the model.
constexpr uint32_t count_word = unit_header_words + uint32_t{context_count} * record_words;
constexpr uint32_t model_word = count_word + 1;
constexpr uint32_t unit_words = model_word + 1;
/// Word indices wrap as 32-bit byte addresses do.
constexpr uint32_t word_index_mask = 0x3fffffffU;

/// The words of a unit's script fields that are not addresses.
constexpr uint32_t time_scale_word = 1;
constexpr uint32_t animating_word = 6;
/// What a script reads from a word that holds an address: only that it is not zero
/// is the same on every machine.
constexpr uint32_t address_value = 1;

/// The words of a thread record's header, in order.
enum HeaderWord : uint32_t {
    status_word,
    pc_word,
    stack_pointer_word,
    sleep_word,
    piece_word,
    axis_word,
    child_word,
    signal_mask_word,
    completion_word,
};

/// The motion words of a piece: a flag, then three axes of each of these.
constexpr uint32_t motion_words = 19;
constexpr uint32_t move_speed_words = 4;
constexpr uint32_t turn_speed_words = 10;

/// The bits of a status word that tell a thread that runs or waits from a free
/// one, and what it waits on.
constexpr uint32_t status_class_mask = 0xff000000U;
constexpr uint32_t wait_kind_mask = 0x00f00000U;
constexpr uint32_t waiting_class = 0x02000000U;

/// Returns the wait bits of a waiting state.
///
/// @param state the state
/// @return its bits under wait_kind_mask
constexpr uint32_t wait_kind(ContextState state) noexcept {
    return static_cast<uint32_t>(state) & wait_kind_mask;
}
} // namespace

uint32_t Vm::unit_word_of(std::size_t index, uint32_t word) noexcept {
    return (unit_header_words + static_cast<uint32_t>(index) * record_words + record_header_words +
            word) &
           word_index_mask;
}

bool Vm::may_read_word(std::size_t index, uint32_t word) const noexcept {
    if (word < stack_slots_)
        return true;
    if (stack_slots_ > stack_capacity && as_signed(word) >= 0)
        return false;
    return unit_word_of(index, word) < unit_words;
}

bool Vm::may_write_word(std::size_t index, uint32_t word) const noexcept {
    if (word < stack_slots_)
        return true;
    if (!may_read_word(index, word))
        return false;
    const auto at = unit_word_of(index, word);
    const auto own = unit_word_of(index, 0) - record_header_words;
    return at >= unit_header_words && at != model_word && at != own + pc_word &&
           at != own + stack_pointer_word;
}

uint32_t Vm::read_word(std::size_t index, uint32_t word) const noexcept {
    if (word < stack_slots_)
        return contexts_[index].slots[word];
    const auto at = unit_word_of(index, word);
    if (at == time_scale_word)
        return as_unsigned(time_scale_);
    if (at == animating_word)
        return motions_active_ ? 1U : 0U;
    if (at == count_word)
        return static_cast<uint32_t>(active_count_);
    if (at == model_word)
        return host_ != nullptr && host_->model_piece_count() != 0 ? address_value : 0U;
    if (at < unit_header_words || at >= unit_words)
        return address_value;
    const auto& context = contexts_[(at - unit_header_words) / record_words];
    const auto field = (at - unit_header_words) % record_words;
    switch (field) {
    case status_word:
        return static_cast<uint32_t>(context.state);
    case pc_word:
        return context.pc;
    case stack_pointer_word:
        return as_unsigned(context.sp);
    case sleep_word:
        return as_unsigned(context.sleep_remaining);
    case piece_word:
        return context.wait_piece;
    case axis_word:
        return context.wait_axis;
    case child_word:
        return static_cast<uint32_t>(context.child);
    case signal_mask_word:
        return context.signal_mask;
    case completion_word:
        return completion_of(context);
    default:
        return context.slots[field - record_header_words];
    }
}

void Vm::write_word(std::size_t index, uint32_t word, uint32_t value) noexcept {
    if (word < stack_slots_) {
        contexts_[index].slots[word] = value;
        return;
    }
    const auto at = unit_word_of(index, word);
    if (at == count_word) {
        active_count_ = value;
        return;
    }
    if (at < unit_header_words || at >= count_word)
        return;
    auto& context = contexts_[(at - unit_header_words) / record_words];
    const auto field = (at - unit_header_words) % record_words;
    switch (field) {
    case status_word:
        context.state = static_cast<ContextState>(value);
        break;
    case pc_word:
        context.pc = value;
        break;
    case stack_pointer_word:
        context.sp = as_signed(value);
        break;
    case sleep_word:
        context.sleep_remaining = as_signed(value);
        break;
    case piece_word:
        context.wait_piece = value;
        break;
    case axis_word:
        context.wait_axis = value;
        break;
    case child_word:
        context.child = value;
        break;
    case signal_mask_word:
        context.signal_mask = value;
        break;
    case completion_word:
        context.completion_written = true;
        context.written_completion = value;
        break;
    default:
        context.slots[field - record_header_words] = value;
        break;
    }
}

uint32_t Vm::completion_of(const StoredContext& context) noexcept {
    if (context.completion_written)
        return context.written_completion;
    return context.return_callback ? address_value : 0U;
}

void Vm::release_context(std::size_t index) noexcept {
    contexts_[index].state = ContextState::stopped;
    --active_count_;
}

Vm::CheckedStep Vm::stop_reaching_out(std::size_t index, ErrorCode code) {
    const auto pc = contexts_[index].pc;
    const auto op = pc < program_->code.size() ? program_->code[pc] & hardened::dispatch_mask : 0U;
    note_script_fault({code, index, pc, op, 0, 0, 0, 0, 0});
    end_script(index);
    return CheckedStep::left;
}

std::size_t Vm::launch_slot(uint32_t script_index) const noexcept {
    if (script_index < program_->entry_points.size())
        for (std::size_t slot = 0; slot < thread_count_; ++slot)
            if (contexts_[slot].state == ContextState::stopped)
                return slot;
    return no_child_context;
}

Vm::CheckedStep Vm::launch_checked(std::size_t index, bool waits) {
    auto& context = contexts_[index];
    const auto script = program_->code[context.pc + 1];
    const auto arguments = program_->code[context.pc + 2];
    const auto child = launch_slot(script);
    // A thread that was freed while it ran would become its own child.
    if (child == index)
        return stop_reaching_out(index, ErrorCode::outside_unit);
    if (child != no_child_context) {
        const auto first = as_unsigned(context.sp) - arguments + 1U;
        for (uint32_t argument = 0; argument < arguments; ++argument)
            if (!may_read_word(index, first + argument))
                return stop_reaching_out(index, ErrorCode::outside_unit);
        (void)allocate_context(script);
        // One word at a time, the last first: a launcher whose stack has run into the
        // child's record reads what the launch has already written there.
        for (uint32_t argument = arguments; argument > 0; --argument) {
            contexts_[child].slots[argument - 1] = read_word(index, as_unsigned(context.sp));
            context.sp = as_signed(as_unsigned(context.sp) - 1U);
        }
        contexts_[child].signal_mask = context.signal_mask;
    }
    context.pc += 3;
    if (!waits)
        return CheckedStep::carried_out;
    context.child = child;
    context.state = ContextState::waiting_for_child;
    return CheckedStep::left;
}

Vm::CheckedStep Vm::return_checked(std::size_t index) {
    auto& context = contexts_[index];
    if (completion_of(context) != 0) {
        const auto top = as_unsigned(context.sp);
        if (context.completion_written || !may_read_word(index, top))
            return stop_reaching_out(index, ErrorCode::outside_unit);
        const auto value = as_signed(read_word(index, top));
        context.sp = as_signed(top - 1U);
        context.return_callback(value);
    }
    release_context(index);
    wake_callers(index);
    return CheckedStep::left;
}

Vm::CheckedStep Vm::check_instruction(std::size_t index, BorrowedWords& borrowed) {
    auto& context = contexts_[index];
    const auto& program = *program_;
    const auto pc = context.pc;
    // The code's end and a word that is no instruction are the machine's own to end at.
    if (pc >= program.code.size())
        return CheckedStep::runs;
    const auto own_words = [&](uint32_t first, uint32_t count) {
        return first < stack_slots_ && count <= stack_slots_ - first;
    };
    if (program.sound_words)
        if (const uint32_t sound = program.sound_words[pc]; sound != 0) {
            const auto pops = sound & Program::sound_pops_mask;
            const auto pushes = (sound >> Program::sound_push_shift) & 1U;
            if (own_words(as_unsigned(context.sp) - pops + 1U, std::max(pops, pushes)))
                return CheckedStep::runs;
        }
    const auto word = program.code[pc];
    const auto shape = hardened::shape_of(word);
    if (!shape.known)
        return CheckedStep::runs;
    if (!hardened::operands_inside(program, pc, shape, false))
        return stop_reaching_out(index, ErrorCode::outside_unit);
    const bool waits = shape.op == opcode::sleep || shape.op == opcode::wait_turn ||
                       shape.op == opcode::wait_move || shape.op == opcode::call_script;
    if (waits && stack_slots_ > stack_capacity) {
        auto held = int64_t{context.sp} + 1 - shape.pops;
        if (shape.op == opcode::call_script &&
            launch_slot(program.code[pc + 1]) != no_child_context)
            held -= program.code[pc + 2];
        if (held > static_cast<int64_t>(stack_capacity))
            return stop_reaching_out(index, ErrorCode::outside_unit);
    }
    if (shape.op == opcode::return_)
        return return_checked(index);
    if (shape.op == opcode::start_script || shape.op == opcode::call_script)
        return launch_checked(index, shape.op == opcode::call_script);
    if (hardened::moves_no_words(shape, word)) {
        const auto top = as_unsigned(context.sp);
        if (shape.op == opcode::stack_alloc)
            context.sp = as_signed(top + 1U);
        else if (shape.op == opcode::pop_stack)
            context.sp = as_signed(top - 1U);
        context.pc += shape.words;
        return CheckedStep::carried_out;
    }
    const auto first = as_unsigned(context.sp) - shape.pops + 1U;
    for (uint32_t taken = 0; taken < shape.pops; ++taken)
        if (!may_read_word(index, first + taken))
            return stop_reaching_out(index, ErrorCode::outside_unit);
    const auto kind = word & hardened::operand_kind_mask;
    if (kind == hardened::local_kind &&
        (shape.op == hardened::push_family || shape.op == hardened::pop_family)) {
        const auto local = program.code[pc + 1];
        const bool pushes = shape.op == hardened::push_family;
        const auto from = pushes ? local : first;
        const auto to = pushes ? first : local;
        if (!may_read_word(index, from) || !may_write_word(index, to))
            return stop_reaching_out(index, ErrorCode::outside_unit);
        const auto value = read_word(index, from);
        context.sp = as_signed(first - 1U + shape.pushes);
        write_word(index, to, value);
        context.pc += shape.words;
        return CheckedStep::carried_out;
    }
    if (shape.pushes != 0 && !may_write_word(index, first))
        return stop_reaching_out(index, ErrorCode::outside_unit);
    if (own_words(first, std::max(shape.pops, shape.pushes)) || shape.pops + shape.pushes == 0)
        return CheckedStep::runs;
    borrowed.first = first;
    for (uint32_t taken = 0; taken < shape.pops; ++taken)
        borrowed.words[taken] = read_word(index, first + taken);
    borrowed.own = context.slots;
    borrowed.lent = true;
    context.slots = borrowed.words;
    context.sp = static_cast<int32_t>(shape.pops) - 1;
    return CheckedStep::runs;
}

void Vm::give_back(std::size_t index, BorrowedWords& borrowed) {
    auto& context = contexts_[index];
    context.slots = borrowed.own;
    borrowed.lent = false;
    const auto left = as_unsigned(context.sp) + 1U;
    context.sp = as_signed(borrowed.first - 1U + left);
    // No instruction leaves more than one word.
    if (left == 1U)
        write_word(index, borrowed.first, borrowed.words[0]);
}

std::optional<uint32_t> Vm::awaited_word(const StoredContext& context) const noexcept {
    const bool turns = (static_cast<uint32_t>(context.state) & wait_kind_mask) ==
                       wait_kind(ContextState::waiting_for_turn);
    const auto at = (context.wait_piece * motion_words + context.wait_axis +
                     (turns ? turn_speed_words : move_speed_words)) &
                    word_index_mask;
    const auto piece = at / motion_words;
    if (piece >= program_->piece_count)
        return std::nullopt;
    const auto field = at % motion_words;
    if (field == 0)
        return piece_active_[piece];
    const auto& motion =
        motions_[std::size_t{piece} * piece_axis_count + (field - 1) % piece_axis_count];
    const std::array<uint32_t, 6> words{
        as_unsigned(motion.move_target),
        as_unsigned(motion.move_speed),
        motion.turn_target,
        as_unsigned(motion.turn_speed),
        as_unsigned(motion.spin_target_speed),
        as_unsigned(motion.spin_acceleration),
    };
    return words[(field - 1) / piece_axis_count];
}

TickResult Vm::turn_checked(std::size_t index, uint32_t elapsed) {
    TickResult result;
    auto& context = contexts_[index];
    const auto status = static_cast<uint32_t>(context.state);
    if ((status & status_class_mask) == waiting_class) {
        switch (status & wait_kind_mask) {
        case wait_kind(ContextState::waiting_for_turn):
        case wait_kind(ContextState::waiting_for_move): {
            const auto speed = awaited_word(context);
            if (!speed) {
                (void)stop_reaching_out(index, ErrorCode::outside_unit);
                return result;
            }
            if (*speed == 0)
                context.state = ContextState::active;
            break;
        }
        case wait_kind(ContextState::sleeping):
            context.sleep_remaining = as_signed(as_unsigned(context.sleep_remaining) - elapsed);
            if (context.sleep_remaining <= 0)
                context.state = ContextState::active;
            break;
        default:
            break;
        }
    }
    if ((static_cast<uint32_t>(context.state) & status_class_mask) ==
        static_cast<uint32_t>(ContextState::active))
        result.error = execute_context(index, result.instructions, 0);
    return result;
}

} // namespace oa::sim::script_vm
