// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script/binding.hpp"

#include "oa/base/text/variant_path.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/script.hpp"
#include "oa/sim/unit_script.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <utility>

namespace oa::kingdoms::sim::script {
namespace {

namespace cob = oa::formats::cob;
namespace vm = oa::sim::script_vm;
namespace us = oa::sim::unit_script;

/// Requires each service only on the path that calls it.
template <class Call>
Call require(Call call, const char* name) {
    if (!call)
        not_implemented(name);
    return call;
}

/// Resolves the cached image or reads the variant's file before falling back to the base path.
const cob::CobProgram*
image_for(UnitScripts& scripts, KingdomsUnitDef& def, uint32_t type, const char* name) {
    if (!def.script) {
        const auto& hooks = scripts.hooks;
        require(hooks.unlock, "unlock unit definitions")(hooks.context);
        def.script = load_unit_program(scripts, type, name);
        if (!def.script)
            return nullptr;
    }
    const oa_ref32 image = def.script;
    if (image > scripts.images.size())
        not_implemented("unit script images");
    return &scripts.images[image - 1];
}

/// Runs the shared bare call on the machine held by the unit.
void start_create(vm::Vm& machine, const cob::CobProgram& image, UnitScripts& scripts) {
    us::UnitScript<vm::Vm> script{&machine};
    const auto& create = us::engine_call(us::ScriptFunction::create);
    const auto status = us::unit_script_call_name(
        script,
        create.name,
        script_names(image, scripts.names),
        vm::find_script,
        {},
        create.form,
        us::ScriptRun::deferred
    );
    if (status == us::ScriptCallStatus::started)
        machine::step_scripts(machine, 0, scripts.allowance);
}

} // namespace

/// Loads the geometry once per definition, before looking up its height.
oa_ref32 unit_model(KingdomsUnitDef& def, const char* name, const BindingHooks& hooks) {
    if (!def.model) {
        require(hooks.unlock, "unlock unit definitions")(hooks.context);
        std::string_view object;
        if (def.object_name)
            object = require(hooks.object_name, "unit object name")(hooks.context, def);
        if (object.empty())
            object = name;
        def.model = require(hooks.geometry, "load unit geometry")(hooks.context, object);
        if (!def.model)
            def.model = require(hooks.empty_geometry, "empty unit geometry")(hooks.context, object);
        def.extent_or_model = require(hooks.height, "unit model height")(hooks.context, def.model);
    }
    return def.model;
}

/// Resolves the model link held by the unit and the piece host.
KingdomsModelObject& model_object(UnitScripts& scripts, oa_ref32 ref) {
    if (ref && scripts.hooks.model_object)
        return scripts.hooks.model_object(scripts.hooks.context, ref);
    if (!ref || ref > scripts.objects.size())
        not_implemented("unit model objects");
    return scripts.objects[ref - 1];
}

std::span<const char* const>
script_names(const cob::CobProgram& image, std::span<const char*> names) {
    if (image.scripts.size() > names.size())
        not_implemented("unit script names");
    names = names.first(image.scripts.size());
    std::transform(
        image.scripts.begin(), image.scripts.end(), names.begin(), [](const cob::Script& entry) {
            return entry.name.c_str();
        }
    );
    return names;
}

oa_ref32 load_unit_program(UnitScripts& scripts, uint32_t type, const char* name) {
    const auto& hooks = scripts.hooks;
    char path[script_path_bytes];
    oa::base::text::build_variant_path(
        path, "scripts", name, "COB", scripts.variant, [&](const char* candidate) {
            return require(hooks.exists, "probe unit script")(hooks.context, candidate);
        }
    );
    auto loaded =
        program::cob_load_script_blob(require(hooks.read, "read unit script")(hooks.context, path));
    if (!loaded.ok())
        return 0;
    if (type >= scripts.images.size())
        not_implemented("unit script images");
    scripts.images[type] = std::move(*loaded.value);
    return type + 1;
}

void pieces::cob_bind_script_object(UnitScriptSlot& slot, oa_ref32 object) noexcept {
    slot.object = object;
}

void sim_bind_unit_script(UnitScripts& scripts, KingdomsUnit& unit) {
    const auto& hooks = scripts.hooks;
    const uint32_t type = unit.def;
    if (type >= scripts.definitions.size())
        not_implemented("unit definition");
    auto& def = scripts.definitions[type];
    char name[script_title_bytes]{};
    std::memcpy(name, def.unitname, sizeof def.unitname);
    const oa_ref32 root = unit_model(def, name, hooks);
    const uint32_t index = unit.slot_index;
    if (const auto* image = image_for(scripts, def, type, name)) {
        if (index >= scripts.slots.size())
            not_implemented("unit script slots");
        auto& slot = scripts.slots[index];
        const auto host = require(hooks.host, "unit script host")(hooks.context, unit);
        auto& owner = slot.owner.emplace(
            program::cob_init_script_owner(
                name, slot.title, host.host, scripts.time_scale, host.hooks
            )
        );
        unit.script = index + 1;
        program::cob_alloc_script_state(owner, image);
        unit.script_machine = require(hooks.build_object, "render_build_unit_object_state")(
            hooks.context, root, *image, unit
        );
        pieces::cob_bind_script_object(slot, unit.script_machine);
        start_create(owner.machine, *image, scripts);
    } else {
        unit.script = 0;
        const oa_ref32 palette = def.side + static_cast<oa_ref32>(offsetof(KingdomsSide, palette));
        unit.script_machine = require(hooks.allocate_object, "render_alloc_model_object_state")(
            hooks.context, root, palette
        );
        model_object(scripts, unit.script_machine).unit = index + 1;
    }
    model_object(scripts, unit.script_machine).draw_count = 0;
}

} // namespace oa::kingdoms::sim::script
