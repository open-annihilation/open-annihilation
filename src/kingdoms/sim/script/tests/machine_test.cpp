// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script/machine.hpp"

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

namespace {

namespace machine = oa::kingdoms::sim::script::machine;
namespace us = oa::sim::unit_script;
namespace vm = oa::sim::script_vm;
namespace state = oa::sim::script_state;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/script/tests/cases/machine_test.txt"
};

enum LookupBuffer : int8_t {
    lookup_machine,
    lookup_program,
    lookup_entries,
    lookup_names,
    lookup_text,
    lookup_code
};

struct LookupCase {
    oa::test::Ref self{};
    oa::test::Ref query{};
    uint32_t machine_active{};
    int32_t result{};
};

inline const auto& lookup_cases = reference_file.cases<LookupCase, 5>("lookup");

enum ClaimNameBuffer : int8_t {
    claim_name_machine,
    claim_name_program,
    claim_name_entries,
    claim_name_names,
    claim_name_text,
    claim_name_code
};

struct ClaimNameCase {
    oa::test::Ref self{};
    oa::test::Ref query{};
    oa::test::Ref machine_program{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into claim_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& claim_name_cases = reference_file.cases<ClaimNameCase, 3>("claim_name");
inline const auto& claim_name_changes = reference_file.changes<8>("claim_name");

enum ClaimIndexBuffer : int8_t {
    claim_index_machine,
    claim_index_program,
    claim_index_entries,
    claim_index_names,
    claim_index_text,
    claim_index_code
};

struct ClaimIndexCase {
    oa::test::Ref self{};
    int32_t index{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into claim_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& claim_index_cases = reference_file.cases<ClaimIndexCase, 5>("claim_index");
inline const auto& claim_index_changes = reference_file.changes<15>("claim_index");

enum StartNameBuffer : int8_t {
    start_name_machine,
    start_name_program,
    start_name_entries,
    start_name_names,
    start_name_text,
    start_name_code
};

struct StartNameCase {
    oa::test::Ref self{};
    oa::test::Ref query{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into start_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& start_name_cases = reference_file.cases<StartNameCase, 3>("start_name");
inline const auto& start_name_changes = reference_file.changes<16>("start_name");

enum StartIndexBuffer : int8_t {
    start_index_machine,
    start_index_program,
    start_index_entries,
    start_index_names,
    start_index_text,
    start_index_code
};

struct StartIndexCase {
    oa::test::Ref self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into start_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& start_index_cases = reference_file.cases<StartIndexCase, 3>("start_index");
inline const auto& start_index_changes = reference_file.changes<16>("start_index");

enum InvokeNameBuffer : int8_t {
    invoke_name_machine,
    invoke_name_program,
    invoke_name_entries,
    invoke_name_names,
    invoke_name_text,
    invoke_name_code
};

struct InvokeNameCase {
    oa::test::Ref self{};
    oa::test::Ref query{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t count{};
    int32_t local0{};
    int32_t local1{};
    int32_t local2{};
    int32_t local3{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into invoke_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& invoke_name_cases = reference_file.cases<InvokeNameCase, 2>("invoke_name");
inline const auto& invoke_name_changes = reference_file.changes<21>("invoke_name");

enum InvokeIndexBuffer : int8_t {
    invoke_index_machine,
    invoke_index_program,
    invoke_index_entries,
    invoke_index_names,
    invoke_index_text,
    invoke_index_code
};

struct InvokeIndexCase {
    oa::test::Ref self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t count{};
    int32_t local0{};
    int32_t local1{};
    int32_t local2{};
    int32_t local3{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into invoke_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& invoke_index_cases = reference_file.cases<InvokeIndexCase, 2>("invoke_index");
inline const auto& invoke_index_changes = reference_file.changes<21>("invoke_index");

enum QueryNameBuffer : int8_t {
    query_name_machine,
    query_name_program,
    query_name_entries,
    query_name_names,
    query_name_text,
    query_name_code,
    query_name_values
};

struct QueryNameCase {
    oa::test::Ref self{};
    oa::test::Ref query{};
    oa::test::Ref a{};
    oa::test::Ref b{};
    oa::test::Ref c{};
    oa::test::Ref d{};
    uint32_t machine_active{};
    int32_t values_words[4]{};
    int32_t result{};
    /// Index into query_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& query_name_cases = reference_file.cases<QueryNameCase, 2>("query_name");
inline const auto& query_name_changes = reference_file.changes<11>("query_name");

enum QueryIndexBuffer : int8_t {
    query_index_machine,
    query_index_program,
    query_index_entries,
    query_index_names,
    query_index_text,
    query_index_code,
    query_index_values
};

struct QueryIndexCase {
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref a{};
    oa::test::Ref b{};
    oa::test::Ref c{};
    oa::test::Ref d{};
    uint32_t machine_active{};
    int32_t values_words[4]{};
    int32_t result{};
    /// Index into query_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& query_index_cases = reference_file.cases<QueryIndexCase, 2>("query_index");
inline const auto& query_index_changes = reference_file.changes<11>("query_index");

enum ScheduleBuffer : int8_t {
    schedule_machine,
    schedule_program,
    schedule_entries,
    schedule_names,
    schedule_text,
    schedule_code
};

struct ScheduleCase {
    oa::test::Ref self{};
    uint32_t elapsed{};
    uint32_t machine_active{};
    /// Index into schedule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& schedule_cases = reference_file.cases<ScheduleCase, 2>("schedule");
inline const auto& schedule_changes = reference_file.changes<17>("schedule");

enum ExecuteBuffer : int8_t {
    execute_machine,
    execute_program,
    execute_entries,
    execute_names,
    execute_text,
    execute_code,
    execute_table,
    execute_strings
};

struct ExecuteCase {
    oa::test::Ref self{};
    uint32_t thread{};
    uint32_t elapsed{};
    uint32_t machine_active{};
    uint32_t code_words[28]{};
    /// Index into execute_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into execute_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExecuteCalled : uint8_t {
    execute_calls_flag,
    execute_calls_sound,
    execute_calls_mission,
    execute_calls_caption,
    execute_calls_piece
};

inline const auto& execute_cases = reference_file.cases<ExecuteCase, 3>("execute");
inline const auto& execute_changes = reference_file.changes<16>("execute");
inline const auto& execute_calls = reference_file.calls<ExecuteCalled, 4, 6>("execute");

enum MotionBuffer : int8_t {
    motion_machine,
    motion_program,
    motion_entries,
    motion_names,
    motion_text,
    motion_code,
    motion_table,
    motion_moves
};

struct MotionCase {
    oa::test::Ref self{};
    uint32_t elapsed{};
    uint32_t machine_active{};
    /// Index into motion_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into motion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MotionCalled : uint8_t {
    motion_calls_position,
    motion_calls_move,
    motion_calls_angle,
    motion_calls_turn
};

inline const auto& motion_cases = reference_file.cases<MotionCase, 3>("motion");
inline const auto& motion_changes = reference_file.changes<5>("motion");
inline const auto& motion_calls = reference_file.calls<MotionCalled, 4, 8>("motion");

enum SaveMachineBuffer : int8_t {
    save_machine_machine,
    save_machine_program,
    save_machine_entries,
    save_machine_names,
    save_machine_text,
    save_machine_code,
    save_machine_table,
    save_machine_moves,
    save_machine_statics,
    save_machine_stream,
    save_machine_payload
};

struct SaveMachineCase {
    oa::test::Ref self{};
    oa::test::Ref stream_arg{};
    uint32_t machine_active{};
    uint32_t stream_size{};
    /// Index into save_machine_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_machine_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveMachineCalled : uint8_t {
    save_machine_calls_visible,
    save_machine_calls_cached,
    save_machine_calls_shaded,
    save_machine_calls_position,
    save_machine_calls_angle
};

inline const auto& save_machine_cases = reference_file.cases<SaveMachineCase, 1>("save_machine");
inline const auto& save_machine_changes = reference_file.changes<124>("save_machine");
inline const auto& save_machine_calls =
    reference_file.calls<SaveMachineCalled, 3, 9>("save_machine");

enum LoadMachineBuffer : int8_t {
    load_machine_machine,
    load_machine_program,
    load_machine_entries,
    load_machine_names,
    load_machine_text,
    load_machine_code,
    load_machine_table,
    load_machine_moves,
    load_machine_statics,
    load_machine_stream,
    load_machine_payload,
    load_machine_scratch
};

struct LoadMachineCase {
    oa::test::Ref self{};
    oa::test::Ref stream_arg{};
    uint32_t machine_active{};
    uint32_t stream_size{};
    uint32_t payload_token{};
    int32_t result{};
    /// Index into load_machine_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_machine_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadMachineCalled : uint8_t {
    load_machine_calls_reserve,
    load_machine_calls_visible,
    load_machine_calls_cached,
    load_machine_calls_shaded,
    load_machine_calls_position,
    load_machine_calls_angle,
    load_machine_calls_release
};

inline const auto& load_machine_cases = reference_file.cases<LoadMachineCase, 4>("load_machine");
inline const auto& load_machine_changes = reference_file.changes<116>("load_machine");
inline const auto& load_machine_calls =
    reference_file.calls<LoadMachineCalled, 4, 11>("load_machine");

enum FailedStartBuffer : int8_t {
    failed_start_machine,
    failed_start_program,
    failed_start_entries,
    failed_start_names,
    failed_start_text,
    failed_start_code,
    failed_start_receiver,
    failed_start_table
};

struct FailedStartCase {
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref callback{};
    uint32_t immediate{};
    uint32_t count{};
    uint32_t local0{};
    uint32_t local1{};
    uint32_t local2{};
    uint32_t local3{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into failed_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FailedStartCalled : uint8_t { failed_start_calls_notify };

inline const auto& failed_start_cases = reference_file.cases<FailedStartCase, 2>("failed_start");
inline const auto& failed_start_calls =
    reference_file.calls<FailedStartCalled, 2, 2>("failed_start");

constexpr const char* names[] = {"Walk", "WalkFast", "Walk"};
constexpr char queries[][12] = {"Walk", "WalkFast", "Walk", "walk", "Wal"};

// clang-format off
enum ScriptEventBuffer : int8_t { script_event_unit, script_event_machine, script_event_program, script_event_entries, script_event_names, script_event_text, script_event_code };

struct ScriptEventCase {
    oa::test::Ref actor{};
    oa::test::Ref query{};
    uint32_t machine_active{};
    /// Index into script_event_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScriptEventCalled : uint8_t { script_event_calls_send };

inline const auto& script_event_cases = reference_file.cases<ScriptEventCase, 5>("script_event");
inline const auto& script_event_calls = reference_file.calls<ScriptEventCalled, 7, 5>("script_event");

// clang-format on

/// Checks the complete script announcement, including absent and duplicate names.
void check_script_events() {
    struct Sent {
        uint32_t count{};
        uint32_t actor{};
        int32_t words[6]{};
    };

    for (const auto& row : script_event_cases) {
        Sent sent{};
        oa::kingdoms::sim::orders::OrderQueueHooks hooks{};
        hooks.context = &sent;
        hooks.send_script_call = [](void* context,
                                    uint32_t actor,
                                    int32_t index,
                                    int32_t count,
                                    int32_t a,
                                    int32_t b,
                                    int32_t c,
                                    int32_t d) {
            auto& out = *static_cast<Sent*>(context);
            out = {out.count + 1, actor, {index, count, a, b, c, d}};
        };
        constexpr uint32_t unit = 73;
        const auto query = static_cast<size_t>(row.query.offset) / sizeof(queries[0]);
        machine::post_script_event(
            unit + static_cast<uint32_t>(row.actor.offset), names, queries[query], hooks
        );
        OA_CHECK(sent.count == row.call_count);
        const auto& call = script_event_calls[row.first_call];
        OA_CHECK(call.called == script_event_calls_send);
        OA_CHECK(call.argument_count == std::size(sent.words) + 1);
        OA_CHECK(call.arguments[0].buffer == script_event_unit);
        OA_CHECK(sent.actor == unit + call.arguments[0].offset);
        for (size_t i = 0; i < std::size(sent.words); ++i)
            OA_CHECK(static_cast<uint32_t>(sent.words[i]) == call.arguments[i + 1].offset);
    }
}

constexpr uint32_t entries[] = {0, 1, 0};
constexpr uint32_t returns[] = {0x10065000, 0x10065000};
constexpr state::MachineLayout layout{machine::thread_count};
constexpr std::size_t core_bytes = 2632;
constexpr std::size_t live_threads_begin = 32;
constexpr std::size_t live_motion_flag = 28;
constexpr std::size_t live_axis_data = 4;

using Bytes = std::vector<uint8_t>;

/// Encodes the current state with the same layout used for a saved script.
Bytes encode_machine(const state::State& saved) {
    Bytes bytes(core_bytes + saved.statics.size() * 4 + saved.pieces.size() * 108);
    OA_CHECK(
        state::encode_layout(
            bytes,
            saved.script_identity_token,
            saved.contexts,
            saved.active_context_count,
            saved.statics,
            saved.pieces,
            layout
        ) == state::LayoutStatus::ok
    );
    return bytes;
}

/// Sets up the occupied prefix and the zero-filled free slots of a case.
state::State initial_state(uint32_t active) {
    state::State initial;
    initial.contexts.resize(16);
    initial.active_context_count = active;
    for (std::size_t i = 0; i < 16; ++i) {
        auto& thread = initial.contexts[i];
        if (i < active) {
            thread.execution_state = 0x01000000;
            thread.signal_mask = 1;
        } else {
            thread.stack_pointer = 0;
        }
    }
    return initial;
}

/// Places a live thread or active-count byte in the saved layout.
void set_thread_byte(Bytes& expected, uint32_t offset, uint8_t value) {
    expected.at(offset - live_threads_begin + state::layout::contexts_offset) = value;
}

/// Checks the entire thread bank, including stopped threads and unused locals.
void check_threads(
    const vm::Vm& instance, const auto& test, const auto& changes, std::span<int32_t> locals = {}
) {
    auto expected = encode_machine(initial_state(test.machine_active));
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == test.self.buffer) {
            set_thread_byte(expected, change.offset, change.value);
        } else {
            auto& word = locals[change.offset / 4];
            const auto shift = 8 * (change.offset % 4);
            word = vm::as_signed(
                (vm::as_unsigned(word) & ~(255U << shift)) | (uint32_t(change.value) << shift)
            );
        }
    }
    const auto saved = instance.export_state(0);
    OA_CHECK(saved.ok());
    if (saved.ok())
        OA_CHECK(encode_machine(*saved.state) == expected);
}

/// Looks up the requested name or uses the supplied index directly.
int32_t script_index(const auto& test) {
    if constexpr (requires { test.query; })
        return vm::find_script(
            names, queries[static_cast<std::size_t>(test.query.offset) / sizeof(queries[0])]
        );
    else
        return test.index;
}

/// Checks allocation, four-local calls, immediate execution and synchronous writeback.
void check_start(const auto& cases, const auto& changes) {
    constexpr uint32_t query_code[] = {
        0x10021002, 1, 0x10023002, 0, 0x10021001, 107, 0x10023002, 2, 0x10065000
    };
    for (const auto& test : cases) {
        vm::Program program{returns, entries};
        if constexpr (requires { test.values_words; })
            program.code = query_code;
        if constexpr (requires { test.machine_program; }) {
            if (test.machine_program.buffer < 0)
                program = {};
        }
        vm::Vm instance(program, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(initial_state(test.machine_active)));
        const auto index = static_cast<uint32_t>(script_index(test));
        if constexpr (requires { test.values_words; }) {
            auto values = std::to_array(test.values_words);
            auto expected = values;
            const auto pointer = [&](const auto& ref) -> int32_t* {
                return ref.buffer < 0 ? nullptr
                                      : &values.at(static_cast<std::size_t>(ref.offset) / 4);
            };
            const auto result = instance.query(
                index, {pointer(test.a), pointer(test.b), pointer(test.c), pointer(test.d)}
            );
            OA_CHECK(result.ok() == (test.result != 0));
            check_threads(instance, test, changes, expected);
            OA_CHECK(values == expected);
        } else {
            const auto result = [&] {
                if constexpr (requires { test.count; })
                    return instance.start_parameterized(
                        index, {test.local0, test.local1, test.local2, test.local3}, test.count
                    );
                else
                    return instance.start(index);
            }();
            if constexpr (requires { test.immediate; }) {
                OA_CHECK(result.ok() == (test.result != 0));
                if (result.ok() && test.immediate != 0)
                    OA_CHECK(instance.tick(0).ok());
            } else {
                OA_CHECK((result.ok() ? static_cast<int32_t>(result.context) : -1) == test.result);
            }
            check_threads(instance, test, changes);
        }
    }
}

/// Supplies the two slots used to attach the interpreter to a Kingdoms unit.
struct ScriptUnits {
    oa::kingdoms::KingdomsUnit* units{};
    uint32_t unit_slot_count{};
};

/// Checks that a missing function and an occupied final slot each notify the caller once.
void check_failed_starts() {
    for (const auto& test : failed_start_cases) {
        vm::Vm instance(vm::Program{returns, entries}, machine::profile(30, {}));
        const auto initial = initial_state(test.machine_active);
        OA_CHECK(!instance.import_state(initial));
        oa::kingdoms::KingdomsUnit units[2]{};
        ScriptUnits world{units, 2};
        OA_CHECK(us::unit_script_attach(&world, &units[1], &instance, names, {}, vm::find_script));
        const us::ScriptArgs args{
            {vm::as_signed(test.local0),
             vm::as_signed(test.local1),
             vm::as_signed(test.local2),
             vm::as_signed(test.local3)},
            test.count
        };
        std::vector<int32_t> results;
        const auto run = test.immediate != 0 ? us::ScriptRun::immediate : us::ScriptRun::deferred;
        const auto status = us::unit_script_call_index<vm::Vm>(
            &world, &units[1], test.index, args, run, [&](int32_t value) {
                results.push_back(value);
            }
        );
        us::unit_script_detach(&world, &units[1], &instance);
        OA_CHECK((status == us::ScriptCallStatus::started) == (test.result != 0));
        OA_CHECK(results.size() == test.call_count);
        for (std::size_t i = 0; i < test.call_count; ++i) {
            const auto& call = failed_start_calls[test.first_call + i];
            OA_CHECK(call.called == failed_start_calls_notify);
            OA_CHECK(call.arguments[0].buffer == test.callback.buffer);
            OA_CHECK(results.at(i) == call.arguments[1].offset);
        }
        const auto saved = instance.export_state(0);
        OA_CHECK(saved.ok() && *saved.state == initial);
    }
}

/// Exercises a full machine and a tick with no active threads.
void check_schedule() {
    for (const auto& test : schedule_cases) {
        vm::Vm instance(vm::Program{returns, entries}, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(initial_state(test.machine_active)));
        OA_CHECK(instance.tick(test.elapsed).ok());
        check_threads(instance, test, schedule_changes);
    }
}

enum class Op {
    reserve,
    flag,
    sound,
    mission,
    caption,
    piece,
    position,
    move,
    angle,
    turn,
    visible,
    cached,
    shaded
};

struct Event {
    Op op{};
    std::vector<int64_t> args{};
    int64_t result{};
};

/// Checks the order, operands and results of the operations on the host.
void check_events(
    const std::vector<Event>& seen,
    const auto& calls,
    const auto& test,
    std::initializer_list<Op> operations,
    std::size_t skip = 0
) {
    OA_CHECK(seen.size() + 2 * skip == test.call_count);
    if (seen.size() + 2 * skip != test.call_count)
        return;
    for (std::size_t i = 0; i < seen.size(); ++i) {
        const auto& call = calls[test.first_call + skip + i];
        const auto& event = seen[i];
        OA_CHECK(call.arguments[0].buffer == test.self.buffer);
        OA_CHECK(event.op == operations.begin()[call.called]);
        OA_CHECK(event.result == call.result.offset);
        OA_CHECK(event.args.size() + 1 == call.argument_count);
        for (std::size_t j = 0; j < event.args.size() && j + 1 < call.argument_count; ++j)
            OA_CHECK(event.args[j] == call.arguments[j + 1].offset);
    }
}

struct PieceHost final : vm::Host {
    mutable std::vector<Event> events{};
    state::PieceRecord piece{};

    int32_t piece_position(uint32_t p, uint32_t axis) const override {
        const auto value = piece.axes.at(axis).position;
        events.push_back({Op::position, {p, axis}, value});
        return value;
    }

    int32_t piece_angle(uint32_t p, uint32_t axis) const override {
        const auto value = piece.axes.at(axis).angle;
        events.push_back({Op::angle, {p, axis}, value});
        return vm::as_signed(value);
    }

    uint32_t piece_visible(uint32_t p) const override {
        events.push_back({Op::visible, {p}, piece.visible});
        return piece.visible;
    }

    uint32_t piece_cached(uint32_t p) const override {
        events.push_back({Op::cached, {p}, piece.cached});
        return piece.cached;
    }

    uint32_t piece_shaded(uint32_t p) const override {
        events.push_back({Op::shaded, {p}, piece.shaded});
        return piece.shaded;
    }

    void set_piece_position(uint32_t p, uint32_t axis, int32_t value) override {
        events.push_back({Op::move, {p, axis, value}});
        piece.axes.at(axis).position = value;
    }

    void set_piece_angle(uint32_t p, uint32_t axis, uint32_t value) override {
        events.push_back({Op::turn, {p, axis, value}});
        piece.axes.at(axis).angle = value;
    }

    void set_piece_visible(uint32_t p, uint32_t value) override {
        events.push_back({Op::visible, {p, value}});
        piece.visible = value;
    }

    void set_piece_cached(uint32_t p, uint32_t value) override {
        events.push_back({Op::cached, {p, value}});
        piece.cached = value;
    }

    void set_piece_shaded(uint32_t p, uint32_t value) override {
        events.push_back({Op::shaded, {p, value}});
        piece.shaded = value;
    }

    void dont_shadow(uint32_t p) override { events.push_back({Op::flag, {p, 0}}); }

    void emit_sfx(uint32_t, int32_t) override { OA_CHECK(false); }

    void explode(uint32_t, int32_t) override { OA_CHECK(false); }

    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override {
        OA_CHECK(false);
        return 0;
    }

    void set_unit_value(int32_t, int32_t) override { OA_CHECK(false); }

    void attach_unit(int32_t, int32_t, int32_t) override { OA_CHECK(false); }

    void drop_unit(int32_t) override { OA_CHECK(false); }

    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override { OA_CHECK(false); }

    uint32_t is_carrying_unit(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }

    uint32_t carrier_unit_id() override {
        OA_CHECK(false);
        return 0;
    }

    uint32_t random_bounded(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }
};

constexpr std::array<int32_t, 2> strings{111, 222};

/// Runs the extra instructions, a bad word and a timed sleep in the final thread.
void check_execution() {
    for (const auto& test : execute_cases) {
        PieceHost host;
        vm::MachineHooks hooks;
        hooks.context = &host;
        hooks.set_piece_flag = [](void* context, uint32_t piece, int32_t on) {
            static_cast<PieceHost*>(context)->events.push_back({Op::flag, {piece, on}});
        };
        hooks.play_sound = [](void* context, uint32_t sound, int32_t volume) -> int32_t {
            static_cast<PieceHost*>(context)->events.push_back(
                {Op::sound, {strings.at(sound), volume}, 47}
            );
            return 47;
        };
        hooks.mission_command = [](void* context,
                                   uint32_t command,
                                   const uint32_t* args,
                                   std::size_t count) -> int32_t {
            OA_CHECK(count == 2);
            if (count == 2) {
                OA_CHECK(vm::as_signed(args[0]) == -3);
                OA_CHECK(args[1] == 47);
            }
            static_cast<PieceHost*>(context)->events.push_back(
                {Op::mission, {strings.at(command), static_cast<int64_t>(count), 0}, 82}
            );
            return 82;
        };
        hooks.piece_and_string = [](void* context, uint32_t piece, uint32_t string) {
            static_cast<PieceHost*>(context)->events.push_back(
                {Op::caption, {piece, strings.at(string)}}
            );
        };
        hooks.piece_query = [](void* context, uint32_t piece) -> int32_t {
            static_cast<PieceHost*>(context)->events.push_back({Op::piece, {piece}, 99});
            return 99;
        };
        vm::Vm instance(vm::Program{test.code_words, entries}, host, machine::profile(30, hooks));
        OA_CHECK(!instance.import_state(initial_state(test.machine_active)));
        OA_CHECK(instance.tick_context(test.thread, test.elapsed).ok());
        check_events(
            host.events,
            execute_calls,
            test,
            {Op::flag, Op::sound, Op::mission, Op::caption, Op::piece}
        );
        check_threads(instance, test, execute_changes);
    }
}

/// Checks positions, wrapped angles and speed changes for a moving piece.
void check_motion() {
    for (const auto& test : motion_cases) {
        PieceHost host;
        auto initial = initial_state(test.machine_active);
        initial.pieces.resize(1);
        auto& axis = initial.pieces[0].axes[0];
        axis = {20, 3, 4, 2, 5, 1, 11, 65530};
        vm::Vm instance(vm::Program{returns, entries, 0, 1}, host, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(initial));
        host.events.clear();
        OA_CHECK(instance.tick(test.elapsed).ok());
        check_events(
            host.events, motion_calls, test, {Op::position, Op::move, Op::angle, Op::turn}
        );
        auto expected = encode_machine(initial);
        bool active = true;
        for (const auto& change :
             std::span(motion_changes).subspan(test.first_change, test.change_count)) {
            if (change.buffer == motion_machine || change.offset == 0) {
                active = change.value != 0;
            } else {
                expected.at(core_bytes + change.offset - live_axis_data) = change.value;
            }
        }
        const auto saved = instance.export_state(0);
        OA_CHECK(saved.ok());
        if (!saved.ok())
            continue;
        const auto actual = encode_machine(*saved.state);
        constexpr auto motion_bytes = 18 * 4;
        OA_CHECK(
            std::equal(
                expected.begin() + core_bytes,
                expected.begin() + core_bytes + motion_bytes,
                actual.begin() + core_bytes
            )
        );
        const auto& after = saved.state->pieces[0].axes[0];
        OA_CHECK((after.move_speed_per_tick != 0 || after.turn_speed_per_tick != 0) == active);
    }
}

/// Reconstructs the recorded payload, with zeroes in every unwritten byte.
Bytes saved_bytes(const SaveMachineCase& test) {
    Bytes bytes(test.stream_size);
    for (const auto& change :
         std::span(save_machine_changes).subspan(test.first_change, test.change_count)) {
        OA_CHECK(change.buffer == save_machine_payload);
        bytes.at(change.offset) = change.value;
    }
    return bytes;
}

/// Saves a live thread with a callback, a static and all three piece axes.
void check_save() {
    for (const auto& test : save_machine_cases) {
        PieceHost host;
        vm::Vm instance(vm::Program{returns, entries, 1, 1}, host, machine::profile(30, {}));
        auto initial = initial_state(15);
        initial.statics = {123};
        initial.pieces.resize(1);
        auto& piece = initial.pieces[0];
        piece.visible = 1;
        piece.shaded = 1;
        piece.axes[0] = {1, 4, 7, 10, 13, 16, 11, 14};
        piece.axes[1] = {2, 5, 8, 11, 14, 17, 12, 15};
        piece.axes[2] = {3, 6, 9, 12, 15, 18, 13, 16};
        OA_CHECK(!instance.import_state(initial));
        host.events.clear();
        constexpr int32_t args[] = {73};
        OA_CHECK(instance.start(1, args, [](int32_t) { OA_CHECK(false); }).context == 15);
        const auto saved = instance.export_state(777);
        OA_CHECK(saved.ok());
        check_events(
            host.events,
            save_machine_calls,
            test,
            {Op::visible, Op::cached, Op::shaded, Op::position, Op::angle}
        );
        if (!saved.ok())
            continue;
        OA_CHECK(saved.state->active_context_count == test.machine_active);
        OA_CHECK(encode_machine(*saved.state) == saved_bytes(test));
    }
}

/// Checks length and identity rejection, discarded callbacks and the restored piece.
void check_load() {
    for (const auto& test : load_machine_cases) {
        auto input = saved_bytes(save_machine_cases[0]);
        input.resize(test.stream_size);
        for (unsigned i = 0; i < 4; ++i)
            input.at(i) = static_cast<uint8_t>(test.payload_token >> (8 * i));
        const auto callback =
            state::layout::context_word_offset(15, state::layout::ContextWord::return_callback);
        input.at(callback) = 99;
        auto decoded = initial_state(0);
        decoded.statics.resize(1);
        decoded.pieces.resize(1);
        const auto status = state::decode_layout(
            input,
            777,
            decoded.script_identity_token,
            decoded.contexts,
            decoded.active_context_count,
            decoded.statics,
            decoded.pieces,
            layout
        );
        OA_CHECK((status == state::LayoutStatus::ok) == (test.result != 0));
        if (status != state::LayoutStatus::ok) {
            OA_CHECK(test.change_count == 0 && test.call_count == 0);
            continue;
        }
        PieceHost host;
        vm::Vm instance(vm::Program{returns, entries, 1, 1}, host, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(decoded));
        // The outer two calls acquire and release temporary storage.
        check_events(
            host.events,
            load_machine_calls,
            test,
            {Op::reserve, Op::visible, Op::cached, Op::shaded, Op::move, Op::turn},
            1
        );
        const auto restored = instance.export_state(777);
        OA_CHECK(restored.ok());
        if (!restored.ok())
            continue;
        const auto bytes = encode_machine(*restored.state);
        OA_CHECK(bytes == saved_bytes(save_machine_cases[0]));
        for (const auto& change :
             std::span(load_machine_changes).subspan(test.first_change, test.change_count)) {
            if (change.buffer == load_machine_machine && change.offset != live_motion_flag) {
                OA_CHECK(
                    bytes.at(change.offset - live_threads_begin + state::layout::contexts_offset) ==
                    change.value
                );
            } else if (
                change.buffer == load_machine_statics ||
                (change.buffer == load_machine_moves && change.offset != 0)
            ) {
                OA_CHECK(bytes.at(core_bytes + change.offset) == change.value);
            } else {
                host.events.clear();
                OA_CHECK(instance.tick(1).ok());
                OA_CHECK((!host.events.empty()) == (change.value != 0));
            }
        }
    }
}

} // namespace

void check_machine() {
    check_script_events();
    const auto settings = machine::profile(30, {});
    OA_CHECK(settings.thread_count == 16);
    OA_CHECK(settings.time_scale == 30);
    OA_CHECK(settings.last_unit_value == 46);
    OA_CHECK(machine::piece_flag == 0x10009000U);
    OA_CHECK(machine::shift_left == 0x10039000U);
    OA_CHECK(machine::arithmetic_shift_right == 0x1003a000U);
    OA_CHECK(machine::signed_remainder == 0x1003b000U);
    OA_CHECK(machine::play_sound == 0x10072000U);
    OA_CHECK(machine::mission_command == 0x10073000U);
    OA_CHECK(machine::piece_string == 0x10074000U);
    OA_CHECK(machine::piece_query == 0x10075000U);
    for (const auto& test : lookup_cases)
        OA_CHECK(script_index(test) == test.result);
    check_start(claim_name_cases, claim_name_changes);
    check_start(claim_index_cases, claim_index_changes);
    check_start(start_name_cases, start_name_changes);
    check_start(start_index_cases, start_index_changes);
    check_start(invoke_name_cases, invoke_name_changes);
    check_start(invoke_index_cases, invoke_index_changes);
    check_start(query_name_cases, query_name_changes);
    check_start(query_index_cases, query_index_changes);
    check_failed_starts();
    check_schedule();
    check_execution();
    check_motion();
    check_save();
    check_load();
}
