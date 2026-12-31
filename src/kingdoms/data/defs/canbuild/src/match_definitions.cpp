// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_canbuild/match_definitions.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <utility>

namespace oa::kingdoms::data::defs_canbuild {
namespace {

/// Stops at the first missing match service.
template <class Call>
Call required(Call call, const char* name) {
    if (!call) {
        std::fprintf(stderr, "%s not implemented\n", name);
        std::abort();
    }
    return call;
}

/// Keeps the empty type in slot zero, moving each retained unit with its assets.
void select_units(MatchDefinitions& tables, size_t count) {
    auto& rows = tables.catalogue.units;
    rows[0].def = tables.definitions[0];
    size_t kept = 1;
    for (size_t i = 1; i < count; ++i) {
        const auto& def = tables.definitions[i];
        if (!(def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED))
            continue;
        if (kept != i)
            rows[kept] = std::move(rows[i]);
        rows[kept++].def = def;
    }
    rows.resize(kept);
    std::stable_sort(rows.begin() + 1, rows.end(), [](const auto& left, const auto& right) {
        return formats::tdf::compare_nocase(left.def.unitname, right.def.unitname) < 0;
    });
    for (size_t i = 0; i < kept; ++i) {
        rows[i].def.id = static_cast<uint16_t>(i);
        tables.definitions[i] = rows[i].def;
    }
}

/// Writes the ordered product ids to the live lists and publishes their one-based links.
bool build_menus(MatchDefinitions& tables) {
    auto& catalogue = tables.catalogue;
    if (!load_installed(tables.files, &catalogue, &tables.menus, nullptr, tables.menu_entries))
        return false;
    apply_menus(catalogue, tables.menus);
    tables.products.clear();
    for (const auto& grant : tables.menus.entries)
        tables.products.push_back(grant.id);
    for (const auto& menu : tables.menus.builders) {
        if (menu.count)
            catalogue.units[menu.id].def.build_list_b = menu.begin + 1;
    }
    for (size_t i = 1; i < catalogue.units.size(); ++i)
        tables.definitions[i] = catalogue.units[i].def;
    return true;
}

} // namespace

bool tdf_load_moveinfo_and_canbuild(
    KingdomsGame& game, MatchDefinitions& tables, const DefinitionHooks& hooks
) {
    auto& catalogue = tables.catalogue;
    const auto count = static_cast<size_t>(game.unit_def_count);
    if (!count || count > std::numeric_limits<uint16_t>::max() ||
        count > tables.definitions.size() || count > catalogue.units.size())
        return false;
    const auto movement = tables.files.read_if_present(tables.movement_path);
    if (!movement || movement->bytes.size() > std::numeric_limits<uint32_t>::max() ||
        !defs_movement::load_text(
            reinterpret_cast<const char*>(movement->bytes.data()),
            static_cast<uint32_t>(movement->bytes.size()),
            &tables.movement,
            nullptr
        ))
        return false;
    game.object_cache = required(hooks.create_cache, "create object cache")(hooks.context);
    required(hooks.size_cache, "size object cache")(hooks.context, game.object_cache);
    defs_units::discard_unit_snapshot(tables.snapshot);
    select_units(tables, count);
    const auto active = static_cast<uint32_t>(catalogue.units.size());
    game.unit_def_count = static_cast<int32_t>(active);
    game.type_id_bits = static_cast<uint32_t>(std::bit_width(active));
    auto context = tables.context;
    context.movement = &tables.movement;
    catalogue.weapons.clear();
    catalogue.last_yard.clear();
    constexpr uint32_t complete = 100;
    for (uint32_t i = 1; i < active; ++i) {
        game.unit_load_percent = static_cast<uint8_t>(i * complete / active);
        auto& unit = catalogue.units[i];
        if (!defs_units::load_unit_body(tables.files, tables.set, catalogue, unit, context))
            return false;
        unit.def.script = 0;
        tables.definitions[i] = unit.def;
        if (!tables.delay_scripts) {
            defs_units::discard_unit_snapshot(tables.snapshot);
            unit.def.script = required(hooks.load_script, "load unit script")(
                hooks.context, unit.def.id, unit.def.unitname
            );
            tables.definitions[i].script = unit.def.script;
        }
    }
    required(hooks.resolve_masks, "resolve unit masks")(hooks.context, catalogue);
    if (!build_menus(tables))
        return false;
    game.unit_load_percent = complete;
    game.reload_unit_defs = 1;
    defs_units::store_unit_snapshot(tables.snapshot, tables.definitions.first(active));
    return true;
}

} // namespace oa::kingdoms::data::defs_canbuild
