// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Raw script checksums and the thread a wind change leaves ready to run.
#include "oa/kingdoms/sim/script/wind.hpp"

#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
namespace wind = oa::kingdoms::sim::script::wind;
namespace state = oa::sim::script_state;
namespace us = oa::sim::unit_script;
namespace vm = oa::sim::script_vm;

// Reference cases, generated: set zzztwzykhq, 6 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindStartCase {
    const char* name{};
    WindStartRef self{};
    uint16_t unit_heading{};
    uint32_t definition_traits{};
    int32_t game_speed{};
    int16_t game_direction{};
    uint16_t game_changed{};
    uint32_t machine_active{};
    uint32_t program_count{};
    WindStartRef world{};
    /// Index into wind_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WindStartCase wind_start_cases[] = {
    {"unchanged",
     {wind_start_unit, 0},
     7u,
     2147483648u,
     1,
     21,
     65534u,
     0u,
     2u,
     {wind_start_game, 0},
     0,
     0},
    {"no wind trait",
     {wind_start_unit, 0},
     0u,
     2147483647u,
     2,
     -1,
     1u,
     0u,
     2u,
     {wind_start_game, 0},
     0,
     0},
    {"positive difference",
     {wind_start_unit, 0},
     0u,
     2147483648u,
     123456,
     -1,
     1u,
     0u,
     2u,
     {wind_start_game, 0},
     0,
     21},
    {"negative difference",
     {wind_start_unit, 0},
     65535u,
     4294967295u,
     -37,
     0,
     65535u,
     0u,
     2u,
     {wind_start_game, 0},
     21,
     21},
    {"equal headings",
     {wind_start_unit, 0},
     32768u,
     2147483648u,
     0,
     (-32767 - 1),
     1u,
     0u,
     2u,
     {wind_start_game, 0},
     42,
     21},
    {"missing name",
     {wind_start_unit, 0},
     36u,
     2147483648u,
     20,
     55,
     1u,
     0u,
     1u,
     {wind_start_game, 0},
     63,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WindStartChange wind_start_changes[] = {
    {wind_start_machine, 35, 0x01},   {wind_start_machine, 36, 0x01},
    {wind_start_machine, 40, 0x01},   {wind_start_machine, 60, 0x01},
    {wind_start_machine, 68, 0x40},   {wind_start_machine, 69, 0xe2},
    {wind_start_machine, 70, 0x01},   {wind_start_machine, 71, 0x00},
    {wind_start_machine, 72, 0xff},   {wind_start_machine, 73, 0xff},
    {wind_start_machine, 74, 0x00},   {wind_start_machine, 75, 0x00},
    {wind_start_machine, 76, 0x00},   {wind_start_machine, 77, 0x00},
    {wind_start_machine, 78, 0x00},   {wind_start_machine, 79, 0x00},
    {wind_start_machine, 80, 0x00},   {wind_start_machine, 81, 0x00},
    {wind_start_machine, 82, 0x00},   {wind_start_machine, 83, 0x00},
    {wind_start_machine, 2656, 0x01}, {wind_start_machine, 35, 0x01},
    {wind_start_machine, 36, 0x01},   {wind_start_machine, 40, 0x01},
    {wind_start_machine, 60, 0x01},   {wind_start_machine, 68, 0xdb},
    {wind_start_machine, 69, 0xff},   {wind_start_machine, 70, 0xff},
    {wind_start_machine, 71, 0xff},   {wind_start_machine, 72, 0x01},
    {wind_start_machine, 73, 0x00},   {wind_start_machine, 74, 0xff},
    {wind_start_machine, 75, 0xff},   {wind_start_machine, 76, 0x00},
    {wind_start_machine, 77, 0x00},   {wind_start_machine, 78, 0x00},
    {wind_start_machine, 79, 0x00},   {wind_start_machine, 80, 0x00},
    {wind_start_machine, 81, 0x00},   {wind_start_machine, 82, 0x00},
    {wind_start_machine, 83, 0x00},   {wind_start_machine, 2656, 0x01},
    {wind_start_machine, 35, 0x01},   {wind_start_machine, 36, 0x01},
    {wind_start_machine, 40, 0x01},   {wind_start_machine, 60, 0x01},
    {wind_start_machine, 68, 0x00},   {wind_start_machine, 69, 0x00},
    {wind_start_machine, 70, 0x00},   {wind_start_machine, 71, 0x00},
    {wind_start_machine, 72, 0x00},   {wind_start_machine, 73, 0x00},
    {wind_start_machine, 74, 0x00},   {wind_start_machine, 75, 0x00},
    {wind_start_machine, 76, 0x00},   {wind_start_machine, 77, 0x00},
    {wind_start_machine, 78, 0x00},   {wind_start_machine, 79, 0x00},
    {wind_start_machine, 80, 0x00},   {wind_start_machine, 81, 0x00},
    {wind_start_machine, 82, 0x00},   {wind_start_machine, 83, 0x00},
    {wind_start_machine, 2656, 0x01},
};

// End of reference cases zzztwzykhq.
// Reference cases, generated: set zhqssxmzvy, 6 cases. Do not edit by hand.
enum ScriptHashBuffer : int8_t { script_hash_definition, script_hash_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptHashRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScriptHashCase {
    const char* name{};
    ScriptHashRef self{};
    uint8_t definition_key[8]{};
    uint32_t definition_hash{};
    uint8_t file_head[8]{};
    /// Index into script_hash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into script_hash_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScriptHashCase script_hash_cases[] = {
    {"stored",
     {script_hash_definition, 0},
     {115u, 116u, 111u, 114u, 109u, 0u, 0u, 0u},
     2147483648u,
     {165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u},
     0,
     0,
     0,
     0},
    {"missing",
     {script_hash_definition, 0},
     {98u, 114u, 101u, 101u, 122u, 101u, 0u, 0u},
     0u,
     {165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u},
     0,
     0,
     0,
     3},
    {"empty",
     {script_hash_definition, 0},
     {116u, 111u, 119u, 101u, 114u, 0u, 0u, 0u},
     0u,
     {165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u},
     0,
     0,
     3,
     4},
    {"binary",
     {script_hash_definition, 0},
     {119u, 105u, 110u, 100u, 0u, 0u, 0u, 0u},
     0u,
     {6u, 0u, 255u, 128u, 17u, 35u, 243u, 201u},
     0,
     4,
     7,
     4},
    {"index wrap",
     {script_hash_definition, 0},
     {109u, 105u, 108u, 108u, 0u, 0u, 0u, 0u},
     0u,
     {1u, 0u, 0u, 6u, 0u, 128u, 127u, 75u},
     4,
     4,
     11,
     4},
    {"word changed during read",
     {script_hash_definition, 0},
     {115u, 97u, 105u, 108u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 128u, 1u, 2u, 3u, 4u, 5u, 255u},
     8,
     4,
     15,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScriptHashChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScriptHashChange script_hash_changes[] = {
    {script_hash_definition, 134, 0x75},
    {script_hash_definition, 135, 0x71},
    {script_hash_definition, 136, 0x85},
    {script_hash_definition, 137, 0x91},
    {script_hash_definition, 134, 0xce},
    {script_hash_definition, 135, 0x16},
    {script_hash_definition, 136, 0x60},
    {script_hash_definition, 137, 0xf0},
    {script_hash_definition, 134, 0x43},
    {script_hash_definition, 135, 0xd5},
    {script_hash_definition, 136, 0xa9},
    {script_hash_definition, 137, 0xc7},
};

enum ScriptHashCalled : uint8_t {
    script_hash_calls_unlock,
    script_hash_calls_read,
    script_hash_calls_release,
    script_hash_calls_reload
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScriptHashCall {
    ScriptHashCalled called{};
    uint8_t argument_count{};
    ScriptHashRef arguments[2]{};
    ScriptHashRef result{};
};

inline constexpr ScriptHashCall script_hash_calls[] = {
    {script_hash_calls_unlock, 0, {}, {-1, 0}},
    {script_hash_calls_read, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {script_hash_calls_reload, 0, {}, {-1, 0}},
    {script_hash_calls_unlock, 0, {}, {-1, 0}},
    {script_hash_calls_read, 2, {{-2, 0}, {-2, 0}}, {script_hash_file, 0}},
    {script_hash_calls_release, 1, {{script_hash_file, 0}}, {-1, 0}},
    {script_hash_calls_reload, 0, {}, {-1, 0}},
    {script_hash_calls_unlock, 0, {}, {-1, 0}},
    {script_hash_calls_read, 2, {{-2, 0}, {-2, 0}}, {script_hash_file, 0}},
    {script_hash_calls_release, 1, {{script_hash_file, 0}}, {-1, 0}},
    {script_hash_calls_reload, 0, {}, {-1, 0}},
    {script_hash_calls_unlock, 0, {}, {-1, 0}},
    {script_hash_calls_read, 2, {{-2, 0}, {-2, 0}}, {script_hash_file, 0}},
    {script_hash_calls_release, 1, {{script_hash_file, 0}}, {-1, 0}},
    {script_hash_calls_reload, 0, {}, {-1, 0}},
    {script_hash_calls_unlock, 0, {}, {-1, 0}},
    {script_hash_calls_read, 2, {{-2, 0}, {-2, 0}}, {script_hash_file, 0}},
    {script_hash_calls_release, 1, {{script_hash_file, 0}}, {-1, 0}},
    {script_hash_calls_reload, 0, {}, {-1, 0}},
};
// End of reference cases zhqssxmzvy.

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

/// The file returned to the loader, including a possible table update during the read.
struct ReadInput {
    int32_t length{};
    uint32_t update{};
    const char* path{};
};

constexpr ReadInput reads[] = {
    {8, 0, ""},
    {-1, 0, "scripts\\breeze.cob"},
    {0, 0, "scripts\\tower.cob"},
    {8, 0, "scripts\\wind.cob"},
    {257, 0, "scripts\\mill.cob"},
    {8, 0x4321abcd, "scripts\\sail.cob"},
};
static_assert(std::size(reads) == std::size(script_hash_cases));

struct Loader {
    KingdomsUnitDef definition{};
    std::array<uint8_t, 257> file{};
    ReadInput input{};
    std::vector<ScriptHashCalled> calls{};
    std::string path{};
    uint32_t hash_at_reload{};
    bool borrowed{};
};

/// Opens the definition table for writing.
void unlock(void* context) {
    static_cast<Loader*>(context)->calls.push_back(script_hash_calls_unlock);
}

/// Supplies unmodified script bytes, or reports that the file was missing.
oa::sim::script_checksum::ScriptFile read_script(
    void* context,
    std::string_view directory,
    std::string_view key,
    std::string_view extension,
    uint32_t version
) {
    auto& loader = *static_cast<Loader*>(context);
    loader.calls.push_back(script_hash_calls_read);
    loader.path.append(directory).append("\\").append(key).append(".").append(extension);
    OA_CHECK(version == 6);
    if (loader.input.length < 0)
        return {};
    if (loader.input.update != 0)
        loader.definition.script_hash = loader.input.update;
    loader.borrowed = true;
    return {loader.file.data(), static_cast<std::size_t>(loader.input.length), true};
}

/// Returns the file and snapshots the table at the end of a read.
void reload(void* context) {
    auto& loader = *static_cast<Loader*>(context);
    if (loader.borrowed) {
        loader.calls.push_back(script_hash_calls_release);
        loader.borrowed = false;
    }
    loader.calls.push_back(script_hash_calls_reload);
    loader.hash_at_reload = loader.definition.script_hash;
}

/// Checks the file request, table update and every byte of the definition.
void check_script_hash(const ScriptHashCase& test, ReadInput input) {
    Loader loader{};
    loader.input = input;
    loader.definition.script_hash = test.definition_hash;
    std::memcpy(loader.definition.unitname, test.definition_key, sizeof test.definition_key);
    loader.file.fill(0xa5);
    std::copy(std::begin(test.file_head), std::end(test.file_head), loader.file.begin());
    auto expected = loader.definition;
    for (const auto& change :
         std::span(script_hash_changes).subspan(test.first_change, test.change_count)) {
        OA_CHECK(change.buffer == script_hash_definition);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }

    wind::cob_hash_scripts_file(loader.definition, {&loader, unlock, read_script, reload});
    OA_CHECK(loader.path == input.path);
    OA_CHECK(!loader.borrowed);
    OA_CHECK(loader.calls.size() == test.call_count);
    for (std::size_t i = 0; i < test.call_count; ++i) {
        const auto& call = script_hash_calls[test.first_call + i];
        OA_CHECK(i < loader.calls.size() && loader.calls[i] == call.called);
        if (call.called == script_hash_calls_read)
            OA_CHECK((call.result.buffer == script_hash_file) == (input.length >= 0));
        if (call.called == script_hash_calls_reload)
            OA_CHECK(loader.hash_at_reload == expected.script_hash);
    }
    OA_CHECK(std::memcmp(&loader.definition, &expected, sizeof expected) == 0);
}

} // namespace

void check_wind() {
    OA_CHECK(wind::not_implemented_routines().empty());
    OA_CHECK(std::strcmp(wind::wind_change_name, "WindChange") == 0);
    for (const auto& test : wind_start_cases)
        check_wind_start(test);
    for (std::size_t i = 0; i < std::size(script_hash_cases); ++i)
        check_script_hash(script_hash_cases[i], reads[i]);
}
