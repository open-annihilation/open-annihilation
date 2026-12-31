// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a hardened program's instructions take and give, and the checks made of
// one before it runs.
#pragma once

#include "oa/sim/script_vm.hpp"

#include <cstdint>
#include <limits>

namespace oa::sim::script_vm::hardened {

/// The bits of a code word that name its instruction.
inline constexpr uint32_t dispatch_mask = 0x100ff000U;
/// The PUSH and POP families, whose low bits name the operand's kind.
inline constexpr uint32_t push_family = opcode::push_constant & dispatch_mask;
inline constexpr uint32_t pop_family = opcode::pop_local & dispatch_mask;
/// The bits of a PUSH or POP that name the operand's kind, and the kinds.
inline constexpr uint32_t operand_kind_mask = 7;
inline constexpr uint32_t constant_kind = 1;
inline constexpr uint32_t local_kind = 2;
inline constexpr uint32_t static_kind = 4;
/// The quotient of a division by zero.
inline constexpr int32_t zero_divisor_quotient = 1000;
/// Most times one run of a thread may jump back.
inline constexpr uint32_t jumps_back_limit = 10'000'000;
/// Most stack words a thread of a deep program is given.
inline constexpr std::size_t deep_stack_limit = 128;

/// The words an instruction takes in the code and on the stack, and the
/// operands it names.
struct Shape {
    uint32_t op{};     ///< the instruction, as dispatched
    uint32_t words{1}; ///< code words
    uint32_t pops{};   ///< stack words taken; a launch's arguments are its own
    uint32_t pushes{}; ///< stack words given
    bool piece{};      ///< its first operand is a piece
    bool axis{};       ///< its second operand is an axis
    bool known{true};  ///< false for a word that is no instruction, which ends its thread
};

/// Returns the shape of the instruction a code word names.
///
/// @param word the code word
/// @return its shape; one word and not known for a word that is no instruction
Shape shape_of(uint32_t word) noexcept;

/// Tells whether an instruction only moves the stack pointer or the program
/// counter: a stack allocation, a drop of the top word, and a POP that names no
/// kind of operand, which is passed over.
///
/// @param shape the instruction's shape
/// @param word its code word
/// @return true when it reads and writes no stack word
constexpr bool moves_no_words(const Shape& shape, uint32_t word) noexcept {
    const auto kind = word & operand_kind_mask;
    return shape.op == opcode::stack_alloc || shape.op == opcode::pop_stack ||
           (shape.op == pop_family && kind != local_kind && kind != static_kind);
}

/// Tells whether an instruction and its operands lie inside the program.
///
/// @param program the program
/// @param pc the instruction, inside the code
/// @param shape its shape
/// @param exact also refuses a local past the 32 the record holds, a POP that
///     names no kind of operand and a launch of a script past the entry points,
///     each of which has a behaviour of its own when it runs
/// @return true when they do
bool operands_inside(const Program& program, uint32_t pc, const Shape& shape, bool exact) noexcept;

/// Divides as a hardened script does.
///
/// @param value the dividend
/// @param divisor the divisor
/// @return the quotient toward zero; 1000 for a divisor of zero, and the
///     dividend for the least value divided by -1
constexpr int32_t divide(int32_t value, int32_t divisor) noexcept {
    if (divisor == 0)
        return zero_divisor_quotient;
    if (divisor == -1 && value == std::numeric_limits<int32_t>::min())
        return value;
    return value / divisor;
}

/// Prepares a hardened program: finds the stack words each of its threads is
/// given and the instructions that need no check beyond their stack words.
///
/// A thread has the 32 words of its record. A program whose every path is
/// sound, stays within 128 words and waits holding no more than 32 has the
/// most words a path holds instead; the words past 32 belong to the thread.
///
/// @param[in,out] program the program; stack_slots and sound_words are written
void prepare(Program& program);

} // namespace oa::sim::script_vm::hardened
