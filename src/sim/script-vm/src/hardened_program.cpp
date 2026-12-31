// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The walk of a hardened program's code: which of its instructions are sound,
// and how many stack words its threads hold.
#include "hardened.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace oa::sim::script_vm::hardened {
namespace {

/// Most words the engine starts a script with.
constexpr uint32_t engine_entry_words = 4;

/// What the walk of the code knows of one word.
enum class Mark : uint8_t {
    unreached,
    instruction,
    operand,
};

/// The instructions that can follow one.
struct Successors {
    std::array<uint32_t, 2> at{};
    std::size_t count = 0;
};

/// The instructions a walk has still to visit, each held once.
class WaitingWords {
  public:

    /// Makes an empty list.
    ///
    /// @param words the program's words, the one past them included
    explicit WaitingWords(std::size_t words)
        : words_(std::make_unique<uint32_t[]>(words)), listed_(std::make_unique<bool[]>(words)) {}

    /// Lists an instruction, unless it is listed.
    ///
    /// @param pc the instruction
    void add(uint32_t pc) noexcept {
        if (listed_[pc])
            return;
        listed_[pc] = true;
        words_[count_++] = pc;
    }

    /// Takes the instruction listed last off the list, which must hold one.
    ///
    /// @return the instruction
    uint32_t take() noexcept {
        const auto pc = words_[--count_];
        listed_[pc] = false;
        return pc;
    }

    /// Tells whether nothing is listed.
    [[nodiscard]] bool empty() const noexcept { return count_ == 0; }

  private:

    std::unique_ptr<uint32_t[]> words_{};
    std::unique_ptr<bool[]> listed_{};
    std::size_t count_ = 0;
};

/// Returns the words an instruction takes from the stack, a launch's
/// arguments included.
///
/// @param program the program
/// @param pc the instruction, whole inside the code
/// @param shape its shape
/// @return stack words
uint32_t words_taken(const Program& program, uint32_t pc, const Shape& shape) noexcept {
    const bool launch = shape.op == opcode::start_script || shape.op == opcode::call_script;
    return launch ? program.code[pc + 2] : shape.pops;
}

/// Returns the instructions that can follow one.
///
/// @param program the program
/// @param pc the instruction, whole inside the code
/// @param shape its shape
/// @return none for a RETURN and a word that is no instruction
Successors successors(const Program& program, uint32_t pc, const Shape& shape) noexcept {
    Successors next;
    if (!shape.known || shape.op == opcode::return_)
        return next;
    if (shape.op == opcode::jump || shape.op == opcode::jump_if_false)
        next.at[next.count++] = program.code[pc + 1];
    if (shape.op != opcode::jump)
        next.at[next.count++] = pc + shape.words;
    return next;
}

/// Marks every word the entry points reach.
///
/// @param program the program
/// @return a mark for each code word and one for the word past them, or
///     null when an instruction reached is not sound, a branch goes into an
///     operand, or the code is left other than onto a zero word
std::unique_ptr<Mark[]> reached_words(const Program& program) {
    const auto code_words = static_cast<uint32_t>(program.code.size());
    auto marks = std::make_unique<Mark[]>(program.code.size() + 1);
    WaitingWords waiting(program.code.size() + 1);
    for (const auto entry : program.entry_points)
        waiting.add(entry);
    while (!waiting.empty()) {
        const auto pc = waiting.take();
        if (marks[pc] == Mark::instruction)
            continue;
        if (marks[pc] == Mark::operand)
            return nullptr;
        marks[pc] = Mark::instruction;
        if (pc == code_words)
            continue;
        const auto shape = shape_of(program.code[pc]);
        if (!operands_inside(program, pc, shape, true))
            return nullptr;
        for (uint32_t word = 1; word < shape.words; ++word) {
            if (marks[pc + word] == Mark::instruction)
                return nullptr;
            marks[pc + word] = Mark::operand;
        }
        const auto next = successors(program, pc, shape);
        for (std::size_t index = 0; index < next.count; ++index) {
            const auto target = next.at[index];
            if (target > code_words || (target == code_words && !program.zero_after_code))
                return nullptr;
            waiting.add(target);
        }
    }
    return marks;
}

/// Finds the most words a thread holds anywhere in a sound program.
///
/// The words held on entering an instruction only grow as paths are followed,
/// so the walk ends.
///
/// @param program the program
/// @param marks its reached words (reached_words)
/// @return the most words held; the record's 32 when a path holds more than
///     deep_stack_limit, or a wait would hold more than the record's
std::size_t stack_words(const Program& program, const Mark* marks) {
    constexpr int32_t never = -1;
    const auto words_in_all = program.code.size() + 1;
    const auto held = std::make_unique<int32_t[]>(words_in_all);
    std::fill_n(held.get(), words_in_all, never);
    WaitingWords waiting(words_in_all);
    const auto widen = [&](uint32_t pc, uint32_t words) {
        if (static_cast<int32_t>(words) <= held[pc])
            return;
        held[pc] = static_cast<int32_t>(words);
        waiting.add(pc);
    };
    for (const auto entry : program.entry_points)
        widen(entry, engine_entry_words);
    while (!waiting.empty()) {
        const auto pc = waiting.take();
        if (pc == program.code.size())
            continue;
        const auto shape = shape_of(program.code[pc]);
        const auto next = successors(program, pc, shape);
        const auto taken = words_taken(program, pc, shape);
        const auto words = static_cast<uint32_t>(held[pc]);
        if (next.count == 0 || words < taken)
            continue;
        const auto left = words - taken + shape.pushes;
        if (left > deep_stack_limit)
            return stack_capacity;
        for (std::size_t index = 0; index < next.count; ++index)
            widen(next.at[index], left);
    }
    std::size_t deepest = stack_capacity;
    for (uint32_t pc = 0; pc < program.code.size(); ++pc) {
        if (marks[pc] != Mark::instruction || held[pc] == never)
            continue;
        const auto shape = shape_of(program.code[pc]);
        const auto words = static_cast<std::size_t>(held[pc]);
        const auto taken = std::size_t{words_taken(program, pc, shape)};
        deepest = std::max({deepest, words, words - std::min(words, taken) + shape.pushes});
        const bool waits = shape.op == opcode::wait_turn || shape.op == opcode::wait_move ||
                           shape.op == opcode::call_script;
        const auto kept = waits                       ? words
                          : shape.op == opcode::sleep ? words - std::min<std::size_t>(words, 1)
                                                      : std::size_t{0};
        if (kept > stack_capacity)
            return stack_capacity;
    }
    return deepest;
}
} // namespace

Shape shape_of(uint32_t word) noexcept {
    const auto op = word & dispatch_mask;
    switch (op) {
    case opcode::move:
    case opcode::turn:
    case opcode::spin:
        return {.op = op, .words = 3, .pops = 2, .piece = true, .axis = true};
    case opcode::stop_spin:
    case opcode::move_now:
    case opcode::turn_now:
        return {.op = op, .words = 3, .pops = 1, .piece = true, .axis = true};
    case opcode::wait_turn:
    case opcode::wait_move:
        return {.op = op, .words = 3, .piece = true, .axis = true};
    case opcode::show:
    case opcode::hide:
    case opcode::cache:
    case opcode::dont_cache:
    case opcode::shade:
    case opcode::dont_shade:
    case opcode::dont_shadow:
        return {.op = op, .words = 2, .piece = true};
    case opcode::ignored_piece_op:
        return {.op = op, .words = 2, .pops = 2, .piece = true};
    case opcode::emit_sfx:
    case opcode::explode:
        return {.op = op, .words = 2, .pops = 1, .piece = true};
    case opcode::sleep:
    case opcode::pop_stack:
    case opcode::signal:
    case opcode::set_signal_mask:
    case opcode::drop_unit:
        return {.op = op, .pops = 1};
    case push_family:
        return {.op = op, .words = 2, .pushes = 1};
    case pop_family:
        return {.op = op, .words = 2, .pops = 1};
    case opcode::stack_alloc:
    case opcode::carrier_unit_id:
        return {.op = op, .pushes = 1};
    case opcode::add:
    case opcode::subtract:
    case opcode::multiply:
    case opcode::divide:
    case opcode::bit_and:
    case opcode::bit_or:
    case opcode::bit_xor:
    case opcode::random:
    case opcode::less:
    case opcode::less_equal:
    case opcode::greater:
    case opcode::greater_equal:
    case opcode::equal:
    case opcode::not_equal:
    case opcode::logical_and:
    case opcode::logical_or:
    case opcode::logical_xor:
        return {.op = op, .pops = 2, .pushes = 1};
    case opcode::bit_not:
    case opcode::logical_not:
    case opcode::get_unit_value:
    case opcode::is_carrying_unit:
        return {.op = op, .pops = 1, .pushes = 1};
    case opcode::get:
        return {.op = op, .pops = 5, .pushes = 1};
    case opcode::set_unit_value:
        return {.op = op, .pops = 2};
    case opcode::attach_unit:
        return {.op = op, .pops = 3};
    case opcode::start_script:
    case opcode::call_script:
    case opcode::discard_call:
        return {.op = op, .words = 3};
    case opcode::jump:
        return {.op = op, .words = 2};
    case opcode::jump_if_false:
        return {.op = op, .words = 2, .pops = 1};
    case opcode::return_:
        return {.op = op};
    default:
        return {.op = op, .known = false};
    }
}

bool operands_inside(const Program& program, uint32_t pc, const Shape& shape, bool exact) noexcept {
    if (shape.words > program.code.size() - pc)
        return false;
    if (shape.words == 1)
        return true;
    const auto first = program.code[pc + 1];
    if (shape.axis && (first >= program.piece_count || program.code[pc + 2] >= piece_axis_count))
        return false;
    switch (shape.op) {
    case push_family:
    case pop_family: {
        const auto kind = program.code[pc] & operand_kind_mask;
        if (kind == static_kind)
            return first < program.static_count;
        if (kind == local_kind)
            return !exact || first < stack_capacity;
        return shape.op == push_family ? kind == constant_kind : !exact;
    }
    case opcode::start_script:
    case opcode::call_script:
        return program.code[pc + 2] <= stack_capacity &&
               (!exact || first < program.entry_points.size());
    case opcode::discard_call:
        return false;
    default:
        return true;
    }
}

void prepare(Program& program) {
    program.stack_slots = stack_capacity;
    program.sound_words = nullptr;
    const auto marks = reached_words(program);
    if (!marks)
        return;
    program.stack_slots = stack_words(program, marks.get());
    auto sound = std::make_unique<uint8_t[]>(program.code.size());
    for (uint32_t pc = 0; pc < program.code.size(); ++pc) {
        const auto word = program.code[pc];
        const auto shape = shape_of(word);
        const bool checked = shape.piece || shape.op == opcode::return_ ||
                             shape.op == opcode::start_script || shape.op == opcode::call_script ||
                             shape.op == opcode::sleep || moves_no_words(shape, word);
        if (marks[pc] == Mark::instruction && shape.known && !checked)
            sound[pc] = static_cast<uint8_t>(
                Program::sound_bit | shape.pushes << Program::sound_push_shift | shape.pops
            );
    }
    program.sound_words = std::move(sound);
}

} // namespace oa::sim::script_vm::hardened
