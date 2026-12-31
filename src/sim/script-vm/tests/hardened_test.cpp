// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hardened programs (Program::hardened): the faults that end a thread and leave
// the tick, the results of a division by zero, the unit's script words past a
// thread's own, and the pieces a model lacks. A program that is not hardened
// refuses the same scripts as before.
#include "oa/sim/script_vm.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace vm = oa::sim::script_vm;
namespace op = vm::opcode;

namespace {

using Code = std::vector<uint32_t>;

void require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error(message);
}

constexpr uint32_t word(int32_t value) {
    return static_cast<uint32_t>(value);
}

struct HeldWords {
    Code code{};
    std::vector<uint32_t> entry_points{};
};

/// Lays scripts out one after another as a program with 8 statics and 2 pieces.
///
/// @param scripts the code of each script, whose branches count from its own start
/// @param hardened hardens the program
/// @return the program
vm::Program program_of(const std::vector<Code>& scripts, bool hardened = true) {
    const auto held = std::make_shared<HeldWords>();
    for (const auto& script : scripts) {
        held->entry_points.push_back(static_cast<uint32_t>(held->code.size()));
        held->code.insert(held->code.end(), script.begin(), script.end());
    }
    vm::Program program;
    program.code = held->code;
    program.entry_points = held->entry_points;
    program.static_count = 8;
    program.piece_count = 2;
    program.hardened = hardened;
    program.owner = held;
    return program;
}

/// A model that counts what scripts do to it.
struct ModelHost final : vm::Host {
    std::vector<uint32_t> effects, explosions;
    std::vector<int32_t> attached;
    std::array<std::array<int32_t, 3>, 2> angles{};

    /// @param pieces the model's pieces
    explicit ModelHost(uint32_t pieces = 1) { model_pieces_ = pieces; }

    int32_t piece_position(uint32_t, uint32_t) const override { return 0; }

    int32_t piece_angle(uint32_t piece, uint32_t axis) const override {
        return angles.at(piece).at(axis);
    }

    uint32_t piece_visible(uint32_t) const override { return 0; }

    uint32_t piece_cached(uint32_t) const override { return 0; }

    uint32_t piece_shaded(uint32_t) const override { return 0; }

    void set_piece_position(uint32_t, uint32_t, int32_t) override {}

    void set_piece_angle(uint32_t piece, uint32_t axis, uint32_t value) override {
        angles.at(piece).at(axis) = static_cast<int32_t>(value);
    }

    void set_piece_visible(uint32_t, uint32_t) override {}

    void set_piece_cached(uint32_t, uint32_t) override {}

    void set_piece_shaded(uint32_t, uint32_t) override {}

    void emit_sfx(uint32_t piece, int32_t) override { effects.push_back(piece); }

    void explode(uint32_t piece, int32_t) override { explosions.push_back(piece); }

    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override { return 0; }

    void set_unit_value(int32_t, int32_t) override {}

    void attach_unit(int32_t, int32_t piece, int32_t) override { attached.push_back(piece); }

    void drop_unit(int32_t) override {}

    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override {}

    void dont_shadow(uint32_t) override {}

    uint32_t is_carrying_unit(uint32_t) override { return 0; }

    uint32_t carrier_unit_id() override { return 0; }

    uint32_t random_bounded(uint32_t) override { return 0; }
};

constexpr int32_t time_scale = 30;

/// The stack word of thread 0 that is thread 1's first, and the header words
/// before it, in thread 0's terms.
constexpr uint32_t neighbour_stack = 41;
constexpr uint32_t neighbour_mask = neighbour_stack - 2;
/// A thread's own words before its stack.
constexpr int32_t own_completion = -1;
constexpr int32_t own_counter = -8;

/// Tells whether one thread ended for a fault.
///
/// @param machine the machine
/// @param code the fault
/// @return true when it is the only fault
bool only_fault(const vm::Vm& machine, vm::ErrorCode code) {
    return machine.script_faults().size() == 1 && machine.script_faults()[0].code == code;
}

void divisions_have_a_result() {
    const Code script{
        op::push_constant,
        7,
        op::push_constant,
        0,
        op::divide,
        op::pop_static,
        0,
        op::push_constant,
        word(std::numeric_limits<int32_t>::min()),
        op::push_constant,
        word(-1),
        op::divide,
        op::pop_static,
        1,
        op::return_,
    };
    vm::Vm machine(program_of({script}), time_scale);
    require(machine.start(0).ok() && machine.tick(1).ok(), "a division stopped the tick");
    require(machine.static_value(0) == 1000, "7 / 0 is not 1000");
    require(
        machine.static_value(1) == std::numeric_limits<int32_t>::min(), "the least / -1 changed"
    );
    require(machine.script_faults().empty() && machine.active_count() == 0, "a division faulted");
    vm::Vm plain(program_of({script}, false), time_scale);
    require(plain.start(0).ok() && !plain.tick(1).ok(), "a plain division by zero passed");
}

void bad_operands_end_their_thread_alone() {
    const Code caller{op::call_script, 1, 0, op::push_constant, 1, op::pop_static, 0, op::return_};
    const Code other{op::push_constant, 1, op::pop_static, 1, op::return_};
    const Code bad[]{
        {op::push_static, 8, op::return_}, // a static past the last
        {op::push_constant, 1, op::pop_static, 8, op::return_},
        {op::push_constant & ~7U, 0, op::return_}, // no kind of operand
        {op::wait_turn, 2, 0, op::return_},        // a piece past the last
        {op::wait_move, 0, 3, op::return_},        // an axis past the last
        {op::start_script, 0, 33, op::return_},    // more arguments than a record holds
    };
    for (const auto& script : bad) {
        vm::Vm machine(program_of({caller, script, other}), time_scale);
        require(machine.start(0).ok() && machine.start(2).ok(), "the scripts did not start");
        for (int tick = 0; tick < 3; ++tick)
            require(machine.tick(1).ok(), "a bad operand stopped the tick");
        require(only_fault(machine, vm::ErrorCode::outside_unit), "the fault is another");
        require(machine.static_value(1) == 1, "the other thread did not run");
        require(
            machine.active_count() == 1 && machine.static_value(0) == 0, "the caller did not wait"
        );
    }
}

void threads_reach_their_neighbours() {
    // The launched thread's argument, read and written from the launcher's stack.
    const Code launcher{
        op::push_constant,
        5,
        op::start_script,
        1,
        1,
        op::push_local,
        neighbour_stack,
        op::pop_static,
        0,
        op::push_constant,
        9,
        op::pop_local,
        neighbour_stack + 1,
        op::push_constant,
        64,
        op::pop_local,
        neighbour_mask,
        op::return_,
    };
    const Code launched{
        op::push_local, 1, op::pop_static, 1, op::push_constant, 1000, op::sleep, op::return_
    };
    vm::Vm machine(program_of({launcher, launched}), time_scale);
    require(machine.start(0).ok() && machine.tick(1).ok(), "the neighbours stopped the tick");
    require(machine.script_faults().empty(), "a neighbour's word faulted");
    require(machine.static_value(0) == 5, "the neighbour's argument was not read");
    require(machine.static_value(1) == 9, "the neighbour's local was not written");
    require(machine.context(1).signal_mask == 64, "the neighbour's mask was not written");

    // Its own place in the code, and a word past the unit's.
    const Code outside[]{
        {op::push_constant, 0, op::pop_local, word(own_counter), op::return_},
        {op::push_local, 400, op::return_},
        {op::pop_local, 400, op::return_},
    };
    for (const auto& script : outside) {
        vm::Vm refused(program_of({script}), time_scale);
        require(refused.start(0).ok() && refused.tick(1).ok(), "a far word stopped the tick");
        require(only_fault(refused, vm::ErrorCode::outside_unit), "a far word did not fault");
        require(refused.active_count() == 0, "the thread went on");
    }
}

void a_written_completion_stands() {
    for (const uint32_t written : {0U, 3U}) {
        int calls = 0;
        const Code script{
            op::push_constant,
            written,
            op::pop_local,
            word(own_completion),
            op::push_constant,
            1,
            op::return_
        };
        vm::Vm machine(program_of({script}), time_scale);
        require(machine.start(0, {}, [&](int32_t) { ++calls; }).ok(), "the script did not start");
        require(machine.tick(1).ok() && calls == 0, "a completion written over was called");
        require(machine.active_count() == 0, "the thread went on");
        require(machine.script_faults().empty() == (written == 0), "the wrong completion faulted");
    }
}

void a_refused_launch_keeps_its_arguments() {
    // Seven sleepers fill the pool; the eighth launch leaves its argument.
    Code launcher;
    for (uint32_t launch = 1; launch <= 8; ++launch)
        launcher.insert(launcher.end(), {op::push_constant, launch, op::start_script, 1, 1});
    launcher.insert(launcher.end(), {op::pop_static, 0, op::return_});
    const Code sleeper{op::push_constant, 1000, op::sleep, op::return_};
    vm::Vm machine(program_of({launcher, sleeper}), time_scale);
    require(machine.start(0).ok() && machine.tick(1).ok(), "the launches stopped the tick");
    require(machine.static_value(0) == 8, "the refused launch took its argument");
    require(machine.active_count() == 7 && machine.script_faults().empty(), "the pool is not full");
}

void sound_programs_get_the_stack_they_need() {
    constexpr uint32_t depth = 40;
    Code script;
    for (uint32_t value = 0; value < depth; ++value)
        script.insert(script.end(), {op::push_constant, 1});
    script.insert(script.end(), depth - 1, op::add);
    script.insert(script.end(), {op::pop_static, 0, op::return_});
    vm::Vm machine(program_of({script}), time_scale);
    require(machine.stack_slots() >= depth, "the deep script has the record's stack");
    require(machine.start(0).ok() && machine.tick(1).ok(), "the deep script stopped the tick");
    require(
        machine.static_value(0) == static_cast<int32_t>(depth) && machine.script_faults().empty(),
        "the deep script went wrong"
    );
    // One that holds them while it sleeps keeps the record's 32.
    script.insert(script.end() - 3, {op::push_constant, 1, op::sleep});
    script.insert(script.begin() + depth * 2, {op::push_constant, 1, op::sleep});
    require(
        vm::Vm(program_of({script}), time_scale).stack_slots() == vm::stack_capacity,
        "a script that sleeps holding more than 32 words has more"
    );
}

void endless_loops_stop() {
    vm::Vm machine(program_of({{op::jump, 0}}), time_scale);
    require(machine.start(0).ok() && machine.tick(1).ok(), "an endless loop stopped the tick");
    require(only_fault(machine, vm::ErrorCode::instruction_limit), "an endless loop did not fault");
    require(machine.active_count() == 0, "the loop went on");
}

void missing_model_pieces_arrive() {
    constexpr uint32_t without_debris = 0x20;
    const auto attach = [](Code& script, int32_t piece) {
        script.insert(
            script.end(),
            {op::push_constant,
             4,
             op::push_constant,
             word(piece),
             op::push_constant,
             0,
             op::attach_unit}
        );
    };
    Code script{
        op::push_constant,
        1,
        op::emit_sfx,
        1,
        op::push_constant,
        1,
        op::explode,
        1,
        op::push_constant,
        without_debris,
        op::explode,
        1,
        op::push_constant,
        1,
        op::emit_sfx,
        0,
    };
    for (const int32_t piece : {1, 0, -1})
        attach(script, piece);
    // A turn of many ticks: 300 units at 30 a second.
    script.insert(
        script.end(),
        {op::push_constant,
         30,
         op::push_constant,
         300,
         op::turn,
         1,
         0,
         op::wait_turn,
         1,
         0,
         op::push_constant,
         1,
         op::pop_static,
         0,
         op::return_}
    );
    for (const uint32_t pieces : {1U, 2U}) {
        ModelHost host(pieces);
        vm::Vm machine(program_of({script}), host, time_scale);
        require(machine.start(0).ok() && machine.tick(1).ok(), "the model stopped the tick");
        require(machine.tick(1).ok(), "the model stopped the second tick");
        const bool missing = pieces == 1;
        require(
            machine.static_value(0) == (missing ? 1 : 0), "the turn did not arrive as it should"
        );
        require(host.effects.size() == (missing ? 1U : 2U), "the effects differ");
        require(host.explosions.size() == (missing ? 1U : 2U), "the explosions differ");
        require(
            host.attached ==
                (missing ? std::vector<int32_t>{0, -1} : std::vector<int32_t>{1, 0, -1}),
            "the attached pieces differ"
        );
    }
}

void sound_scripts_play_as_before() {
    const Code script{
        op::stack_alloc,
        op::push_constant,
        0,
        op::pop_local,
        0,
        // 5: count to 6, sleeping between
        op::push_local,
        0,
        op::push_constant,
        1,
        op::add,
        op::pop_local,
        0,
        op::push_constant,
        600,
        op::push_constant,
        300,
        op::turn,
        0,
        1,
        op::push_constant,
        40,
        op::sleep,
        op::push_local,
        0,
        op::pop_static,
        0,
        op::push_local,
        0,
        op::push_constant,
        6,
        op::less,
        op::jump_if_false,
        35,
        op::jump,
        5,
        // 35
        op::call_script,
        1,
        1,
        op::return_,
    };
    const Code called{op::wait_turn, 0, 1, op::push_constant, 1, op::pop_static, 1, op::return_};
    ModelHost hosts[2];
    vm::Vm hardened(program_of({script, called}), hosts[0], time_scale);
    vm::Vm plain(program_of({script, called}, false), hosts[1], time_scale);
    require(hardened.start(0).ok() && plain.start(0).ok(), "the scripts did not start");
    for (int tick = 0; tick < 40; ++tick) {
        require(hardened.tick(1).ok() && plain.tick(1).ok(), "a sound script stopped the tick");
        require(
            hardened.active_count() == plain.active_count() &&
                hardened.static_value(0) == plain.static_value(0) &&
                hardened.static_value(1) == plain.static_value(1) &&
                hardened.turn_speed(0, 1) == plain.turn_speed(0, 1),
            "the hardened script plays another way"
        );
    }
    require(plain.static_value(1) == 1 && plain.active_count() == 0, "the scripts did not end");
}

} // namespace

int main() {
    try {
        divisions_have_a_result();
        bad_operands_end_their_thread_alone();
        threads_reach_their_neighbours();
        a_written_completion_stands();
        a_refused_launch_keeps_its_arguments();
        sound_programs_get_the_stack_they_need();
        endless_loops_stop();
        missing_model_pieces_arrive();
        sound_scripts_play_as_before();
        std::cout << "hardened script tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
