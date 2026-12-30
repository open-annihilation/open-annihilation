// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Weapon targets and busy transitions through the unit placement calls.
#include "oa/kingdoms/sim/combat/slots.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/combat/tests/cases/slots_test.txt"
};

enum PlaceClearBuffer : int8_t { place_clear_unit };

struct PlaceClearCase {
    const char* name{};
    oa::test::Ref inunit{};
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

inline const auto& place_clear_cases = reference_file.cases<PlaceClearCase, 18>("place_clear");
inline const auto& place_clear_changes = reference_file.changes<43>("place_clear");

enum PlaceBusyBuffer : int8_t { place_busy_unit };

struct PlaceBusyCase {
    oa::test::Ref inunit{};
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

enum PlaceBusyCalled : uint8_t { place_busy_calls_clear_target };

inline const auto& place_busy_cases = reference_file.cases<PlaceBusyCase, 18>("place_busy");
inline const auto& place_busy_changes = reference_file.changes<11>("place_busy");
inline const auto& place_busy_calls = reference_file.calls<PlaceBusyCalled, 2, 11>("place_busy");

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
