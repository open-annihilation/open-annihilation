// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The thread a wind change leaves ready to run.
#include "oa/kingdoms/sim/script/wind.hpp"

#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
namespace wind = oa::kingdoms::sim::script::wind;
namespace state = oa::sim::script_state;
namespace us = oa::sim::unit_script;
namespace vm = oa::sim::script_vm;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/script/tests/cases/wind_test.txt"
};

enum WindStartBuffer : int8_t {
    wind_start_unit,
    wind_start_definition,
    wind_start_game,
    wind_start_machine,
    wind_start_program,
    wind_start_entries,
    wind_start_names,
    wind_start_text,
    wind_start_code
};

struct WindStartCase {
    const char* name{};
    oa::test::Ref self{};
    uint16_t unit_heading{};
    uint32_t definition_traits{};
    int32_t game_speed{};
    int16_t game_direction{};
    uint16_t game_changed{};
    uint32_t machine_active{};
    uint32_t program_count{};
    oa::test::Ref world{};
    /// Index into wind_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& wind_start_cases = reference_file.cases<WindStartCase, 6>("wind_start");
inline const auto& wind_start_changes = reference_file.changes<63>("wind_start");

struct ScriptUnits {
    KingdomsUnit* units{};
    uint32_t unit_slot_count{};
};

/// Encodes the bank of sixteen threads followed by its active count.
auto thread_bytes(const state::State& saved) {
    std::array<uint8_t, 2632> bytes{};
    OA_CHECK(
        state::encode_layout(
            bytes, 0, saved.contexts, saved.active_context_count, {}, {}, state::MachineLayout{16}
        ) == state::LayoutStatus::ok
    );
    return bytes;
}

/// Checks both gates, exact name selection and every byte of the deferred start.
void check_wind_start(const WindStartCase& test) {
    constexpr const char* names[] = {"windchange", "WindChange"};
    constexpr uint32_t entries[] = {0, 1};
    constexpr uint32_t code[] = {0x10065000, 0x10065000};
    const auto functions = std::span(names).first(test.program_count);
    vm::Vm instance(
        vm::Program{code, std::span(entries).first(test.program_count)},
        oa::kingdoms::sim::script::machine::profile(30, {})
    );
    state::State initial;
    initial.contexts.resize(16);
    initial.active_context_count = test.machine_active;
    for (std::size_t i = 0; i < initial.contexts.size(); ++i)
        initial.contexts[i].stack_pointer = 0;
    std::fill_n(initial.contexts[0].slots.begin(), 4, 0x55555555);
    OA_CHECK(!instance.import_state(initial));

    KingdomsUnit units[2]{};
    ScriptUnits world{units, 2};
    auto& unit = world.units[1];
    unit.heading = test.unit_heading;
    KingdomsUnitDef definition{};
    definition.trait_flags = test.definition_traits;
    KingdomsGame game{};
    game.wind_changed = test.game_changed;
    game.wind_speed = test.game_speed;
    game.wind_dir = test.game_direction;
    const auto before = unit;
    OA_CHECK(us::unit_script_attach(&world, &unit, &instance, functions, {}, vm::find_script));
    auto* script = us::unit_script_of<vm::Vm>(&world, &unit);
    OA_CHECK(script);
    wind::cob_start_wind_change(*script, game, unit, definition, functions);
    us::unit_script_detach(&world, &unit, &instance);
    OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);

    auto expected = thread_bytes(initial);
    constexpr std::size_t first_live_thread = 32;
    for (const auto& change :
         std::span(wind_start_changes).subspan(test.first_change, test.change_count)) {
        OA_CHECK(change.buffer == wind_start_machine);
        expected.at(change.offset - first_live_thread + state::layout::contexts_offset) =
            change.value;
    }
    const auto saved = instance.export_state(0);
    OA_CHECK(saved.ok());
    if (saved.ok())
        OA_CHECK(thread_bytes(*saved.state) == expected);
}

} // namespace

void check_wind() {
    OA_CHECK(std::strcmp(wind::wind_change_name, "WindChange") == 0);
    for (const auto& test : wind_start_cases)
        check_wind_start(test);
}
