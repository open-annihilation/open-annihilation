// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit script threads share their live model across immediate and deferred calls.
#include "oa/kingdoms/sim/script/unit_host.hpp"
#include "oa/base/game_math.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/sim/script.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace script = oa::kingdoms::sim::script;
namespace vm = oa::sim::script_vm;
namespace us = oa::sim::unit_script;
namespace state = oa::sim::script_state;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/script/tests/cases/unit_host_test.txt"};

enum HostAngleBuffer : int8_t { host_angle_machine, host_angle_model };

struct HostAngleCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t axis{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_angle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_angle_cases = reference_file.cases<HostAngleCase, 9>("host_angle");
inline const auto& host_angle_changes = reference_file.changes<32>("host_angle");

enum HostVisibleBuffer : int8_t { host_visible_machine, host_visible_model };

struct HostVisibleCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_visible_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_visible_cases = reference_file.cases<HostVisibleCase, 9>("host_visible");
inline const auto& host_visible_changes = reference_file.changes<23>("host_visible");

enum HostCachedBuffer : int8_t { host_cached_machine, host_cached_model };

struct HostCachedCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_cached_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_cached_cases = reference_file.cases<HostCachedCase, 9>("host_cached");
inline const auto& host_cached_changes = reference_file.changes<23>("host_cached");

enum HostShadedBuffer : int8_t { host_shaded_machine, host_shaded_model };

struct HostShadedCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_shaded_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_shaded_cases = reference_file.cases<HostShadedCase, 9>("host_shaded");
inline const auto& host_shaded_changes = reference_file.changes<12>("host_shaded");

enum HostShadowBuffer : int8_t { host_shadow_machine, host_shadow_model };

struct HostShadowCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t value{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    /// Index into host_shadow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_shadow_cases = reference_file.cases<HostShadowCase, 9>("host_shadow");
inline const auto& host_shadow_changes = reference_file.changes<12>("host_shadow");

enum HostShownBuffer : int8_t { host_shown_machine, host_shown_model };

struct HostShownCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint8_t result{};
};

inline const auto& host_shown_cases = reference_file.cases<HostShownCase, 9>("host_shown");

enum HostCacheBuffer : int8_t { host_cache_machine, host_cache_model };

struct HostCacheCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint8_t result{};
};

inline const auto& host_cache_cases = reference_file.cases<HostCacheCase, 9>("host_cache");

enum HostShadeBuffer : int8_t { host_shade_machine, host_shade_model };

struct HostShadeCase {
    oa::test::Ref self{};
    uint32_t piece{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint8_t result{};
};

inline const auto& host_shade_cases = reference_file.cases<HostShadeCase, 9>("host_shade");

enum HostStartBuffer : int8_t { host_start_machine, host_start_model, host_start_dispatch, host_start_entries, host_start_program, host_start_names, host_start_text, host_start_code, host_start_motions };

struct HostStartCase {
    oa::test::Ref self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    int32_t result{};
    /// Index into host_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_start_cases = reference_file.cases<HostStartCase, 6>("host_start");
inline const auto& host_start_changes = reference_file.changes<72>("host_start");

enum HostInvokeBuffer : int8_t { host_invoke_machine, host_invoke_model, host_invoke_dispatch, host_invoke_entries, host_invoke_program, host_invoke_names, host_invoke_text, host_invoke_code, host_invoke_motions };

struct HostInvokeCase {
    oa::test::Ref self{};
    oa::test::Ref query{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t count{};
    int32_t time{};
    uint32_t second{};
    uint32_t third{};
    uint32_t fourth{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    int32_t result{};
    /// Index into host_invoke_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_invoke_cases = reference_file.cases<HostInvokeCase, 6>("host_invoke");
inline const auto& host_invoke_changes = reference_file.changes<56>("host_invoke");

enum HostControlsBuffer : int8_t { host_controls_machine, host_controls_model, host_controls_dispatch, host_controls_entries, host_controls_program, host_controls_names, host_controls_text, host_controls_code, host_controls_motions, host_controls_unit, host_controls_rider, host_controls_child };

struct HostControlsCase {
    oa::test::Ref self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t model_draw{};
    uint32_t model_dirty{};
    uint8_t model_refresh{};
    uint16_t model_stamp{};
    uint16_t model_flags{};
    int16_t model_angles[3]{};
    uint16_t unit_slot{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_child{};
    uint32_t unit_changed{};
    uint16_t rider_slot{};
    uint16_t child_slot{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into host_controls_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_controls_cases = reference_file.cases<HostControlsCase, 6>("host_controls");
inline const auto& host_controls_changes = reference_file.changes<104>("host_controls");

enum CobChainHasIdBuffer : int8_t { cob_chain_has_id_vm, cob_chain_has_id_table, cob_chain_has_id_units };

struct CobChainHasIdCase {
    const char* name{};
    oa::test::Ref machine{};
    uint32_t query{};
    oa::test::Ref vm_object{};
    oa::test::Ref table_unit{};
    uint16_t units_carrier{};
    oa::test::Ref units_head{};
    uint16_t units_first{};
    oa::test::Ref units_next{};
    uint16_t units_last{};
    uint16_t units_other{};
    uint32_t result{};
};

inline const auto& cob_chain_has_id_cases = reference_file.cases<CobChainHasIdCase, 3>("cob_chain_has_id");

// clang-format on

/// A script bound before its model is installed. The two links deliberately differ.
struct Match {
    static constexpr uint32_t unit_slot_count = 5;
    KingdomsUnit storage[unit_slot_count]{};
    KingdomsUnit* units{storage};
    uint32_t seed{};
    /// The unit array starts at this place, so a carrier link names a place.
    KingdomsGame game{};
    KingdomsModelObject object{};
    std::vector<KingdomsModelPiece> pieces;
    script::UnitHost host;

    /// Creates one stable host and then installs the model.
    explicit Match(std::size_t count = 2) : pieces(count), host(storage[1], {this, model, world}) {
        game.unit_array_begin = 4096;
        game.unit_array_end = game.unit_array_begin + (unit_slot_count - 1) * sizeof(KingdomsUnit);
        storage[1].slot_index = 1;
        storage[1].script = 2;
        storage[1].script_machine = 7;
    }

    /// Resolves the single model link.
    static script::HostModel model(void* context, oa_ref32 link) {
        auto& match = *static_cast<Match*>(context);
        OA_CHECK(link == 7);
        return {match.object, match.pieces};
    }

    /// Supplies the unit pool and an empty motion table during Create.
    static script::values::ValueWorld world(void* context, KingdomsUnit& unit) {
        auto& match = *static_cast<Match*>(context);
        OA_CHECK(&unit == &match.storage[1]);
        script::values::ValueWorld result{};
        result.grid.units = match.units;
        result.grid.units_end = match.units + match.unit_slot_count - 1;
        result.grid.random_state = &match.seed;
        result.grid.game = &match.game;
        return result;
    }

    /// Sets the model fields read and written by the piece operations.
    void load(const auto& row) {
        object = {};
        object.draw_count = row.model_draw;
        object.transform_dirty = row.model_dirty;
        object.refresh_layers = row.model_refresh;
        auto& piece = pieces[1];
        piece = {};
        piece.flags = row.model_flags;
        piece.transform_stamp = row.model_stamp;
        piece.pitch = row.model_angles[0];
        piece.heading = row.model_angles[1];
        piece.bank = row.model_angles[2];
    }

    /// Puts the contiguous model records in their recorded order.
    auto bytes() const {
        std::array<uint8_t, sizeof(KingdomsModelObject) + 2 * sizeof(KingdomsModelPiece)> result{};
        std::memcpy(result.data(), &object, sizeof object);
        std::memcpy(result.data() + sizeof object, pieces.data(), 2 * sizeof(KingdomsModelPiece));
        return result;
    }
};

/// Checks a setter against every changed byte of the header and both pieces.
void writes(const auto& cases, const auto& changes, auto run) {
    for (const auto& row : cases) {
        Match match;
        match.load(row);
        auto expected = match.bytes();
        for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == 1);
            expected.at(change.offset) = change.value;
        }
        run(match.host, row);
        OA_CHECK(match.bytes() == expected);
    }
}

/// A piece the model does not have reads as zero, and every write or effect on it is passed over.
void missing_piece() {
    Match match;
    const auto before = match.bytes();
    const auto hooks = match.host.hooks();
    for (const uint32_t piece : {2u, 0xffffffffu}) {
        hooks.set_piece_flag(hooks.context, piece, 1);
        match.host.set_piece_position(piece, 0, 5);
        match.host.set_piece_angle(piece, 0, 5);
        match.host.set_piece_visible(piece, 0);
        match.host.set_piece_cached(piece, 1);
        match.host.set_piece_shaded(piece, 1);
        match.host.emit_sfx(piece, 1);
        match.host.explode(piece, 1);
        OA_CHECK(match.host.piece_position(piece, 0) == 0 && match.host.piece_angle(piece, 0) == 0);
        OA_CHECK(match.host.piece_visible(piece) == 0 && match.host.piece_cached(piece) == 0);
        OA_CHECK(match.host.piece_shaded(piece) == 0);
    }
    OA_CHECK(match.bytes() == before);
}

/// Attach and drop reach the match with the script's own numbers in the order it gave them, and
/// the piece instruction the profile replaces is passed over. The script runs on to its end.
void carry_requests() {
    constexpr uint32_t code[]{
        vm::opcode::push_constant,
        5,
        vm::opcode::push_constant,
        1,
        vm::opcode::push_constant,
        0,
        vm::opcode::attach_unit,
        vm::opcode::push_constant,
        5,
        vm::opcode::drop_unit,
        vm::opcode::push_constant,
        1,
        vm::opcode::pop_static,
        0,
        vm::opcode::return_
    };
    constexpr uint32_t entries[]{0};
    Match match;

    struct Requests {
        Match& match;
        std::array<int32_t, 3> attached{};
        int32_t dropped{};
    } requests{match};

    script::HostServices services{&requests};
    services.model = [](void* owner, oa_ref32 link) {
        return Match::model(&static_cast<Requests*>(owner)->match, link);
    };
    services.attach =
        [](void* owner, KingdomsUnit& unit, int32_t slot, int32_t piece, int32_t mode) {
            auto& seen = *static_cast<Requests*>(owner);
            OA_CHECK(&unit == &seen.match.storage[1]);
            seen.attached = {slot, piece, mode};
        };
    services.drop = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        auto& seen = *static_cast<Requests*>(owner);
        OA_CHECK(&unit == &seen.match.storage[1]);
        seen.dropped = slot;
    };
    script::UnitHost host{match.storage[1], services};
    vm::Vm machine(
        vm::Program{code, entries, 1, 2}, host, script::machine::profile(30, host.hooks())
    );
    const auto before = match.bytes();
    OA_CHECK(machine.start(0).ok() && machine.tick(0).ok());
    OA_CHECK((requests.attached == std::array<int32_t, 3>{5, 1, 0}) && requests.dropped == 5);
    OA_CHECK(machine.active_count() == 0 && machine.static_value(0) == 1);
    host.ignored_piece_op(1, 2, 3);
    OA_CHECK(match.bytes() == before);
}

/// Checks that each read returns its own bit without changing the model.
void reads(const auto& cases, auto read) {
    for (const auto& row : cases) {
        Match match;
        match.load(row);
        const auto before = match.bytes();
        OA_CHECK((match.host.*read)(row.piece) == row.result);
        OA_CHECK(match.bytes() == before);
    }
}

/// Reads the full thread bank and the active count through the shared state codec.
auto threads(const vm::Vm& machine) {
    const auto saved = machine.export_state(0);
    OA_CHECK(saved.ok());
    std::array<uint8_t, state::core_size(16)> bytes{};
    if (saved.ok()) {
        const auto& value = *saved.state;
        OA_CHECK(
            state::encode_layout(
                bytes, 0, value.contexts, value.active_context_count, {}, {}, {16}
            ) == state::LayoutStatus::ok
        );
    }
    return bytes;
}

/// Starts with the empty thread bank and zeroed movement axes of a newly bound unit.
void clear_threads(vm::Vm& machine) {
    state::State initial;
    initial.contexts.resize(16);
    for (auto& thread : initial.contexts.records)
        thread.stack_pointer = 0;
    initial.pieces.resize(2);
    OA_CHECK(!machine.import_state(initial));
}

/// Checks both passengers and a bystander in the same unit array.
void carrying() {
    for (const auto& row : cob_chain_has_id_cases) {
        Match match;
        OA_CHECK(row.machine.buffer == cob_chain_has_id_vm && row.machine.offset == 0);
        OA_CHECK(row.vm_object.buffer == cob_chain_has_id_table && row.vm_object.offset == 0);
        OA_CHECK(row.table_unit.buffer == cob_chain_has_id_units);
        OA_CHECK(row.table_unit.offset == sizeof(KingdomsUnit));
        OA_CHECK(row.units_head.buffer == cob_chain_has_id_units);
        OA_CHECK(row.units_next.buffer == cob_chain_has_id_units);
        match.object.unit = 2;
        match.storage[1].slot_index = row.units_carrier;
        match.storage[1].chain =
            match.game.unit_array_begin + static_cast<oa_ref32>(row.units_head.offset);
        match.storage[2].slot_index = row.units_first;
        match.storage[2].chain_next =
            match.game.unit_array_begin + static_cast<oa_ref32>(row.units_next.offset);
        match.storage[3].slot_index = row.units_last;
        match.storage[4].slot_index = row.units_other;
        OA_CHECK(match.host.is_carrying_unit(row.query) == row.result);
    }
}

/// Exercises carry queries, the pre-motion selectors, a live model write and the match generator.
void controls() {
    constexpr uint32_t code[]{0x10045000, 0x10021001, 91,         0x10044000, 0x10021001,
                              17,         0x10042000, 0x10021001, 29,         0x10042000,
                              0x10021001, 31,         0x10021001, 0,          0x10082000,
                              0x10021001, 0,          0x10021001, 32767,      0x10041000,
                              0x10021001, 1000,       0x10013000, 0x10065000};
    constexpr uint32_t entries[]{0, 15};
    for (const auto& row : host_controls_cases) {
        Match match;
        vm::Vm machine(
            vm::Program{code, entries, 0, 2},
            match.host,
            script::machine::profile(30, match.host.hooks())
        );
        OA_CHECK(!machine.program_error());
        clear_threads(machine);
        match.load(row);
        match.object.unit = 2;
        match.seed = row.seed;
        auto& unit = match.storage[1];
        unit.slot_index = row.unit_slot;
        unit.dirty_bits = row.unit_changed;
        unit.carrier = row.unit_carrier.buffer == host_controls_rider
                           ? match.game.unit_array_begin + 2 * sizeof(KingdomsUnit)
                           : 0;
        unit.chain = row.unit_child.buffer == host_controls_child
                         ? match.game.unit_array_begin + 3 * sizeof(KingdomsUnit)
                         : 0;
        match.storage[2].slot_index = row.rider_slot;
        match.storage[3].slot_index = row.child_slot;

        auto expected_unit = unit;
        auto expected_model = match.bytes();
        auto expected_threads = threads(machine);
        for (const auto& change :
             std::span{host_controls_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == host_controls_machine)
                expected_threads.at(change.offset - 32 + state::layout::contexts_offset) =
                    change.value;
            else if (change.buffer == host_controls_model)
                expected_model.at(change.offset) = change.value;
            else {
                OA_CHECK(change.buffer == host_controls_unit);
                reinterpret_cast<uint8_t*>(&expected_unit)[change.offset] = change.value;
            }
        }
        const auto started = machine.start(static_cast<uint32_t>(row.index));
        OA_CHECK(started.ok() == (row.result != 0));
        if (started.ok() && row.immediate)
            OA_CHECK(machine.tick(0).ok());
        OA_CHECK(threads(machine) == expected_threads);
        OA_CHECK(match.bytes() == expected_model);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof unit) == 0);
        OA_CHECK(row.seed_written && match.seed == row.seed_after);
        OA_CHECK(machine.script_faults().empty());
    }
}

/// Runs the indexed entry or invokes the second entry by name on the same machine as Create.
void starts(const auto& cases, const auto& changes) {
    constexpr uint32_t code[]{0x10021001, 0xfffcffff, 0x1000b000, 1,          2,
                              0x10005000, 1,          0x10007000, 1,          0x10009000,
                              1,          0x10021001, 1000,       0x10013000, 0x10065000,
                              0x10021002, 0,          0x1000c000, 1,          1,
                              0x1000d000, 1,          0x1000a000, 1,          0x10021001,
                              2000,       0x10013000, 0x10065000};
    constexpr uint32_t entries[]{0, 15};
    constexpr const char* names[]{"Create", "SetMaxReloadTime"};
    constexpr char queries[] = "Create\0\0SetMaxReloadTime\0setMaxReloadTime\0Absent";
    for (const auto& row : cases) {
        Match match;
        vm::Vm machine(
            vm::Program{code, entries, 0, 2},
            match.host,
            script::machine::profile(30, match.host.hooks())
        );
        OA_CHECK(!machine.program_error());
        clear_threads(machine);
        if constexpr (requires { row.query; }) {
            OA_CHECK(machine.start(0).ok());
            OA_CHECK(machine.tick(0).ok());
            OA_CHECK(machine.context(0).sleep_remaining == 30);
        }
        match.load(row);
        auto expected_model = match.bytes();
        auto expected_threads = threads(machine);
        for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == row.self.buffer)
                expected_threads.at(change.offset - 32 + state::layout::contexts_offset) =
                    change.value;
            else {
                OA_CHECK(change.buffer == 1);
                expected_model.at(change.offset) = change.value;
            }
        }
        bool started{};
        if constexpr (requires { row.query; }) {
            auto* unit = &match.storage[1];
            OA_CHECK(us::unit_script_attach(&match, unit, &machine, names, {}, vm::find_script));
            const us::ScriptArgs arguments{
                {row.time,
                 vm::as_signed(row.second),
                 vm::as_signed(row.third),
                 vm::as_signed(row.fourth)},
                row.count
            };
            const auto status = us::unit_script_call_name<vm::Vm>(
                &match,
                unit,
                queries + row.query.offset,
                names,
                vm::find_script,
                arguments,
                us::CallForm::arguments,
                row.immediate ? us::ScriptRun::immediate : us::ScriptRun::deferred
            );
            us::unit_script_detach(&match, unit, &machine);
            started = status == us::ScriptCallStatus::started;
        } else {
            started = machine.start(static_cast<uint32_t>(row.index)).ok();
            if (started && row.immediate)
                OA_CHECK(machine.tick(0).ok());
        }
        OA_CHECK(started == (row.result != 0));
        OA_CHECK(threads(machine) == expected_threads);
        OA_CHECK(match.bytes() == expected_model);
        OA_CHECK(machine.script_faults().empty());
    }
}

/// Runs Create on both installed commander images, retaining each host through the named call.
void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("commander scripts"));
    store.discover(oa::kingdoms_discovery_plan());
    for (const auto* name : {"ARAKING", "TARNECRO"}) {
        const auto file = store.read(std::string("scripts/") + name + ".COB");
        const auto loaded = script::program::cob_load_script_blob(file.bytes);
        OA_CHECK(loaded.ok());
        if (!loaded.ok())
            continue;
        const auto& image = *loaded.value;
        Match match(image.header.piece_count);
        match.object.unit = 2;
        match.object.piece_count = static_cast<int32_t>(image.header.piece_count);
        char title[32]{};
        auto owner =
            script::program::cob_init_script_owner(name, title, match.host, 30, match.host.hooks());
        script::program::cob_alloc_script_state(owner, &image);
        auto& machine = owner.machine;
        OA_CHECK(!machine.program_error());
        std::vector<const char*> names;
        for (const auto& entry : image.scripts)
            names.push_back(entry.name.c_str());
        auto* unit = &match.storage[1];
        OA_CHECK(us::unit_script_attach(&match, unit, &machine, names, {}, vm::find_script));
        const auto create = us::unit_script_call_name<vm::Vm>(
            &match,
            unit,
            "Create",
            names,
            vm::find_script,
            {},
            us::CallForm::bare,
            us::ScriptRun::immediate
        );
        OA_CHECK(create == us::ScriptCallStatus::started);
        OA_CHECK(machine.active_count() == (std::string_view(name) == "ARAKING" ? 3U : 4U));
        OA_CHECK(match.object.transform_dirty == 1);
        const auto status = us::unit_script_call_name<vm::Vm>(
            &match,
            unit,
            "SetMaxReloadTime",
            names,
            vm::find_script,
            {{30}, 1},
            us::CallForm::arguments,
            us::ScriptRun::deferred
        );
        OA_CHECK(
            status == us::ScriptCallStatus::started || status == us::ScriptCallStatus::no_function
        );
        OA_CHECK(machine.script_faults().empty());
        us::unit_script_detach(&match, unit, &machine);
    }
}

/// Answers every question of a script with a drawn number.
struct DrawnHost final : vm::Host {
    mutable uint32_t seed{7};

    int32_t draw(uint32_t bound) const {
        return static_cast<int32_t>(oa::base::game_math::random_bounded(seed, bound));
    }

    int32_t piece_position(uint32_t, uint32_t) const override { return draw(65536); }

    int32_t piece_angle(uint32_t, uint32_t) const override { return draw(65536); }

    uint32_t piece_visible(uint32_t) const override { return 1; }

    uint32_t piece_cached(uint32_t) const override { return 0; }

    uint32_t piece_shaded(uint32_t) const override { return 0; }

    void set_piece_position(uint32_t, uint32_t, int32_t) override {}

    void set_piece_angle(uint32_t, uint32_t, uint32_t) override {}

    void set_piece_visible(uint32_t, uint32_t) override {}

    void set_piece_cached(uint32_t, uint32_t) override {}

    void set_piece_shaded(uint32_t, uint32_t) override {}

    void emit_sfx(uint32_t, int32_t) override {}

    void explode(uint32_t, int32_t) override {}

    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override {
        return draw(3) == 0 ? 0 : draw(200) - 50;
    }

    void set_unit_value(int32_t, int32_t) override {}

    void attach_unit(int32_t, int32_t, int32_t) override { OA_CHECK(!"an installed attach"); }

    void drop_unit(int32_t) override { OA_CHECK(!"an installed drop"); }

    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override {}

    void dont_shadow(uint32_t) override {}

    uint32_t is_carrying_unit(uint32_t) override { return 0; }

    uint32_t carrier_unit_id() override { return 0; }

    uint32_t random_bounded(uint32_t bound) override {
        return static_cast<uint32_t>(draw(bound ? bound : 1));
    }
};

/// No installed unit script comes near the fewest instructions a step may always run, whichever
/// function starts with whichever numbers.
void installed_steps() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("unit scripts"));
    store.discover(oa::kingdoms_discovery_plan());
    std::size_t scripts = 0, longest = 0;
    std::string longest_name;
    for (const auto& found : store.find("scripts\\*.COB")) {
        const auto file = store.read("scripts\\" + found.name);
        const auto loaded = script::program::cob_load_script_blob(file.bytes);
        OA_CHECK(loaded.ok());
        if (!loaded.ok())
            continue;
        ++scripts;
        const auto& image = *loaded.value;
        for (uint32_t function = 0; function < image.entry_points.size(); ++function) {
            for (const int32_t number : {0, 1, -1, 90, 0x7fffffff, -0x7fffffff - 1}) {
                DrawnHost host;
                auto hooks = vm::MachineHooks{};
                hooks.set_piece_flag = [](void*, uint32_t, int32_t) {};
                hooks.play_sound = [](void*, uint32_t, int32_t) { return 0; };
                char title[32]{};
                auto owner = script::program::cob_init_script_owner("", title, host, 30, hooks);
                script::program::cob_alloc_script_state(owner, &image);
                auto& machine = owner.machine;
                OA_CHECK(machine.start(0).ok());
                OA_CHECK(
                    machine.start_parameterized(function, {number, number, number, number}, 4).ok()
                );
                for (uint32_t tick = 0; tick < 90; ++tick) {
                    script::machine::Allowance allowance{};
                    script::machine::step_scripts(machine, 1, allowance);
                    if (allowance.used > longest) {
                        longest = allowance.used;
                        longest_name = found.name + " " + image.scripts[function].name;
                    }
                }
            }
        }
    }
    std::printf("%zu scripts, longest step %zu in %s\n", scripts, longest, longest_name.c_str());
    OA_CHECK(scripts > 200);
    OA_CHECK(longest > 0 && longest < script::machine::least_instructions / 2);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        installed();
        installed_steps();
    } else {
        writes(host_angle_cases, host_angle_changes, [](auto& host, const auto& row) {
            host.set_piece_angle(row.piece, row.axis, row.value);
        });
        writes(host_visible_cases, host_visible_changes, [](auto& host, const auto& row) {
            host.set_piece_visible(row.piece, row.value);
        });
        writes(host_cached_cases, host_cached_changes, [](auto& host, const auto& row) {
            host.set_piece_cached(row.piece, row.value);
        });
        writes(host_shaded_cases, host_shaded_changes, [](auto& host, const auto& row) {
            host.set_piece_shaded(row.piece, row.value);
        });
        writes(host_shadow_cases, host_shadow_changes, [](auto& host, const auto& row) {
            const auto hooks = host.hooks();
            hooks.set_piece_flag(hooks.context, row.piece, vm::as_signed(row.value));
        });
        missing_piece();
        carry_requests();
        reads(host_shown_cases, &script::UnitHost::piece_visible);
        reads(host_cache_cases, &script::UnitHost::piece_cached);
        reads(host_shade_cases, &script::UnitHost::piece_shaded);
        carrying();
        controls();
        starts(host_start_cases, host_start_changes);
        starts(host_invoke_cases, host_invoke_changes);
    }
    return oa::test::check_exit_status();
}
