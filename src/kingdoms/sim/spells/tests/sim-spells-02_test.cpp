// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana of the selected units. Each expected amount is a literal. An unset
// call or a full store ends the program and names the list.

#include "oa/kingdoms/sim/spells.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::spells::ManaHooks;
using oa::kingdoms::sim::spells::SelectedList;
using oa::kingdoms::sim::spells::append_selected_unit;
using oa::kingdoms::sim::spells::clear_selected_mana;
using oa::kingdoms::sim::spells::fill_selected_mana;
using oa::kingdoms::sim::spells::mana_not_implemented;

struct Trace {
    KingdomsUnit* pending[4]{};
    uint32_t pending_count = 0;
    int collects = 0;
    uint32_t count_at_collect = 0;
    int adds = 0;
    float amounts[4]{};
    int32_t seen_add[4]{};
    int spends = 0;
    float costs[4]{};
    int32_t seen_spend[4]{};
    uint8_t spend_result = 0;
    bool lie = false;
    bool overflow = false;
};

/// Sum is amount plus current. A strictly greater sum stores the maximum.
void add_mana(void* context, KingdomsUnit& unit, float amount) {
    Trace& trace = *static_cast<Trace*>(context);
    OA_CHECK(trace.adds < 4);
    trace.amounts[trace.adds] = amount;
    trace.seen_add[trace.adds] = unit.kill_count;
    trace.adds += 1;
    const float sum = amount + unit.mana_current;
    unit.mana_current = sum;
    if (sum > unit.mana_max)
        unit.mana_current = unit.mana_max;
}

/// Spends when cost is not strictly greater. Returns the byte the test set,
/// including 0, so a caller that stopped on 0 would leave a later unit.
uint8_t spend_mana(void* context, KingdomsUnit& unit, float cost) {
    Trace& trace = *static_cast<Trace*>(context);
    OA_CHECK(trace.spends < 4);
    trace.costs[trace.spends] = cost;
    trace.seen_spend[trace.spends] = unit.kill_count;
    trace.spends += 1;
    if (!(cost > unit.mana_current)) {
        unit.mana_current = unit.mana_current - cost;
        return trace.spend_result;
    }
    return 0;
}

void collect(void* context, SelectedList& selected) {
    Trace& trace = *static_cast<Trace*>(context);
    trace.collects += 1;
    trace.count_at_collect = selected.count;
    if (trace.lie) {
        selected.count = selected.capacity + 1;
        return;
    }
    if (trace.overflow) {
        append_selected_unit(selected, trace.pending[0]);
        append_selected_unit(selected, trace.pending[0]);
        return;
    }
    for (uint32_t index = 0; index < trace.pending_count; ++index)
        append_selected_unit(selected, trace.pending[index]);
}

ManaHooks hooks_for(Trace& trace) {
    ManaHooks hooks;
    hooks.context = &trace;
    hooks.collect = collect;
    hooks.add_mana = add_mana;
    hooks.spend_mana = spend_mana;
    return hooks;
}

// Reference cases, generated: set vrvvhtpqsz, 4 cases. Do not edit by hand.
enum FillSelectedManaBuffer : int8_t { fill_selected_mana_units, fill_selected_mana_list };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillSelectedManaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillSelectedManaCase {
    const char* name{};
    uint32_t selector{};
    /// Bit pattern.
    uint32_t units_unit0_current{};
    /// Bit pattern.
    uint32_t units_unit0_most{};
    /// Bit pattern.
    uint32_t units_unit1_current{};
    /// Bit pattern.
    uint32_t units_unit1_most{};
    /// Bit pattern.
    uint32_t units_unit2_current{};
    /// Bit pattern.
    uint32_t units_unit2_most{};
    /// Bit pattern.
    uint32_t units_unit3_current{};
    /// Bit pattern.
    uint32_t units_unit3_most{};
    /// Bit pattern.
    uint32_t units_unit4_current{};
    /// Bit pattern.
    uint32_t units_unit4_most{};
    /// Bit pattern.
    uint32_t units_unit5_current{};
    /// Bit pattern.
    uint32_t units_unit5_most{};
    /// Bit pattern.
    uint32_t units_unit6_current{};
    /// Bit pattern.
    uint32_t units_unit6_most{};
    /// Bit pattern.
    uint32_t units_unit7_current{};
    /// Bit pattern.
    uint32_t units_unit7_most{};
    FillSelectedManaRef list_units[8]{};
    /// Index into fill_selected_mana_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FillSelectedManaCase fill_selected_mana_cases[] = {
    {"four units",
     1515870810u,
     0x3f800000u,
     0x49f42400u,
     0x41200000u,
     0x42200000u,
     0x42c80000u,
     0x42200000u,
     0x80000000u,
     0x41000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     {{fill_selected_mana_units, 0},
      {fill_selected_mana_units, 512},
      {fill_selected_mana_units, 1024},
      {fill_selected_mana_units, 1536},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142}},
     0,
     6},
    {"nothing selected",
     1515870810u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     {{-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142}},
     6,
     2},
    {"sum equals maximum",
     1515870810u,
     0x00000000u,
     0x497423f0u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     {{fill_selected_mana_units, 0},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142}},
     8,
     3},
    {"sum above maximum",
     1515870810u,
     0x00000000u,
     0x497423e0u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     {{fill_selected_mana_units, 0},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142}},
     11,
     3},
};

enum FillSelectedManaCalled : uint8_t {
    fill_selected_mana_calls_collect,
    fill_selected_mana_calls_add,
    fill_selected_mana_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillSelectedManaCall {
    FillSelectedManaCalled called{};
    uint8_t argument_count{};
    FillSelectedManaRef arguments[2]{};
    FillSelectedManaRef result{};
};

inline constexpr FillSelectedManaCall fill_selected_mana_calls[] = {
    {fill_selected_mana_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {fill_selected_mana_calls_add,
     2,
     {{fill_selected_mana_units, 216}, {-1, 1232348144}},
     {-1, 305419776}},
    {fill_selected_mana_calls_add,
     2,
     {{fill_selected_mana_units, 728}, {-1, 1232348144}},
     {-1, 305419776}},
    {fill_selected_mana_calls_add,
     2,
     {{fill_selected_mana_units, 1240}, {-1, 1232348144}},
     {-1, 305419776}},
    {fill_selected_mana_calls_add,
     2,
     {{fill_selected_mana_units, 1752}, {-1, 1232348144}},
     {-1, 305419776}},
    {fill_selected_mana_calls_release, 1, {{fill_selected_mana_list, 0}}, {-1, 0}},
    {fill_selected_mana_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {fill_selected_mana_calls_release, 1, {{fill_selected_mana_list, 0}}, {-1, 0}},
    {fill_selected_mana_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {fill_selected_mana_calls_add,
     2,
     {{fill_selected_mana_units, 216}, {-1, 1232348144}},
     {-1, 305419776}},
    {fill_selected_mana_calls_release, 1, {{fill_selected_mana_list, 0}}, {-1, 0}},
    {fill_selected_mana_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {fill_selected_mana_calls_add,
     2,
     {{fill_selected_mana_units, 216}, {-1, 1232348144}},
     {-1, 305419776}},
    {fill_selected_mana_calls_release, 1, {{fill_selected_mana_list, 0}}, {-1, 0}},
};

// End of reference cases vrvvhtpqsz.
// Reference cases, generated: set tpszhpxwzg, 3 cases. Do not edit by hand.
enum ClearSelectedManaBuffer : int8_t { clear_selected_mana_units, clear_selected_mana_list };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearSelectedManaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearSelectedManaCase {
    const char* name{};
    uint32_t selector{};
    /// Bit pattern.
    uint32_t units_unit0_current{};
    /// Bit pattern.
    uint32_t units_unit0_most{};
    /// Bit pattern.
    uint32_t units_unit1_current{};
    /// Bit pattern.
    uint32_t units_unit1_most{};
    /// Bit pattern.
    uint32_t units_unit2_current{};
    /// Bit pattern.
    uint32_t units_unit2_most{};
    /// Bit pattern.
    uint32_t units_unit3_current{};
    /// Bit pattern.
    uint32_t units_unit3_most{};
    /// Bit pattern.
    uint32_t units_unit4_current{};
    /// Bit pattern.
    uint32_t units_unit4_most{};
    /// Bit pattern.
    uint32_t units_unit5_current{};
    /// Bit pattern.
    uint32_t units_unit5_most{};
    /// Bit pattern.
    uint32_t units_unit6_current{};
    /// Bit pattern.
    uint32_t units_unit6_most{};
    /// Bit pattern.
    uint32_t units_unit7_current{};
    /// Bit pattern.
    uint32_t units_unit7_most{};
    ClearSelectedManaRef list_units[8]{};
    /// Index into clear_selected_mana_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClearSelectedManaCase clear_selected_mana_cases[] = {
    {"two units",
     1515870810u,
     0x41480000u,
     0x42200000u,
     0xc0800000u,
     0x41000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     {{clear_selected_mana_units, 0},
      {clear_selected_mana_units, 512},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142}},
     0,
     4},
    {"zero current",
     1515870810u,
     0x00000000u,
     0x40a00000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     {{clear_selected_mana_units, 0},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142}},
     4,
     3},
    {"nothing selected",
     1515870810u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     {{-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142},
      {-1, 4008636142}},
     7,
     2},
};

enum ClearSelectedManaCalled : uint8_t {
    clear_selected_mana_calls_collect,
    clear_selected_mana_calls_spend,
    clear_selected_mana_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClearSelectedManaCall {
    ClearSelectedManaCalled called{};
    uint8_t argument_count{};
    ClearSelectedManaRef arguments[2]{};
    ClearSelectedManaRef result{};
};

inline constexpr ClearSelectedManaCall clear_selected_mana_calls[] = {
    {clear_selected_mana_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {clear_selected_mana_calls_spend,
     2,
     {{clear_selected_mana_units, 216}, {-1, 1095237632}},
     {-1, 305419776}},
    {clear_selected_mana_calls_spend,
     2,
     {{clear_selected_mana_units, 728}, {-1, 3229614080}},
     {-1, 305419776}},
    {clear_selected_mana_calls_release, 1, {{clear_selected_mana_list, 0}}, {-1, 0}},
    {clear_selected_mana_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {clear_selected_mana_calls_spend,
     2,
     {{clear_selected_mana_units, 216}, {-1, 0}},
     {-1, 305419776}},
    {clear_selected_mana_calls_release, 1, {{clear_selected_mana_list, 0}}, {-1, 0}},
    {clear_selected_mana_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {clear_selected_mana_calls_release, 1, {{clear_selected_mana_list, 0}}, {-1, 0}},
};
// End of reference cases tpszhpxwzg.

/// Float stored as its bit pattern.
float float_from_bits(uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

uint32_t bits_of(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

/// Units the reference cases lay out 512 bytes apart; the case's unit k is units[k].
struct Recorded {
    KingdomsUnit units[8]{};
    std::size_t calls_seen = 0;
    std::size_t expected_first = 0;
    std::size_t expected_count = 0;
    bool spend_run = false;
    uint32_t add_unit[8]{};
    uint32_t add_bits[8]{};
    uint32_t seen = 0;
    KingdomsUnit* chosen[8]{};
    uint32_t chosen_count = 0;
};

void recorded_collect(void* context, SelectedList& selected) {
    Recorded& recorded = *static_cast<Recorded*>(context);
    for (uint32_t index = 0; index < recorded.chosen_count; ++index)
        append_selected_unit(selected, recorded.chosen[index]);
}

void recorded_add(void* context, KingdomsUnit& unit, float amount) {
    Recorded& recorded = *static_cast<Recorded*>(context);
    OA_CHECK(recorded.seen < 8);
    if (recorded.seen < 8) {
        recorded.add_unit[recorded.seen] = static_cast<uint32_t>(&unit - recorded.units);
        recorded.add_bits[recorded.seen] = bits_of(amount);
    }
    recorded.seen += 1;
}

uint8_t recorded_spend(void* context, KingdomsUnit& unit, float cost) {
    recorded_add(context, unit, cost);
    return 1;
}

/// Lays out one reference case: its mana pairs and its selection.
template <typename Case, typename Ref>
void lay_out(
    Recorded& recorded, const Case& reference, const uint32_t (&mana)[16], int8_t units_buffer
) {
    for (uint32_t index = 0; index < 8; ++index) {
        recorded.units[index].mana_current = float_from_bits(mana[2 * index]);
        recorded.units[index].mana_max = float_from_bits(mana[2 * index + 1]);
    }
    recorded.chosen_count = 0;
    for (const Ref& entry : reference.list_units)
        if (entry.buffer == units_buffer)
            recorded.chosen[recorded.chosen_count++] = &recorded.units[entry.offset / 512];
}

void check_reference_fill() {
    for (const FillSelectedManaCase& reference : fill_selected_mana_cases) {
        Recorded recorded;
        const uint32_t mana[16] = {
            reference.units_unit0_current,
            reference.units_unit0_most,
            reference.units_unit1_current,
            reference.units_unit1_most,
            reference.units_unit2_current,
            reference.units_unit2_most,
            reference.units_unit3_current,
            reference.units_unit3_most,
            reference.units_unit4_current,
            reference.units_unit4_most,
            reference.units_unit5_current,
            reference.units_unit5_most,
            reference.units_unit6_current,
            reference.units_unit6_most,
            reference.units_unit7_current,
            reference.units_unit7_most
        };
        lay_out<FillSelectedManaCase, FillSelectedManaRef>(
            recorded, reference, mana, fill_selected_mana_units
        );
        KingdomsUnit* slots[8]{};
        SelectedList selected{slots, 8, 3};
        ManaHooks hooks;
        hooks.context = &recorded;
        hooks.collect = recorded_collect;
        hooks.add_mana = recorded_add;
        fill_selected_mana(selected, hooks);
        uint32_t want = 0;
        for (uint32_t call = 0; call < reference.call_count; ++call) {
            const FillSelectedManaCall& expected =
                fill_selected_mana_calls[reference.first_call + call];
            if (expected.called != fill_selected_mana_calls_add)
                continue;
            OA_CHECK(want < recorded.seen && want < 8);
            if (want < recorded.seen && want < 8) {
                OA_CHECK(recorded.add_unit[want] == (expected.arguments[0].offset - 216) / 512);
                OA_CHECK(
                    static_cast<int64_t>(recorded.add_bits[want]) == expected.arguments[1].offset
                );
            }
            want += 1;
        }
        OA_CHECK(recorded.seen == want);
        OA_CHECK(selected.count == 0);
    }
}

void check_reference_clear() {
    for (const ClearSelectedManaCase& reference : clear_selected_mana_cases) {
        Recorded recorded;
        const uint32_t mana[16] = {
            reference.units_unit0_current,
            reference.units_unit0_most,
            reference.units_unit1_current,
            reference.units_unit1_most,
            reference.units_unit2_current,
            reference.units_unit2_most,
            reference.units_unit3_current,
            reference.units_unit3_most,
            reference.units_unit4_current,
            reference.units_unit4_most,
            reference.units_unit5_current,
            reference.units_unit5_most,
            reference.units_unit6_current,
            reference.units_unit6_most,
            reference.units_unit7_current,
            reference.units_unit7_most
        };
        lay_out<ClearSelectedManaCase, ClearSelectedManaRef>(
            recorded, reference, mana, clear_selected_mana_units
        );
        KingdomsUnit* slots[8]{};
        SelectedList selected{slots, 8, 3};
        ManaHooks hooks;
        hooks.context = &recorded;
        hooks.collect = recorded_collect;
        hooks.spend_mana = recorded_spend;
        clear_selected_mana(selected, hooks);
        uint32_t want = 0;
        for (uint32_t call = 0; call < reference.call_count; ++call) {
            const ClearSelectedManaCall& expected =
                clear_selected_mana_calls[reference.first_call + call];
            if (expected.called != clear_selected_mana_calls_spend)
                continue;
            OA_CHECK(want < recorded.seen && want < 8);
            if (want < recorded.seen && want < 8) {
                OA_CHECK(recorded.add_unit[want] == (expected.arguments[0].offset - 216) / 512);
                OA_CHECK(
                    static_cast<int64_t>(recorded.add_bits[want]) == expected.arguments[1].offset
                );
            }
            want += 1;
        }
        OA_CHECK(recorded.seen == want);
        OA_CHECK(selected.count == 0);
    }
}

void check_names() {
    std::printf("not implemented %zu\n", mana_not_implemented.size());
    OA_CHECK(mana_not_implemented.empty());
}

void check_fill() {
    KingdomsUnit units[3]{};
    units[0].mana_current = 1.0f;
    units[0].mana_max = 2000000.0f;
    units[0].kill_count = 9;
    units[1].mana_current = 10.0f;
    units[1].mana_max = 40.0f;
    units[1].kill_count = 3;
    units[2].mana_current = 100.0f;
    units[2].mana_max = 40.0f;
    units[2].kill_count = 7;
    KingdomsUnit* slots[4]{};
    SelectedList selected{slots, 4, 7};
    Trace trace;
    trace.pending[0] = &units[0];
    trace.pending[1] = &units[1];
    trace.pending[2] = &units[2];
    trace.pending_count = 3;
    fill_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.collects == 1);
    OA_CHECK(trace.count_at_collect == 0);
    OA_CHECK(trace.adds == 3);
    OA_CHECK(trace.spends == 0);
    OA_CHECK(trace.amounts[0] == 999999.0f);
    OA_CHECK(trace.amounts[1] == 999999.0f);
    OA_CHECK(trace.amounts[2] == 999999.0f);
    OA_CHECK(trace.seen_add[0] == 9);
    OA_CHECK(trace.seen_add[1] == 3);
    OA_CHECK(trace.seen_add[2] == 7);
    OA_CHECK(units[0].mana_current == 1000000.0f);
    OA_CHECK(units[0].mana_max == 2000000.0f);
    OA_CHECK(units[0].kill_count == 9);
    OA_CHECK(units[1].mana_current == 40.0f);
    OA_CHECK(units[1].mana_max == 40.0f);
    OA_CHECK(units[1].kill_count == 3);
    OA_CHECK(units[2].mana_current == 40.0f);
    OA_CHECK(units[2].mana_max == 40.0f);
    OA_CHECK(units[2].kill_count == 7);
    OA_CHECK(selected.count == 0);
    std::printf("filled 3\n");
}

void check_fill_empty() {
    KingdomsUnit unit{};
    unit.mana_current = 5.0f;
    unit.mana_max = 9.0f;
    unit.kill_count = 4;
    KingdomsUnit* slots[1]{};
    SelectedList selected{slots, 1, 7};
    Trace trace;
    fill_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.collects == 1);
    OA_CHECK(trace.count_at_collect == 0);
    OA_CHECK(trace.adds == 0);
    OA_CHECK(unit.mana_current == 5.0f);
    OA_CHECK(unit.mana_max == 9.0f);
    OA_CHECK(selected.count == 0);
}

void check_fill_exactly_full() {
    KingdomsUnit unit{};
    unit.mana_current = 1.0f;
    unit.mana_max = 2000000.0f;
    unit.kill_count = 2;
    KingdomsUnit* slots[1]{};
    SelectedList selected{slots, 1, 0};
    Trace trace;
    trace.pending[0] = &unit;
    trace.pending_count = 1;
    fill_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.adds == 1);
    OA_CHECK(trace.amounts[0] == 999999.0f);
    OA_CHECK(unit.mana_current == 1000000.0f);
    OA_CHECK(selected.count == 0);
}

void check_clear() {
    KingdomsUnit units[2]{};
    units[0].mana_current = 12.5f;
    units[0].mana_max = 40.0f;
    units[0].kill_count = 9;
    units[1].mana_current = -4.0f;
    units[1].mana_max = 8.0f;
    units[1].kill_count = 4;
    KingdomsUnit* slots[2]{};
    SelectedList selected{slots, 2, 7};
    Trace trace;
    trace.spend_result = 0;
    trace.pending[0] = &units[0];
    trace.pending[1] = &units[1];
    trace.pending_count = 2;
    clear_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.collects == 1);
    OA_CHECK(trace.count_at_collect == 0);
    OA_CHECK(trace.adds == 0);
    OA_CHECK(trace.spends == 2);
    OA_CHECK(trace.costs[0] == 12.5f);
    OA_CHECK(trace.costs[1] == -4.0f);
    OA_CHECK(trace.seen_spend[0] == 9);
    OA_CHECK(trace.seen_spend[1] == 4);
    OA_CHECK(units[0].mana_current == 0.0f);
    OA_CHECK(units[0].mana_max == 40.0f);
    OA_CHECK(units[0].kill_count == 9);
    OA_CHECK(units[1].mana_current == 0.0f);
    OA_CHECK(units[1].mana_max == 8.0f);
    OA_CHECK(units[1].kill_count == 4);
    OA_CHECK(selected.count == 0);
    std::printf("cleared 2\n");
}

void check_clear_zero_and_empty() {
    KingdomsUnit unit{};
    unit.mana_current = 0.0f;
    unit.mana_max = 5.0f;
    unit.kill_count = 6;
    KingdomsUnit* slots[1]{};
    SelectedList selected{slots, 1, 3};
    Trace trace;
    trace.pending[0] = &unit;
    trace.pending_count = 1;
    clear_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.spends == 1);
    OA_CHECK(trace.costs[0] == 0.0f);
    OA_CHECK(unit.mana_current == 0.0f);
    OA_CHECK(unit.mana_max == 5.0f);
    OA_CHECK(unit.kill_count == 6);
    OA_CHECK(selected.count == 0);

    Trace empty;
    SelectedList none{slots, 1, 3};
    clear_selected_mana(none, hooks_for(empty));
    OA_CHECK(empty.collects == 1);
    OA_CHECK(empty.count_at_collect == 0);
    OA_CHECK(empty.spends == 0);
    OA_CHECK(unit.mana_current == 0.0f);
    OA_CHECK(none.count == 0);
}

#ifndef _WIN32
template <typename Call>
void expect_named_end(const char* want, Call&& call) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    if (std::strcmp(buffer, want) != 0)
        std::printf("ended with [%s]\n", buffer);
    OA_CHECK(std::strcmp(buffer, want) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void check_ends() {
    KingdomsUnit unit{};
    unit.mana_current = 3.0f;
    unit.mana_max = 9.0f;
    KingdomsUnit* slots[1]{};
    expect_named_end("not implemented: selected units\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        ManaHooks hooks = hooks_for(trace);
        hooks.collect = nullptr;
        fill_selected_mana(selected, hooks);
    });
    expect_named_end("not implemented: mana add\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.pending[0] = &unit;
        trace.pending_count = 1;
        ManaHooks hooks = hooks_for(trace);
        hooks.add_mana = nullptr;
        fill_selected_mana(selected, hooks);
    });
    expect_named_end("not implemented: mana spend\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.pending[0] = &unit;
        trace.pending_count = 1;
        ManaHooks hooks = hooks_for(trace);
        hooks.spend_mana = nullptr;
        clear_selected_mana(selected, hooks);
    });
    expect_named_end("list full: selected units\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.pending[0] = &unit;
        trace.overflow = true;
        fill_selected_mana(selected, hooks_for(trace));
    });
    expect_named_end("list full: selected units\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.lie = true;
        fill_selected_mana(selected, hooks_for(trace));
    });
    expect_named_end("list full: selected units\n", [&] {
        KingdomsUnit* two[2]{};
        SelectedList selected{two, 1, 1};
        append_selected_unit(selected, &unit);
    });

    SelectedList empty{slots, 1, 4};
    Trace quiet;
    ManaHooks hooks = hooks_for(quiet);
    hooks.add_mana = nullptr;
    hooks.spend_mana = nullptr;
    fill_selected_mana(empty, hooks);
    OA_CHECK(quiet.collects == 1);
    OA_CHECK(quiet.adds == 0);
    clear_selected_mana(empty, hooks);
    OA_CHECK(quiet.collects == 2);
    OA_CHECK(quiet.spends == 0);
    std::printf("ends named\n");
}
#endif

} // namespace

int main() {
    check_names();
    check_fill();
    check_fill_empty();
    check_fill_exactly_full();
    check_clear();
    check_clear_zero_and_empty();
    check_reference_fill();
    check_reference_clear();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
