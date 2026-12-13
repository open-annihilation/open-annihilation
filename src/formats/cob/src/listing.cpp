// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/cob.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace oa::formats::cob {
namespace {

// The machine dispatches on these bits of an instruction word. Push and pop
// also keep the low three bits, which select the variable.
constexpr uint32_t dispatch_mask = 0x100ff000U;
constexpr uint32_t push_family = 0x10021000U;
constexpr uint32_t pop_family = 0x10023000U;
constexpr uint32_t flag_mask = 0x7U;

constexpr uint32_t jump_word = 0x10064000U;
constexpr uint32_t jump_if_false_word = 0x10066000U;

struct Opcode {
    uint32_t word = 0;
    const char* name = nullptr;
    uint8_t operands = 0;
};

// Every instruction the machine runs, with the number of inline words after
// the opcode word. The two piece instructions at the end of the table are
// unused by the shipped scripts. 0x10021000, whose low three bits are clear,
// pushes a stack value the instruction does not supply. The same low bits
// select a constant, a local or a static on the other pushes. 0x10039000
// shifts its first stack value left by the low five bits of the second,
// 0x1003a000 is that shift to the right keeping the sign, and 0x1003b000 is
// the signed remainder.
constexpr Opcode opcodes[] = {
    {0x10001000U, "MOVE", 2},
    {0x10002000U, "TURN", 2},
    {0x10003000U, "SPIN", 2},
    {0x10004000U, "STOP_SPIN", 2},
    {0x10005000U, "SHOW", 1},
    {0x10006000U, "HIDE", 1},
    {0x10007000U, "CACHE", 1},
    {0x10008000U, "DONT_CACHE", 1},
    {0x10009000U, "PIECE_OP_09", 1},
    {0x1000A000U, "DONT_SHADOW", 1},
    {0x1000B000U, "MOVE_NOW", 2},
    {0x1000C000U, "TURN_NOW", 2},
    {0x1000D000U, "SHADE", 1},
    {0x1000E000U, "DONT_SHADE", 1},
    {0x1000F000U, "EMIT_SFX", 1},
    {0x10011000U, "WAIT_FOR_TURN", 2},
    {0x10012000U, "WAIT_FOR_MOVE", 2},
    {0x10013000U, "SLEEP", 0},
    {0x10021000U, "PUSH_UNSET", 1},
    {0x10021001U, "PUSH_CONST", 1},
    {0x10021002U, "PUSH_LOCAL", 1},
    {0x10021004U, "PUSH_STATIC", 1},
    {0x10022000U, "STACK_ALLOC", 0},
    {0x10023002U, "POP_LOCAL", 1},
    {0x10023004U, "POP_STATIC", 1},
    {0x10024000U, "POP_STACK", 0},
    {0x10031000U, "ADD", 0},
    {0x10032000U, "SUB", 0},
    {0x10033000U, "MUL", 0},
    {0x10034000U, "DIV", 0},
    {0x10035000U, "BITWISE_AND", 0},
    {0x10036000U, "BITWISE_OR", 0},
    {0x10037000U, "XOR", 0},
    {0x10038000U, "NOT", 0},
    {0x10039000U, "SHIFT_LEFT", 0},
    {0x1003A000U, "ARITHMETIC_SHIFT_RIGHT", 0},
    {0x1003B000U, "SIGNED_REMAINDER", 0},
    {0x10041000U, "RAND", 0},
    {0x10042000U, "GET_UNIT_VALUE", 0},
    {0x10043000U, "GET", 0},
    {0x10044000U, "IS_CARRYING_UNIT", 0},
    {0x10045000U, "CARRIER_UNIT_ID", 0},
    {0x10051000U, "LESS_THAN", 0},
    {0x10052000U, "LESS_OR_EQUAL", 0},
    {0x10053000U, "GREATER_THAN", 0},
    {0x10054000U, "GREATER_EQUAL", 0},
    {0x10055000U, "EQUAL", 0},
    {0x10056000U, "NOT_EQUAL", 0},
    {0x10057000U, "LOGICAL_AND", 0},
    {0x10058000U, "LOGICAL_OR", 0},
    {0x10059000U, "XOR_ALT", 0},
    {0x1005A000U, "LOGICAL_NOT", 0},
    {0x10061000U, "START_SCRIPT", 2},
    {0x10062000U, "CALL_SCRIPT", 2},
    {0x10063000U, "DISCARD_CALL", 2},
    {0x10064000U, "JUMP", 1},
    {0x10065000U, "RETURN", 0},
    {0x10066000U, "JUMP_IF_FALSE", 1},
    {0x10067000U, "SIGNAL", 0},
    {0x10068000U, "SET_SIGNAL_MASK", 0},
    {0x10071000U, "EXPLODE", 1},
    {0x10072000U, "PLAY_SOUND", 1},
    {0x10073000U, "MISSION_COMMAND", 2},
    {0x10074000U, "PIECE_STRING", 2},
    {0x10075000U, "PIECE_QUERY", 1},
    {0x10082000U, "SET_VALUE", 0},
    {0x10083000U, "ATTACH_UNIT", 0},
    {0x10084000U, "DROP_UNIT", 0},
};

/// The word the machine dispatches on.
uint32_t dispatch_word(uint32_t raw) noexcept {
    const uint32_t family = raw & dispatch_mask;
    if (family == push_family || family == pop_family)
        return family | (raw & flag_mask);
    return family;
}

const Opcode* find_opcode(uint32_t word) noexcept {
    for (const Opcode& opcode : opcodes)
        if (opcode.word == word)
            return &opcode;
    return nullptr;
}

/// Inline words after a raw instruction word.
int operand_count(uint32_t raw) noexcept {
    const uint32_t family = raw & dispatch_mask;
    if (family == push_family || family == pop_family)
        return 1;
    if (const Opcode* opcode = find_opcode(family))
        return opcode->operands;
    return 0;
}

void append_format(std::string& out, const char* format, uint32_t value) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, format, value);
    out += buffer;
}

void append_signed(std::string& out, int32_t value) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%d", static_cast<int>(value));
    out += buffer;
}

void append_unsigned(std::string& out, uint32_t value) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%u", value);
    out += buffer;
}

/// Quotes a string the way a listing quotes a sound or a command.
void append_quoted(std::string& out, std::string_view text) {
    out.push_back('"');
    for (const unsigned char byte : text) {
        switch (byte) {
        case '\\':
        case '"':
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
            break;
        case '\a':
            out += "\\a";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\v':
            out += "\\v";
            break;
        default:
            if (byte < 0x20U || byte == 0x7fU) {
                char buffer[8];
                std::snprintf(buffer, sizeof buffer, "\\x%02X", byte);
                out += buffer;
            } else
                out.push_back(static_cast<char>(byte));
            break;
        }
    }
    out.push_back('"');
}

struct Instruction {
    uint32_t offset = 0;
    uint32_t raw = 0;
    uint32_t canonical = 0;
    int32_t operand = 0;
    int32_t operand2 = 0;
    int operands = 0;
};

std::string mnemonic(const Instruction& instruction) {
    const Opcode* opcode = find_opcode(instruction.canonical);
    std::string name;
    if (opcode != nullptr)
        name = opcode->name;
    else {
        name = "UNKNOWN_";
        name += "0x";
        append_format(name, "%08X", instruction.canonical);
    }
    if (instruction.raw != instruction.canonical) {
        name += "@0x";
        append_format(name, "%08X", instruction.raw);
    }
    return name;
}

void append_padded_name(std::string& out, const std::string& name) {
    out += name;
    if (name.size() < 20U)
        out.append(20U - name.size(), ' ');
}

/// One script, from its entry to the next later entry.
void append_script(
    std::string& out,
    const std::vector<uint32_t>& code,
    uint32_t entry,
    uint32_t end_word,
    std::string_view name
) {
    out += ".script ";
    out += name;
    out.push_back('\n');

    std::vector<Instruction> instructions;
    const uint32_t code_words = static_cast<uint32_t>(code.size());
    uint32_t word = entry;
    const uint32_t limit = end_word < code_words ? end_word : code_words;
    // One mark per code word says whether an instruction of this script
    // starts there, so a jump decides its loop mark without searching.
    std::vector<char> starts(limit, 0);
    while (word < limit) {
        const uint32_t raw = code[word];
        const int operands = operand_count(raw);
        if (word + 1U + static_cast<uint32_t>(operands) > code_words)
            break;
        Instruction instruction;
        instruction.offset = word * 4U;
        instruction.raw = raw;
        instruction.canonical = dispatch_word(raw);
        instruction.operands = operands;
        if (operands >= 1)
            instruction.operand = static_cast<int32_t>(code[word + 1U]);
        if (operands >= 2)
            instruction.operand2 = static_cast<int32_t>(code[word + 2U]);
        starts[word] = 1;
        instructions.push_back(instruction);
        word += 1U + static_cast<uint32_t>(operands);
    }

    for (const Instruction& instruction : instructions) {
        const std::string name_text = mnemonic(instruction);
        append_format(out, "%04X", instruction.offset);
        out += "  ";
        if (instruction.operands >= 2) {
            append_padded_name(out, name_text);
            out.push_back(' ');
            append_signed(out, instruction.operand);
            out += ", ";
            append_signed(out, instruction.operand2);
        } else if (instruction.operands == 1) {
            append_padded_name(out, name_text);
            out.push_back(' ');
            append_signed(out, instruction.operand);
        } else
            out += name_text;

        if (instruction.canonical == jump_word || instruction.canonical == jump_if_false_word) {
            const uint32_t target_word = static_cast<uint32_t>(instruction.operand);
            const uint32_t target = target_word * 4U;
            const bool loop = target_word < starts.size() && starts[target_word] != 0 &&
                              target_word <= instruction.offset / 4U;
            out += "       ; -> 0x";
            append_format(out, "%04X", target);
            if (loop)
                out += " (loop)";
        }
        out.push_back('\n');
    }
}

} // namespace

std::string assembly_listing(const CobProgram& program) {
    std::string out;
    out += ".version ";
    append_unsigned(out, program.header.version_signature);
    out += "\n.statics ";
    append_unsigned(out, program.header.static_variable_count);
    out.push_back('\n');
    if (program.header.sound_count != 0U) {
        out += ".records ";
        append_unsigned(out, program.header.sound_count);
        out.push_back('\n');
    }
    for (const std::string& text : program.strings) {
        out += ".string ";
        append_quoted(out, text);
        out.push_back('\n');
    }
    for (const std::string& piece : program.piece_names) {
        out += ".piece ";
        out += piece;
        out.push_back('\n');
    }
    out.push_back('\n');

    const uint32_t code_words = static_cast<uint32_t>(program.code.size());
    for (std::size_t index = 0; index < program.scripts.size(); ++index) {
        const Script& script = program.scripts[index];
        uint32_t end = code_words;
        if (script.entry_word < code_words) {
            for (const Script& other : program.scripts) {
                if (other.entry_word > script.entry_word && other.entry_word < end)
                    end = other.entry_word;
            }
        }
        std::string name = script.name;
        if (name.empty()) {
            name = "script_";
            append_unsigned(name, static_cast<uint32_t>(index));
        }
        const uint32_t entry = script.entry_word < code_words ? script.entry_word : code_words;
        append_script(out, program.code, entry, end, name);
        out.push_back('\n');
    }
    return out;
}

} // namespace oa::formats::cob
