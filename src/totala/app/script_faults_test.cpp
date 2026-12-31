// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The log lines for the faults in a unit script's own code: each names the
// unit type, its script file, the script, the instruction and the piece or
// the code word, and says what the engine did instead.

#include "oa/app/script_faults.hpp"

#include "oa/test/check.hpp"

#include <memory>
#include <string>

namespace {

namespace vm = oa::sim::script_vm;
using oa::sim::match_runtime::ScriptFaultNote;

std::string line(const ScriptFaultNote& note) {
    return oa::app::script_fault_line("hellfire", "scripts/hellfire.COB", note);
}

} // namespace

int main() {
    auto program = std::make_shared<oa::formats::cob::CobProgram>();
    program->entry_points = {0, 13};
    program->scripts = {{"Create", 0}, {"Other", 13}};
    program->piece_names = {"Flare1", "Flare2"};
    // TAUIP's Hellfire: MOVE_NOW Flare2 on the x axis with nothing pushed.
    OA_CHECK(
        line(
            {program.get(),
             0,
             {vm::ErrorCode::stack_underflow, 0, 5, vm::opcode::move_now, 1, 0, 1, 0, 0}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Create: MOVE_NOW of piece Flare2 on "
        "the x axis has no value on the stack; it reads 0 and the script goes on"
    );
    OA_CHECK(
        line(
            {program.get(),
             0,
             {vm::ErrorCode::stack_underflow, 0, 2, vm::opcode::move, 0, 2, 2, 1, 0}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Create: MOVE of piece Flare1 on the "
        "z axis lacks 1 of its 2 stack values; it reads 0 and the script goes on"
    );
    OA_CHECK(
        line(
            {program.get(),
             1,
             {vm::ErrorCode::stack_underflow, 0, 13, vm::opcode::spin, 1, 1, 2, 0, 0}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Other: SPIN of piece Flare2 on the "
        "y axis lacks 2 of its 2 stack values; they read 0 and the script goes on"
    );
    OA_CHECK(
        line(
            {program.get(),
             1,
             {vm::ErrorCode::invalid_piece, 0, 13, vm::opcode::turn, 9, 1, 2, 0, 0}}
        ) == "open-annihilation: scripts/hellfire.COB (hellfire), Other: TURN of piece 9, past the "
             "script's 2 pieces, is skipped and the script goes on"
    );
    OA_CHECK(
        line(
            {program.get(),
             0,
             {vm::ErrorCode::invalid_axis, 0, 2, vm::opcode::wait_turn, 1, 4, 0, 0, 0}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Create: WAIT_FOR_TURN of piece Flare2 "
        "on axis 4, outside x, y and z, is skipped and the script goes on"
    );
    OA_CHECK(
        line(
            {program.get(),
             0,
             {vm::ErrorCode::stack_underflow, 0, 3, vm::opcode::explode, 0, 0, 1, 0, 0}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Create: EXPLODE of piece Flare1 has "
        "no value on the stack; it reads 0 and the script goes on"
    );
    OA_CHECK(
        line(
            {program.get(),
             -1,
             {vm::ErrorCode::invalid_piece, 0, 40, vm::opcode::hide, 2, 0, 0, 0, 0}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), code word 40: HIDE of piece 2, past "
        "the script's 2 pieces, is skipped and the script goes on"
    );
    // A metal maker some mods carry: a POP's word reads as SLEEP, and the
    // script ends at its operand.
    OA_CHECK(
        line({program.get(), 1, {vm::ErrorCode::unsupported_opcode, 0, 30, 1, 0, 0, 0, 0, 0}}) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Other: code word 30 holds "
        "0x00000001, which is no instruction; the script ends there, as in 3.1c"
    );
    OA_CHECK(
        line(
            {program.get(),
             -1,
             {vm::ErrorCode::unsupported_opcode, 0, 9, 0x10039000, 0, 0, 0, 0, 0}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), code word 9 holds 0x10039000, which "
        "is no instruction; the script ends there, as in 3.1c"
    );
    // Some mods' Killed scripts jump to the end of the code.
    program->code.resize(60);
    OA_CHECK(
        line(
            {program.get(),
             1,
             {vm::ErrorCode::program_counter_out_of_range,
              0,
              44,
              vm::opcode::jump_if_false,
              0,
              0,
              0,
              0,
              60}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Other: JUMP_IF_FALSE at code word 44 "
        "goes on to word 60, past the code's 60 words; the script ends there, as in 3.1c"
    );
    OA_CHECK(
        line(
            {program.get(),
             1,
             {vm::ErrorCode::program_counter_out_of_range,
              0,
              58,
              vm::opcode::pop_static & 0x100ff000U,
              0,
              0,
              0,
              0,
              60}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Other: the instruction at code word "
        "58 goes on to word 60, past the code's 60 words; the script ends there, as in 3.1c"
    );
    OA_CHECK(
        line(
            {program.get(),
             1,
             {vm::ErrorCode::program_counter_out_of_range, 0, 61, 0, 0, 0, 0, 0, 61}}
        ) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Other: the script goes on to word "
        "61, past the code's 60 words; the script ends there, as in 3.1c"
    );
    // A hardened script stops where it would reach outside its unit.
    OA_CHECK(
        line({program.get(), 1, {vm::ErrorCode::outside_unit, 0, 44, 0, 0, 0, 0, 0, 0}}) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Other: the instruction at code word "
        "44 reaches outside the unit; the script stops there"
    );
    OA_CHECK(
        line({program.get(), 1, {vm::ErrorCode::instruction_limit, 0, 44, 0, 0, 0, 0, 0, 0}}) ==
        "open-annihilation: scripts/hellfire.COB (hellfire), Other: the instruction at code word "
        "44 jumps back for ever without waiting; the script stops there"
    );
    // The chat names the first types a match disabled, and counts the rest.
    std::vector<oa::sim::unit_spawn::LoadedType> types(20);
    OA_CHECK(oa::app::disabled_type_lines(types, {}).empty());
    types[2].unit_name = "armflash";
    types[2].script_path = "scripts/armflash.COB";
    types[2].script_error = {oa::base::bytes::DecodeCode::malformed, 0, "bad"};
    const std::vector<std::string_view> names{"", "Peewee", "Flash"};
    OA_CHECK((
        oa::app::disabled_type_lines(types, names) ==
        std::vector<std::string>{"Flash (armflash) disabled:", "its script armflash.COB is invalid"}
    ));
    for (std::size_t type = 1; type <= 18; ++type)
        types[type].script_error = types[2].script_error;
    const auto lines = oa::app::disabled_type_lines(types, names);
    OA_CHECK(lines.size() == 33 && lines.back() == "and 2 more unit types");
    return oa::test::check_exit_status();
}
