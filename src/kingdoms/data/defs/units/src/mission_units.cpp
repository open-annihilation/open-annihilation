// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match unit sets and mission restrictions.

#include "oa/kingdoms/data/defs_units/mission_units.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include <cstdio>
#include <cstdlib>
#include <limits>

namespace oa::kingdoms::data::defs_units {
namespace {

constexpr std::string_view pending[] = {"ui_saved_player_name", "sim_mission_first_dword"};

/// Stops when the match owner cannot supply the requested unit data.
[[noreturn]] void fail(const char* message) {
    std::fprintf(stderr, "mission unit list: %s\n", message);
    std::abort();
}

/// Opens an installed definition file and parses its top-level sections.
struct UnitList {
    const AssetStore& files;
    formats::tdf::Document document{};

    ~UnitList() { formats::tdf::document_free(&document); }

    /// Reads through the same file handles as the unit loader.
    bool open(const char* path) {
        tdf::reader::OpenPathHooks hooks{};
        hooks.context = this;
        hooks.open_archived = [](void* context, const char* name) -> void* {
            return static_cast<UnitList*>(context)->files.open(name);
        };
        hooks.file_size = [](void*, void* file) {
            return static_cast<int32_t>(AssetStore::length(static_cast<ResourceFile*>(file)));
        };
        hooks.seek = [](void*, void* file, int32_t position) {
            AssetStore::seek(static_cast<ResourceFile*>(file), static_cast<uint32_t>(position));
        };
        hooks.read = [](void*, void* file, void* data, int32_t size) {
            return AssetStore::read(
                static_cast<ResourceFile*>(file),
                {static_cast<uint8_t*>(data), static_cast<size_t>(size)}
            );
        };
        hooks.file_flag = [](void*, void* file) {
            return static_cast<int32_t>(AssetStore::archived(static_cast<ResourceFile*>(file)));
        };
        hooks.describe = [](void* context,
                            tdf::reader::DefinitionDocument&,
                            void* data,
                            int32_t size,
                            int32_t flag,
                            const char*) {
            auto& list = *static_cast<UnitList*>(context);
            if (!formats::tdf::parse_text(
                    &list.document,
                    static_cast<const char*>(data),
                    static_cast<uint32_t>(size),
                    flag != 0,
                    nullptr
                ))
                fail("invalid definition file");
        };
        hooks.close = [](void*, void* file) {
            AssetStore::close(static_cast<ResourceFile*>(file));
        };
        tdf::reader::DefinitionDocument file{};
        constexpr uint32_t archived = 0;
        return tdf::reader::open_path(file, path, archived, hooks) != 0;
    }
};

/// Accepts the first matching slot, including the empty definition.
void accept(std::span<KingdomsUnitDef> definitions, const char* name) {
    for (auto& def : definitions) {
        if (formats::tdf::compare_nocase(def.unitname, name) == 0) {
            def.trait_flags |= OA_KINGDOMS_TRAIT_ACCEPTED;
            break;
        }
    }
}

} // namespace

void defs_reload_unit_fbi(KingdomsGame& game, MissionUnits& units) {
    if (units.initial_load != 0)
        units.initial_load = 0;
    else if (units.previous_balance != units.filter.crusades_balance)
        game.reload_unit_defs = 1;
    units.previous_balance = units.filter.crusades_balance;

    if (game.unit_def_count != 0 && game.reload_unit_defs == 0)
        return;

    if (!units.files || !units.loaded)
        fail("missing unit catalogue");
    if (!load_installed(*units.files, game, units.filter, units.loaded, &units.context, nullptr))
        fail("cannot read unit definitions");

    const auto& loaded = units.loaded->units;
    if (loaded.size() > units.definitions.size() ||
        loaded.size() > std::numeric_limits<int32_t>::max())
        fail("unit definition table full");
    for (size_t i = 0; i < loaded.size(); ++i)
        units.definitions[i] = loaded[i].def;
    game.unit_def_count = static_cast<int32_t>(loaded.size());
    game.reload_unit_defs = 0;
}

void defs_select_mission_units(const KingdomsGame& game, MissionUnits& units, const char* path) {
    if (!path)
        return;
    if (!units.files)
        fail("missing mission files");
    UnitList list{*units.files};
    if (!list.open(path))
        return;

    const int32_t count = game.unit_def_count;
    if (count < 0 || static_cast<size_t>(count) > units.definitions.size() ||
        game.side_count > OA_KINGDOMS_SIDE_SLOT_COUNT)
        fail("invalid definition count");
    auto definitions = units.definitions.first(static_cast<size_t>(count));
    const auto& hooks = units.snapshots;
    if (!hooks.discard)
        fail("not implemented: discard_unit_snapshot");
    hooks.discard(hooks.context, definitions);
    for (size_t i = 1; i < definitions.size(); ++i)
        definitions[i].trait_flags &= ~OA_KINGDOMS_TRAIT_ACCEPTED;

    const auto* root = list.document.root;
    for (uint32_t i = 0; i < formats::tdf::child_count(root); ++i)
        accept(definitions, formats::tdf::child_at(root, i)->name);
    for (int32_t i = 0; i < game.side_count; ++i) {
        const auto* commander = game.sides[i].commander;
        if (commander[0] != '\0')
            accept(definitions, commander);
    }

    if (!hooks.store)
        fail("not implemented: store_unit_snapshot");
    hooks.store(hooks.context, definitions);
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return pending;
}

} // namespace oa::kingdoms::data::defs_units
