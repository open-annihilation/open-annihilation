// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/script_state.hpp"
#include "oa/sim/script_vm.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace vm = oa::sim::script_vm;
namespace state = oa::sim::script_state;

void require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error(message);
}

namespace {

struct HeldWords {
    std::vector<uint32_t> code;
    std::vector<uint32_t> entry_points;
};

vm::Program
owning_program(std::vector<uint32_t> code, std::vector<uint32_t> entries, std::size_t statics) {
    const auto held = std::make_shared<HeldWords>();
    held->code = std::move(code);
    held->entry_points = std::move(entries);
    vm::Program program;
    program.code = held->code;
    program.entry_points = held->entry_points;
    program.static_count = statics;
    program.owner = held;
    return program;
}

uint32_t read_u32(std::span<const uint8_t> bytes, std::size_t offset) {
    require(offset + 4 <= bytes.size(), "payload read is in range");
    return static_cast<uint32_t>(bytes[offset]) | (static_cast<uint32_t>(bytes[offset + 1]) << 8U) |
           (static_cast<uint32_t>(bytes[offset + 2]) << 16U) |
           (static_cast<uint32_t>(bytes[offset + 3]) << 24U);
}

constexpr state::MachineLayout odd_layout() noexcept {
    state::MachineLayout layout;
    layout.thread_count = 3;
    layout.piece.stride = 160;
    layout.piece.visible = 0;
    layout.piece.turn_target = 4;
    layout.piece.move_target = 16;
    layout.piece.move_speed = 40;
    layout.piece.angle = 64;
    layout.piece.turn_speed = 80;
    layout.piece.spin_target_speed = 100;
    layout.piece.spin_acceleration = 120;
    layout.piece.position = 140;
    layout.piece.cached = 152;
    layout.piece.shaded = 156;
    return layout;
}

static_assert(odd_layout().thread_count != state::layout::context_count);
static_assert(odd_layout().piece.stride != state::layout::piece_bytes);
static_assert(odd_layout().piece.move_target != 0);
static_assert(odd_layout().piece.visible == 0);

struct OddAxis {
    uint32_t tag = 0;
    int32_t position = 0;
    uint8_t gap[3]{};
    int32_t move_speed = 0;
    int32_t move_target = 0;
    uint32_t angle = 0;
    int32_t turn_speed = 0;
    uint32_t turn_target = 0;
    int32_t spin_target_speed = 0;
    int32_t spin_acceleration = 0;
    uint32_t tail = 0;
};

static_assert(sizeof(OddAxis) != state::layout::piece_bytes);
static_assert(offsetof(OddAxis, move_target) != 0);
static_assert(offsetof(OddAxis, position) != 72);

constexpr vm::MotionMembers<OddAxis> odd_fields{
    &OddAxis::move_target,
    &OddAxis::move_speed,
    &OddAxis::turn_target,
    &OddAxis::turn_speed,
    &OddAxis::spin_target_speed,
    &OddAxis::spin_acceleration,
    &OddAxis::position,
    &OddAxis::angle,
};

void keep_padding(const OddAxis& axis) {
    require(axis.tag == 0xA5A5A5A5U, "move step wrote a field before the record");
    require(
        axis.gap[0] == 0xAB && axis.gap[1] == 0xAB && axis.gap[2] == 0xAB, "move step wrote the gap"
    );
    require(axis.tail == 0x5A5A5A5AU, "move step wrote a field after the record");
}

void motion_on_odd_record() {
    OddAxis axis;
    axis.tag = 0xA5A5A5A5U;
    axis.gap[0] = axis.gap[1] = axis.gap[2] = 0xAB;
    axis.tail = 0x5A5A5A5AU;
    axis.position = 0;
    axis.move_target = 100;
    axis.move_speed = 30;
    require(vm::step_move(axis, odd_fields, 3), "a move short of its target is still moving");
    require(axis.position == 90 && axis.move_speed == 30, "move advanced by speed times elapsed");
    require(!vm::step_move(axis, odd_fields, 1), "a move that passes its target completes");
    require(axis.position == 100 && axis.move_speed == 0, "a completed move snaps to the target");
    keep_padding(axis);

    axis.position = 0;
    axis.move_target = -80;
    axis.move_speed = -30;
    require(
        vm::step_move(axis, odd_fields, 2), "a negative move short of its target is still moving"
    );
    require(
        axis.position == -60 && axis.move_speed == -30, "negative move advanced toward the target"
    );
    require(!vm::step_move(axis, odd_fields, 1), "a negative move completes from below");
    require(
        axis.position == -80 && axis.move_speed == 0,
        "a completed negative move snaps to the target"
    );
    require(!vm::step_move(axis, odd_fields, 5), "a stopped move does not advance");
    require(axis.position == -80, "a stopped move leaves the position");

    axis.turn_speed = 0;
    axis.spin_acceleration = 5;
    axis.spin_target_speed = 12;
    vm::step_spin(axis, odd_fields);
    require(axis.turn_speed == 5 && axis.spin_acceleration == 5, "spin adds acceleration once");
    vm::step_spin(axis, odd_fields);
    require(
        axis.turn_speed == 10, "a second spin adds acceleration once more, not times an elapsed"
    );
    vm::step_spin(axis, odd_fields);
    require(axis.turn_speed == 12 && axis.spin_acceleration == 0, "spin snaps to the target speed");
    vm::step_spin(axis, odd_fields);
    require(axis.turn_speed == 12, "a finished spin does not change the speed");

    axis.turn_speed = 10;
    axis.spin_acceleration = -4;
    axis.spin_target_speed = 1;
    vm::step_spin(axis, odd_fields);
    require(axis.turn_speed == 6 && axis.spin_acceleration == -4, "negative spin steps once");
    vm::step_spin(axis, odd_fields);
    vm::step_spin(axis, odd_fields);
    require(axis.turn_speed == 1 && axis.spin_acceleration == 0, "negative spin snaps from above");

    axis.angle = 0;
    axis.turn_target = 100;
    axis.turn_speed = 40;
    require(vm::step_turn(axis, odd_fields, 2), "a turn short of its target is still turning");
    require(axis.angle == 80 && axis.turn_speed == 40, "turn advanced by speed times elapsed");
    require(!vm::step_turn(axis, odd_fields, 1), "a turn that reaches its target completes");
    require(axis.angle == 100 && axis.turn_speed == 0, "a completed turn snaps to the target");

    axis.angle = 65530;
    axis.turn_target = 10;
    axis.turn_speed = 20;
    require(!vm::step_turn(axis, odd_fields, 1), "a turn across the wrap completes");
    require(axis.angle == 10 && axis.turn_speed == 0, "a wrapping turn snaps to the target");

    axis.angle = 65500;
    axis.turn_target = vm::unit::continuous_spin_target;
    axis.turn_speed = 100;
    require(vm::step_turn(axis, odd_fields, 2), "a continuous spin does not complete");
    require(axis.angle == 164 && axis.turn_speed == 100, "a continuous spin keeps the low 16 bits");
    keep_padding(axis);
}

void packed_layout_matches_encode() {
    state::State saved;
    saved.script_identity_token = 0x11223344U;
    saved.active_context_count = 2;
    saved.contexts[1].execution_state = 3;
    saved.contexts[1].stack_pointer = 4;
    saved.contexts[1].slots[0] = -5;
    saved.contexts[1].signal_mask = 9;
    saved.statics = {7, -8};
    saved.pieces.resize(1);
    saved.pieces[0].axes[0].move_target = 11;
    saved.pieces[0].axes[1].move_target = -9;
    saved.pieces[0].axes[2].angle = 0xABCDU;
    saved.pieces[0].visible = 1;
    saved.pieces[0].cached = 2;
    saved.pieces[0].shaded = 4;

    const auto encoded = state::encode(saved);
    std::vector<uint8_t> via_layout(encoded.size());
    require(
        state::encode_layout(
            via_layout,
            saved.script_identity_token,
            saved.contexts,
            saved.active_context_count,
            saved.statics,
            saved.pieces,
            state::total_annihilation_layout()
        ) == state::LayoutStatus::ok,
        "packed layout encode failed"
    );
    require(via_layout == encoded, "the packed layout writer disagreed with encode");
}

void odd_layout_round_trip() {
    constexpr auto layout = odd_layout();
    std::array<state::ContextRecord, layout.thread_count> contexts{};
    contexts[1].execution_state = 0x01000000U;
    contexts[1].program_counter = 40;
    contexts[1].stack_pointer = 2;
    contexts[1].sleep_remaining = -6;
    contexts[1].slots[3] = -15;
    contexts[1].signal_mask = 0x4U;
    uint32_t active = 1;
    std::array<int32_t, 2> statics{7, -8};
    std::array<state::PieceRecord, 1> pieces{};
    pieces[0].axes[0].move_target = static_cast<int32_t>(0x22222222);
    pieces[0].axes[1].move_speed_per_tick = -3;
    pieces[0].axes[2].turn_target = 90;
    pieces[0].axes[0].turn_speed_per_tick = 4;
    pieces[0].axes[1].spin_target_speed_per_tick = 5;
    pieces[0].axes[2].spin_acceleration_per_update = -6;
    pieces[0].axes[0].position = 70;
    pieces[0].axes[1].angle = 0xABCDu;
    pieces[0].visible = 0x11111111U;
    pieces[0].cached = 2;
    pieces[0].shaded = 4;

    const auto size = state::encoded_size(statics.size(), pieces.size(), layout);
    require(size.has_value(), "odd layout has a size");
    require(
        *size != state::layout::core_bytes + 8 + state::layout::piece_bytes,
        "odd layout size differs"
    );
    std::vector<uint8_t> bytes(*size, 0x5A);
    require(
        state::encode_layout(bytes, 0x99U, contexts, active, statics, pieces, layout) ==
            state::LayoutStatus::ok,
        "odd layout encode failed"
    );

    const auto core = state::core_size(layout.thread_count);
    const auto piece = core + statics.size() * 4;
    require(
        read_u32(bytes, piece + layout.piece.visible) == pieces[0].visible,
        "visible sits at its offset"
    );
    require(
        read_u32(bytes, piece + layout.piece.move_target) == 0x22222222U,
        "move target sits at its offset, not at the start of the piece"
    );
    require(
        read_u32(bytes, piece + layout.piece.angle + 4) == 0xABCDU,
        "angle Y sits with the angle group"
    );
    require(read_u32(bytes, piece + 30) == 0, "a gap in the piece stride is cleared");
    require(
        read_u32(bytes, state::layout::dword_bytes + state::layout::context_bytes + 0) ==
            0x01000000U,
        "the second thread record follows the first"
    );

    std::array<state::ContextRecord, layout.thread_count> back_contexts{};
    uint32_t back_active = 0;
    uint32_t identity = 0;
    std::array<int32_t, 2> back_statics{};
    std::array<state::PieceRecord, 1> back_pieces{};
    require(
        state::decode_layout(
            bytes, 0x99U, identity, back_contexts, back_active, back_statics, back_pieces, layout
        ) == state::LayoutStatus::ok,
        "odd layout decode failed"
    );
    require(identity == 0x99U, "identity word came back");
    require(back_active == 1, "active count came back");
    require(back_contexts[1].program_counter == 40, "context program counter came back");
    require(back_contexts[1].stack_pointer == 2, "context stack pointer came back");
    require(back_contexts[1].sleep_remaining == -6, "context sleep came back");
    require(back_contexts[1].slots[3] == -15, "context stack slot came back");
    require(back_contexts[0].execution_state == 0, "an idle context stayed idle");
    require(back_statics[1] == -8, "statics came back");
    require(back_pieces[0] == pieces[0], "piece fields came back from the odd offsets");

    const std::array<uint32_t, 1> entries{40};
    require(
        state::claim_context(back_contexts, back_active, 0, entries) == 0,
        "claim took the first free thread"
    );
    require(back_active == 2, "claim incremented the active count");
    require(back_contexts[0].program_counter == 40, "claim stored the entry word");
    require(
        state::claim_context(back_contexts, back_active, 0, entries) == 2,
        "claim skipped the busy thread"
    );
    require(
        state::claim_context(back_contexts, back_active, 0, entries) == -1,
        "claim stops when every thread is busy"
    );
}

struct QuietHost : vm::Host {
    std::vector<std::tuple<uint32_t, uint32_t, uint32_t>> ignored;
    std::vector<int32_t> got;
    std::vector<std::pair<int32_t, int32_t>> set;

    int32_t piece_position(uint32_t, uint32_t) const override { return 0; }

    int32_t piece_angle(uint32_t, uint32_t) const override { return 0; }

    uint32_t piece_visible(uint32_t) const override { return 0; }

    uint32_t piece_cached(uint32_t) const override { return 0; }

    uint32_t piece_shaded(uint32_t) const override { return 0; }

    void set_piece_position(uint32_t, uint32_t, int32_t) override {}

    void set_piece_angle(uint32_t, uint32_t, uint32_t) override {}

    void set_piece_visible(uint32_t, uint32_t) override {}

    void set_piece_cached(uint32_t, uint32_t) override {}

    void set_piece_shaded(uint32_t, uint32_t) override {}

    void emit_sfx(uint32_t, int32_t) override {}

    void explode(uint32_t, int32_t) override {}

    int32_t get_unit_value(int32_t first, int32_t, int32_t, int32_t, int32_t) override {
        got.push_back(first);
        return 8;
    }

    void set_unit_value(int32_t selector, int32_t value) override {
        set.emplace_back(selector, value);
    }

    void attach_unit(int32_t, int32_t, int32_t) override {}

    void drop_unit(int32_t) override {}

    void ignored_piece_op(uint32_t piece, uint32_t first, uint32_t second) override {
        ignored.emplace_back(piece, first, second);
    }

    void dont_shadow(uint32_t) override {}

    uint32_t is_carrying_unit(uint32_t) override { return 0; }

    uint32_t carrier_unit_id() override { return 0; }

    uint32_t random_bounded(uint32_t) override { return 0; }
};

struct HookState {
    std::vector<std::pair<uint32_t, int32_t>> flags;
    std::vector<std::tuple<uint32_t, int32_t>> sounds;
    uint32_t mission_string = 0;
    std::vector<uint32_t> mission_args;
    std::vector<std::pair<uint32_t, uint32_t>> piece_strings;
    std::vector<uint32_t> queries;
    std::vector<int32_t> got;
    std::vector<std::pair<int32_t, int32_t>> set;
};

void set_flag(void* context, uint32_t piece, int32_t on) {
    static_cast<HookState*>(context)->flags.emplace_back(piece, on);
}

int32_t play_sound(void* context, uint32_t string_index, int32_t volume) {
    static_cast<HookState*>(context)->sounds.emplace_back(string_index, volume);
    return 5;
}

int32_t
mission_command(void* context, uint32_t string_index, const uint32_t* args, std::size_t argc) {
    auto* hooks = static_cast<HookState*>(context);
    hooks->mission_string = string_index;
    for (std::size_t index = 0; index < argc; ++index)
        hooks->mission_args.push_back(args[index]);
    return 11;
}

void piece_and_string(void* context, uint32_t piece, uint32_t string_index) {
    static_cast<HookState*>(context)->piece_strings.emplace_back(piece, string_index);
}

int32_t piece_query(void* context, uint32_t piece) {
    static_cast<HookState*>(context)->queries.push_back(piece);
    return 123;
}

int32_t hook_get(void* context, int32_t selector, int32_t, int32_t, int32_t, int32_t) {
    static_cast<HookState*>(context)->got.push_back(selector);
    return 9;
}

void hook_set(void* context, int32_t selector, int32_t value) {
    static_cast<HookState*>(context)->set.emplace_back(selector, value);
}

void threads_and_time_scale() {
    auto program = owning_program({vm::opcode::return_}, {0}, 0);
    vm::MachineProfile wide;
    wide.thread_count = 16;
    vm::Vm machine(program, wide);
    require(machine.thread_count() == 16, "the machine kept the caller's thread count");
    for (std::size_t index = 0; index < 16; ++index) {
        const auto started = machine.start(0);
        require(
            started.ok() && started.context == index, "each thread started, including the ninth"
        );
    }
    const auto full = machine.start(0);
    require(
        !full.ok() && full.error->code == vm::ErrorCode::no_free_context,
        "the seventeenth start was refused"
    );
    require(
        full.context == 16 && full.error->context == 16, "a full machine names its own thread count"
    );
    require(
        full.error->message == "every script thread is active", "a wider machine does not say eight"
    );
    require(machine.tick(0).ok() && machine.active_count() == 0, "a tick runs every thread");
    const auto saved = machine.export_state(1);
    require(
        !saved.ok() && saved.error->code == vm::ErrorCode::invalid_state,
        "the eight-thread save is refused for another thread count"
    );

    vm::Vm eight(owning_program({vm::opcode::return_}, {0}, 0));
    for (std::size_t index = 0; index < vm::context_count; ++index)
        require(eight.start(0).ok(), "the default machine has eight threads");
    const auto eight_full = eight.start(0);
    require(
        eight_full.error.has_value() &&
            eight_full.error->message == "all eight VM contexts are active" &&
            eight_full.context == vm::context_count,
        "the eight-thread refusal is unchanged"
    );
    vm::Vm fresh(owning_program({vm::opcode::return_}, {0}, 0));
    const auto outside = fresh.tick_context(vm::context_count, 0);
    require(
        outside.error.has_value() &&
            outside.error->message == "context index is outside the eight-context array",
        "an index past eight is still refused with the eight-thread message"
    );

    vm::MachineProfile none;
    none.thread_count = 0;
    vm::Vm refused(owning_program({vm::opcode::return_}, {0}, 0), none);
    require(refused.thread_count() == vm::context_count, "a zero thread count falls back to eight");
    require(
        refused.program_error().has_value() &&
            refused.program_error()->code == vm::ErrorCode::invalid_state,
        "a zero thread count is reported"
    );

    vm::MachineProfile scaled;
    scaled.time_scale = 10;
    vm::Vm sleeper(
        owning_program({vm::opcode::push_constant, 1000, vm::opcode::sleep}, {0}, 0), scaled
    );
    require(sleeper.start(0).ok(), "sleep script started");
    require(sleeper.tick(0).ok(), "sleep script ran");
    require(
        sleeper.context(0).state == vm::ContextState::sleeping &&
            sleeper.context(0).sleep_remaining == 10,
        "the profile time scale multiplies sleep"
    );
}

void opcode_bindings() {
    HookState hooks;
    vm::MachineProfile profile;
    profile.hooks.context = &hooks;
    profile.hooks.set_piece_flag = set_flag;
    profile.hooks.play_sound = play_sound;
    profile.hooks.mission_command = mission_command;
    profile.hooks.piece_and_string = piece_and_string;
    profile.hooks.piece_query = piece_query;
    profile.opcodes = {
        vm::OpcodeBinding{0x10009000U, vm::OpcodeEffect::set_shadow},
        vm::OpcodeBinding{0x10039000U, vm::OpcodeEffect::shift_left},
        vm::OpcodeBinding{0x1003a000U, vm::OpcodeEffect::shift_right},
        vm::OpcodeBinding{0x1003b000U, vm::OpcodeEffect::signed_remainder},
        vm::OpcodeBinding{0x10072000U, vm::OpcodeEffect::play_sound},
        vm::OpcodeBinding{0x10073000U, vm::OpcodeEffect::mission_command},
        vm::OpcodeBinding{0x10074000U, vm::OpcodeEffect::piece_and_string},
        vm::OpcodeBinding{0x10075000U, vm::OpcodeEffect::piece_query},
    };
    const uint32_t negative_eight = static_cast<uint32_t>(-8);
    const uint32_t negative_seven = static_cast<uint32_t>(-7);
    vm::Vm machine(
        owning_program(
            {
                vm::opcode::push_constant,
                6,
                vm::opcode::push_constant,
                3,
                0x10039000U,
                vm::opcode::pop_static,
                0,
                vm::opcode::push_constant,
                negative_eight,
                vm::opcode::push_constant,
                1,
                0x1003a000U,
                vm::opcode::pop_static,
                1,
                vm::opcode::push_constant,
                negative_seven,
                vm::opcode::push_constant,
                3,
                0x1003b000U,
                vm::opcode::pop_static,
                2,
                vm::opcode::push_constant,
                9,
                0x10072000U,
                4,
                vm::opcode::pop_static,
                3,
                vm::opcode::push_constant,
                10,
                vm::opcode::push_constant,
                20,
                vm::opcode::push_constant,
                30,
                0x10073000U,
                7,
                3,
                vm::opcode::pop_static,
                4,
                0x10074000U,
                2,
                8,
                0x10075000U,
                5,
                vm::opcode::push_constant,
                11,
                vm::opcode::push_constant,
                22,
                0x10009000U,
                4,
                vm::opcode::pop_static,
                5,
                vm::opcode::pop_static,
                6,
                vm::opcode::return_,
            },
            {0},
            7
        ),
        profile
    );
    require(machine.start(0).ok(), "bound script started");
    const auto ran = machine.tick(0);
    require(ran.ok(), "bound script faulted");
    require(machine.static_value(0) == 48, "shift left did not push 6 << 3");
    require(machine.static_value(1) == -4, "arithmetic shift right did not keep the sign");
    require(machine.static_value(2) == -1, "signed remainder did not keep the dividend's sign");
    require(machine.static_value(3) == 5, "play-sound did not push the hook result");
    require(machine.static_value(4) == 11, "mission-command did not push the hook result");
    require(
        machine.static_value(5) == 22 && machine.static_value(6) == 11, "set-shadow popped a value"
    );
    require(machine.context(0).stack_pointer == -1, "a bound script left a value on the stack");
    require(
        hooks.sounds.size() == 1 && std::get<0>(hooks.sounds[0]) == 4 &&
            std::get<1>(hooks.sounds[0]) == 9,
        "play-sound did not pass the string and volume"
    );
    require(
        hooks.mission_string == 7 && hooks.mission_args.size() == 3,
        "mission-command lost an argument"
    );
    require(
        hooks.mission_args[0] == 10 && hooks.mission_args[1] == 20 && hooks.mission_args[2] == 30,
        "mission-command did not pass argument 0 first"
    );
    require(
        hooks.piece_strings.size() == 1 &&
            hooks.piece_strings[0] == std::pair<uint32_t, uint32_t>{2, 8},
        "piece-and-string was not called"
    );
    require(hooks.queries.size() == 1 && hooks.queries[0] == 5, "piece-query was not called");
    require(
        hooks.flags.size() == 1 && hooks.flags[0] == std::pair<uint32_t, int32_t>{4, 1},
        "set-shadow did not ask for the bit"
    );

    vm::MachineProfile clear;
    clear.hooks.context = &hooks;
    clear.hooks.set_piece_flag = set_flag;
    hooks.flags.clear();
    clear.opcodes[0] = {0x1000E000U, vm::OpcodeEffect::clear_shadow};
    vm::Vm clearer(owning_program({0x1000E000U, 6, vm::opcode::return_}, {0}, 0), clear);
    require(clearer.start(0).ok() && clearer.tick(0).ok(), "clear-shadow script faulted");
    require(
        hooks.flags.size() == 1 && hooks.flags[0] == std::pair<uint32_t, int32_t>{6, 0},
        "clear-shadow did not pass zero"
    );

    QuietHost host;
    vm::Vm builtin(
        owning_program(
            {vm::opcode::push_constant,
             11,
             vm::opcode::push_constant,
             22,
             0x10009000U,
             4,
             vm::opcode::return_},
            {0},
            0
        ),
        host
    );
    require(builtin.start(0).ok() && builtin.tick(0).ok(), "the unbound piece opcode faulted");
    require(
        builtin.context(0).stack_pointer == -1, "the unbound piece opcode did not pop two values"
    );
    require(
        host.ignored.size() == 1 && std::get<0>(host.ignored[0]) == 4,
        "the unbound piece opcode skipped the host"
    );

    vm::Vm zero(
        owning_program(
            {vm::opcode::push_constant,
             1,
             vm::opcode::push_constant,
             0,
             0x1003b000U,
             vm::opcode::return_},
            {0},
            0
        ),
        profile
    );
    require(zero.start(0).ok(), "remainder script started");
    const auto divided = zero.tick(0);
    require(
        !divided.ok() && divided.error->code == vm::ErrorCode::divide_by_zero,
        "a zero remainder divisor was not refused"
    );

    const uint32_t most_negative = static_cast<uint32_t>(std::numeric_limits<int32_t>::min());
    vm::Vm overflow(
        owning_program(
            {vm::opcode::push_constant,
             most_negative,
             vm::opcode::push_constant,
             static_cast<uint32_t>(-1),
             0x1003b000U,
             vm::opcode::return_},
            {0},
            0
        ),
        profile
    );
    require(overflow.start(0).ok(), "overflow remainder started");
    const auto overflowed = overflow.tick(0);
    require(
        !overflowed.ok() && overflowed.error->code == vm::ErrorCode::signed_divide_overflow,
        "the overflowing remainder was not refused"
    );
}

void unit_value_hook() {
    QuietHost host;
    HookState hooks;
    vm::MachineProfile profile;
    profile.last_unit_value = 30;
    profile.hooks.context = &hooks;
    profile.hooks.get_unit_value = hook_get;
    profile.hooks.set_unit_value = hook_set;
    vm::Vm machine(
        owning_program(
            {
                vm::opcode::push_constant,
                20,
                vm::opcode::get_unit_value,
                vm::opcode::pop_static,
                0,
                vm::opcode::push_constant,
                25,
                vm::opcode::get_unit_value,
                vm::opcode::pop_static,
                1,
                vm::opcode::push_constant,
                40,
                vm::opcode::get_unit_value,
                vm::opcode::pop_static,
                2,
                vm::opcode::push_constant,
                20,
                vm::opcode::push_constant,
                1,
                vm::opcode::set_unit_value,
                vm::opcode::push_constant,
                21,
                vm::opcode::push_constant,
                2,
                vm::opcode::set_unit_value,
                vm::opcode::push_constant,
                31,
                vm::opcode::push_constant,
                3,
                vm::opcode::set_unit_value,
                vm::opcode::return_,
            },
            {0},
            3
        ),
        host,
        profile
    );
    require(machine.start(0).ok() && machine.tick(0).ok(), "unit-value script faulted");
    require(machine.static_value(0) == 8, "a common selector did not reach the host");
    require(
        machine.static_value(1) == 9, "a selector inside the caller's range did not reach the hook"
    );
    require(machine.static_value(2) == 0, "a selector past the caller's last did not push zero");
    require(
        host.got.size() == 1 && host.got[0] == 20,
        "the host saw a selector outside the common range"
    );
    require(
        hooks.got.size() == 1 && hooks.got[0] == 25,
        "the hook saw a common or out-of-range selector"
    );
    require(
        host.set.size() == 1 && host.set[0] == std::pair<int32_t, int32_t>{20, 1},
        "a common set did not reach the host"
    );
    require(
        hooks.set.size() == 1 && hooks.set[0] == std::pair<int32_t, int32_t>{21, 2},
        "a set inside the caller's range did not reach the hook"
    );

    QuietHost plain_host;
    vm::Vm plain(
        owning_program(
            {vm::opcode::push_constant, 21, vm::opcode::get_unit_value, vm::opcode::return_}, {0}, 0
        ),
        plain_host
    );
    require(plain.start(0).ok() && plain.tick(0).ok(), "an unbound extension selector faulted");
    require(
        plain_host.got.size() == 1 && plain_host.got[0] == 21,
        "with no hook every selector reaches the host"
    );
}

} // namespace

int main() {
    try {
        motion_on_odd_record();
        packed_layout_matches_encode();
        odd_layout_round_trip();
        threads_and_time_scale();
        opcode_bindings();
        unit_value_hook();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
