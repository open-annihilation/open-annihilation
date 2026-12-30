// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// `oa-tool replay builds`: the builds in a recording, read from its records.
// The unit names come from the installed game, or from a mod layered over it.
// The map is not loaded and no match is started.

#include "arguments.hpp"
#include "command.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/profile_data_layout.hpp"
#include "oa/core/unit_def.h"
#include "oa/data/defs/asset_files.hpp"
#include "oa/data/defs/files.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/defs/unit_catalog.hpp"
#include "oa/data/defs/unit_header.hpp"
#include "oa/data/defs/unit_records.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/netgame/replication/deltas.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/session/demo.hpp"
#include "oa/session/demo/builds.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace oa::tool {
namespace {

namespace fs = std::filesystem;
namespace defs = oa::data::defs;

int usage(Output& output, std::string_view problem) {
    output.err << "oa-tool replay builds: " << problem << '\n';
    output.err << "run 'oa-tool help replay builds'\n";
    return exit_usage;
}

struct WeaponFiles {
    defs::WeaponTdfSet set{};

    ~WeaponFiles() { defs::weapon_tdf_set_free(&set); }

    WeaponFiles() = default;
    WeaponFiles(const WeaponFiles&) = delete;
    WeaponFiles& operator=(const WeaponFiles&) = delete;
};

struct UnitTables {
    defs::UnitDefTables tables{};

    ~UnitTables() { defs::unit_def_tables_free(&tables); }

    UnitTables() = default;
    UnitTables(const UnitTables&) = delete;
    UnitTables& operator=(const UnitTables&) = delete;
};

void read_movement(const defs::Files& files, const char* path, oa::UnitDef& unit) {
    oa::formats::tdf::Document document;
    oa::formats::tdf::document_init(&document);
    oa::formats::tdf::ParseError error{};
    const bool loaded = defs::load_tdf_file(&files, path, &document, &error);
    const oa::formats::tdf::Block* info =
        loaded ? oa::formats::tdf::find_child(document.root, "UNITINFO") : nullptr;
    if (info != nullptr) {
        unit.bm_code = static_cast<int8_t>(oa::formats::tdf::get_int(info, "bmcode", unit.bm_code));
        if (oa::formats::tdf::get_int(info, "canfly", 0) != 0)
            unit.flags |= OA_UNIT_DEF_FLAG_CAN_FLY;
        if (oa::formats::tdf::get_int(info, "isfeature", 0) != 0)
            unit.flags |= OA_UNIT_DEF_FLAG_IS_FEATURE;
    }
    oa::formats::tdf::document_free(&document);
    if (!loaded || info == nullptr)
        throw Failure(std::string(path) + ": the unit's movement cannot be read");
}

std::vector<oa::session::demo::BuildUnitType> load_unit_table(
    const fs::path& game, const fs::path& mod, const oa::session::demo::RecordedUnitKeys& recorded
) {
    app::ModChoice choice;
    choice.folder = mod;
    const app::GameInstall install = app::inspect_game_install(game, {}, app::demo_1997, choice);
    if (!install.profile_errors.empty() || !install.problem.empty() || !install.folder ||
        install.archives.empty() || install.folders.empty())
        throw Failure(
            oa::platform::path_to_utf8(game) + ": " + app::describe_install_problem(install)
        );
    defs::use_data_layout(app::data_layout_of(install.profile.get()));

    oa::AssetStore store(install.folders);
    for (const fs::path& candidate : install.archives) {
        const fs::path archive = candidate.is_absolute() ? candidate : game / candidate;
        store.mount(archive);
    }
    const defs::Files files = defs::asset_store_files(&store);
    WeaponFiles weapons;
    if (!defs::load_weapon_tdf_set(&files, nullptr, false, &weapons.set))
        throw Failure("cannot list the weapon files");
    const defs::DataLayout& layout = defs::data_layout();
    const defs::UnitHeaderSources sources{
        "", &weapons.set, layout.build_version[0], layout.build_version[1], false, false, nullptr
    };
    std::vector<std::string> names;
    files.list(
        files.context,
        defs::directory_name(defs::DataDirectory::units),
        defs::unit_extension(),
        [](void* user, const char* name) {
            if (name != nullptr)
                static_cast<std::vector<std::string>*>(user)->emplace_back(name);
        },
        &names
    );
    UnitTables units;
    if (!defs::unit_def_tables_allocate(&units.tables, static_cast<uint32_t>(names.size() + 1U)))
        throw Failure("unit catalog exceeds the unit table");
    for (std::size_t index = 0; index < names.size(); ++index) {
        char path[defs::path_capacity];
        defs::build_variant_path(
            &files,
            path,
            sizeof path,
            defs::directory_name(defs::DataDirectory::units),
            names[index].c_str(),
            defs::unit_extension(),
            nullptr
        );
        bool refused = false;
        oa::UnitDef& unit = units.tables.records[index + 1U];
        if (!defs::load_unit_header(&files, path, unit, sources, &refused))
            throw Failure(std::string(path) + ": cannot be read");
        read_movement(files, path, unit);
    }
    if (recorded.verdicts) {
        const std::unordered_set<uint32_t> kept(recorded.hashes.begin(), recorded.hashes.end());
        for (uint32_t index = 1; index < units.tables.count; ++index) {
            oa::UnitDef& unit = units.tables.records[index];
            unit.flags &= ~OA_UNIT_DEF_FLAG_AVAILABLE;
            if (kept.contains(unit.fbi_hash))
                unit.flags |= OA_UNIT_DEF_FLAG_AVAILABLE;
        }
    }
    units.tables.count = defs::unit_defs_finalize_catalog(units.tables.records, units.tables.count);

    std::vector<oa::session::demo::BuildUnitType> table(units.tables.count);
    for (uint32_t index = 0; index < units.tables.count; ++index) {
        const oa::UnitDef& unit = units.tables.records[index];
        oa::session::demo::BuildUnitType type;
        type.fbi_hash = unit.fbi_hash;
        if (index != 0)
            type.name = unit.unit_name;
        if (unit.bm_code == oa::netgame::unit_def_bm_code_mobile)
            type.movement = (unit.flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0 ? 2 : 1;
        type.feature = (unit.flags & OA_UNIT_DEF_FLAG_IS_FEATURE) != 0;
        table[index] = std::move(type);
    }
    return table;
}

} // namespace

int run_replay_builds(std::span<const std::string> arguments, Output& output) {
    static constexpr OptionSpec options[] = {
        {"game-dir", true, false}, {"mod-dir", true, false}, {"json", false, false}
    };
    std::string problem;
    const std::optional<Arguments> parsed = parse_arguments(arguments, options, problem);
    if (!parsed)
        return usage(output, problem);
    if (parsed->positional.size() != 1)
        return usage(output, "one recording is required");
    const fs::path path = oa::platform::path_from_utf8(parsed->positional[0]);
    const oa::session::demo::RecordedUnitKeys recorded =
        oa::session::demo::demo_recorded_unit_keys(path);
    if (!recorded.refusal.empty())
        throw Failure(recorded.refusal);
    std::string game_dir;
    if (const std::string* named = parsed->value("game-dir"))
        game_dir = *named;
    else if (const auto from_env = oa::platform::environment_value("OA_GAME_DIR"))
        game_dir = *from_env;
    if (game_dir.empty())
        throw Failure("OA_GAME_DIR is not set and --game-dir was not given");
    fs::path mod;
    if (const std::string* named = parsed->value("mod-dir"))
        mod = oa::platform::path_from_utf8(*named);
    const std::vector<oa::session::demo::BuildUnitType> table =
        load_unit_table(oa::platform::path_from_utf8(game_dir), mod, recorded);
    const oa::session::demo::BuildReport report = oa::session::demo::demo_list_builds(path, table);
    if (report.table_mismatch) {
        output.err << report.refusal << '\n';
        return exit_failed;
    }
    if (!report.refusal.empty())
        throw Failure(report.refusal);
    output.out << oa::session::demo::demo_builds_text(report, parsed->flags.contains("json"));
    return exit_done;
}

} // namespace oa::tool
