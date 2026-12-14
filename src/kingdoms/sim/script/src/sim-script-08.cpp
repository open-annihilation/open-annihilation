// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bind the shared checksum to the unit key and the stored script hash.
#include "oa/kingdoms/sim/script/wind.hpp"

#include "oa/formats/cob.hpp"
#include "oa/kingdoms/sim/script.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace oa::kingdoms::sim::script::wind {
namespace {

/// Provides the shared checksum with access to the definition in place.
struct ScriptDefinition {
    KingdomsUnitDef& definition;
    char key[sizeof(KingdomsUnitDef::unitname)]{};

    /// Returns the key up to the terminator or the end of its field.
    [[nodiscard]] std::string_view unit_name() noexcept {
        std::memcpy(key, definition.unitname, sizeof key);
        return {key, std::find(std::begin(key), std::end(key), '\0')};
    }

    /// Reads the current word, including changes made during loading.
    [[nodiscard]] uint32_t identity() const noexcept { return definition.script_hash; }

    /// Stores the combined word.
    void store_identity(uint32_t value) { definition.script_hash = value; }
};

} // namespace

void cob_hash_scripts_file(KingdomsUnitDef& definition, const ScriptFileHooks& hooks) {
    ScriptDefinition record{definition};
    bool unlocked = false;
    const auto fetch = [&](std::string_view key, uint32_t version) {
        if (!hooks.unlock)
            not_implemented("unlock unit definitions");
        hooks.unlock(hooks.context);
        unlocked = true;
        if (!hooks.read)
            not_implemented("read unit script");
        return hooks.read(hooks.context, "scripts", key, "cob", version);
    };
    oa::sim::script_checksum::fold_script_checksum(
        record, oa::formats::cob::version_kingdoms, fetch
    );
    if (unlocked) {
        if (!hooks.reload)
            not_implemented("reload unit definitions");
        hooks.reload(hooks.context);
    }
}

} // namespace oa::kingdoms::sim::script::wind
