// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit placement, model and script caches, variant files and immediate Create.
#include "oa/kingdoms/sim/script.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "resting_pieces.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <string_view>
#include <utility>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::script;
namespace vm = oa::sim::script_vm;
namespace cob = oa::formats::cob;

struct Paths {
    std::string_view geometry;
    std::string_view probe;
    std::string_view load;
};

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/script/tests/cases/binding_test.txt"
};

enum BindBuffer : int8_t {
    bind_unit,
    bind_def,
    bind_object,
    bind_model_name,
    bind_owner,
    bind_image,
    bind_table,
    bind_create,
    bind_other,
    bind_links
};

struct BindCase {
    const char* name{};
    oa::test::Ref target{};
    uint16_t unit_slot{};
    oa::test::Ref unit_definition{};
    uint32_t unit_script{};
    uint32_t unit_model{};
    uint16_t def_id{};
    uint32_t def_side{};
    int32_t def_height{};
    oa::test::Ref def_name{};
    oa::test::Ref def_image{};
    uint32_t def_model{};
    uint32_t object_draws{};
    uint32_t object_unit{};
    uint8_t model_name_first{};
    oa::test::Ref owner_image{};
    uint32_t image_count{};
    oa::test::Ref image_table{};
    oa::test::Ref table_first{};
    oa::test::Ref table_second{};
    uint32_t links_unit{};
    uint32_t links_owner{};
    uint32_t links_image{};
    uint32_t links_object{};
    uint32_t variant{};
    /// Index into bind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindCalled : uint8_t {
    bind_calls_unlock,
    bind_calls_text,
    bind_calls_geometry,
    bind_calls_height,
    bind_calls_probe,
    bind_calls_close,
    bind_calls_load,
    bind_calls_allocate,
    bind_calls_title,
    bind_calls_attach,
    bind_calls_build,
    bind_calls_pieces,
    bind_calls_start,
    bind_calls_plain
};

using BindCall = oa::test::Call<BindCalled, 4>;

inline const auto& bind_cases = reference_file.cases<BindCase, 24>("bind");
inline const auto& bind_changes = reference_file.changes<485>("bind");
inline const auto& bind_calls = reference_file.calls<BindCalled, 4, 206>("bind");

constexpr Paths paths[] = {
    {"ARAKING", "", "scripts\\ARAKING.COB"},
    {"TARNECRO", "", "scripts\\TARNECRO.COB"},
    {"foo.ext", "", ""},
    {"Q", "", "scripts\\Q.COB"},
    {"vErLiege", "", "scripts\\vErLiege.COB"},
    {"1234567890123456789012345678901", "", ""},
    {"Dragon", "scripts-Mod\\TARNECRO.COB", "scripts\\TARNECRO.COB"},
    {"Dragon", "scripts-Mod\\foo.COB", "scripts-Mod\\foo.COB"},
    {"Dragon", "", ""},
    {"", "scripts-Mod\\vErLiege.COB", "scripts-Mod\\vErLiege.COB"},
    {"",
     "scripts-Mod\\1234567890123456789012345678901.COB",
     "scripts\\1234567890123456789012345678901.COB"},
    {"", "", ""},
    {"", "", "scripts\\foo.COB"},
    {"", "scripts-Mod\\Q.COB", "scripts-Mod\\Q.COB"},
    {"", "", ""},
    {"",
     "scripts-Mod\\1234567890123456789012345678901.COB",
     "scripts-Mod\\1234567890123456789012345678901.COB"},
    {"", "", "scripts\\ARAKING.COB"},
    {"", "", ""},
    {"Q", "scripts-Mod\\Q.COB", "scripts\\Q.COB"},
    {"vErLiege", "scripts-Mod\\vErLiege.COB", "scripts-Mod\\vErLiege.COB"},
    {"1234567890123456789012345678901", "", ""},
    {"ARAKING", "scripts-Mod\\ARAKING.COB", "scripts-Mod\\ARAKING.COB"},
    {"TARNECRO", "scripts-Mod\\TARNECRO.COB", "scripts\\TARNECRO.COB"},
    {"foo.ext", "", ""},
};

enum BindObjectRefBuffer : int8_t { bind_object_ref_machine };

struct BindObjectRefCase {
    const char* name{};
    oa::test::Ref owner{};
    uint32_t object{};
    uint32_t machine_object{};
    /// Index into bind_object_ref_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bind_object_ref_cases =
    reference_file.cases<BindObjectRefCase, 6>("bind_object_ref");
inline const auto& bind_object_ref_changes = reference_file.changes<16>("bind_object_ref");

/// Applies the recorded object link bytes, including a clear and an unchanged link.
void check_object_links() {
    for (const auto& row : bind_object_ref_cases) {
        OA_CHECK(row.owner.buffer == bind_object_ref_machine);
        UnitScriptSlot slot;
        slot.object = row.machine_object;
        std::array<uint8_t, 4> expected{};
        oa::base::bytes::store_le32(expected.data(), row.machine_object);
        for (const auto& change :
             std::span(bind_object_ref_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == row.owner.buffer);
            expected.at(change.offset - 2660) = change.value;
        }
        pieces::cob_bind_script_object(slot, row.object);
        OA_CHECK(slot.object == oa::base::bytes::load_le32(expected.data()));
    }
}

/// Both functions set a different piece's flag and then sleep for one second.
using File = std::array<uint8_t, 144>;

File script_file(const BindCase& row) {
    File bytes{};
    const uint32_t words[] = {6,          row.image_count,
                              2,          10,
                              1,          0,
                              92,         100,
                              108,        52,
                              116,        0,
                              0,          0x10009000,
                              0,          0x10021001,
                              1000,       0x10013000,
                              0x10009000, 1,
                              0x10021001, 1000,
                              0x10013000, 0,
                              5,          116,
                              123,        130,
                              135};
    for (std::size_t i = 0; i < std::size(words); ++i)
        oa::base::bytes::store_le32(bytes.data() + i * 4, words[i]);
    OA_CHECK(row.image_table.buffer == bind_table);
    std::memcpy(bytes.data() + 116, row.table_first.buffer == bind_create ? "Create" : "create", 7);
    std::memcpy(
        bytes.data() + 123, row.table_second.buffer == bind_create ? "Create" : "create", 7
    );
    std::memcpy(bytes.data() + 130, "base\0arm", 9);
    return bytes;
}

/// Consumes calls in order. Script construction and dispatch use the running machine.
struct Placement {
    const BindCase& row;
    const Paths& path;
    std::span<const BindCall> calls;
    File file;
    test::RestingPieces host{};
    KingdomsUnit units[4]{};
    KingdomsUnitDef defs[4]{};
    KingdomsModelObject objects[2]{};
    cob::CobProgram images[4]{};
    UnitScriptSlot slots[4]{};
    const char* names[3]{nullptr, nullptr, "Create"};
    KingdomsUnit& unit;
    KingdomsUnitDef& def;
    UnitScriptSlot& slot;
    KingdomsModelObject& object = objects[1];
    int64_t started = 4294967295LL;
    bool rejected{};
    bool modelless{};
    oa_ref32 loaded{};

    Placement(const BindCase& input, const Paths& expected)
        : row(input), path(expected),
          calls(std::span(bind_calls).subspan(row.first_call, row.call_count)),
          file(script_file(row)), unit(units[row.unit_slot]), def(defs[row.def_id]),
          slot(slots[row.unit_slot]) {
        OA_CHECK(row.target.buffer == bind_unit && row.unit_definition.buffer == bind_def);
        unit.slot_index = row.unit_slot;
        unit.def = row.def_id;
        unit.script = row.unit_script;
        unit.script_machine = row.unit_model;
        def.id = row.def_id;
        def.side = row.def_side;
        def.extent_or_model = row.def_height;
        def.object_name = row.def_name.buffer == bind_model_name ? 1 : 0;
        std::memcpy(def.unitname, row.name, std::strlen(row.name) + 1);
        def.model = row.def_model;
        if (row.def_image.buffer == bind_image) {
            auto loaded = program::cob_load_script_blob(file);
            OA_CHECK(loaded.ok());
            if (loaded.ok())
                images[row.def_id] = std::move(*loaded.value);
            def.script = row.def_id + 1u;
        }
        object.draw_count = row.object_draws;
        object.unit = row.object_unit;
    }

    const BindCall& next(BindCalled expected) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return bind_calls[0];
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == expected);
        return call;
    }

    static Placement& get(void* p) { return *static_cast<Placement*>(p); }

    static std::string_view object_name(void* p, const KingdomsUnitDef& definition) {
        auto& self = get(p);
        const auto& text = self.next(bind_calls_text);
        OA_CHECK(&definition == &self.def && text.arguments[0].buffer == bind_def);
        OA_CHECK(text.arguments[0].offset == 652);
        return self.row.model_name_first ? "Dragon" : "";
    }

    static oa_ref32 geometry(void* p, std::string_view key) {
        auto& self = get(p);
        const auto& load = self.next(bind_calls_geometry);
        OA_CHECK(key == self.path.geometry);
        const auto source = load.arguments[0];
        OA_CHECK(
            (source.buffer == bind_model_name && source.offset == 0) ||
            (source.buffer == bind_def && source.offset == 32)
        );
        self.loaded = static_cast<oa_ref32>(load.result.offset);
        return self.modelless ? 0 : self.loaded;
    }

    static oa_ref32 empty_geometry(void* p, std::string_view key) {
        auto& self = get(p);
        OA_CHECK(self.modelless && key == self.path.geometry);
        return self.loaded;
    }

    static int32_t height(void* p, oa_ref32 root) {
        auto& self = get(p);
        const auto& call = self.next(bind_calls_height);
        OA_CHECK(root == call.arguments[0].offset && root == self.def.model);
        return static_cast<int32_t>(call.result.offset);
    }

    static bool exists(void* p, const char* candidate) {
        auto& self = get(p);
        const auto& probe = self.next(bind_calls_probe);
        OA_CHECK(probe.arguments[0].buffer == -2 && self.path.probe == candidate);
        if (probe.result.offset == 0)
            return false;
        OA_CHECK(self.next(bind_calls_close).arguments[0].offset == probe.result.offset);
        return true;
    }

    static std::span<const uint8_t> read(void* p, const char* filename) {
        auto& self = get(p);
        const auto& call = self.next(bind_calls_load);
        OA_CHECK(call.arguments[0].buffer == -2 && self.path.load == filename);
        if (call.result.buffer == bind_image)
            return self.file;
        if (self.rejected) {
            self.file[0] = 7;
            return self.file;
        }
        return {};
    }

    static oa_ref32 plain(void* p, oa_ref32 root, oa_ref32 palette) {
        auto& self = get(p);
        const auto& call = self.next(bind_calls_plain);
        OA_CHECK(call.arguments[0].offset == root && call.arguments[1].offset == palette);
        OA_CHECK(self.unit.script == 0 && call.result.buffer == bind_object);
        return 2;
    }

    static void set_flag(void* p, uint32_t piece, int32_t on) {
        auto& self = get(p);
        OA_CHECK(self.started == 4294967295LL && on == 1);
        OA_CHECK(self.unit.script_machine == 2 && self.slot.object == 2);
        OA_CHECK(self.object.unit == self.row.unit_slot + 1u);
        OA_CHECK(self.object.draw_count == self.row.object_draws);
        self.started = piece;
    }

    static UnitScriptHost machine_host(void* p, KingdomsUnit& placed) {
        auto& self = get(p);
        OA_CHECK(&placed == &self.unit && placed.script == self.row.unit_script);
        const auto& allocation = self.next(bind_calls_allocate);
        OA_CHECK(allocation.arguments[0].offset == 2664 && allocation.result.buffer == bind_owner);
        return {self.host, {.context = p, .set_piece_flag = set_flag}};
    }

    static oa_ref32
    build(void* p, oa_ref32 root, const cob::CobProgram& image, KingdomsUnit& placed) {
        auto& self = get(p);
        const auto& title = self.next(bind_calls_title);
        OA_CHECK(title.arguments[0].buffer == bind_owner && title.arguments[1].buffer == bind_def);
        OA_CHECK(title.arguments[1].offset == 32 && title.result.buffer == bind_owner);
        OA_CHECK(self.slot.owner.has_value());
        const auto& owner = self.slot.owner.value();
        OA_CHECK(owner.title == self.row.name && owner.title.data() == self.slot.title);
        const auto& attach = self.next(bind_calls_attach);
        OA_CHECK(
            attach.arguments[0].buffer == bind_owner &&
            attach.arguments[1].buffer == self.row.owner_image.buffer
        );
        OA_CHECK(owner.machine.program().code.data() == image.code.data());
        OA_CHECK(!owner.machine.program_error() && owner.machine.active_count() == 0);
        OA_CHECK(
            placed.script == self.row.unit_slot + 1u && placed.script_machine == self.row.unit_model
        );
        OA_CHECK(
            self.def.script == self.row.def_id + 1u && &image == &self.images[self.row.def_id]
        );
        const auto& call = self.next(bind_calls_build);
        OA_CHECK(root == call.arguments[0].offset && call.arguments[1].buffer == bind_image);
        OA_CHECK(call.arguments[2].buffer == bind_unit && &placed == &self.unit);
        OA_CHECK(call.result.buffer == bind_object);
        self.object.unit = placed.slot_index + 1u;
        return 2;
    }

    void check_start() {
        const auto& pieces_call = next(bind_calls_pieces);
        OA_CHECK(
            pieces_call.arguments[0].buffer == bind_owner &&
            pieces_call.arguments[1].buffer == bind_object
        );
        OA_CHECK(slot.object == 2);
        const auto& start = next(bind_calls_start);
        OA_CHECK(start.arguments[0].buffer == bind_owner && start.arguments[1].offset == started);
        OA_CHECK(start.arguments[2].offset == 0 && start.arguments[3].offset == 1);
        const auto& machine = slot.owner.value().machine;
        if (start.arguments[1].offset == 4294967295LL) {
            OA_CHECK(machine.active_count() == 0);
        } else {
            OA_CHECK(machine.active_count() == 1);
            OA_CHECK(machine.context(0).state == vm::ContextState::sleeping);
            OA_CHECK(machine.context(0).sleep_remaining == 30);
            OA_CHECK(machine.context(0).stack_pointer == -1);
        }
    }

    UnitScripts bindings() {
        return {
            defs,
            images,
            slots,
            objects,
            row.table_first.buffer == bind_create ? std::span(names).first(2)
                                                  : std::span<const char*>(names),
            row.variant ? "Mod" : nullptr,
            30,
            {this,
             [](void* p) { get(p).next(bind_calls_unlock); },
             object_name,
             geometry,
             height,
             exists,
             read,
             machine_host,
             plain,
             build,
             nullptr,
             empty_geometry}
        };
    }

    void check() {
        auto want_unit = unit;
        auto want_def = def;
        auto want_object = object;
        if (row.def_image.buffer == bind_image)
            want_def.script = row.links_image;
        for (const auto& change :
             std::span(bind_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == bind_unit)
                reinterpret_cast<uint8_t*>(&want_unit)[change.offset] = change.value;
            else if (change.buffer == bind_def)
                reinterpret_cast<uint8_t*>(&want_def)[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == bind_object);
                reinterpret_cast<uint8_t*>(&want_object)[change.offset] = change.value;
            }
        }
        auto scripts = bindings();
        sim::core::units::UnitEnv env{};
        env.units = units;
        env.unit_count = 4;
        env.defs = defs;
        env.def_count = 4;
        env.calls.context = &scripts;
        env.calls.bind_script = [](void* p, KingdomsUnit& placed) {
            sim_bind_unit_script(*static_cast<UnitScripts*>(p), placed);
        };
        env.calls.bind_script(env.calls.context, env.units[row.unit_slot]);
        if (want_unit.script == row.links_owner) {
            check_start();
            want_unit.script = row.unit_slot + 1u;
        } else {
            OA_CHECK(want_unit.script == 0 && !slot.owner);
        }
        OA_CHECK(calls.empty());
        OA_CHECK(
            want_unit.script_machine == row.links_object && want_object.unit == row.links_unit
        );
        want_unit.script_machine = 2;
        want_object.unit = row.unit_slot + 1u;
        if (want_def.script == row.links_image)
            want_def.script = row.def_id + 1u;
        OA_CHECK(std::memcmp(&unit, &want_unit, sizeof unit) == 0);
        OA_CHECK(std::memcmp(&def, &want_def, sizeof def) == 0);
        OA_CHECK(std::memcmp(&object, &want_object, sizeof object) == 0);
    }
};

/// Exercises the first missing entry of each bounded store.
void check_bounds() {
    oa::test::expect_not_implemented("unit definition", [] {
        Placement p(bind_cases[1], paths[1]);
        auto storage = p.bindings();
        storage.definitions = storage.definitions.first(p.row.def_id);
        sim_bind_unit_script(storage, p.unit);
    });
    oa::test::expect_not_implemented("unit script images", [] {
        Placement p(bind_cases[10], paths[10]);
        auto storage = p.bindings();
        storage.images = {};
        sim_bind_unit_script(storage, p.unit);
    });
    oa::test::expect_not_implemented("unit script images", [] {
        Placement p(bind_cases[2], paths[2]);
        auto storage = p.bindings();
        storage.images = storage.images.first(p.row.def_id);
        sim_bind_unit_script(storage, p.unit);
    });
    oa::test::expect_not_implemented("unit script images", [] {
        Placement p(bind_cases[1], paths[1]);
        auto storage = p.bindings();
        storage.images = storage.images.first(p.row.def_id);
        sim_bind_unit_script(storage, p.unit);
    });
    oa::test::expect_not_implemented("unit script slots", [] {
        Placement p(bind_cases[1], paths[1]);
        auto storage = p.bindings();
        storage.slots = storage.slots.first(p.row.unit_slot);
        sim_bind_unit_script(storage, p.unit);
    });
    oa::test::expect_not_implemented("unit model objects", [] {
        Placement p(bind_cases[0], paths[0]);
        auto storage = p.bindings();
        storage.objects = storage.objects.first(1);
        sim_bind_unit_script(storage, p.unit);
    });
    oa::test::expect_not_implemented("unit script names", [] {
        Placement p(bind_cases[1], paths[1]);
        auto storage = p.bindings();
        storage.names = storage.names.first(1);
        sim_bind_unit_script(storage, p.unit);
    });
    oa::test::expect_not_implemented("render_build_unit_object_state", [] {
        Placement p(bind_cases[1], paths[1]);
        auto storage = p.bindings();
        storage.hooks.build_object = nullptr;
        sim_bind_unit_script(storage, p.unit);
    });
}

} // namespace

int main() {
    OA_CHECK(script_path_bytes == 256 && script_title_bytes == 33);
    check_bounds();
    check_object_links();
    static_assert(std::size(paths) == oa::test::row_count<decltype(bind_cases)>);
    for (std::size_t i = 0; i < std::size(bind_cases); ++i)
        Placement(bind_cases[i], paths[i]).check();
    Placement refused(bind_cases[0], paths[0]);
    refused.rejected = true;
    refused.check();
    const auto* first_load =
        std::find_if(std::begin(bind_cases), std::end(bind_cases), [](const auto& row) {
            return row.def_model == 0;
        });
    OA_CHECK(first_load != std::end(bind_cases));
    Placement modelless(*first_load, paths[first_load - std::begin(bind_cases)]);
    modelless.modelless = true;
    modelless.check();
    OA_CHECK(modelless.loaded && modelless.def.model == modelless.loaded);
    return oa::test::check_exit_status();
}
