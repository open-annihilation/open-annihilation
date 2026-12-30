// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint tests, order targets, command rectangles, reclaim points and squad slots.

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <string>
#include <type_traits>
#include <cstdint>
#include <cstring>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;
namespace map = oa::kingdoms::sim::map;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/placement_test.txt"
};

enum KeepSeekBuffer : int8_t { keep_seek_goal };

struct KeepSeekCase {
    const char* name{};
    oa::test::Ref self{};
    uint16_t goal_flags{};
    int32_t result{};
};

inline const auto& keep_seek_cases = reference_file.cases<KeepSeekCase, 2>("keep_seek");

enum BaseGoalBuffer : int8_t { base_goal_goal };

struct BaseGoalCase {
    oa::test::Ref goal_ref{};
    uint32_t order{};
    oa::test::Ref result{};
    /// Index into base_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& base_goal_cases = reference_file.cases<BaseGoalCase, 2>("base_goal");
inline const auto& base_goal_changes = reference_file.changes<8>("base_goal");

enum BindSeekBuffer : int8_t { bind_seek_goal, bind_seek_sink };

struct BindSeekCase {
    oa::test::Ref goal_ref{};
    uint32_t unit{};
    oa::test::Ref sink_ref{};
    oa::test::Ref result{};
    /// Index into bind_seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindSeekCalled : uint8_t { bind_seek_calls_get };

inline const auto& bind_seek_cases = reference_file.cases<BindSeekCase, 2>("bind_seek");
inline const auto& bind_seek_changes = reference_file.changes<70>("bind_seek");
inline const auto& bind_seek_calls = reference_file.calls<BindSeekCalled, 2, 15>("bind_seek");

enum CommandAreaBuffer : int8_t { command_area_rect };

struct CommandAreaCase {
    oa::test::Ref rect_ref{};
    int32_t x{};
    int32_t y{};
    int32_t rect_origin[2]{};
    int32_t rect_pad[2]{};
    int32_t rect_extent[2]{};
    uint32_t result{};
};

inline const auto& command_area_cases = reference_file.cases<CommandAreaCase, 12>("command_area");

enum FreeSeekBuffer : int8_t { free_seek_goal, free_seek_sink };

struct FreeSeekCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref sink_ref{};
    oa::test::Ref result{};
    /// Index into free_seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FreeSeekCalled : uint8_t { free_seek_calls_get };

inline const auto& free_seek_cases = reference_file.cases<FreeSeekCase, 2>("free_seek");
inline const auto& free_seek_changes = reference_file.changes<62>("free_seek");
inline const auto& free_seek_calls = reference_file.calls<FreeSeekCalled, 2, 15>("free_seek");

enum LoadSeekBuffer : int8_t { load_seek_goal, load_seek_stream };

struct LoadSeekCase {
    oa::test::Ref goal_ref{};
    uint32_t order{};
    oa::test::Ref stream_ref{};
    uint32_t key{};
    oa::test::Ref result{};
    /// Index into load_seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadSeekCalled : uint8_t {
    load_seek_calls_open,
    load_seek_calls_mark,
    load_seek_calls_read,
    load_seek_calls_resolve
};

using LoadSeekCall = oa::test::Call<LoadSeekCalled, 3>;

inline const auto& load_seek_cases = reference_file.cases<LoadSeekCase, 4>("load_seek");
inline const auto& load_seek_changes = reference_file.changes<88>("load_seek");
inline const auto& load_seek_calls = reference_file.calls<LoadSeekCalled, 3, 14>("load_seek");

enum PackSeekBuffer : int8_t { pack_seek_goal, pack_seek_sink };

struct PackSeekCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref sink_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    /// Index into pack_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PackSeekCalled : uint8_t { pack_seek_calls_put };

using PackSeekCall = oa::test::Call<PackSeekCalled, 3>;

inline const auto& pack_seek_cases = reference_file.cases<PackSeekCase, 2>("pack_seek");
inline const auto& pack_seek_calls = reference_file.calls<PackSeekCalled, 3, 15>("pack_seek");

enum RequestHeadingBuffer : int8_t { request_heading_goal };

struct RequestHeadingCase {
    oa::test::Ref goal_ref{};
    uint16_t angle{};
    uint16_t goal_flags{};
    uint16_t goal_heading{};
    /// Index into request_heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& request_heading_cases =
    reference_file.cases<RequestHeadingCase, 3>("request_heading");
inline const auto& request_heading_changes = reference_file.changes<7>("request_heading");

enum SaveSeekBuffer : int8_t { save_seek_goal, save_seek_stream, save_seek_unit };

struct SaveSeekCase {
    oa::test::Ref goal_ref{};
    uint32_t unused{};
    oa::test::Ref stream_ref{};
    uint32_t key{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    uint16_t goal_hold{};
    uint16_t goal_tail{};
    oa::test::Ref goal_unit{};
    uint16_t unit_slot{};
    uint32_t unit_flags{};
    uint32_t result{};
    /// Index into save_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveSeekCalled : uint8_t { save_seek_calls_open, save_seek_calls_mark, save_seek_calls_write };

inline const auto& save_seek_cases = reference_file.cases<SaveSeekCase, 3>("save_seek");
inline const auto& save_seek_calls = reference_file.calls<SaveSeekCalled, 3, 9>("save_seek");

enum TurnStepBuffer : int8_t {
    turn_step_goal,
    turn_step_out,
    turn_step_unit,
    turn_step_motion,
    turn_step_definition
};

struct TurnStepCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref out_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    oa::test::Ref goal_unit{};
    oa::test::Ref unit_motion{};
    oa::test::Ref unit_definition{};
    uint16_t definition_rate{};
    int32_t result{};
    /// Index into turn_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& turn_step_cases = reference_file.cases<TurnStepCase, 2>("turn_step");
inline const auto& turn_step_changes = reference_file.changes<34>("turn_step");

namespace bank = oa::data::save_bank;
namespace movement = oa::kingdoms::sim::movement;

template <class T>
auto bytes_of(const T& value) {
    return std::bit_cast<std::array<uint8_t, sizeof(T)>>(value);
}

template <class T, class Case, class Changes>
void check_record(
    const T& before, const T& after, const Case& c, const Changes& changes, int buffer
) {
    auto expected = bytes_of(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer)
            expected.at(change.offset) = change.value;
    }
    OA_CHECK(bytes_of(after) == expected);
}

struct GuardedSeek {
    SeekGoal goal{};
    uint32_t guard{};
};

GuardedSeek initial_seek() {
    std::array<uint8_t, 48> bytes{};
    bytes.fill(0xa5);
    auto record = std::bit_cast<GuardedSeek>(bytes);
    record.goal.owner.kind = 3;
    return record;
}

map::CellPoint coordinates(const int32_t (&v)[3]) {
    return {v[0], v[1], v[2]};
}

void test_goal_fields() {
    for (const auto& c : base_goal_cases) {
        std::array<uint8_t, 54> bytes{};
        bytes.fill(0xa5);
        auto goal = std::bit_cast<OrderTarget>(bytes);
        auto before = goal;
        before.owner.kind = 1;
        auto& result = order_target_base(goal.owner, c.order);
        OA_CHECK(c.result.buffer == base_goal_goal && &result == &goal.owner);
        check_record(before, goal, c, base_goal_changes, base_goal_goal);
    }
    for (const auto& c : request_heading_cases) {
        SeekGoal goal{};
        goal.flags = c.goal_flags;
        goal.heading = c.goal_heading;
        const auto before = goal;
        seek_goal_set_heading(goal, c.angle);
        check_record(before, goal, c, request_heading_changes, request_heading_goal);
    }
    for (const auto& c : command_area_cases) {
        CommandArea rect{};
        rect.origin_x = c.rect_origin[0];
        rect.origin_y = c.rect_origin[1];
        rect.pad_x = c.rect_pad[0];
        rect.pad_y = c.rect_pad[1];
        rect.extent_x = c.rect_extent[0];
        rect.extent_y = c.rect_extent[1];
        OA_CHECK(command_rect_contains(rect, c.x, c.y) == c.result);
    }
}

void test_turns() {
    struct Flight {
        KingdomsUnit unit{};
        KingdomsUnitDef def{};
        movement::Motion motion{};
    };

    for (const auto& c : turn_step_cases) {
        Flight flight{};
        flight.unit.def = c.unit_definition.buffer;
        flight.unit.motion = c.unit_motion.buffer;
        flight.def.turn_rate = c.definition_rate;
        FlyingGoalHooks tables{};
        tables.context = &flight;
        tables.unit = [](void* ctx, oa_ref32 ref) -> KingdomsUnit& {
            OA_CHECK(ref == turn_step_unit);
            return static_cast<Flight*>(ctx)->unit;
        };
        tables.definition = [](void* ctx, oa_ref32 ref) -> const KingdomsUnitDef& {
            OA_CHECK(ref == turn_step_definition);
            return static_cast<Flight*>(ctx)->def;
        };
        tables.motion = [](void* ctx, oa_ref32 ref) -> const movement::Motion& {
            OA_CHECK(ref == turn_step_motion);
            return static_cast<Flight*>(ctx)->motion;
        };
        KingdomsOrder order{};
        order.bound = c.goal_unit.buffer;
        SeekGoal goal{};
        air_goal_seek(goal, order, coordinates(c.goal_point), coordinates(c.goal_step));
        seek_goal_set_heading(goal, c.goal_heading);
        OA_CHECK(goal.flags == c.goal_flags && goal.point.x == 100);
        const auto before = goal;
        map::CellPoint out{};
        OA_CHECK(air_goal_step(goal, out, tables) == c.result);
        check_record(before, goal, c, turn_step_changes, turn_step_goal);
        check_record(map::CellPoint{}, out, c, turn_step_changes, turn_step_out);
        OA_CHECK(goal.step.y == 0);
        if (c.definition_rate == 0)
            OA_CHECK(goal.step.x == 100000 && goal.step.z == -300000);
        else
            OA_CHECK(goal.step.x == 70113 && goal.step.z == -308357);
    }
}

struct Account {
    bank::Bank saved{};

    Account() {
        bank::bank_init(&saved);
        OA_CHECK(bank::bank_reset(&saved));
        OA_CHECK(!bank::bank_open_account(&saved, "goals"));
    }

    ~Account() { bank::bank_destroy(&saved); }

    Account(const Account&) = delete;
    Account& operator=(const Account&) = delete;
};

void test_saved_goals() {
    for (const auto& c : load_seek_cases) {
        Account account;
        auto& saved = account.saved;
        const auto* calls = load_seek_calls + c.first_call;
        OA_CHECK(calls[0].called == load_seek_calls_open && calls[0].arguments[1].offset == c.key);
        OA_CHECK(calls[1].called == load_seek_calls_mark && calls[1].arguments[1].offset == 0);
        OA_CHECK(calls[2].called == load_seek_calls_read && calls[2].arguments[2].offset == 42);
        const auto count = static_cast<uint32_t>(calls[2].result.offset);
        const auto name = std::to_string(c.key);
        const SeekGoalImage image{
            {'i', 'g', 'n', 'o', 'r', 'e', 'd', '!'},
            199,
            0x3457,
            {111, -222, 333},
            {444, 555, -666},
            0x3232,
            0xabcd,
            0xdcba
        };
        bank::bank_open_blob_name(&saved, name.c_str());
        if (count != 0)
            OA_CHECK(bank::bank_blob_write(&saved, &image, count) == count);
        bank::bank_open_blob_name(&saved, "other");

        struct Lookup {
            bank::Bank* saved{};
            const LoadSeekCall* resolve{};
            uint32_t seen{};
        } lookup{&saved, c.call_count == 4 ? calls + 3 : nullptr};

        PlacementHooks hooks{};
        hooks.context = &lookup;
        hooks.unit_from_word = [](void* ctx, uint32_t word, bank::Bank& source) -> oa_ref32 {
            auto& state = *static_cast<Lookup*>(ctx);
            ++state.seen;
            OA_CHECK(state.saved == &source && state.resolve != nullptr);
            if (!state.resolve)
                return 0;
            const auto& call = *state.resolve;
            OA_CHECK(call.called == load_seek_calls_resolve && call.arguments[0].offset == word);
            OA_CHECK(call.arguments[1].buffer == load_seek_stream);
            return static_cast<oa_ref32>(call.result.offset);
        };
        KingdomsOrder order{};
        order.self = c.order;
        auto record = initial_seek();
        const auto before = record;
        record.goal.owner.kind = 0;
        auto& result = seek_goal_read(record.goal, order, saved, name.c_str(), hooks);
        OA_CHECK(&result == &record.goal && c.result.buffer == load_seek_goal);
        OA_CHECK(lookup.seen + 3 == c.call_count);
        check_record(before, record, c, load_seek_changes, load_seek_goal);
    }

    // Complete images written to the bank, including the zero prefix.
    using Image = std::array<uint8_t, 42>;
    constexpr Image written[] = {
        {0x0, 0x0, 0x0,  0x0,  0x0,  0x0,  0x0,  0x0, 0xc7, 0x1, 0x5b, 0x5a, 0x64, 0x0,
         0x0, 0x0, 0x44, 0xfd, 0xff, 0xff, 0x20, 0x3, 0x0,  0x0, 0x92, 0x4d, 0xff, 0xff,
         0x0, 0x0, 0x0,  0x0,  0x4e, 0x61, 0xbc, 0x0, 0x41, 0x1, 0xf3, 0xb1, 0xfe, 0xff},
        {0x0, 0x0, 0x0,  0x0,  0x0,  0x0,  0x0,  0x0, 0x0,  0x0, 0x5b, 0x5a, 0x64, 0x0,
         0x0, 0x0, 0x44, 0xfd, 0xff, 0xff, 0x20, 0x3, 0x0,  0x0, 0x92, 0x4d, 0xff, 0xff,
         0x0, 0x0, 0x0,  0x0,  0x4e, 0x61, 0xbc, 0x0, 0x41, 0x1, 0xf3, 0xb1, 0xfe, 0xff},
        {0x0, 0x0, 0x0,  0x0,  0x0,  0x0,  0x0,  0x0, 0x0,  0x0, 0x5b, 0x5a, 0x64, 0x0,
         0x0, 0x0, 0x44, 0xfd, 0xff, 0xff, 0x20, 0x3, 0x0,  0x0, 0x92, 0x4d, 0xff, 0xff,
         0x0, 0x0, 0x0,  0x0,  0x4e, 0x61, 0xbc, 0x0, 0x41, 0x1, 0xf3, 0xb1, 0xfe, 0xff}
    };
    for (const auto& c : save_seek_cases) {
        Account account;
        auto& saved = account.saved;
        const auto* calls = save_seek_calls + c.first_call;
        OA_CHECK(
            c.call_count == 3 && calls[0].called == save_seek_calls_open &&
            calls[0].arguments[1].offset == c.key
        );
        OA_CHECK(calls[1].called == save_seek_calls_mark && calls[1].arguments[1].offset == 0);
        OA_CHECK(calls[2].called == save_seek_calls_write && calls[2].arguments[2].offset == 42);
        const auto name = std::to_string(c.key);
        bank::bank_open_blob_name(&saved, name.c_str());
        const uint8_t old = 0x55;
        OA_CHECK(bank::bank_blob_write(&saved, &old, 1) == 1);
        bank::bank_open_blob_name(&saved, "other");
        KingdomsUnit unit{};
        unit.slot_index = c.unit_slot;
        unit.flags = c.unit_flags;
        PlacementHooks hooks{};
        hooks.context = &unit;
        hooks.unit = [](void* ctx, oa_ref32 ref) -> const KingdomsUnit& {
            OA_CHECK(ref == save_seek_unit);
            return *static_cast<KingdomsUnit*>(ctx);
        };
        SeekGoal goal{};
        goal.flags = c.goal_flags;
        goal.point = coordinates(c.goal_point);
        goal.step = coordinates(c.goal_step);
        goal.heading = c.goal_heading;
        goal.hold = c.goal_hold;
        goal.carried_after_heading = c.goal_tail;
        goal.unit = c.goal_unit.buffer == save_seek_unit ? save_seek_unit : 0;
        const auto before = bytes_of(goal);
        OA_CHECK(seek_goal_write(goal, saved, name.c_str(), hooks) == c.result);
        OA_CHECK(bytes_of(goal) == before);
        OA_CHECK(bank::bank_open_blob_name(&saved, name.c_str()));
        OA_CHECK(bank::bank_blob_size(&saved) == 42);
        bank::bank_blob_seek(&saved, 0);
        Image image{};
        OA_CHECK(bank::bank_blob_read(&saved, image.data(), 42) == 42);
        OA_CHECK(image == written[&c - save_seek_cases]);
    }
}

template <class Call>
struct BitCalls {
    const Call* next{};
    const Call* end{};

    static uint32_t read(void* ctx, void* reader, int32_t width) {
        auto& fixture = *static_cast<BitCalls*>(ctx);
        OA_CHECK(reader == ctx && fixture.next < fixture.end);
        if (fixture.next == fixture.end)
            return 0;
        const auto& call = *fixture.next++;
        OA_CHECK(call.arguments[1].offset == width);
        return static_cast<uint32_t>(call.result.offset);
    }
};

template <class Case, class Call, class Changes>
void test_unpack(const Case& c, const Call* calls, const Changes& changes) {
    auto record = initial_seek();
    const auto before = record;
    record.goal.owner.kind = 0;
    BitCalls<Call> fixture{calls + c.first_call, calls + c.first_call + c.call_count};
    PlacementHooks hooks{};
    hooks.context = &fixture;
    hooks.read_bits = BitCalls<Call>::read;
    SeekGoal* result{};
    if constexpr (requires { c.unit; })
        result = &seek_goal_unpack(record.goal, c.unit, &fixture, hooks);
    else
        result = &seek_goal_unpack_free(record.goal, &fixture, hooks);
    OA_CHECK(result == &record.goal && c.result.buffer == c.goal_ref.buffer);
    OA_CHECK(fixture.next == fixture.end);
    check_record(before, record, c, changes, c.goal_ref.buffer);
}

void test_goal_bits() {
    for (const auto& c : pack_seek_cases) {
        SeekGoal goal{};
        goal.flags = c.goal_flags;
        goal.point = coordinates(c.goal_point);
        goal.step = coordinates(c.goal_step);
        goal.heading = c.goal_heading;
        const auto before = bytes_of(goal);
        BitCalls<PackSeekCall> fixture{
            pack_seek_calls + c.first_call, pack_seek_calls + c.first_call + c.call_count
        };
        PlacementHooks hooks{};
        hooks.context = &fixture;
        hooks.write_bits = [](void* ctx, void* writer, uint32_t value, int32_t width) {
            auto& output = *static_cast<BitCalls<PackSeekCall>*>(ctx);
            OA_CHECK(writer == ctx && output.next < output.end);
            if (output.next == output.end)
                return;
            const auto& call = *output.next++;
            OA_CHECK(
                call.called == pack_seek_calls_put && call.arguments[0].buffer == pack_seek_sink
            );
            OA_CHECK(call.arguments[1].offset == value);
            OA_CHECK(call.arguments[2].offset == width);
        };
        seek_goal_pack(goal, &fixture, hooks);
        OA_CHECK(fixture.next == fixture.end);
        OA_CHECK(bytes_of(goal) == before);
    }
    for (const auto& c : bind_seek_cases)
        test_unpack(c, bind_seek_calls, bind_seek_changes);
    for (const auto& c : free_seek_cases)
        test_unpack(c, free_seek_calls, free_seek_changes);
}

struct InsideSpanCase {
    uint32_t point{};
    uint32_t origin{};
    uint32_t span{};
    uint8_t result{};
};

inline const auto& inside_span_cases = reference_file.cases<InsideSpanCase, 18>("inside_span");

enum FootprintBuffer : int8_t { footprint_yard, footprint_tiles, footprint_cells };

struct FootprintCase {
    const char* name{};
    oa::test::Ref grid{};
    uint32_t origin{};
    uint32_t span{};
    uint32_t other{};
    uint32_t rect{};
    uint32_t mode{};
    uint32_t limit{};
    int32_t yard_width{};
    int32_t yard_height{};
    oa::test::Ref yard_data{};
    uint32_t tiles_words[8]{};
    uint8_t result{};
    /// Index into footprint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into footprint_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FootprintCalled : uint8_t { footprint_calls_reserve, footprint_calls_release };

inline const auto& footprint_cases = reference_file.cases<FootprintCase, 48>("footprint");
inline const auto& footprint_changes = reference_file.changes<408>("footprint");
inline const auto& footprint_calls = reference_file.calls<FootprintCalled, 1, 206>("footprint");

// The caller provides the full allocation up front. Use the final allocation's
// size for each walk so that exact fits and exhausted stores both matter.
int32_t footprint_capacity(const FootprintCase& c) {
    int32_t capacity = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = footprint_calls[c.first_call + i];
        if (call.called == footprint_calls_reserve)
            capacity = static_cast<int32_t>(call.arguments[0].offset / 4);
    }
    return capacity;
}

uint8_t run_walk(const FootprintCase& c, PlacementCells& cells) {
    const YardGrid yard{c.yard_width, c.yard_height, c.tiles_words};
    return sim_probe_placement(yard, c.origin, c.span, c.other, c.rect, c.mode, c.limit, cells);
}

void check_walk(const FootprintCase& c) {
    uint32_t border[16];
    for (auto& cell : border)
        cell = 0xa5a5a5a5u;
    const int32_t capacity = footprint_capacity(c);
    PlacementCells cells{border, capacity};
    OA_CHECK(run_walk(c, cells) == c.result);
    if (capacity == 0) {
        OA_CHECK(cells.begin == nullptr && cells.end == nullptr && cells.cap == nullptr);
    } else {
        OA_CHECK(cells.begin == border);
        OA_CHECK(cells.cap == border + capacity);
        OA_CHECK(cells.end >= border && cells.end <= border + capacity);
    }

    // A popped cell remains in the store beyond the new end.
    uint8_t expected[64];
    for (auto& byte : expected)
        byte = 0xa5;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = footprint_changes[c.first_change + i];
        OA_CHECK(change.buffer == footprint_cells);
        expected[change.offset] = change.value;
    }
    for (uint32_t i = 0; i < 64; ++i)
        OA_CHECK(static_cast<uint8_t>(border[i / 4] >> (8 * (i % 4))) == expected[i]);
}

void test_probe() {
    for (const auto& c : inside_span_cases)
        OA_CHECK(cell_inside(c.point, c.origin, c.span) == c.result);
    for (const auto& c : footprint_cases)
        check_walk(c);

    // Leave one cell free at the largest perimeter, then try appending again.
    static uint32_t border[131065]{};
    PlacementCells last{border, 131065, border, border + 131063, border + 131065};
    OA_CHECK(run_walk(footprint_cases[0], last) == footprint_cases[0].result);
    OA_CHECK(last.end == border + 131064);
    oa::test::expect_not_implemented("placement cells", [] {
        PlacementCells full{border, 131065, border, border + 131064, border + 131065};
        run_walk(footprint_cases[0], full);
    });
    oa::test::expect_not_implemented("placement cells", [] {
        uint32_t pair[2]{};
        PlacementCells small{pair, 1, pair, pair + 1, pair + 1};
        run_walk(footprint_cases[0], small);
    });
    oa::test::expect_not_implemented("placement cells", [] {
        uint32_t one[1]{};
        PlacementCells zero{one, 0};
        run_walk(footprint_cases[0], zero);
    });
    oa::test::expect_not_implemented("placement cells", [] {
        PlacementCells absent{nullptr, 1};
        run_walk(footprint_cases[0], absent);
    });
}

enum ReclaimBuffer : int8_t {
    reclaim_actor,
    reclaim_first,
    reclaim_last,
    reclaim_result_point,
    reclaim_def,
    reclaim_player,
    reclaim_game,
    reclaim_features,
    reclaim_options,
    reclaim_settings,
    reclaim_plots,
    reclaim_words,
    reclaim_los,
    reclaim_anims
};

struct ReclaimCase {
    const char* name{};
    oa::test::Ref unit{};
    oa::test::Ref from{};
    oa::test::Ref to{};
    oa::test::Ref out{};
    int32_t actor_x{};
    int32_t actor_z{};
    oa::test::Ref actor_definition{};
    oa::test::Ref actor_seat{};
    int32_t first_x{};
    int32_t first_y{};
    int32_t first_z{};
    int32_t last_x{};
    int32_t last_y{};
    int32_t last_z{};
    uint32_t def_caps{};
    oa::test::Ref player_los{};
    uint32_t player_pitch{};
    uint32_t player_rows{};
    uint8_t game_periodic{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_sight{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_animations{};
    int32_t game_definition_count{};
    uint32_t features_flags{};
    oa::test::Ref options_settings{};
    uint8_t settings_grid{};
    uint16_t plots_anchor{};
    uint16_t plots_second{};
    uint8_t plots_back{};
    uint8_t plots_metal{};
    uint16_t plots_far{};
    uint16_t plots_next_row{};
    uint16_t plots_corner{};
    uint16_t plots_raised{};
    uint8_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t words_bits[10]{};
    uint8_t los_visible[10]{};
    uint8_t anims_first_allow{};
    uint8_t anims_second_allow{};
    oa::test::Ref match{};
    oa::test::Ref options_ptr{};
    int32_t result{};
    /// Index into reclaim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& reclaim_cases = reference_file.cases<ReclaimCase, 60>("reclaim");
inline const auto& reclaim_changes = reference_file.changes<360>("reclaim");

enum IssueBuffer : int8_t {
    issue_window,
    issue_units,
    issue_position,
    issue_definition,
    issue_player,
    issue_game,
    issue_words,
    issue_feature,
    issue_cell,
    issue_options,
    issue_mode,
    issue_scripts,
    issue_names
};

struct IssueCase {
    const char* name{};
    oa::test::Ref span{};
    uint32_t squad{};
    uint32_t command{};
    int32_t drop_gate{};
    oa::test::Ref target{};
    oa::test::Ref point{};
    int32_t count{};
    int32_t extra{};
    oa::test::Ref window_first{};
    oa::test::Ref window_last{};
    uint32_t units_motion{};
    uint32_t units_squad0{};
    uint32_t units_flags0{};
    oa::test::Ref units_def0{};
    oa::test::Ref units_seat0{};
    uint32_t units_squad1{};
    uint32_t units_flags1{};
    oa::test::Ref units_def1{};
    oa::test::Ref units_seat1{};
    uint32_t units_squad2{};
    uint32_t units_flags2{};
    oa::test::Ref units_def2{};
    oa::test::Ref units_seat2{};
    uint32_t units_squad3{};
    uint32_t units_flags3{};
    oa::test::Ref units_def3{};
    oa::test::Ref units_seat3{};
    uint32_t units_squad4{};
    uint32_t units_flags4{};
    oa::test::Ref units_def4{};
    oa::test::Ref units_seat4{};
    int32_t position_coords[3]{};
    uint32_t definition_flags{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint32_t player_pitch{};
    uint32_t player_rows{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_plots{};
    int32_t game_feature_count{};
    oa::test::Ref game_features{};
    oa::test::Ref game_sight{};
    uint16_t words_sight{};
    uint32_t feature_flags{};
    uint16_t cell_marks{};
    oa::test::Ref options_click{};
    uint8_t mode_assist{};
    oa::test::Ref scripts_name0{};
    uint32_t scripts_marks0{};
    oa::test::Ref scripts_name1{};
    uint32_t scripts_marks1{};
    oa::test::Ref scripts_name2{};
    uint32_t scripts_marks2{};
    oa::test::Ref scripts_name3{};
    uint32_t scripts_marks3{};
    oa::test::Ref scripts_name4{};
    uint32_t scripts_marks4{};
    uint8_t names_text[33]{};
    oa::test::Ref match{};
    oa::test::Ref options_ptr{};
    oa::test::Ref first_script{};
    oa::test::Ref script_end{};
    /// Index into issue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into issue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IssueCalled : uint8_t { issue_calls_queue };

using IssueCall = oa::test::Call<IssueCalled, 11>;

inline const auto& issue_cases = reference_file.cases<IssueCase, 19>("issue");
inline const auto& issue_changes = reference_file.changes<4>("issue");
inline const auto& issue_calls = reference_file.calls<IssueCalled, 11, 18>("issue");

void test_reclaim(const ReclaimCase& c) {
    static KingdomsGame game{};
    game.feature_def_count = c.game_definition_count;
    game.periodic_seat = c.game_periodic;
    game.map_tiles_x = c.game_width;
    game.map_tiles_y = c.game_height;
    KingdomsUnit unit{};
    unit.pos_x = c.actor_x;
    unit.pos_z = c.actor_z;
    KingdomsPlayer seat{};
    seat.los_pitch = c.player_pitch;
    seat.los_rows = c.player_rows;
    KingdomsMatchSettings settings{};
    settings.los_on = c.settings_grid;
    KingdomsUnitDef def{};
    def.capability_flags = c.def_caps;
    sim::features::FeatureAnimation animations[2]{};
    animations[0].allow = c.anims_first_allow;
    animations[1].allow = c.anims_second_allow;
    KingdomsFeature features[2]{};
    features[1].flags = c.features_flags;
    map::MapPlot plots[20]{};
    plots[0].feature = c.plots_anchor;
    plots[0].back_z = c.plots_slot;
    plots[0].marks = c.plots_marks;
    plots[1].feature = c.plots_second;
    plots[1].back_x = c.plots_back;
    plots[4].feature = c.plots_next_row;
    plots[5].feature = c.plots_corner;
    plots[8].feature = c.plots_raised;
    plots[18].feature = c.plots_far;
    plots[18].metal = c.plots_metal;
    const map::CellPoint from{c.first_x, c.first_y, c.first_z};
    const map::CellPoint to{c.last_x, c.last_y, c.last_z};
    map::CellPoint out{0x5a5a5a5a, 0x5a5a5a5a, 0x5a5a5a5a};
    uint8_t expected[12]{};
    std::memcpy(expected, &out, sizeof expected);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = reclaim_changes[c.first_change + i];
        OA_CHECK(change.buffer == reclaim_result_point);
        expected[change.offset] = change.value;
    }
    const int32_t result = nearest_reclaim_point(
        unit,
        def,
        seat,
        c.los_visible,
        c.words_bits,
        features,
        animations,
        game,
        plots,
        settings,
        from,
        to,
        out
    );
    OA_CHECK(result == c.result);
    OA_CHECK(std::memcmp(&out, expected, sizeof expected) == 0);
}

struct IssueQueue {
    const IssueCase& sample;
    KingdomsUnit* units{};
    const KingdomsGame& game;
    map::UnitWindow window{};
    OrderPoint point{};
    ScriptKind scripts[5]{};
    KingdomsPlayer player{};
    KingdomsUnitDef definition{};
    KingdomsFeature feature{};
    uint32_t next{};
    uint32_t end{};
    uint32_t drops{};

    KingdomsUnit* resolve(oa::test::Ref ref) const {
        if (ref.buffer == -1)
            return nullptr;
        OA_CHECK(ref.buffer == issue_units);
        return units + ref.offset / 312;
    }

    static uint8_t script_index(void* context, const char* name) {
        const auto& fixture = *static_cast<IssueQueue*>(context);
        const auto& names = fixture.sample.names_text;
        const auto length = std::strlen(name) + 1;
        for (uint8_t i = 0; i < 5; ++i) {
            const uint32_t offset = fixture.scripts[i].name;
            if (offset + length <= sizeof(names) && std::memcmp(names + offset, name, length) == 0)
                return i;
        }
        return 0;
    }

    // The queue reads only the low byte of its first argument.
    static const ScriptKind* script_at(void* context, uint8_t kind) {
        auto& fixture = *static_cast<IssueQueue*>(context);
        OA_CHECK(fixture.next < fixture.end);
        if (fixture.next < fixture.end) {
            const IssueCall& call = issue_calls[fixture.next++];
            OA_CHECK(call.called == issue_calls_queue && call.argument_count == 11);
            OA_CHECK(static_cast<uint8_t>(call.arguments[0].offset) == kind);
        }

        // Queuing the first order can change the last unit of the live window.
        const auto& c = fixture.sample;
        if (c.change_count != 0 && fixture.next == c.first_call + 1) {
            OA_CHECK(c.change_count == 2);
            const auto& low = issue_changes[c.first_change];
            const auto& high = issue_changes[c.first_change + 1];
            OA_CHECK(low.buffer == issue_window && high.buffer == issue_window);
            OA_CHECK(low.offset == 120 && high.offset == 121);
            const uint32_t last = (static_cast<uint32_t>(high.value) << 8) | low.value;
            const uint32_t offset = last - fixture.game.unit_array_begin;
            OA_CHECK(offset % 312 == 0 && offset / 312 < 5);
            if (offset % 312 == 0 && offset / 312 < 5)
                fixture.window.end = fixture.units + offset / 312;
        }
        OA_CHECK(kind < 5);
        return &fixture.scripts[kind < 5 ? kind : 0];
    }

    static void drop(void* context, KingdomsUnit& unit, int32_t flag) {
        auto& fixture = *static_cast<IssueQueue*>(context);
        if (fixture.next > fixture.sample.first_call) {
            const auto& call = issue_calls[fixture.next - 1];
            OA_CHECK(fixture.resolve(call.arguments[2]) == &unit);
        }
        OA_CHECK(flag == 0);
        ++fixture.drops;
    }
};

void test_issue(const IssueCase& c) {
    static KingdomsGame game{};
    game.unit_array_begin = 0x1100;
    game.map_tiles_x = c.game_width;
    game.map_tiles_y = c.game_height;
    game.feature_def_count = c.game_feature_count;
    KingdomsUnit units[5]{};
    const uint32_t squads[] = {
        c.units_squad0, c.units_squad1, c.units_squad2, c.units_squad3, c.units_squad4
    };
    const uint32_t flags[] = {
        c.units_flags0, c.units_flags1, c.units_flags2, c.units_flags3, c.units_flags4
    };
    const oa::test::Ref definitions[] = {
        c.units_def0, c.units_def1, c.units_def2, c.units_def3, c.units_def4
    };
    const oa::test::Ref seats[] = {
        c.units_seat0, c.units_seat1, c.units_seat2, c.units_seat3, c.units_seat4
    };
    const oa::test::Ref names[] = {
        c.scripts_name0, c.scripts_name1, c.scripts_name2, c.scripts_name3, c.scripts_name4
    };
    const uint32_t marks[] = {
        c.scripts_marks0, c.scripts_marks1, c.scripts_marks2, c.scripts_marks3, c.scripts_marks4
    };
    IssueQueue fixture{c, units, game};
    for (int i = 0; i < 5; ++i) {
        units[i].squad_index = squads[i];
        units[i].flags = flags[i];
        units[i].def = definitions[i].buffer;
        units[i].seat = seats[i].buffer;
        OA_CHECK(names[i].buffer == issue_names);
        fixture.scripts[i].name = static_cast<uint32_t>(names[i].offset);
        fixture.scripts[i].marks = marks[i];
    }
    units[0].motion = c.units_motion;
    fixture.window = {fixture.resolve(c.window_first), fixture.resolve(c.window_last)};
    fixture.point = {c.position_coords[0], c.position_coords[1], c.position_coords[2]};
    fixture.definition.capability_flags = c.definition_flags;
    fixture.feature.flags = c.feature_flags;
    fixture.player.occupied = c.player_occupied;
    fixture.player.status = c.player_status;
    fixture.player.los_pitch = c.player_pitch;
    fixture.player.los_rows = c.player_rows;
    fixture.next = c.first_call;
    fixture.end = c.first_call + c.call_count;
    map::MapPlot plots[1]{};
    plots[0].marks = c.cell_marks;
    const OrderChoiceView view{&c.words_sight, &fixture.feature, plots};
    OrderChoiceHooks choice{};
    choice.context = &fixture;
    choice.script_index = IssueQueue::script_index;
    choice.seat_of = [](void* context, const KingdomsUnit& unit) {
        OA_CHECK(unit.seat == issue_player);
        return &static_cast<IssueQueue*>(context)->player;
    };
    choice.definition_of = [](void* context, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        OA_CHECK(unit.def == issue_definition);
        return &static_cast<IssueQueue*>(context)->definition;
    };
    choice.feature_can_reclaim = [](void* context, const map::MapPlot* plot) {
        auto& state = *static_cast<IssueQueue*>(context);
        return static_cast<uint32_t>(
            feature_low_byte_mark(plot, state.game, &state.feature, nullptr)
        );
    };
    KingdomsOrder orders[6]{};
    uint8_t used[6]{};
    OrderStore store{orders, used, 6, 0};
    OrderQueueEnv env{};
    env.units = units;
    env.unit_count = 5;
    env.game = &game;
    env.orders = &store;
    env.choice_hooks = &choice;
    env.choice_view = &view;
    env.assist_mode = c.mode_assist;
    env.hooks.context = &fixture;
    env.hooks.script_at = IssueQueue::script_at;
    env.hooks.drop_marked_orders = IssueQueue::drop;
    env.hooks.player_from_ref = [](void* context, oa_ref32 seat) {
        OA_CHECK(seat == issue_player);
        return &static_cast<IssueQueue*>(context)->player;
    };
    SquadIssue issue{
        c.command,
        c.drop_gate,
        fixture.resolve(c.target),
        c.point.buffer == issue_position ? &fixture.point : nullptr,
        c.count,
        c.extra
    };
    issue_squad_order(fixture.window, c.squad, issue, env);
    OA_CHECK(fixture.next == fixture.end);
    uint32_t queued = 0;
    uint32_t drops = 0;
    for (uint32_t i = c.first_call; i < fixture.end; ++i) {
        const auto& call = issue_calls[i];
        if (call.called != issue_calls_queue)
            continue;
        const auto& args = call.arguments;
        const auto& order = orders[++queued];
        OA_CHECK(order.kind == static_cast<uint8_t>(args[0].offset));
        if (args[1].offset == 0)
            ++drops;
        OA_CHECK(fixture.resolve(args[2])->node_list == queued);
        OA_CHECK(order.bound == game.unit_array_begin + args[2].offset);
        OA_CHECK(
            order.target ==
            (args[3].buffer == issue_units ? game.unit_array_begin + args[3].offset : 0)
        );
        const bool placed = args[4].buffer == issue_position;
        OA_CHECK(order.pos_x == (placed ? fixture.point.x : 0));
        OA_CHECK(order.pos_y == (placed ? fixture.point.y : 0));
        OA_CHECK(order.pos_z == (placed ? fixture.point.z : 0));
        OA_CHECK(order.count == static_cast<int32_t>(args[5].offset));
        OA_CHECK(order.extra == static_cast<int32_t>(args[6].offset));
        OA_CHECK(((order.marks & 0x1000u) != 0) == (args[7].offset == 0));
        OA_CHECK(((order.marks & 0x800000u) != 0) == (args[8].offset != 0));
        OA_CHECK(order.span_a == args[9].offset && order.span_d == args[10].offset);
    }
    OA_CHECK(queued == store.cursor);
    OA_CHECK(drops == fixture.drops);
}

void test_map() {
    for (const auto& sample : reclaim_cases)
        test_reclaim(sample);
    for (const auto& sample : issue_cases)
        test_issue(sample);
}

using SlotReader = int32_t (*)(const KingdomsPlayer*, int32_t, const SquadSlot*);
static_assert(std::is_same_v<decltype(&sim_slot_occupied), SlotReader>);
static_assert(std::is_same_v<decltype(&sim_ground_listed), SlotReader>);
static_assert(std::is_same_v<decltype(&sim_ground_listed_footprint), SlotReader>);

enum SetWatchedBuffer : int8_t { set_watched_seat, set_watched_slots };

struct SetWatchedCase {
    oa::test::Ref player{};
    int32_t slot{};
    int32_t value{};
    oa::test::Ref seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t slots_dirty{};
    /// Index into set_watched_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_watched_cases = reference_file.cases<SetWatchedCase, 8>("set_watched");
inline const auto& set_watched_changes = reference_file.changes<9>("set_watched");

enum SlotOccupiedBuffer : int8_t { slot_occupied_seat, slot_occupied_slots };

struct SlotOccupiedCase {
    oa::test::Ref player{};
    int32_t slot{};
    oa::test::Ref seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline const auto& slot_occupied_cases = reference_file.cases<SlotOccupiedCase, 7>("slot_occupied");

enum SetGroundRosterBuffer : int8_t { set_ground_roster_seat, set_ground_roster_slots };

struct SetGroundRosterCase {
    oa::test::Ref player{};
    int32_t slot{};
    int32_t value{};
    oa::test::Ref seat_squads{};
    /// Index into set_ground_roster_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_ground_roster_cases =
    reference_file.cases<SetGroundRosterCase, 7>("set_ground_roster");
inline const auto& set_ground_roster_changes = reference_file.changes<5>("set_ground_roster");

enum GroundRosterBuffer : int8_t { ground_roster_seat, ground_roster_slots };

struct GroundRosterCase {
    oa::test::Ref player{};
    int32_t slot{};
    oa::test::Ref seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline const auto& ground_roster_cases = reference_file.cases<GroundRosterCase, 7>("ground_roster");

enum SetGroundListedBuffer : int8_t { set_ground_listed_seat, set_ground_listed_slots };

struct SetGroundListedCase {
    oa::test::Ref player{};
    int32_t slot{};
    int32_t value{};
    oa::test::Ref seat_squads{};
    /// Index into set_ground_listed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_ground_listed_cases =
    reference_file.cases<SetGroundListedCase, 7>("set_ground_listed");
inline const auto& set_ground_listed_changes = reference_file.changes<5>("set_ground_listed");

enum GroundListedBuffer : int8_t { ground_listed_seat, ground_listed_slots };

struct GroundListedCase {
    oa::test::Ref player{};
    int32_t slot{};
    oa::test::Ref seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline const auto& ground_listed_cases = reference_file.cases<GroundListedCase, 7>("ground_listed");

enum SetGroundRosterFootprintBuffer : int8_t {
    set_ground_roster_footprint_seat,
    set_ground_roster_footprint_slots
};

struct SetGroundRosterFootprintCase {
    oa::test::Ref player{};
    int32_t slot{};
    int32_t value{};
    oa::test::Ref seat_squads{};
    /// Index into set_ground_roster_footprint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_ground_roster_footprint_cases =
    reference_file.cases<SetGroundRosterFootprintCase, 7>("set_ground_roster_footprint");
inline const auto& set_ground_roster_footprint_changes =
    reference_file.changes<5>("set_ground_roster_footprint");

enum GroundRosterFootprintBuffer : int8_t {
    ground_roster_footprint_seat,
    ground_roster_footprint_slots
};

struct GroundRosterFootprintCase {
    oa::test::Ref player{};
    int32_t slot{};
    oa::test::Ref seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline const auto& ground_roster_footprint_cases =
    reference_file.cases<GroundRosterFootprintCase, 7>("ground_roster_footprint");

enum SetGroundListedFootprintBuffer : int8_t {
    set_ground_listed_footprint_seat,
    set_ground_listed_footprint_slots
};

struct SetGroundListedFootprintCase {
    oa::test::Ref player{};
    int32_t slot{};
    int32_t value{};
    oa::test::Ref seat_squads{};
    /// Index into set_ground_listed_footprint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_ground_listed_footprint_cases =
    reference_file.cases<SetGroundListedFootprintCase, 7>("set_ground_listed_footprint");
inline const auto& set_ground_listed_footprint_changes =
    reference_file.changes<5>("set_ground_listed_footprint");

enum GroundListedFootprintBuffer : int8_t {
    ground_listed_footprint_seat,
    ground_listed_footprint_slots
};

struct GroundListedFootprintCase {
    oa::test::Ref player{};
    int32_t slot{};
    oa::test::Ref seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline const auto& ground_listed_footprint_cases =
    reference_file.cases<GroundListedFootprintCase, 7>("ground_listed_footprint");

enum SetGroundRosterAverageBuffer : int8_t {
    set_ground_roster_average_seat,
    set_ground_roster_average_slots
};

struct SetGroundRosterAverageCase {
    oa::test::Ref player{};
    int32_t slot{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    oa::test::Ref seat_squads{};
    /// Index into set_ground_roster_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_ground_roster_average_cases =
    reference_file.cases<SetGroundRosterAverageCase, 7>("set_ground_roster_average");
inline const auto& set_ground_roster_average_changes =
    reference_file.changes<16>("set_ground_roster_average");

enum CopyGroundRosterAverageBuffer : int8_t {
    copy_ground_roster_average_seat,
    copy_ground_roster_average_slots,
    copy_ground_roster_average_out
};

struct CopyGroundRosterAverageCase {
    oa::test::Ref point{};
    oa::test::Ref player{};
    int32_t slot{};
    oa::test::Ref seat_squads{};
    int32_t slots_row0[3]{};
    int32_t slots_row1[3]{};
    int32_t slots_row99[3]{};
    int32_t slots_row100[3]{};
    int32_t out_coordinates[3]{};
    oa::test::Ref result{};
    /// Index into copy_ground_roster_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& copy_ground_roster_average_cases =
    reference_file.cases<CopyGroundRosterAverageCase, 7>("copy_ground_roster_average");
inline const auto& copy_ground_roster_average_changes =
    reference_file.changes<30>("copy_ground_roster_average");

enum SetGroundListedAverageBuffer : int8_t {
    set_ground_listed_average_seat,
    set_ground_listed_average_slots
};

struct SetGroundListedAverageCase {
    oa::test::Ref player{};
    int32_t slot{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    oa::test::Ref seat_squads{};
    /// Index into set_ground_listed_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_ground_listed_average_cases =
    reference_file.cases<SetGroundListedAverageCase, 7>("set_ground_listed_average");
inline const auto& set_ground_listed_average_changes =
    reference_file.changes<16>("set_ground_listed_average");

/// Includes a guard row so a store to the first invalid high index is visible.
using SlotTable = std::array<SquadSlot, 101>;

/// Supplies a table even in the no-seat and missing-table cases.
template <class Case>
const KingdomsPlayer* slot_player(KingdomsPlayer& seat, const Case& c) {
    seat.squads = c.seat_squads.buffer < 0 ? 0u : 1u;
    return c.player.buffer < 0 ? nullptr : &seat;
}

/// Checks each reader with distinct values on either side of both boundaries.
template <class Cases, class Store>
void check_slot_read(const Cases& cases, SlotReader read_slot, Store store) {
    for (const auto& c : cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        store(table[0], c.slots_row0);
        store(table[1], c.slots_row1);
        store(table[99], c.slots_row99);
        store(table[100], c.slots_row100);
        OA_CHECK(read_slot(slot_player(seat, c), c.slot, table.data()) == c.result);
    }
}

/// Compares the complete table or point, including bytes that must stay put.
template <class T, class Case, class Changes>
void check_slot_bytes(
    const T& before, const T& after, const Case& c, const Changes& changes, int buffer
) {
    using Bytes = std::array<uint8_t, sizeof(T)>;
    auto expected = std::bit_cast<Bytes>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        OA_CHECK(change.buffer == buffer);
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::bit_cast<Bytes>(after) == expected);
}

/// Exercises count, area and average stores with the same slot bounds.
template <class Cases, class Changes, class Write>
void check_slot_write(const Cases& cases, const Changes& changes, int buffer, Write write_slot) {
    for (const auto& c : cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        const KingdomsPlayer* player = slot_player(seat, c);
        if constexpr (requires { c.x; })
            write_slot(player, c.slot, c.x, c.y, c.z, table.data());
        else
            write_slot(player, c.slot, c.value, table.data());
        check_slot_bytes(SlotTable{}, table, c, changes, buffer);
    }
}

/// Checks reads, stores, dirty marking and both average-copy paths.
void test_slots() {
    for (const auto& c : set_watched_cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        table[0].watched = c.slots_row0;
        table[1].watched = c.slots_row1;
        table[1].dirty = c.slots_dirty;
        table[99].watched = c.slots_row99;
        table[100].watched = c.slots_row100;
        const auto before = table;
        sim_set_slot_watched(slot_player(seat, c), c.slot, c.value, table.data());
        check_slot_bytes(before, table, c, set_watched_changes, set_watched_slots);
    }
    check_slot_read(slot_occupied_cases, sim_slot_occupied, [](SquadSlot& row, int32_t v) {
        row.occupied = v;
    });
    check_slot_read(ground_roster_cases, sim_ground_roster, [](SquadSlot& row, int32_t v) {
        row.ground_roster = v;
    });
    check_slot_read(ground_listed_cases, sim_ground_listed, [](SquadSlot& row, int32_t v) {
        row.ground_listed = v;
    });
    check_slot_read(
        ground_roster_footprint_cases, sim_ground_roster_footprint, [](SquadSlot& row, int32_t v) {
            row.ground_roster_footprint = v;
        }
    );
    check_slot_read(
        ground_listed_footprint_cases, sim_ground_listed_footprint, [](SquadSlot& row, int32_t v) {
            row.ground_listed_footprint = v;
        }
    );
    check_slot_write(
        set_ground_roster_cases,
        set_ground_roster_changes,
        set_ground_roster_slots,
        sim_set_ground_roster
    );
    check_slot_write(
        set_ground_listed_cases,
        set_ground_listed_changes,
        set_ground_listed_slots,
        sim_set_ground_listed
    );
    check_slot_write(
        set_ground_roster_footprint_cases,
        set_ground_roster_footprint_changes,
        set_ground_roster_footprint_slots,
        sim_set_ground_roster_footprint
    );
    check_slot_write(
        set_ground_listed_footprint_cases,
        set_ground_listed_footprint_changes,
        set_ground_listed_footprint_slots,
        sim_set_ground_listed_footprint
    );
    check_slot_write(
        set_ground_roster_average_cases,
        set_ground_roster_average_changes,
        set_ground_roster_average_slots,
        sim_set_ground_roster_average
    );
    check_slot_write(
        set_ground_listed_average_cases,
        set_ground_listed_average_changes,
        set_ground_listed_average_slots,
        sim_set_ground_listed_average
    );

    const auto position = [](const int32_t (&v)[3]) { return SquadPoint{v[0], v[1], v[2]}; };
    for (const auto& c : copy_ground_roster_average_cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        table[0].ground_roster_average = position(c.slots_row0);
        table[1].ground_roster_average = position(c.slots_row1);
        table[99].ground_roster_average = position(c.slots_row99);
        table[100].ground_roster_average = position(c.slots_row100);
        const auto before = position(c.out_coordinates);
        auto out = before;
        OA_CHECK(c.point.buffer == copy_ground_roster_average_out && c.point.offset == 0);
        auto* result =
            sim_copy_ground_roster_average(&out, slot_player(seat, c), c.slot, table.data());
        OA_CHECK(c.result.buffer == copy_ground_roster_average_out && c.result.offset == 0);
        OA_CHECK(result == &out);
        check_slot_bytes(
            before, out, c, copy_ground_roster_average_changes, copy_ground_roster_average_out
        );
    }
}

} // namespace

int main() {
    for (const auto& c : keep_seek_cases)
        OA_CHECK(keep_sliding_goal == c.result);
    test_goal_fields();
    test_turns();
    test_saved_goals();
    test_goal_bits();
    test_probe();
    test_map();
    test_slots();
    return oa::test::check_exit_status();
}
