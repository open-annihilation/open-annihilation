// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Weapon state transitions, unit targets, paralysis orders and received hit effects.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;
namespace calls = oa::kingdoms::sim::script::calls;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/combat/tests/cases/hits_test.txt"
};

enum BusyBuffer : int8_t { busy_unit };

struct BusyCase {
    oa::test::Ref inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    /// Index into busy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into busy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BusyCalled : uint8_t { busy_calls_clear };

inline const auto& busy_cases = reference_file.cases<BusyCase, 9>("busy");
inline const auto& busy_changes = reference_file.changes<9>("busy");
inline const auto& busy_calls = reference_file.calls<BusyCalled, 2, 9>("busy");

enum ReadyBuffer : int8_t { ready_unit };

struct ReadyCase {
    oa::test::Ref inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    /// Index into ready_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ready_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadyCalled : uint8_t { ready_calls_clear };

inline const auto& ready_cases = reference_file.cases<ReadyCase, 9>("ready");
inline const auto& ready_changes = reference_file.changes<9>("ready");
inline const auto& ready_calls = reference_file.calls<ReadyCalled, 2, 9>("ready");

enum BusyNotifyBuffer : int8_t { busy_notify_unit, busy_notify_definition };

struct BusyNotifyCase {
    oa::test::Ref inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    oa::test::Ref unit_definition{};
    uint32_t unit_script{};
    uint32_t definition_traits{};
    /// Index into busy_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into busy_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BusyNotifyCalled : uint8_t { busy_notify_calls_notify };

inline const auto& busy_notify_cases = reference_file.cases<BusyNotifyCase, 6>("busy_notify");
inline const auto& busy_notify_changes = reference_file.changes<30>("busy_notify");
inline const auto& busy_notify_calls = reference_file.calls<BusyNotifyCalled, 9, 9>("busy_notify");

enum ReadyNotifyBuffer : int8_t { ready_notify_unit, ready_notify_definition };

struct ReadyNotifyCase {
    oa::test::Ref inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    oa::test::Ref unit_definition{};
    uint32_t unit_script{};
    uint32_t definition_traits{};
    /// Index into ready_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ready_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadyNotifyCalled : uint8_t { ready_notify_calls_notify };

inline const auto& ready_notify_cases = reference_file.cases<ReadyNotifyCase, 6>("ready_notify");
inline const auto& ready_notify_changes = reference_file.changes<30>("ready_notify");
inline const auto& ready_notify_calls =
    reference_file.calls<ReadyNotifyCalled, 9, 9>("ready_notify");

enum ParalyzeBuffer : int8_t { paralyze_unit, paralyze_seat, paralyze_definition, paralyze_order };

struct ParalyzeCase {
    const char* name{};
    oa::test::Ref inunit{};
    int32_t ticks{};
    oa::test::Ref unit_head{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_owner{};
    uint32_t unit_flags{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint32_t definition_traits{};
    uint8_t order_kind{};
    int32_t order_count{};
    /// Index into paralyze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into paralyze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ParalyzeCalled : uint8_t { paralyze_calls_find, paralyze_calls_issue };

inline const auto& paralyze_cases = reference_file.cases<ParalyzeCase, 15>("paralyze");
inline const auto& paralyze_changes = reference_file.changes<10>("paralyze");
inline const auto& paralyze_calls = reference_file.calls<ParalyzeCalled, 11, 13>("paralyze");

enum EnqueueBuffer : int8_t {
    enqueue_units,
    enqueue_seat,
    enqueue_definition,
    enqueue_orders,
    enqueue_game,
    enqueue_kinds
};

struct EnqueueCase {
    const char* name{};
    oa::test::Ref inunits{};
    int32_t ticks{};
    oa::test::Ref units_head{};
    oa::test::Ref units_definition{};
    oa::test::Ref units_owner{};
    uint32_t units_flags{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint32_t definition_traits{};
    uint8_t orders_kind{};
    int32_t orders_count{};
    uint8_t orders_added_kind{};
    oa::test::Ref orders_added_bound{};
    oa::test::Ref orders_added_self{};
    int32_t orders_added_count{};
    uint32_t orders_added_marks{};
    oa::test::Ref orders_added_next{};
    oa::test::Ref game_units{};
    uint32_t game_unit_base{};
    oa::test::Ref game_orders{};
    uint32_t game_order_base{};
    uint32_t game_tick{};
    uint32_t kinds_handler{};
    uint32_t kinds_marks{};
    oa::test::Ref game_pointer{};
    oa::test::Ref kind_table{};
    oa::test::Ref kind_end{};
    /// Index into enqueue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enqueue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EnqueueCalled : uint8_t { enqueue_calls_find, enqueue_calls_alloc };

inline const auto& enqueue_cases = reference_file.cases<EnqueueCase, 4>("enqueue");
inline const auto& enqueue_changes = reference_file.changes<93>("enqueue");
inline const auto& enqueue_calls = reference_file.calls<EnqueueCalled, 2, 8>("enqueue");

enum HitBuffer : int8_t {
    hit_record,
    hit_units,
    hit_game,
    hit_seat,
    hit_definition,
    hit_machine,
    hit_settings,
    hit_options,
    hit_order
};

struct HitCase {
    const char* name{};
    oa::test::Ref inrecord{};
    uint16_t record_target{};
    uint16_t record_source{};
    int16_t record_amount{};
    uint8_t record_direction{};
    uint8_t record_kind{};
    uint32_t units_outside{};
    uint32_t units_beyond{};
    uint32_t units_reserved{};
    uint8_t units_state{};
    oa::test::Ref units_head{};
    uint32_t units_flags{};
    int16_t units_health{};
    /// Bit pattern.
    uint32_t units_build{};
    oa::test::Ref units_seat{};
    oa::test::Ref units_definition{};
    oa::test::Ref units_machine{};
    uint32_t units_script{};
    uint32_t units_credit{};
    uint8_t units_creditseat{};
    oa::test::Ref units_secondseat{};
    uint32_t units_attacker{};
    uint8_t units_fromseat{};
    oa::test::Ref game_first{};
    uint32_t game_base{};
    oa::test::Ref game_last{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint32_t definition_maximum{};
    uint32_t machine_emitter{};
    oa::test::Ref settings_options{};
    uint8_t options_blood{};
    uint8_t order_kind{};
    int32_t order_count{};
    oa::test::Ref gameref{};
    oa::test::Ref settingsref{};
    /// Index into hit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HitCalled : uint8_t {
    hit_calls_react,
    hit_calls_find,
    hit_calls_query,
    hit_calls_allocate,
    hit_calls_make,
    hit_calls_emit,
    hit_calls_script
};

using HitCall = oa::test::Call<HitCalled, 9>;

inline const auto& hit_cases = reference_file.cases<HitCase, 47>("hit");
inline const auto& hit_changes = reference_file.changes<306>("hit");
inline const auto& hit_calls = reference_file.calls<HitCalled, 9, 85>("hit");

/// Applies the changed bytes for a single buffer.
template <class T, class Case, class Change>
void apply_changes(T& before, const Case& row, const Change* changes, int buffer) {
    auto expected = std::as_writable_bytes(std::span(&before, 1));
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& c = changes[row.first_change + i];
        if (c.buffer == buffer) {
            OA_CHECK(c.offset < expected.size());
            if (c.offset < expected.size())
                expected[c.offset] = std::byte{c.value};
        }
    }
}

/// Checks the whole record, including the bytes that no change names.
template <class T, class Case, class Change>
void check_bytes(T before, const T& after, const Case& row, const Change* changes, int buffer) {
    apply_changes(before, row, changes, buffer);
    const auto expected = std::as_bytes(std::span(&before, 1));
    const auto actual = std::as_bytes(std::span(&after, 1));
    for (size_t i = 0; i < actual.size(); ++i) {
        if (expected[i] != actual[i])
            std::fprintf(
                stderr,
                "Buffer %d byte %zu expected %d got %d\n",
                buffer,
                i,
                std::to_integer<int>(expected[i]),
                std::to_integer<int>(actual[i])
            );
        OA_CHECK(expected[i] == actual[i]);
    }
}

struct Clearing {
    KingdomsUnit* expected{};
    bool busy{};
    uint32_t indices[3]{};
    size_t count{};
    uint32_t notified[3]{};
    size_t notifications{};

    static void clear(void* context, KingdomsUnit& unit, uint32_t slot) {
        auto& log = *static_cast<Clearing*>(context);
        OA_CHECK(&unit == log.expected);
        OA_CHECK(log.count < 3 && slot < 3);
        if (log.count < 3 && slot < 3) {
            OA_CHECK(((unit.weapons[slot].flags & 4) != 0) == log.busy);
            log.indices[log.count++] = slot;
            // These units have no traits that restrict TargetCleared to one weapon.
            auto& weapon = unit.weapons[slot];
            WeaponTarget target{};
            std::memcpy(&target, weapon.block_after_weapon, sizeof(target));
            if (target.unit_or_x == 0 && target.marker_or_z == 0x8000)
                return;
            target.unit_or_x = 0;
            target.marker_or_z = 0x8000;
            std::memcpy(weapon.block_after_weapon, &target, sizeof(target));
            log.notified[log.notifications++] = slot;
        }
    }
};

template <class Case, class Change, class Call, class Operation>
void check_transition(
    const Case& row, const Change* changes, const Call* calls_made, Operation operation, bool busy
) {
    KingdomsUnit unit{};
    unit.weapons[0].weapon = row.unit_weapon0;
    unit.weapons[1].weapon = row.unit_weapon1;
    unit.weapons[2].weapon = row.unit_weapon2;
    unit.weapons[0].flags = row.unit_flags0;
    unit.weapons[1].flags = row.unit_flags1;
    unit.weapons[2].flags = row.unit_flags2;
    const WeaponTarget targets[] = {
        {row.unit_id0, row.unit_marker0},
        {row.unit_id1, row.unit_marker1},
        {row.unit_id2, row.unit_marker2}
    };
    for (size_t i = 0; i < 3; ++i)
        std::memcpy(unit.weapons[i].block_after_weapon, &targets[i], sizeof(WeaponTarget));
    if constexpr (requires { row.unit_script; }) {
        OA_CHECK(row.definition_traits == 0);
        unit.def = 1;
        unit.script = row.unit_script;
    }
    const KingdomsUnit before = unit;
    Clearing log{&unit, busy};
    operation(unit, row.slot, TargetHooks{&log, Clearing::clear});
    check_bytes(before, unit, row, changes, row.inunit.buffer);
    if constexpr (requires { row.unit_script; }) {
        OA_CHECK(log.notifications == row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls_made[row.first_call + i];
            OA_CHECK(call.argument_count == 9);
            OA_CHECK(call.arguments[0].offset == unit.script);
            OA_CHECK(call.arguments[4].offset == 1);
            OA_CHECK(call.arguments[5].offset == log.notified[i]);
        }
    } else {
        OA_CHECK(log.notifications == 0);
        OA_CHECK(log.count == row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls_made[row.first_call + i];
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(call.arguments[0].buffer == row.inunit.buffer);
            OA_CHECK(call.arguments[0].offset == 0);
            OA_CHECK(call.arguments[1].offset == log.indices[i]);
        }
    }
}

// clang-format off
enum TargetClearBuffer : int8_t { target_clear_unit, target_clear_definition };

struct TargetClearCase {
    oa::test::Ref subject{};
    uint32_t slot{};
    uint16_t unit_first0{};
    uint16_t unit_first1{};
    uint16_t unit_first2{};
    uint16_t unit_second0{};
    uint16_t unit_second1{};
    uint16_t unit_second2{};
    oa::test::Ref unit_type_ref{};
    uint32_t unit_machine{};
    uint32_t unit_flags{};
    uint32_t definition_traits{};
    /// Index into target_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into target_clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TargetClearCalled : uint8_t { target_clear_calls_notify };
using TargetClearCall = oa::test::Call<TargetClearCalled, 9>;

inline const auto& target_clear_cases = reference_file.cases<TargetClearCase, 9>("target_clear");
inline const auto& target_clear_changes = reference_file.changes<12>("target_clear");
inline const auto& target_clear_calls = reference_file.calls<TargetClearCalled, 9, 5>("target_clear");

// clang-format on

// clang-format off
enum LiveTargetBuffer : int8_t { live_target_unit, live_target_type, live_target_game, live_target_pool };

struct LiveTargetCase {
    const char* name{};
    oa::test::Ref actor{};
    uint32_t slot{};
    oa::test::Ref unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    uint32_t unit_pick0{};
    uint32_t unit_pick1{};
    uint32_t unit_pick2{};
    uint32_t type_traits{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t pool_one{};
    uint32_t pool_two{};
    oa::test::Ref match{};
    oa::test::Ref result{};
    /// Index into live_target_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into live_target_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LiveTargetCalled : uint8_t { live_target_calls_script };
using LiveTargetCall = oa::test::Call<LiveTargetCalled, 9>;

inline const auto& live_target_cases = reference_file.cases<LiveTargetCase, 20>("live_target");
inline const auto& live_target_changes = reference_file.changes<8>("live_target");
inline const auto& live_target_calls = reference_file.calls<LiveTargetCalled, 9, 7>("live_target");

enum StoreTargetBuffer : int8_t { store_target_unit, store_target_other, store_target_definition };

struct StoreTargetCase {
    oa::test::Ref caster{};
    oa::test::Ref enemy{};
    uint32_t slot{};
    oa::test::Ref unit_definition{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint32_t unit_target0{};
    uint32_t unit_target1{};
    uint32_t unit_target2{};
    uint16_t other_id{};
    uint32_t definition_traits{};
    /// Index into store_target_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& store_target_cases = reference_file.cases<StoreTargetCase, 25>("store_target");
inline const auto& store_target_changes = reference_file.changes<103>("store_target");

// clang-format on

template <class Call, auto Notify>
struct TargetNotice {
    std::span<const Call> calls;
    const KingdomsUnit& unit;
    const KingdomsUnit& expected;

    static void
    run(void* data,
        oa_ref32 script,
        const char* name,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e,
        int32_t f,
        int32_t g) {
        auto& state = *static_cast<TargetNotice*>(data);
        OA_CHECK(!state.calls.empty());
        if (state.calls.empty())
            return;
        const auto call = state.calls.front();
        state.calls = state.calls.subspan(1);
        OA_CHECK(std::memcmp(&state.unit, &state.expected, sizeof(KingdomsUnit)) == 0);
        OA_CHECK(call.called == Notify && call.argument_count == 9);
        OA_CHECK(call.arguments[0].offset == script);
        OA_CHECK(std::string_view(name) == "TargetCleared");
        const int32_t args[] = {a, b, c, d, e, f, g};
        for (std::size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(call.arguments[i + 2].offset == args[i]);
    }
};

void check_store_target() {
    for (const auto& row : store_target_cases) {
        KingdomsUnit unit, other;
        std::memset(&unit, 0xa5, sizeof unit);
        std::memset(&other, 0xa5, sizeof other);
        unit.def = 1;
        unit.flags = row.unit_flags;
        unit.dirty_bits = row.unit_dirty;
        other.slot_index = row.other_id;
        const uint32_t words[] = {row.unit_target0, row.unit_target1, row.unit_target2};
        for (size_t i = 0; i < std::size(words); ++i) {
            auto target = read_target(unit.weapons[i]);
            target.unit_or_x = static_cast<int16_t>(words[i]);
            target.marker_or_z = static_cast<uint16_t>(words[i] >> 16);
            std::memcpy(unit.weapons[i].block_after_weapon, &target, sizeof target);
        }
        KingdomsUnitDef definitions[2]{};
        definitions[1].trait_flags = row.definition_traits;
        ShotEnv env{};
        env.definitions = {definitions, 2};
        const auto before = unit;
        const auto target_before = other;
        sim_set_weapon_target(env, unit, other, row.slot);
        check_bytes(before, unit, row, store_target_changes, store_target_unit);
        check_bytes(target_before, other, row, store_target_changes, store_target_other);
    }
}

void check_clear_target() {
    for (const auto& row : target_clear_cases) {
        KingdomsUnit unit;
        std::memset(&unit, 0xa5, sizeof unit);
        unit.def = 1;
        unit.script = row.unit_machine;
        unit.flags = row.unit_flags;
        const uint16_t first[] = {row.unit_first0, row.unit_first1, row.unit_first2};
        const uint16_t second[] = {row.unit_second0, row.unit_second1, row.unit_second2};
        for (std::size_t i = 0; i < 3; ++i) {
            WeaponTarget target{};
            auto& bytes = unit.weapons[i].block_after_weapon;
            std::memcpy(&target, bytes, sizeof target);
            target.unit_or_x = std::bit_cast<int16_t>(first[i]);
            target.marker_or_z = second[i];
            std::memcpy(bytes, &target, sizeof target);
        }
        auto expected = unit;
        for (const auto& change :
             std::span{target_clear_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == target_clear_unit);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        TargetNotice<TargetClearCall, target_clear_calls_notify> notice{
            std::span{target_clear_calls}.subspan(row.first_call, row.call_count), unit, expected
        };
        KingdomsUnitDef defs[2]{};
        defs[1].trait_flags = row.definition_traits;
        ShotEnv env{};
        env.definitions = {defs, 2};
        env.calls.context = &notice;
        env.calls.run_script = decltype(notice)::run;
        sim_clear_weapon_target(env, unit, row.slot);
        OA_CHECK(notice.calls.empty());
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
        sim_clear_weapon_target({}, unit, row.slot);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

void check_live_target() {
    for (const auto& row : live_target_cases) {
        KingdomsUnit pool[3]{};
        pool[1].flags = row.pool_one;
        pool[2].flags = row.pool_two;
        KingdomsUnit unit{};
        unit.def = 1;
        unit.script = row.unit_script;
        unit.flags = row.unit_flags;
        const uint32_t picks[] = {row.unit_pick0, row.unit_pick1, row.unit_pick2};
        for (size_t i = 0; i < std::size(picks); ++i) {
            const WeaponTarget target{
                static_cast<int16_t>(picks[i]), static_cast<uint16_t>(picks[i] >> 16)
            };
            std::memcpy(unit.weapons[i].block_after_weapon, &target, sizeof target);
        }
        auto expected = unit;
        for (const auto& change :
             std::span{live_target_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == live_target_unit);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        TargetNotice<LiveTargetCall, live_target_calls_script> notice{
            std::span{live_target_calls}.subspan(row.first_call, row.call_count), unit, expected
        };
        KingdomsUnitDef defs[2]{};
        defs[1].trait_flags = row.type_traits;
        ShotEnv env{};
        env.definitions = {defs, 2};
        env.units = {pool, pool + row.game_last.offset / 312};
        env.calls.context = &notice;
        env.calls.run_script = decltype(notice)::run;
        auto* result = sim_weapon_target(env, unit, row.slot);
        OA_CHECK(
            result ==
            (row.result.buffer == live_target_pool ? pool + row.result.offset / 312 : nullptr)
        );
        OA_CHECK(notice.calls.empty());
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

void check_targets() {
    for (const auto& row : busy_cases)
        check_transition(row, busy_changes, busy_calls, sim_set_weapon_busy, true);
    for (const auto& row : ready_cases)
        check_transition(row, ready_changes, ready_calls, sim_clear_weapon_busy, false);
    for (const auto& row : busy_notify_cases)
        check_transition(row, busy_notify_changes, busy_notify_calls, sim_set_weapon_busy, true);
    for (const auto& row : ready_notify_cases)
        check_transition(
            row, ready_notify_changes, ready_notify_calls, sim_clear_weapon_busy, false
        );
}

struct Match {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    // The last two records are alive but lie beyond the inclusive end of the pool.
    std::array<KingdomsUnit, 5> units{};
    KingdomsUnitDef definition{};
    orders::KingdomsOrder nodes[4]{};
    uint8_t used[4]{};
    orders::OrderStore store{nodes, used, 4, 1};
    orders::ScriptKind script{};
    orders::OrderQueueEnv queue{};
    orders::OrderPieceEnv pieces{};
    orders::BuilderSquadHooks reactions{};
    uint32_t random{};
    uint8_t paralysis{8};
    int finds{};
    int issues{};

    Match() {
        queue.game = game.get();
        queue.units = units.data();
        queue.unit_count = 3;
        queue.random_state = &random;
        queue.orders = &store;
        pieces.queue = &queue;
        reactions.pieces = &pieces;
        game->local_seat = 5;
        game->unit_array_begin = 1000;
        queue.hooks.context = this;
        queue.hooks.unit_definition = [](void* p, oa_ref32 def) -> const KingdomsUnitDef* {
            OA_CHECK(def == 1);
            return &static_cast<Match*>(p)->definition;
        };
        queue.hooks.player_from_ref = [](void* p, oa_ref32 seat) {
            OA_CHECK(seat == 1);
            return &static_cast<Match*>(p)->game->players[0];
        };
        queue.hooks.kind_for_name = [](void* p, const char* name) {
            auto& m = *static_cast<Match*>(p);
            OA_CHECK(std::string_view(name) == "paralyze");
            ++m.finds;
            return m.paralysis;
        };
        queue.hooks.script_at = [](void* p, uint8_t kind) -> const orders::ScriptKind* {
            auto& m = *static_cast<Match*>(p);
            OA_CHECK(kind == m.paralysis);
            ++m.issues;
            return &m.script;
        };
    }
};

void check_paralysis() {
    for (const auto& row : paralyze_cases) {
        Match m{};
        auto& unit = m.units[1];
        unit.flags = row.unit_flags;
        unit.seat = 1;
        unit.def = 1;
        unit.node_list = row.unit_head.buffer == paralyze_order ? 1 : 0;
        m.game->players[0].occupied = row.seat_occupied;
        m.game->players[0].status = row.seat_status;
        m.definition.trait_flags = row.definition_traits;
        m.nodes[1].kind = row.order_kind;
        m.nodes[1].count = row.order_count;
        m.used[1] = static_cast<uint8_t>(unit.node_list);
        if (std::string_view(row.name) == "miss")
            m.paralysis = 0;
        const auto before = m.nodes[1];
        const KingdomsUnit original = unit;
        sim_apply_paralyze(m.queue, unit, row.ticks);
        check_bytes(before, m.nodes[1], row, paralyze_changes, paralyze_order);
        OA_CHECK(m.finds + m.issues == static_cast<int>(row.call_count));
        if (row.call_count) {
            OA_CHECK(m.finds == 1);
            OA_CHECK(paralyze_calls[row.first_call].called == paralyze_calls_find);
        }
        if (row.call_count == 2) {
            const auto& issue = paralyze_calls[row.first_call + 1];
            OA_CHECK(issue.called == paralyze_calls_issue);
            OA_CHECK(m.issues == 1);
            OA_CHECK(unit.node_list == 2);
            const auto& added = m.nodes[2];
            OA_CHECK(added.kind == issue.arguments[0].offset);
            OA_CHECK(added.next == original.node_list);
            OA_CHECK(added.target == issue.arguments[3].offset);
            OA_CHECK(static_cast<uint32_t>(added.count) == issue.arguments[5].offset);
            OA_CHECK(added.extra == issue.arguments[6].offset);
        } else {
            check_bytes(original, unit, row, paralyze_changes, paralyze_unit);
        }
    }
}

/// Checks the writes made when the order queue handles the request itself.
void check_new_orders() {
    for (const auto& row : enqueue_cases) {
        Match m{};
        auto& unit = m.units[1];
        unit.flags = row.units_flags;
        unit.seat = 1;
        unit.def = 1;
        unit.node_list = row.units_head.buffer == enqueue_orders ? 1 : 0;
        m.game->players[0].occupied = row.seat_occupied;
        m.game->players[0].status = row.seat_status;
        m.game->sim_tick = row.game_tick;
        m.definition.trait_flags = row.definition_traits;
        m.script.handler = row.kinds_handler;
        m.script.marks = row.kinds_marks;
        m.nodes[1].kind = row.orders_kind;
        m.nodes[1].count = row.orders_count;
        m.used[1] = static_cast<uint8_t>(unit.node_list);
        std::array<KingdomsUnit, 2> units{m.units[0], unit};
        if (unit.node_list)
            units[1].node_list = row.game_order_base + static_cast<uint32_t>(row.units_head.offset);
        std::array<orders::KingdomsOrder, 3> nodes{m.nodes[0], m.nodes[1], m.nodes[2]};
        apply_changes(units, row, enqueue_changes, enqueue_units);
        apply_changes(nodes, row, enqueue_changes, enqueue_orders);

        sim_apply_paralyze(m.queue, unit, row.ticks);
        OA_CHECK(m.finds == 1 && m.issues == 1);
        OA_CHECK(row.call_count == 2);
        OA_CHECK(enqueue_calls[row.first_call].called == enqueue_calls_find);
        const auto& allocation = enqueue_calls[row.first_call + 1];
        OA_CHECK(allocation.called == enqueue_calls_alloc);
        OA_CHECK(
            allocation.arguments[0].offset == static_cast<int64_t>(sizeof(orders::KingdomsOrder))
        );
        OA_CHECK(allocation.result.buffer == enqueue_orders);
        OA_CHECK(
            allocation.result.offset ==
            static_cast<int64_t>(unit.node_list * sizeof(orders::KingdomsOrder))
        );

        // The store uses slot numbers, and the match supplies the unit pool's base.
        const auto order_slot = [&](uint32_t ref) -> uint32_t {
            if (!ref)
                return 0;
            const uint32_t offset = ref - row.game_order_base;
            OA_CHECK(offset % sizeof(orders::KingdomsOrder) == 0);
            return static_cast<uint32_t>(offset / sizeof(orders::KingdomsOrder));
        };
        units[1].node_list = order_slot(units[1].node_list);
        auto& added = nodes[2];
        added.self = order_slot(added.self);
        added.next = order_slot(added.next);
        added.bound = m.game->unit_array_begin + (added.bound - row.game_unit_base);
        // The queue dispatches directly and leaves both method tokens empty.
        added.method = 0;
        added.callback_method = 0;
        OA_CHECK(std::memcmp(units.data(), m.units.data(), sizeof(units)) == 0);
        OA_CHECK(std::memcmp(nodes.data(), m.nodes, sizeof(nodes)) == 0);
    }
}

struct HitScene {
    Match match{};
    HitEnv env{match.queue, match.reactions};
    calls::PieceMachine machine{};
    calls::ScriptPiece piece{};
    calls::ScriptVertex vertices[2]{{11, 22, -33}, {55, 77, -99}};
    const HitCase& row;
    uint32_t cursor{};

    const HitCall& next(HitCalled expected) {
        if (cursor >= row.call_count) {
            std::fprintf(stderr, "%s unexpected call %d\n", row.name, static_cast<int>(expected));
            OA_CHECK(cursor < row.call_count);
            static constexpr HitCall missing{};
            return missing;
        }
        const auto& call = hit_calls[row.first_call + cursor++];
        OA_CHECK(call.called == expected);
        return call;
    }

    explicit HitScene(const HitCase& input) : row(input) {
        match.units[0].flags = row.units_reserved;
        match.units[3].flags = row.units_outside;
        match.units[4].flags = row.units_beyond;
        match.nodes[1].kind = row.order_kind;
        match.nodes[1].count = row.order_count;
        auto& unit = match.units[1];
        unit.node_list = row.units_head.buffer == hit_order ? 1 : 0;
        match.used[1] = static_cast<uint8_t>(unit.node_list);
        unit.credit_state = row.units_state;
        unit.seat = 1;
        unit.def = 1;
        unit.script_machine = 6;
        unit.script = row.units_script;
        unit.health = row.units_health;
        unit.build_remaining = std::bit_cast<float>(row.units_build);
        unit.flags = row.units_flags;
        unit.credit_unit = row.units_credit;
        unit.credit_seat = row.units_creditseat;
        match.units[2].flags = row.units_attacker;
        match.units[2].seat_byte = row.units_fromseat;
        match.units[2].seat = 1;
        match.game->players[0].occupied = row.seat_occupied;
        match.game->players[0].status = row.seat_status;
        match.definition.max_damage = row.definition_maximum;
        machine.spray_emitter = row.machine_emitter;
        piece.vertices = 12;
        env.blood = row.options_blood;
        match.reactions.context = this;
        match.reactions.notify_unit = [](void* p, KingdomsUnit& self, int32_t code) {
            auto& scene = *static_cast<HitScene*>(p);
            const auto& call = scene.next(hit_calls_react);
            OA_CHECK(code == 16);
            OA_CHECK(&self == &scene.match.units[1]);
            OA_CHECK(self.attach_extra == 240);
            OA_CHECK(self.credit_state == scene.row.units_state);
            OA_CHECK(self.credit_unit == scene.row.units_credit);
            OA_CHECK(call.arguments[1].offset == 312);
            OA_CHECK(call.arguments[2].offset == static_cast<uint16_t>(scene.row.record_amount));
        };
        match.reactions.unit_definition = [](void* p,
                                             const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &static_cast<HitScene*>(p)->match.definition;
        };
        match.reactions.unit_owner = [](void* p, const KingdomsUnit&) {
            return &static_cast<HitScene*>(p)->match.game->players[0];
        };
        env.scripts.context = this;
        env.scripts.start_named_script = [](void* p,
                                            oa_ref32 script,
                                            const char* name,
                                            oa_ref32 callback,
                                            int32_t run,
                                            int32_t count,
                                            int32_t first,
                                            int32_t second,
                                            int32_t third,
                                            int32_t fourth) {
            const auto& call = static_cast<HitScene*>(p)->next(hit_calls_script);
            const auto& args = call.arguments;
            OA_CHECK(script == args[0].offset);
            OA_CHECK(std::string_view(name) == "HitByWeapon");
            OA_CHECK(callback == args[2].offset);
            OA_CHECK(run == args[3].offset);
            OA_CHECK(count == args[4].offset);
            OA_CHECK(first == args[5].offset);
            OA_CHECK(static_cast<uint32_t>(second) == args[6].offset);
            OA_CHECK(static_cast<uint32_t>(third) == args[7].offset);
            OA_CHECK(fourth == args[8].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        env.scripts.query_script = [](void* p,
                                      oa_ref32 script,
                                      const char* name,
                                      int32_t* piece_index,
                                      int32_t* second,
                                      int32_t* third,
                                      int32_t* fourth) {
            auto& scene = *static_cast<HitScene*>(p);
            const auto& call = scene.next(hit_calls_query);
            OA_CHECK(script == scene.row.units_script);
            OA_CHECK(std::string_view(name) == "QueryBlood");
            OA_CHECK(*piece_index == -1 && !second && !third && !fourth);
            if (call.result.offset)
                *piece_index = 0;
            return 1;
        };
        env.scripts.refresh_piece_transforms = [](void* p, KingdomsUnit* self) {
            OA_CHECK(self == &static_cast<HitScene*>(p)->match.units[1]);
        };
        env.scripts.resolve_vertices = [](void* p, oa_ref32 ref) -> const calls::ScriptVertex* {
            OA_CHECK(ref == 12);
            return static_cast<HitScene*>(p)->vertices;
        };
        env.calls.context = this;
        env.calls.model = [](void* p, oa_ref32 ref) {
            auto& scene = *static_cast<HitScene*>(p);
            OA_CHECK(ref == 6);
            return HitModel{&scene.machine, {&scene.piece, 1}};
        };
        env.effects.context = this;
        env.effects.make_emitter =
            [](void* p, uint32_t capacity, const KingdomsUnitDef& def, uint32_t colours) {
                auto& scene = *static_cast<HitScene*>(p);
                const auto& storage = scene.next(hit_calls_allocate);
                OA_CHECK(storage.arguments[0].offset == 44);
                const auto& call = scene.next(hit_calls_make);
                OA_CHECK(storage.result.offset == call.arguments[0].offset);
                OA_CHECK(capacity == call.arguments[1].offset);
                OA_CHECK(&def == &scene.match.definition);
                OA_CHECK(call.arguments[2].buffer == hit_definition);
                OA_CHECK(call.arguments[2].offset == offsetof(KingdomsUnitDef, blood_1));
                OA_CHECK(colours == call.arguments[3].offset);
                return static_cast<oa_ref32>(call.result.offset);
            };
        env.calls.emit = [](void* p,
                            oa_ref32 emitter,
                            int32_t count,
                            const map::CellPoint& point,
                            const map::CellPoint& direction) {
            auto& scene = *static_cast<HitScene*>(p);
            const auto& call = scene.next(hit_calls_emit);
            OA_CHECK(emitter == scene.machine.spray_emitter);
            OA_CHECK(emitter == call.arguments[0].offset);
            OA_CHECK(count == call.arguments[1].offset);
            OA_CHECK(point.x == 11 && point.y == 22 && point.z == 33);
            OA_CHECK(direction.x == 44 && direction.y == 55 && direction.z == 66);
        };
    }

    void run() {
        const HitRecord record{
            8,
            row.record_target,
            row.record_source,
            row.record_amount,
            row.record_direction,
            row.record_kind
        };
        const auto before = match.units;
        const auto old_machine = machine;
        const auto old_order = match.nodes[1];
        net_handle_weapon_hit(env, record);
        if (match.finds) {
            OA_CHECK(match.finds == 1);
            next(hit_calls_find);
        }
        OA_CHECK(match.issues == 0);
        check_bytes(old_order, match.nodes[1], row, hit_changes, hit_order);
        OA_CHECK(cursor == row.call_count);
        // Stored unit references are one-based in combat. Compare the corresponding pool addresses.
        auto after = match.units;
        for (auto& unit : after) {
            if (unit.credit_unit != 0 && unit.credit_unit <= after.size())
                unit.credit_unit = row.game_base + (unit.credit_unit - 1) * 312;
        }
        check_bytes(before, after, row, hit_changes, hit_units);
        check_bytes(old_machine, machine, row, hit_changes, hit_machine);
    }
};

void check_missing_state() {
    oa::test::expect_not_implemented("order head", [] {
        Match m{};
        auto& unit = m.units[1];
        unit.flags = 16777216;
        unit.seat = 1;
        unit.def = 1;
        m.game->players[0].occupied = 1;
        m.game->players[0].status = 1;
        m.store.capacity = 3;
        unit.node_list = 3;
        m.nodes[3].kind = 8;
        sim_apply_paralyze(m.queue, unit, 16);
    });
    oa::test::expect_not_implemented("weapon slot", [] {
        KingdomsUnit unit{};
        sim_set_weapon_target({}, unit, unit, 3);
    });
    oa::test::expect_not_implemented("sim_clear_weapon_target", [] {
        KingdomsUnit unit{};
        unit.weapons[1].weapon = 1;
        sim_set_weapon_busy(unit, 1, {});
    });
}

} // namespace

int main() {
    check_missing_state();
    check_store_target();
    check_clear_target();
    check_live_target();
    check_targets();
    check_paralysis();
    check_new_orders();
    for (const auto& row : hit_cases)
        HitScene(row).run();
    return oa::test::check_exit_status();
}
