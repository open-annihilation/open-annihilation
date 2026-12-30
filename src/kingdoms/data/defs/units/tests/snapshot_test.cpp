// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saving and releasing the active unit definitions, including allocation failure.
#include "oa/kingdoms/data/defs_units/snapshot.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstring>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::data::defs_units;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/data/defs/units/tests/cases/snapshot_test.txt"};

enum SaveUnitsBuffer : int8_t { save_units_game, save_units_units, save_units_image };

struct SaveUnitsCase {
    oa::test::Ref game_table{};
    int32_t game_count{};
    uint16_t units_id{};
    uint32_t units_model{};
    oa::test::Ref world{};
    oa::test::Ref saved{};
    uint8_t changed{};
    uint32_t last_check{};
    bool changed_written{};
    uint8_t changed_after{};
    bool last_check_written{};
    uint32_t last_check_after{};
    /// Index into save_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveUnitsCalled : uint8_t { save_units_calls_protect, save_units_calls_allocate };

inline const auto& save_units_cases = reference_file.cases<SaveUnitsCase, 4>("save_units");
inline const auto& save_units_changes = reference_file.changes<3365>("save_units");
inline const auto& save_units_calls = reference_file.calls<SaveUnitsCalled, 2, 11>("save_units");

enum DiscardUnitsBuffer : int8_t { discard_units_game, discard_units_units, discard_units_image };

struct DiscardUnitsCase {
    oa::test::Ref game_table{};
    int32_t game_count{};
    uint16_t units_id{};
    uint32_t units_model{};
    oa::test::Ref world{};
    oa::test::Ref saved{};
    uint8_t changed{};
    uint32_t last_check{};
    bool changed_written{};
    uint8_t changed_after{};
    bool last_check_written{};
    uint32_t last_check_after{};
    /// Index into discard_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DiscardUnitsCalled : uint8_t { discard_units_calls_unprotect, discard_units_calls_release };

inline const auto& discard_units_cases = reference_file.cases<DiscardUnitsCase, 4>("discard_units");
inline const auto& discard_units_calls = reference_file.calls<DiscardUnitsCalled, 1, 8>("discard_units");

// clang-format on

/// Compares the entire reservation and checks the live records remain unchanged.
void check_save(const SaveUnitsCase& row) {
    std::array<KingdomsUnitDef, 2> table{};
    table[0].id = row.units_id;
    table[0].model = row.units_model;
    const std::array original = table;
    std::array<uint8_t, 1352> storage{};
    auto expected = storage;
    const auto calls = std::span(save_units_calls).subspan(row.first_call, row.call_count);
    const bool available = calls[1].result.buffer == save_units_image;
    UnitSnapshot snapshot{storage, {}, row.last_check, row.changed};
    if (!available)
        snapshot.storage = {};
    store_unit_snapshot(snapshot, std::span(table).first(static_cast<size_t>(row.game_count)));
    for (const auto change :
         std::span(save_units_changes).subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == save_units_image);
        expected[change.offset] = change.value;
    }
    OA_CHECK(storage == expected);
    OA_CHECK(std::memcmp(original.data(), table.data(), sizeof(table)) == 0);
    OA_CHECK(snapshot.restored == (row.changed_written ? row.changed_after : row.changed));
    OA_CHECK(snapshot.last_check == row.last_check);
    OA_CHECK(
        snapshot.image.size() == (available ? static_cast<size_t>(calls[1].arguments[1].offset) : 0)
    );
    if (available)
        OA_CHECK(snapshot.image.data() == storage.data());
}

/// Checks both the no-image path and releasing an existing image.
void check_discard(const DiscardUnitsCase& row) {
    std::array<uint8_t, 1352> storage{};
    UnitSnapshot snapshot{storage, {}, row.last_check, row.changed};
    if (row.saved.buffer == discard_units_image)
        snapshot.image = storage;
    const auto calls = std::span(discard_units_calls).subspan(row.first_call, row.call_count);
    OA_CHECK(calls.back().called == discard_units_calls_unprotect);
    OA_CHECK(calls.back().arguments[0].buffer == discard_units_units);
    OA_CHECK((calls.front().arguments[0].buffer == discard_units_image) == !snapshot.image.empty());
    if (!snapshot.image.empty()) {
        OA_CHECK(calls.size() == 3);
        OA_CHECK(calls.front().called == discard_units_calls_unprotect);
        OA_CHECK(calls[1].called == discard_units_calls_release);
        OA_CHECK(calls[1].arguments[0].buffer == discard_units_image);
    }
    discard_unit_snapshot(snapshot);
    OA_CHECK(snapshot.image.empty());
    OA_CHECK(
        snapshot.last_check == (row.last_check_written ? row.last_check_after : row.last_check)
    );
    OA_CHECK(snapshot.restored == row.changed);
}
} // namespace

int main() {
    for (const auto& row : save_units_cases)
        check_save(row);
    for (const auto& row : discard_units_cases)
        check_discard(row);
    return oa::test::check_exit_status();
}
