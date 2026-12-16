// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_types.hpp"

namespace oa::kingdoms::app {

bool MatchTypes::load(
    KingdomsGame& game,
    data::defs_canbuild::MatchDefinitions& tables,
    sim::script::UnitScripts& scripts,
    int32_t width,
    int32_t height
) {
    struct Load {
        MatchTypes& types;
        sim::script::UnitScripts& scripts;
        int32_t width{};
        int32_t height{};
        bool sized{};
    } state{*this, scripts, width, height};

    data::defs_canbuild::DefinitionHooks hooks{};
    hooks.context = &state;
    hooks.create_cache = [](void* context) -> oa_ref32 {
        auto& cache = static_cast<Load*>(context)->types.pictures;
        present::model::initialize_object_pictures(cache.record);
        return 1;
    };
    hooks.size_cache = [](void* context, oa_ref32 cache) {
        auto& load = *static_cast<Load*>(context);
        constexpr float initial_scale = 1.0f;
        load.sized = cache == 1 && present::model::resize_object_pictures(
                                       load.types.pictures, load.width, load.height, initial_scale
                                   );
    };
    hooks.load_script = [](void* context, uint16_t type, const char* name) {
        return sim::script::load_unit_program(static_cast<Load*>(context)->scripts, type, name);
    };
    hooks.resolve_masks = [](void* context, data::defs_units::UnitTable& units) {
        data::defs_units::bind_unit_categories(
            static_cast<Load*>(context)->types.categories, units
        );
    };
    if (!data::defs_canbuild::tdf_load_moveinfo_and_canbuild(game, tables, hooks) || !state.sized)
        return false;
    scripts.definitions = tables.definitions.first(static_cast<std::size_t>(game.unit_def_count));
    return true;
}

} // namespace oa::kingdoms::app
