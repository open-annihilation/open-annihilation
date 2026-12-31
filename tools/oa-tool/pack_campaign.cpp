// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "pack_campaign.hpp"

#include "files.hpp"
#include "package_entries.hpp"

#include "oa/data/defs/layout.hpp"
#include "oa/data/map_fit/map_fit.hpp"
#include "oa/data/map_pack/campaign.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <exception>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

namespace oa::tool {
namespace {

namespace map_pack = oa::data::map_pack;
namespace map_fit = oa::data::map_fit;
namespace tdf = oa::formats::tdf;
namespace tnt = oa::formats::tnt;
namespace ota = oa::formats::ota;

using detail::folded;

/// Where the packer writes the picture it draws.
constexpr std::string_view drawn_picture = "previews/campaign.png";

/// The side a Kingdoms map gives a player whose line names none.
constexpr std::string_view first_kingdom = "aramon";

/// A key of a Total Annihilation map's header, and the file its value names.
struct NamedFile {
    const char* key{};       ///< the key in GlobalHeader
    const char* folder{};    ///< the folder the game looks in, with its slash
    const char* extension{}; ///< the extension the game adds
};

/// The files a Total Annihilation mission's map names.
constexpr std::array<NamedFile, 6> named_files{{
    {"brief", "camps/briefs/", ".txt"},
    {"narration", "camps/briefs/", ".wav"},
    {"missionhint", "camps/hints/", ".txt"},
    {"glamour", "bitmaps/glamour/", ".pcx"},
    {"glamoursound", "camps/briefs/", ".wav"},
    {"useonlyunits", "camps/useonly/", ".tdf"},
}};

/// The folder's campaign table.
struct Table {
    std::string side;                        ///< the header's campaignside
    std::vector<map_pack::Mission> missions; ///< each mission's stem and title, in order
};

/// Parses a file of the folder as a TDF.
///
/// @param source the file
/// @return the document
/// @throws Failure when it does not parse
tdf::OwnedDocument read_tdf(const Source& source) {
    const std::vector<uint8_t> bytes = read_file(source.path);
    tdf::OwnedDocument document;
    tdf::ParseError error{};
    if (!document.parse(std::string(bytes.begin(), bytes.end()), &error))
        throw Failure(source.name + " could not be read: " + tdf::describe(error));
    return document;
}

/// Returns a key's value, or an empty text.
///
/// @param block the block; null has no keys
/// @param key the key
/// @return the value
std::string value_of(const tdf::Block* block, const char* key) {
    const char* value = block != nullptr ? tdf::find_value(block, key) : nullptr;
    return value != nullptr ? value : "";
}

/// Returns a name without its extension.
///
/// @param name the name
/// @return the part before its last dot, or the whole name without one
std::string without_extension(const std::string& name) {
    return name.substr(0, name.find_last_of('.'));
}

/// Reads the folder's campaign table.
///
/// @param sources the folder's files
/// @return the table; nothing when the folder has none
/// @throws Failure when it has more than one
std::optional<Table> read_table(const std::map<std::string, Source>& sources) {
    const Source* found = nullptr;
    for (const auto& [key, source] : sources) {
        if (!key.starts_with("camps/") || !key.ends_with(".tdf") ||
            key.find('/', std::string_view("camps/").size()) != std::string::npos)
            continue;
        if (found != nullptr)
            throw Failure(
                "the folder holds two campaign tables, " + found->name + " and " + source.name +
                "; list the missions in oamap.yaml"
            );
        found = &source;
    }
    if (found == nullptr)
        return std::nullopt;
    const tdf::OwnedDocument document = read_tdf(*found);
    Table table;
    table.side = value_of(tdf::find_child(document.root(), "HEADER"), "campaignside");
    for (std::size_t index = 0; index < map_pack::most_missions; ++index) {
        const tdf::Block* block =
            tdf::find_child(document.root(), ("MISSION" + std::to_string(index)).c_str());
        if (block == nullptr)
            break;
        map_pack::Mission mission;
        mission.stem = without_extension(value_of(block, "missionfile"));
        mission.title = value_of(block, "missionname");
        table.missions.push_back(std::move(mission));
    }
    return table;
}

/// Returns the side a Kingdoms map's line for a player names.
///
/// The line is words such as `logo 9 creon` or `passive ally logo 5 creon`;
/// the side is the word after the logo's number.
///
/// @param line the line
/// @return the side, or the first kingdom when the line names none
std::string player_side(const std::string& line) {
    std::vector<std::string> words(1);
    for (const char character : line) {
        if (std::isspace(static_cast<unsigned char>(character)) != 0)
            words.emplace_back();
        else
            words.back().push_back(character);
    }
    std::erase_if(words, [](const std::string& word) { return word.empty(); });
    const bool named = !words.empty() &&
                       std::isdigit(static_cast<unsigned char>(words.back().front())) == 0 &&
                       folded(words.back()) != "logo";
    std::string side = named ? folded(words.back()) : std::string(first_kingdom);
    side.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(side.front())));
    return side;
}

/// Collects every value of a key anywhere below a block.
///
/// @param block the block
/// @param key the key
/// @param[in,out] values receives the values
void values_below(const tdf::Block* block, const char* key, std::vector<std::string>& values) {
    if (const char* value = tdf::find_value(block, key); value != nullptr && value[0] != '\0')
        values.emplace_back(value);
    for (uint32_t index = 0; index < tdf::child_count(block); ++index)
        values_below(tdf::child_at(block, index), key, values);
}

/// What every mission of one campaign is built from.
struct Folder {
    const std::map<std::string, Source>& sources;   ///< the folder's files
    const std::map<std::string, Section>& sections; ///< the feature sections it defines
    oa::AssetStore& store;                          ///< the game
    bool kingdoms{};                                ///< the pack's game is Kingdoms
};

/// Adds a file of the folder, when it is there.
///
/// @param folder the folder
/// @param path the path
/// @param[in,out] files the mission's files
/// @return true when the folder has it
bool take(
    const Folder& folder, const std::string& path, std::map<std::string, std::string>& files
) {
    const Source* source = find_source(folder.sources, folded(path));
    if (source != nullptr)
        add_file(files, source->name);
    return source != nullptr;
}

/// Completes one mission from its map.
///
/// @param folder the folder
/// @param[in,out] mission the mission; its stem is set
/// @param[out] terrain the mission's terrain, for the campaign's picture
/// @param[out] kingdom the kingdom whose palette its minimap uses
/// @return the line the packer prints
std::string build_mission(
    const Folder& folder,
    map_pack::Mission& mission,
    tnt::ParseResult& terrain,
    std::string& kingdom
) {
    const std::string base =
        std::string(map_pack::mission_folder(folder.kingdoms)) + "/" + mission.stem;
    const Source* map = find_source(folder.sources, folded(base + ".ota"));
    const Source* land = find_source(folder.sources, folded(base + ".tnt"));
    if (map == nullptr || land == nullptr)
        throw Failure(
            "the mission '" + mission.stem + "' has no " + base + (map == nullptr ? ".ota" : ".tnt")
        );
    // The name in the package is the disk's, so the stem follows it too.
    const std::string own_name = map->name.substr(map->name.find_last_of('/') + 1);
    mission.stem = without_extension(own_name);

    const auto versions = folder.kingdoms ? map_fit::TerrainVersions::kingdoms
                                          : map_fit::TerrainVersions::total_annihilation;
    const std::vector<uint8_t> land_bytes = read_file(land->path);
    std::vector<uint8_t> scenario;
    if (const Source* file = find_source(folder.sources, folded(base + ".crt")))
        scenario = read_file(file->path);
    map_fit::MapUses uses;
    std::string error;
    if (!map_fit::uses_of(
            read_file(map->path),
            land_bytes,
            scenario,
            oa::data::defs::DataLayout{},
            uses,
            &error,
            versions
        ))
        throw Failure(mission.stem + ": " + error);
    terrain =
        folder.kingdoms ? tnt::parse(land_bytes, tnt::Accepted::kingdoms) : tnt::parse(land_bytes);

    std::map<std::string, std::string> files;
    std::vector<std::string> needs;
    walk_uses(uses, folder.sections, folder.sources, files, needs);
    for (const std::string& path : uses.terrain)
        if (folder.store.provided_above_pack_layer(path) || !take(folder, path, files))
            add_need(needs, path);
    for (const auto& [key, source] : folder.sources)
        if (map_pack::own_mission_file(source.name, mission.stem, folder.kingdoms))
            add_file(files, source.name);

    const tdf::OwnedDocument document = read_tdf(*map);
    const tdf::Block* header = tdf::find_child(document.root(), "GlobalHeader");
    kingdom = value_of(header, "kingdom");
    std::vector<std::string> profiles;
    values_below(document.root(), "aiprofile", profiles);
    for (const std::string& profile : profiles)
        if (!take(folder, "ai/" + profile + ".txt", files))
            add_need(needs, "ai/" + profile + ".txt");
    if (folder.kingdoms) {
        if (mission.briefing.empty() && files.contains(folded(base + ".txt")))
            mission.briefing = files.at(folded(base + ".txt"));
        if (mission.side.empty())
            mission.side = player_side(value_of(header, "Player1"));
    } else {
        for (const NamedFile& named : named_files) {
            const std::string value = value_of(header, named.key);
            if (value.empty())
                continue;
            const std::string path = named.folder + without_extension(value) + named.extension;
            if (!take(folder, path, files))
                add_need(needs, path);
            else if (&named == named_files.data() && mission.briefing.empty())
                mission.briefing = files.at(folded(path));
        }
    }
    mission.files.clear();
    for (const auto& [key, path] : files)
        mission.files.push_back(path);

    sort_needs(needs);
    std::string line = mission.stem + ": " + std::to_string(files.size()) +
                       " files; needs from the game: " + (needs.empty() ? "nothing" : "");
    for (std::size_t index = 0; index < needs.size(); ++index)
        line += (index != 0 ? ", " : "") + needs[index];
    return line;
}

/// Draws a map's minimap as a PNG.
///
/// @param store the game
/// @param terrain the map's terrain
/// @param kingdom the kingdom whose palette it uses; empty for the game's own
/// @param stem the map's name, for a failure
/// @return the PNG; empty when the map has no minimap
std::vector<uint8_t> draw_picture(
    oa::AssetStore& store,
    const tnt::ParseResult& terrain,
    const std::string& kingdom,
    const std::string& stem
) {
    if (!terrain.ok() || !terrain.map || !terrain.map->minimap)
        return {};
    const auto crop = crop_minimap(
        *terrain.map->minimap, terrain.map->attribute_width, terrain.map->attribute_height
    );
    if (!crop)
        return {};
    return preview_png(
        kingdom.empty() ? load_palette(store) : load_kingdom_palette(store, kingdom), *crop, stem
    );
}

/// Fills what the header left out of a mission from the campaign table.
///
/// @param table the table
/// @param[in,out] mission the mission
void fill_from_table(const Table& table, map_pack::Mission& mission) {
    for (const map_pack::Mission& listed : table.missions)
        if (folded(listed.stem) == folded(mission.stem) && mission.title.empty())
            mission.title = listed.title;
}

} // namespace

BuiltCampaign build_campaign(
    const map_pack::Manifest& header,
    const std::map<std::string, Source>& sources,
    const std::map<std::string, Section>& sections,
    oa::AssetStore& store
) {
    BuiltCampaign built;
    built.manifest = header;
    const Folder folder{sources, sections, store, map_pack::kingdoms_pack(header.supported_games)};
    if (!folder.kingdoms && std::any_of(sources.begin(), sources.end(), [](const auto& entry) {
            return entry.first.starts_with("missions/");
        }))
        throw Failure(
            "the folder holds missions/, so it is for Total Annihilation: Kingdoms; write "
            "supportedGames: [kingdoms] in oamap.yaml"
        );

    map_pack::Campaign& campaign = *built.manifest.campaign;
    if (campaign.title.empty())
        campaign.title = header.name;
    const std::optional<Table> table = read_table(sources);
    if (campaign.missions.empty() && table)
        campaign.missions = table->missions;
    if (campaign.missions.empty())
        throw Failure("the folder lists no mission, in oamap.yaml or in camps/<name>.tdf");

    std::vector<uint8_t> first_picture;
    for (map_pack::Mission& mission : campaign.missions) {
        if (table) {
            fill_from_table(*table, mission);
            if (!folder.kingdoms && mission.side.empty())
                mission.side = table->side;
        }
        if (mission.title.empty())
            mission.title = mission.stem;
        tnt::ParseResult terrain;
        std::string kingdom;
        built.lines.push_back(build_mission(folder, mission, terrain, kingdom));
        if (&mission == campaign.missions.data() && campaign.picture.empty() &&
            find_source(sources, drawn_picture) == nullptr)
            first_picture =
                draw_picture(store, terrain, folder.kingdoms ? kingdom : "", mission.stem);
    }

    if (campaign.picture.empty()) {
        if (const Source* own = find_source(sources, drawn_picture))
            campaign.picture = own->name;
        else if (!first_picture.empty())
            campaign.picture = drawn_picture;
        built.picture = std::move(first_picture);
    }
    std::set<std::string> shared;
    for (const std::string& path : campaign.files) {
        if (find_source(sources, folded(path)) == nullptr)
            throw Failure("the folder has no " + path);
        shared.insert(folded(path));
    }
    for (const auto& [key, source] : sources)
        if (key.starts_with("sounds/") && key.ends_with(".wav") && !shared.contains(key))
            campaign.files.push_back(source.name);
    return built;
}

} // namespace oa::tool
