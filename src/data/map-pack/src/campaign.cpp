// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The campaign block of oamap.yaml: its missions in order, the files each
// brings, and the campaign table the games read.

#include "oa/data/map_pack/campaign.hpp"

#include "manifest_rules.hpp"
#include "oa/data/map_pack/map_name.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace oa::data::map_pack {

namespace {

using namespace rules;

/// The keys of the campaign block.
constexpr std::array<std::string_view, 5> campaign_keys{
    "title",
    "picture",
    "closing",
    "files",
    "missions",
};

/// The keys of one mission.
constexpr std::array<std::string_view, 6> mission_keys{
    "stem",
    "title",
    "briefing",
    "difficulty",
    "side",
    "files",
};

/// The keys of requires.mod. The id is required.
constexpr std::array<std::string_view, 2> mod_keys{"id", "name"};

/// The most characters of a side's name.
constexpr std::size_t most_side_characters = 32;

/// The most bytes of a mod's id.
constexpr std::size_t most_mod_id_bytes = 64;

/// The most characters of a mod's name.
constexpr std::size_t most_mod_name_characters = 64;

/// The extensions a Kingdoms mission's own files under missions/ may have.
constexpr std::array<std::string_view, 6> kingdoms_mission_extensions{
    ".ota",
    ".tnt",
    ".cob",
    ".txt",
    ".tdf",
    ".crt",
};

/// A folder and an extension, of files a campaign may bring.
struct FileKind {
    std::string_view folder{};    ///< the top folder, without a slash
    std::string_view extension{}; ///< the extension, with its dot
};

/// The files every campaign may share between its missions.
constexpr std::array<FileKind, 2> shared_kinds{{
    {"ai", ".txt"},
    {"sounds", ".wav"},
}};

/// The further files a Total Annihilation campaign may bring.
constexpr std::array<FileKind, 5> totala_kinds{{
    {"camps/briefs", ".txt"},
    {"camps/briefs", ".wav"},
    {"camps/hints", ".txt"},
    {"camps/useonly", ".tdf"},
    {"bitmaps/glamour", ".pcx"},
}};

/// Tells whether a path is one of a list of kinds.
///
/// @param path the path
/// @param kinds the folders and extensions
/// @return true when one kind's folder and extension both match
template <std::size_t count>
bool of_kind(std::string_view path, const std::array<FileKind, count>& kinds) {
    return std::any_of(kinds.begin(), kinds.end(), [path](const FileKind& kind) {
        return under_folder(path, kind.folder) && ends_ascii(path, kind.extension);
    });
}

/// Tells whether a path is a file the campaign's missions may share.
///
/// @param path the path
/// @param kingdoms whether the pack's games are Kingdoms
/// @return true when it is one
bool shared_file(std::string_view path, bool kingdoms) {
    if (feature_or_model(path) || of_kind(path, shared_kinds))
        return true;
    return kingdoms ? terrain_picture(path) : of_kind(path, totala_kinds);
}

/// Reports a title that a campaign table cannot hold.
///
/// @param title the title
/// @param key its path
/// @param position where it is written
/// @param[in,out] problems the problems
void title_marks(
    std::string_view title,
    const std::string& key,
    oamod::TextPosition position,
    std::vector<Problem>& problems
) {
    if (title.find_first_of(";{}[]") != std::string_view::npos ||
        title.find("//") != std::string_view::npos || title.find("/*") != std::string_view::npos)
        add_problem(problems, position, key, "title must not hold ; { } [ ] // or /*");
}

/// Reads one list of files.
///
/// @param node the list
/// @param key its path
/// @param stem the mission's stem; empty for the campaign's shared files
/// @param kingdoms whether the pack's games are Kingdoms
/// @param[out] files the paths, those that broke a rule included
/// @param[in,out] problems the problems
void read_file_list(
    const oamod::Node& node,
    const std::string& key,
    std::string_view stem,
    bool kingdoms,
    std::vector<std::string>& files,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::sequence) {
        add_problem(problems, node.position, key, "files must be a list of paths");
        return;
    }
    if (node.children.size() > most_files_per_map)
        add_problem(
            problems,
            node.position,
            key,
            "files must list at most " + std::to_string(most_files_per_map) + " paths"
        );
    std::vector<std::string> seen;
    for (std::size_t index = 0; index < node.children.size(); ++index) {
        const oamod::Node& item = node.children[index];
        const std::string file_key = key + "[" + std::to_string(index) + "]";
        if (item.kind != oamod::NodeKind::string) {
            add_problem(problems, item.position, file_key, "a file must be a path");
            continue;
        }
        path_shape(item.text, file_key, item.position, problems);
        if (!shared_file(item.text, kingdoms) &&
            (stem.empty() || !own_mission_file(item.text, stem, kingdoms)))
            add_problem(
                problems,
                item.position,
                file_key,
                item.text + (stem.empty() ? " is not a file a campaign shares between missions"
                                          : " is not a file this mission may bring")
            );
        std::string fold = folded(item.text);
        if (std::find(seen.begin(), seen.end(), fold) != seen.end())
            add_problem(problems, item.position, file_key, "this file is listed twice");
        else
            seen.push_back(std::move(fold));
        files.push_back(item.text);
    }
}

/// Reads a mission's difficulty.
///
/// @param node the value
/// @param key its path
/// @param[in,out] problems the problems
/// @return the difficulty, or unrated when the value is not one
Difficulty
read_difficulty(const oamod::Node& node, const std::string& key, std::vector<Problem>& problems) {
    for (const Difficulty difficulty : {Difficulty::easy, Difficulty::medium, Difficulty::hard})
        if (node.kind == oamod::NodeKind::string && node.text == difficulty_word(difficulty))
            return difficulty;
    add_problem(problems, node.position, key, "difficulty must be easy, medium or hard");
    return Difficulty::unrated;
}

/// What every mission of one campaign is read with.
struct MissionRules {
    ManifestUse use{};     ///< whether a mission must be complete
    std::string_view id{}; ///< the pack's id; empty when it broke its rule
    bool kingdoms{};       ///< the pack's games are Kingdoms
};

/// Reads a mission's stem, and checks the name the game gives the mission.
///
/// @param node the mission
/// @param prefix the mission's path
/// @param rules the campaign's rules
/// @param earlier the missions read before it
/// @param[in,out] problems the problems
/// @return the stem, or an empty one when it broke its rule
std::string read_stem(
    const oamod::Node& node,
    const std::string& prefix,
    const MissionRules& rules,
    const std::vector<Mission>& earlier,
    std::vector<Problem>& problems
) {
    const oamod::Node* stem = oamod::find_entry(node, "stem");
    const std::string key = prefix + ".stem";
    if (stem == nullptr || stem->kind != oamod::NodeKind::string || !valid_stem(stem->text)) {
        add_problem(
            problems,
            stem != nullptr ? stem->position : node.position,
            key,
            "stem must be 1 to " + std::to_string(most_stem_bytes) +
                " bytes of letters, digits, space and the marks _ - . ' ( ), not starting or "
                "ending with a space or a dot"
        );
        return {};
    }
    const std::string fold = folded(stem->text);
    for (const Mission& mission : earlier)
        if (folded(mission.stem) == fold)
            add_problem(
                problems, stem->position, key, "stem repeats " + stem->text + ", ignoring case"
            );
    if (!rules.id.empty() && !map_name_fits(pack_map_name(stem->text, rules.id)))
        add_problem(
            problems,
            stem->position,
            key,
            pack_map_name(stem->text, rules.id) + " must fit in " +
                std::to_string(most_map_name_bytes) + " bytes, the space a saved game has for it"
        );
    return stem->text;
}

/// Reports a packed mission without its map or its briefing.
///
/// @param mission the mission
/// @param node where it is written; it has files
/// @param prefix its path
/// @param kingdoms whether the pack's games are Kingdoms
/// @param[in,out] problems the problems
void check_complete_mission(
    const Mission& mission,
    const oamod::Node& node,
    const std::string& prefix,
    bool kingdoms,
    std::vector<Problem>& problems
) {
    const auto lists = [&mission](std::string_view path) {
        const std::string fold = folded(path);
        return std::any_of(
            mission.files.begin(), mission.files.end(), [&fold](const std::string& file) {
                return folded(file) == fold;
            }
        );
    };
    for (const std::string_view extension : {".ota", ".tnt"}) {
        const std::string path =
            std::string{mission_folder(kingdoms)} + "/" + mission.stem + std::string{extension};
        if (!mission.stem.empty() && !lists(path))
            add_problem(
                problems,
                oamod::find_entry(node, "files")->position,
                prefix + ".files",
                "files must list " + path
            );
    }
    if (!mission.briefing.empty() && !lists(mission.briefing))
        add_problem(
            problems,
            oamod::find_entry(node, "briefing")->position,
            prefix + ".briefing",
            "briefing must be one of the mission's files"
        );
}

/// Reads one mission.
///
/// @param node the mission
/// @param index its place in the campaign, from 0
/// @param rules the campaign's rules
/// @param[in,out] missions the missions read so far; this one is appended
/// @param[in,out] problems the problems
void read_mission(
    const oamod::Node& node,
    std::size_t index,
    const MissionRules& rules,
    std::vector<Mission>& missions,
    std::vector<Problem>& problems
) {
    const std::string prefix = "campaign.missions[" + std::to_string(index) + "]";
    if (node.kind != oamod::NodeKind::mapping) {
        add_problem(problems, node.position, prefix, "a mission must be a mapping");
        return;
    }
    refuse_unknown_keys(node, mission_keys, prefix, problems);
    const bool package = rules.use == ManifestUse::package;
    Mission mission;
    mission.stem = read_stem(node, prefix, rules, missions, problems);
    const auto wanted = [&](std::string_view name) {
        const oamod::Node* value = oamod::find_entry(node, name);
        if (value == nullptr && package)
            add_problem(
                problems,
                node.position,
                prefix + "." + std::string{name},
                std::string{name} + " is required"
            );
        return value;
    };
    if (const oamod::Node* title = wanted("title")) {
        const std::string key = prefix + ".title";
        if (one_line_text(*title, key, most_title_characters, problems, mission.title))
            title_marks(mission.title, key, title->position, problems);
    }
    if (const oamod::Node* side = wanted("side"))
        one_line_text(*side, prefix + ".side", most_side_characters, problems, mission.side);
    if (const oamod::Node* difficulty = oamod::find_entry(node, "difficulty"))
        mission.difficulty = read_difficulty(*difficulty, prefix + ".difficulty", problems);
    if (const oamod::Node* briefing = oamod::find_entry(node, "briefing")) {
        const std::string key = prefix + ".briefing";
        if (briefing->kind != oamod::NodeKind::string || !ends_ascii(briefing->text, ".txt")) {
            add_problem(problems, briefing->position, key, "briefing must be the path of a .txt");
        } else {
            path_shape(briefing->text, key, briefing->position, problems);
            mission.briefing = briefing->text;
        }
    }
    if (const oamod::Node* files = wanted("files")) {
        read_file_list(
            *files, prefix + ".files", mission.stem, rules.kingdoms, mission.files, problems
        );
        if (package)
            check_complete_mission(mission, node, prefix, rules.kingdoms, problems);
    }
    missions.push_back(std::move(mission));
}

/// Reports a Total Annihilation campaign whose missions are not all one side.
///
/// @param node the missions
/// @param missions the missions
/// @param[in,out] problems the problems
void check_one_side(
    const oamod::Node& node, const std::vector<Mission>& missions, std::vector<Problem>& problems
) {
    for (const Mission& mission : missions) {
        if (mission.side.empty() || mission.side == missions.front().side)
            continue;
        add_problem(
            problems,
            node.position,
            "campaign.missions",
            "every mission of a Total Annihilation campaign must be for one side"
        );
        return;
    }
}

/// Reads the text shown when the campaign is won.
///
/// @param node the closing value
/// @param[out] closing the text
/// @param[in,out] problems the problems
void read_closing(const oamod::Node& node, std::string& closing, std::vector<Problem>& problems) {
    const std::string key = "campaign.closing";
    if (node.kind != oamod::NodeKind::string) {
        add_problem(problems, node.position, key, "closing must be a string");
        return;
    }
    std::string joined = node.text;
    std::replace(joined.begin(), joined.end(), '\n', ' ');
    if (!one_line(joined))
        add_problem(problems, node.position, key, "closing must be plain text and line breaks");
    const std::size_t count = character_count(node.text);
    if (count < 1 || count > most_closing_characters)
        add_problem(
            problems,
            node.position,
            key,
            "closing must be 1 to " + std::to_string(most_closing_characters) +
                " characters (it has " + std::to_string(count) + ")"
        );
    closing = node.text;
}

/// Tells whether a text is lower-case kebab-case of 1 to most_mod_id_bytes.
///
/// @param text the text
/// @return true when it is
bool mod_id(std::string_view text) {
    if (text.empty() || text.size() > most_mod_id_bytes || text.front() == '-' ||
        text.back() == '-' || text.find("--") != std::string_view::npos)
        return false;
    return std::all_of(text.begin(), text.end(), [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
               letter == '-';
    });
}

} // namespace

std::string_view difficulty_word(Difficulty difficulty) noexcept {
    switch (difficulty) {
    case Difficulty::unrated:
        return "";
    case Difficulty::easy:
        return "easy";
    case Difficulty::medium:
        return "medium";
    case Difficulty::hard:
        return "hard";
    }
    return "";
}

std::string_view mission_folder(bool kingdoms) noexcept {
    return kingdoms ? "missions" : "maps";
}

bool own_mission_file(std::string_view path, std::string_view stem, bool kingdoms) {
    const std::string fold = folded(path);
    const std::string own =
        std::string{mission_folder(kingdoms)} + "/" + folded(stem); // without its extension
    if (!kingdoms)
        return fold == own + ".ota" || fold == own + ".tnt";
    if (fold == "movies/" + folded(stem) + ".bik" || fold == "movies/post" + folded(stem) + ".bik")
        return true;
    return std::any_of(
        kingdoms_mission_extensions.begin(),
        kingdoms_mission_extensions.end(),
        [&](std::string_view extension) { return fold == own + std::string{extension}; }
    );
}

std::string shown_mission_file(
    std::string_view path, std::string_view stem, std::string_view id, bool kingdoms
) {
    if (!own_mission_file(path, stem, kingdoms))
        return std::string{path};
    const std::size_t dot = path.rfind('.');
    return std::string{path.substr(0, dot)} + map_name_separator + std::string{id} +
           std::string{path.substr(dot)};
}

std::string campaign_table_name(std::string_view id) {
    return pack_map_name(campaign_table_stem, id);
}

std::string campaign_table_id(std::string_view name) {
    const std::size_t slash = name.find_last_of("/\\");
    if (slash != std::string_view::npos)
        name.remove_prefix(slash + 1);
    if (ends_ascii(name, ".tdf"))
        name.remove_suffix(4);
    const auto split = split_pack_map_name(name);
    if (!split || folded(split->stem) != campaign_table_stem)
        return {};
    return std::string{split->id};
}

std::string write_campaign_table(const Manifest& manifest) {
    std::string out;
    if (!manifest.campaign)
        return out;
    const std::vector<Mission>& missions = manifest.campaign->missions;
    out += "[HEADER]\n\t{\n\tcampaignside=";
    out += missions.empty() ? std::string{} : missions.front().side;
    out += ";\n\t}\n";
    for (std::size_t index = 0; index < missions.size(); ++index) {
        out += "[MISSION" + std::to_string(index) + "]\n\t{\n\tmissionfile=";
        out += pack_map_name(missions[index].stem, manifest.id) + ".ota;\n\tmissionname=";
        out += missions[index].title + ";\n\t}\n";
    }
    return out;
}

namespace rules {

void read_campaign(
    const oamod::Node& node,
    ManifestUse use,
    std::string_view id,
    bool kingdoms,
    Campaign& campaign,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::mapping) {
        add_problem(problems, node.position, "campaign", "campaign must be a mapping");
        return;
    }
    refuse_unknown_keys(node, campaign_keys, "campaign", problems);
    const bool package = use == ManifestUse::package;
    if (const oamod::Node* title = oamod::find_entry(node, "title"))
        one_line_text(*title, "campaign.title", most_title_characters, problems, campaign.title);
    else if (package)
        add_problem(problems, node.position, "campaign.title", "title is required");
    if (const oamod::Node* picture = oamod::find_entry(node, "picture"))
        read_preview(*picture, "campaign.picture", campaign.picture, problems);
    if (const oamod::Node* closing = oamod::find_entry(node, "closing"))
        read_closing(*closing, campaign.closing, problems);
    if (const oamod::Node* files = oamod::find_entry(node, "files"))
        read_file_list(*files, "campaign.files", {}, kingdoms, campaign.files, problems);
    const oamod::Node* missions = oamod::find_entry(node, "missions");
    if (missions == nullptr && !package)
        return;
    if (missions == nullptr || missions->kind != oamod::NodeKind::sequence ||
        missions->children.empty() || missions->children.size() > most_missions) {
        add_problem(
            problems,
            missions != nullptr ? missions->position : node.position,
            "campaign.missions",
            "missions must be a list of 1 to " + std::to_string(most_missions) + " missions"
        );
        return;
    }
    const MissionRules mission_rules{use, id, kingdoms};
    for (std::size_t index = 0; index < missions->children.size(); ++index)
        read_mission(missions->children[index], index, mission_rules, campaign.missions, problems);
    if (!kingdoms)
        check_one_side(*missions, campaign.missions, problems);
}

void read_mod_need(const oamod::Node& node, ModNeed& mod, std::vector<Problem>& problems) {
    if (node.kind != oamod::NodeKind::mapping) {
        add_problem(problems, node.position, "requires.mod", "requires.mod takes an id and a name");
        return;
    }
    refuse_unknown_keys(node, mod_keys, "requires.mod", problems);
    const oamod::Node* id = oamod::find_entry(node, "id");
    if (id == nullptr || id->kind != oamod::NodeKind::string || !mod_id(id->text))
        add_problem(
            problems,
            id != nullptr ? id->position : node.position,
            "requires.mod.id",
            "requires.mod.id must be 1 to " + std::to_string(most_mod_id_bytes) +
                " bytes of lower-case kebab-case"
        );
    else
        mod.id = id->text;
    if (const oamod::Node* name = oamod::find_entry(node, "name"))
        one_line_text(*name, "requires.mod.name", most_mod_name_characters, problems, mod.name);
}

} // namespace rules

} // namespace oa::data::map_pack
