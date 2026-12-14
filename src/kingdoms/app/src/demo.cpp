// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The demo's single-player choices use the Kingdoms definition and map readers.
#include "demo.hpp"

#include "menu_controls.hpp"

#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/data/campaign.hpp"
#include "oa/kingdoms/data/defs_ai.hpp"
#include "oa/kingdoms/data/defs_canbuild.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"

#include <algorithm>
#include <filesystem>
#include <stdexcept>

namespace oa::kingdoms::app {
namespace {

namespace units = data::defs_units;
namespace campaign = data::campaign;
namespace prefs = oa::platform::preferences;
namespace fs = std::filesystem;

/// Reads a definition as text without assuming a terminating zero.
std::string text_file(const oa::AssetStore& store, const std::string& path) {
    const auto file = store.read(path);
    return {file.bytes.begin(), file.bytes.end()};
}

/// Reads the standard unit set and resolves its sides, movement classes and build menus.
units::UnitTable load_roster(const oa::AssetStore& store, std::vector<std::string>& reports) {
    data::defs_sides::SideTable sides;
    const auto side_file = text_file(store, "gamedata/sidedata.tdf");
    data::defs_movement::MovementTable movement;
    const auto moves = text_file(store, "gamedata/moveinfo.tdf");
    if (!data::defs_sides::load_text(
            side_file.data(), static_cast<uint32_t>(side_file.size()), &sides, nullptr
        ) ||
        !data::defs_movement::load_text(
            moves.data(), static_cast<uint32_t>(moves.size()), &movement, nullptr
        ))
        throw std::runtime_error("Cannot read the sides or movement classes.");
    units::UnitTable table;
    const units::LoadContext context{&movement, sides.sides, sides.count};
    data::defs_canbuild::MenuTable menus;
    if (!units::load_installed(store, units::UnitSet::standard, &table, &context, nullptr) ||
        !data::defs_canbuild::load_installed(store, &table, &menus))
        throw std::runtime_error("Cannot read the units or build menus.");
    data::defs_canbuild::apply_menus(table, menus);
    std::string choices;
    for (int32_t i = 0; i < sides.count; ++i) {
        const auto& side = sides.sides[i];
        if (units::find_by_unitname(&table, side.commander))
            choices += " " + std::string(side.name);
    }
    reports.push_back(
        "Standard balance, " + std::to_string(table.units.size() - 1) + " units. Sides:" + choices
    );
    return table;
}

/// Opens one map and its terrain, keeping only profile entries for loaded units.
void load_map(
    const oa::AssetStore& store,
    const units::UnitTable& table,
    const std::string& path,
    std::vector<std::string>& reports
) {
    const auto description = oa::formats::ota::parse(text_file(store, path));
    if (!description.ok() || !description.metadata->kingdoms_map)
        throw std::runtime_error("Cannot read the map description.");
    const auto& map = *description.metadata->kingdoms_map;
    const auto terrain = oa::formats::tnt::parse(
        store.read(path.substr(0, path.rfind('.')) + ".tnt").bytes,
        oa::formats::tnt::Accepted::kingdoms
    );
    if (!terrain.ok())
        throw std::runtime_error("Cannot read the terrain.");
    const auto& grid = *terrain.map->kingdoms;
    for (const auto& marker : map.units)
        if (!units::find_by_unitname(&table, marker.unit_name.c_str()))
            throw std::runtime_error("The map needs a missing unit.");
    auto profile = data::defs_ai::parse_profile(text_file(store, "ai/" + map.ai_profile + ".txt"));
    const auto omitted = std::erase_if(profile.lines, [&](const auto& line) {
        return !units::find_by_unitname(&table, line.unit.c_str());
    });
    reports.push_back(
        path + " " + std::to_string(grid.width) + "x" + std::to_string(grid.height) + ", " +
        std::to_string(map.specials.size()) + " specials, " + std::to_string(map.units.size()) +
        " units, AI " + map.ai_profile + " " + std::to_string(profile.lines.size()) + " entries, " +
        std::to_string(omitted) + " skipped."
    );
}

/// Reads the demo's language without loading the full game's settings.
std::string demo_language() {
    const auto file = prefs::default_file();
    platform::Options options;
    options.restore(
        prefs::load(file.parent_path() / oa::platform::kingdoms().demo_bundle_id / file.filename())
    );
    return options.language();
}

/// Counts only the player's demo saves.
std::size_t saved_games() {
    const auto folder = prefs::default_user_folder() / oa::platform::kingdoms().demo_bundle_id /
                        oa::platform::application().saves_folder;
    std::size_t count = 0;
    if (fs::is_directory(folder)) {
        for (const auto& entry : fs::directory_iterator(folder)) {
            const auto extension = oa::platform::path_to_utf8(entry.path().extension());
            if (entry.is_regular_file() &&
                same_name(extension, oa::platform::application().saved_game_extension))
                ++count;
        }
    }
    return count;
}

/// Opens the campaign in chapter order. A campaign entry can name a map whose
/// own header does not mark it as a mission.
std::string load_story(
    const oa::AssetStore& store, const units::UnitTable& table, std::vector<std::string>& reports
) {
    const auto book =
        campaign::load_campaign(text_file(store, "camps/book of darien.tdf"), demo_language());
    if (!book.ok || !book.table.count)
        throw std::runtime_error("Cannot read the campaign.");
    for (int32_t i = 0; i < book.table.count; ++i) {
        const auto& chapter = book.table.missions[i];
        const auto path = std::string("missions/") + chapter.file;
        const auto allowed = campaign::load_mission_units(
            text_file(store, path.substr(0, path.rfind('.')) + ".tdf")
        );
        if (!allowed.ok)
            throw std::runtime_error("Cannot read the mission's unit list.");
        int32_t available = 0;
        for (int32_t j = 0; j < allowed.units.count; ++j)
            if (units::find_by_unitname(&table, allowed.units.units[j]))
                ++available;
        reports.push_back(
            std::string(chapter.name) + ", " + std::to_string(available) +
            " listed units available."
        );
        load_map(store, table, path, reports);
    }
    return "Book of Darien: " + std::to_string(book.table.count) +
           (book.table.count == 1 ? " chapter" : " chapters") +
           " loaded. Play is not available yet.";
}
} // namespace

std::string
demo_choice(const oa::AssetStore& store, std::string_view name, std::vector<std::string>& reports) {
    try {
        if (same_name(name, "PlayPlayer"))
            return "The full game adds LAN and Internet play, more maps and longer campaigns.";
        if (same_name(name, "Options"))
            return "Demo language: " + demo_language() +
                   ". Saved games: " + std::to_string(saved_games()) + ".";
        if (same_name(name, "PlayStory"))
            return load_story(store, load_roster(store, reports), reports);
        if (same_name(name, "PlayComputer")) {
            const auto maps = store.find("maps\\*.ota");
            if (maps.empty())
                return "No skirmish map found.";
            const auto& file = maps.front().name;
            load_map(store, load_roster(store, reports), "maps/" + file, reports);
            return file.substr(0, file.rfind('.')) + " loaded. Play is not available yet.";
        }
    } catch (const std::exception& error) {
        reports.push_back(error.what());
        return "The demo could not open this selection.";
    }
    return {};
}
} // namespace oa::kingdoms::app
