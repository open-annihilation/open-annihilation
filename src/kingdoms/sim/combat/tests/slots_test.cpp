// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Weapon targets and busy transitions through the unit placement calls.
#include "oa/kingdoms/sim/combat/slots.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;

// Reference cases, generated: set zrrshynhpk, 18 cases. Do not edit by hand.
enum PlaceClearBuffer : int8_t { place_clear_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlaceClearRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlaceClearCase {
    const char* name{};
    PlaceClearRef inunit{};
    int32_t slot{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    /// Index into place_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PlaceClearCase place_clear_cases[] = {
    {"case 0", {place_clear_unit, 0}, 0, 0, 32768u, -23131, 42405u, -23131, 42405u, 0, 0},
    {"case 1", {place_clear_unit, 0}, 0, 1234, 32768u, -23131, 42405u, -23131, 42405u, 0, 2},
    {"case 2", {place_clear_unit, 0}, 0, 0, 0u, -23131, 42405u, -23131, 42405u, 2, 1},
    {"case 3", {place_clear_unit, 0}, 0, -1, 65535u, -23131, 42405u, -23131, 42405u, 3, 4},
    {"case 4", {place_clear_unit, 0}, 1, -23131, 42405u, 0, 32768u, -23131, 42405u, 7, 0},
    {"case 5", {place_clear_unit, 0}, 1, -23131, 42405u, 1234, 32768u, -23131, 42405u, 7, 2},
    {"case 6", {place_clear_unit, 0}, 1, -23131, 42405u, 0, 0u, -23131, 42405u, 9, 1},
    {"case 7", {place_clear_unit, 0}, 1, -23131, 42405u, -1, 65535u, -23131, 42405u, 10, 4},
    {"case 8", {place_clear_unit, 0}, 2, -23131, 42405u, -23131, 42405u, 0, 32768u, 14, 0},
    {"case 9", {place_clear_unit, 0}, 2, -23131, 42405u, -23131, 42405u, 1234, 32768u, 14, 2},
    {"case 10", {place_clear_unit, 0}, 2, -23131, 42405u, -23131, 42405u, 0, 0u, 16, 1},
    {"case 11", {place_clear_unit, 0}, 2, -23131, 42405u, -23131, 42405u, -1, 65535u, 17, 4},
    {"seed 26151276 case 0", {place_clear_unit, 0}, 1, 8, 256u, -27985, 24u, -11764, 170u, 21, 4},
    {"seed 26151276 case 1", {place_clear_unit, 0}, 1, 8, 0u, 1, 65146u, -250, 65264u, 25, 3},
    {"seed 26151276 case 2", {place_clear_unit, 0}, 0, 281, 59883u, -2272, 65535u, 1340, 8u, 28, 4},
    {"seed 26151276 case 3",
     {place_clear_unit, 0},
     2,
     6468,
     62890u,
     31019,
     1818u,
     -2363,
     4735u,
     32,
     4},
    {"seed 26151276 case 4",
     {place_clear_unit, 0},
     2,
     28378,
     32767u,
     10017,
     118u,
     -1267,
     1u,
     36,
     4},
    {"seed 26151276 case 5", {place_clear_unit, 0}, 2, 5067, 1u, -1, 65283u, -8677, 256u, 40, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlaceClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlaceClearChange place_clear_changes[] = {
    {place_clear_unit, 16, 0x00}, {place_clear_unit, 17, 0x00}, {place_clear_unit, 19, 0x80},
    {place_clear_unit, 16, 0x00}, {place_clear_unit, 17, 0x00}, {place_clear_unit, 18, 0x00},
    {place_clear_unit, 19, 0x80}, {place_clear_unit, 44, 0x00}, {place_clear_unit, 45, 0x00},
    {place_clear_unit, 47, 0x80}, {place_clear_unit, 44, 0x00}, {place_clear_unit, 45, 0x00},
    {place_clear_unit, 46, 0x00}, {place_clear_unit, 47, 0x80}, {place_clear_unit, 72, 0x00},
    {place_clear_unit, 73, 0x00}, {place_clear_unit, 75, 0x80}, {place_clear_unit, 72, 0x00},
    {place_clear_unit, 73, 0x00}, {place_clear_unit, 74, 0x00}, {place_clear_unit, 75, 0x80},
    {place_clear_unit, 44, 0x00}, {place_clear_unit, 45, 0x00}, {place_clear_unit, 46, 0x00},
    {place_clear_unit, 47, 0x80}, {place_clear_unit, 44, 0x00}, {place_clear_unit, 46, 0x00},
    {place_clear_unit, 47, 0x80}, {place_clear_unit, 16, 0x00}, {place_clear_unit, 17, 0x00},
    {place_clear_unit, 18, 0x00}, {place_clear_unit, 19, 0x80}, {place_clear_unit, 72, 0x00},
    {place_clear_unit, 73, 0x00}, {place_clear_unit, 74, 0x00}, {place_clear_unit, 75, 0x80},
    {place_clear_unit, 72, 0x00}, {place_clear_unit, 73, 0x00}, {place_clear_unit, 74, 0x00},
    {place_clear_unit, 75, 0x80}, {place_clear_unit, 72, 0x00}, {place_clear_unit, 73, 0x00},
    {place_clear_unit, 75, 0x80},
};

// End of reference cases zrrshynhpk.
// Reference cases, generated: set mntvjvtgtg, 18 cases. Do not edit by hand.
enum PlaceBusyBuffer : int8_t { place_busy_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlaceBusyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlaceBusyCase {
    PlaceBusyRef inunit{};
    int32_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint16_t unit_marker0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint16_t unit_marker1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    uint16_t unit_marker2{};
    /// Index into place_busy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into place_busy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlaceBusyCase place_busy_cases[] = {
    {{place_busy_unit, 0},
     0,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     0,
     1,
     0,
     1},
    {{place_busy_unit, 0},
     0,
     1u,
     42468u,
     32768u,
     2u,
     42469u,
     32768u,
     3u,
     42470u,
     32768u,
     1,
     0,
     1,
     0},
    {{place_busy_unit, 0},
     0,
     0u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     1,
     0,
     1,
     0},
    {{place_busy_unit, 0},
     1,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     1,
     1,
     1,
     1},
    {{place_busy_unit, 0},
     1,
     1u,
     42468u,
     32768u,
     2u,
     42469u,
     32768u,
     3u,
     42470u,
     32768u,
     2,
     0,
     2,
     0},
    {{place_busy_unit, 0},
     1,
     1u,
     42464u,
     32768u,
     0u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     2,
     0,
     2,
     0},
    {{place_busy_unit, 0},
     2,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     2,
     1,
     2,
     1},
    {{place_busy_unit, 0},
     2,
     1u,
     42468u,
     32768u,
     2u,
     42469u,
     32768u,
     3u,
     42470u,
     32768u,
     3,
     0,
     3,
     0},
    {{place_busy_unit, 0},
     2,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     0u,
     42466u,
     32768u,
     3,
     0,
     3,
     0},
    {{place_busy_unit, 0},
     3,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     3,
     3,
     3,
     3},
    {{place_busy_unit, 0},
     3,
     1u,
     42468u,
     32768u,
     2u,
     42469u,
     32768u,
     3u,
     42470u,
     32768u,
     6,
     0,
     6,
     0},
    {{place_busy_unit, 0},
     3,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     6,
     3,
     6,
     3},
    {{place_busy_unit, 0},
     257,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     9,
     1,
     9,
     1},
    {{place_busy_unit, 0},
     257,
     1u,
     42468u,
     32768u,
     2u,
     42469u,
     32768u,
     3u,
     42470u,
     32768u,
     10,
     0,
     10,
     0},
    {{place_busy_unit, 0},
     257,
     1u,
     42464u,
     32768u,
     0u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     10,
     0,
     10,
     0},
    {{place_busy_unit, 0},
     -254,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     3u,
     42466u,
     32768u,
     10,
     1,
     10,
     1},
    {{place_busy_unit, 0},
     -254,
     1u,
     42468u,
     32768u,
     2u,
     42469u,
     32768u,
     3u,
     42470u,
     32768u,
     11,
     0,
     11,
     0},
    {{place_busy_unit, 0},
     -254,
     1u,
     42464u,
     32768u,
     2u,
     42465u,
     32768u,
     0u,
     42466u,
     32768u,
     11,
     0,
     11,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlaceBusyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlaceBusyChange place_busy_changes[] = {
    {place_busy_unit, 38, 0xe4},
    {place_busy_unit, 66, 0xe5},
    {place_busy_unit, 94, 0xe6},
    {place_busy_unit, 38, 0xe4},
    {place_busy_unit, 66, 0xe5},
    {place_busy_unit, 94, 0xe6},
    {place_busy_unit, 38, 0xe4},
    {place_busy_unit, 66, 0xe5},
    {place_busy_unit, 94, 0xe6},
    {place_busy_unit, 66, 0xe5},
    {place_busy_unit, 94, 0xe6},
};

enum PlaceBusyCalled : uint8_t { place_busy_calls_clear_target };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlaceBusyCall {
    PlaceBusyCalled called{};
    uint8_t argument_count{};
    PlaceBusyRef arguments[2]{};
    PlaceBusyRef result{};
};

inline constexpr PlaceBusyCall place_busy_calls[] = {
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 0}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 1}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 2}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 0}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 1}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 2}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 0}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 1}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 2}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 1}}, {-1, 0}},
    {place_busy_calls_clear_target, 2, {{place_busy_unit, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases mntvjvtgtg.

/// Applies the recorded changes, checking the whole unit including the other two slots.
template <class Case, class Change>
void check_unit(
    KingdomsUnit before, const KingdomsUnit& after, const Case& row, const Change* changes
) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    OA_CHECK(row.inunit.offset == 0);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        OA_CHECK(change.buffer == row.inunit.buffer);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof(before)) == 0);
}

/// Sets up the two target words without changing the surrounding bytes.
void set_target(KingdomsWeaponSlot& slot, int16_t id, uint16_t marker) {
    WeaponTarget target{};
    std::memcpy(&target, slot.block_after_weapon, sizeof(target));
    target.unit_or_x = id;
    target.marker_or_z = marker;
    std::memcpy(slot.block_after_weapon, &target, sizeof(target));
}

struct TargetCalls {
    KingdomsUnit* placed{};
    uint32_t slots[3]{};
    uint32_t count{};
};

/// Checks that the target has been cleared before the busy transition calls back.
void clear_target(void* context, KingdomsUnit& unit, uint32_t slot) {
    auto& calls = *static_cast<TargetCalls*>(context);
    OA_CHECK(&unit == calls.placed);
    OA_CHECK(calls.count < 3 && slot < 3);
    if (calls.count >= 3 || slot >= 3)
        return;
    calls.slots[calls.count++] = slot;
    OA_CHECK((unit.weapons[slot].flags & 4) != 0);
    WeaponTarget target{};
    std::memcpy(&target, unit.weapons[slot].block_after_weapon, sizeof(target));
    OA_CHECK(target.unit_or_x == 0 && target.marker_or_z == 0x8000);
}

/// Exercises both callbacks through the placement table with the same match context.
void check_placement() {
    core::units::UnitCalls calls{};
    TargetCalls log{};
    calls.context = &log;
    bind_weapon_slots<clear_target>(calls);
    OA_CHECK(calls.context == &log);
    for (const auto& row : place_clear_cases) {
        KingdomsUnit unit{};
        std::memset(&unit, 0xa5, sizeof(unit));
        log = {&unit};
        set_target(unit.weapons[0], row.unit_id0, row.unit_marker0);
        set_target(unit.weapons[1], row.unit_id1, row.unit_marker1);
        set_target(unit.weapons[2], row.unit_id2, row.unit_marker2);
        const KingdomsUnit before = unit;
        calls.clear_weapon_words(calls.context, unit, row.slot);
        check_unit(before, unit, row, place_clear_changes);
        OA_CHECK(log.count == 0);
    }

    for (const auto& row : place_busy_cases) {
        KingdomsUnit unit{};
        log = {&unit};
        unit.weapons[0].weapon = row.unit_weapon0;
        unit.weapons[1].weapon = row.unit_weapon1;
        unit.weapons[2].weapon = row.unit_weapon2;
        unit.weapons[0].flags = row.unit_flags0;
        unit.weapons[1].flags = row.unit_flags1;
        unit.weapons[2].flags = row.unit_flags2;
        const uint16_t markers[] = {row.unit_marker0, row.unit_marker1, row.unit_marker2};
        for (int32_t slot = 0; slot < 3; ++slot) {
            calls.clear_weapon_words(calls.context, unit, slot);
            WeaponTarget target{};
            std::memcpy(&target, unit.weapons[slot].block_after_weapon, sizeof(target));
            OA_CHECK(target.unit_or_x == 0 && target.marker_or_z == markers[slot]);
        }
        const KingdomsUnit before = unit;
        calls.ready_weapon_slot(calls.context, unit, row.slot);
        check_unit(before, unit, row, place_busy_changes);
        OA_CHECK(log.count == row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = place_busy_calls[row.first_call + i];
            OA_CHECK(call.called == place_busy_calls_clear_target);
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(call.arguments[0].buffer == row.inunit.buffer);
            OA_CHECK(call.arguments[0].offset == 0);
            OA_CHECK(call.arguments[1].buffer == -1);
            OA_CHECK(call.arguments[1].offset == log.slots[i]);
        }
    }
}
} // namespace

int main() {
    check_placement();
    return oa::test::check_exit_status();
}
