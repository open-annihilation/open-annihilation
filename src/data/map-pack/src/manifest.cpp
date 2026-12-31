// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/map_pack/manifest.hpp"

#include "manifest_rules.hpp"
#include "oa/data/map_pack/map_name.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/data/content_bundles/content_needs.hpp"
#include "oa/formats/oamod/package_keys.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <array>
#include <string>
#include <utility>

namespace oa::data::map_pack {

namespace {

using namespace rules;

/// The top-level keys a manifest may hold, in the order they are written.
constexpr std::array<std::string_view, 14> manifest_keys{
    "oamap",
    "id",
    "name",
    "version",
    "description",
    "homepage",
    "tags",
    "supportedGames",
    "requiredExpansions",
    "author",
    "packaging",
    "requires",
    "maps",
    "campaign",
};

/// The keys of one map's index entry.
constexpr std::array<std::string_view, 7> map_keys{
    "stem",
    "name",
    "description",
    "players",
    "size",
    "preview",
    "files",
};

/// The keys of the author block. The name is required.
constexpr std::array<std::string_view, 2> author_keys{"name", "email"};

/// The keys of the packaging block. All three are required.
constexpr std::array<std::string_view, 3> packaging_keys{"revision", "date", "packager"};

/// The keys of the requires block.
constexpr std::array<std::string_view, 3> requires_keys{"base", "engine", "mod"};

/// The most characters of the pack's name. A map's title has its own bound.
constexpr std::size_t most_pack_name_characters = 64;

/// The most characters of the author's version text.
constexpr std::size_t most_version_characters = 32;

/// The most characters of the pack's description, as a mod's description allows.
constexpr std::size_t most_pack_description_characters = 120;

/// The most characters of the packager's name.
constexpr std::size_t most_packager_characters = 64;

/// The most bytes of an author's name, as a mod's author name allows.
constexpr std::size_t most_author_name_bytes = 128;

/// The most bytes of an e-mail address, as a mod's author e-mail allows.
constexpr std::size_t most_email_bytes = 254;

/// The range of a package revision, as a mod's revision allows.
constexpr int64_t least_revision = 1;
constexpr int64_t most_revision = 65535;

/// The fewest players a map lists.
constexpr int32_t least_players = 2;

/// The fewest paths a packed map lists: its own OTA and its own TNT.
constexpr std::size_t least_files_per_map = 2;

/// Tells whether an e-mail address has the shape a mod's author e-mail has.
///
/// One @ with text on both sides, a dot in the part after it, and no white
/// space or control character, at most most_email_bytes.
///
/// @param text the address
/// @return true when it has that shape
bool email_address(std::string_view text) {
    if (text.empty() || text.size() > most_email_bytes)
        return false;
    for (const unsigned char character : text)
        if (character <= ' ' || character == 0x7F)
            return false;
    const std::size_t at = text.find('@');
    if (at == 0 || at == std::string_view::npos || text.find('@', at + 1) != std::string_view::npos)
        return false;
    const std::string_view domain = text.substr(at + 1);
    const std::size_t dot = domain.find('.');
    return dot != std::string_view::npos && dot != 0 && domain.back() != '.';
}

/// Tells whether a text is a calendar date, YYYY-MM-DD, that exists.
///
/// February has 29 days in a Gregorian leap year.
///
/// @param text the date
/// @return true when it is such a date
bool calendar_date(std::string_view text) {
    constexpr std::size_t year_digits = 4;
    constexpr std::size_t month_start = year_digits + 1;
    constexpr std::size_t day_start = month_start + 3;
    constexpr std::size_t date_length = day_start + 2;
    if (text.size() != date_length || text[month_start - 1] != '-' || text[day_start - 1] != '-')
        return false;
    const auto digits = [text](std::size_t start, std::size_t count, int& value) {
        value = 0;
        for (const char character : text.substr(start, count)) {
            if (character < '0' || character > '9')
                return false;
            value = value * 10 + (character - '0');
        }
        return true;
    };
    int year = 0;
    int month = 0;
    int day = 0;
    if (!digits(0, year_digits, year) || !digits(month_start, 2, month) ||
        !digits(day_start, 2, day))
        return false;
    if (month < 1 || month > 12 || day < 1)
        return false;
    constexpr std::array<int, 12> month_days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    const int days = month == 2 && leap ? 29 : month_days[static_cast<std::size_t>(month - 1)];
    return day <= days;
}

/// Reads one side of a map's size.
///
/// @param text the digits
/// @param[out] side the side, when the text is a whole number from 1 to most_map_side
/// @return true when `side` was set
bool map_side(std::string_view text, int& side) {
    if (text.empty() || text.size() > 3 || (text.size() > 1 && text.front() == '0'))
        return false;
    side = 0;
    for (const char character : text) {
        if (character < '0' || character > '9')
            return false;
        side = side * 10 + (character - '0');
    }
    return side >= 1 && side <= most_map_side;
}

/// Tells whether a size is `<width>x<height>` with each side in range.
///
/// @param text the size
/// @return true when both sides are whole numbers from 1 to most_map_side
bool map_size(std::string_view text) {
    const std::size_t split = text.find('x');
    if (split == std::string_view::npos || text.find('x', split + 1) != std::string_view::npos)
        return false;
    int width = 0;
    int height = 0;
    return map_side(text.substr(0, split), width) && map_side(text.substr(split + 1), height);
}

/// Tells whether a path is this map's own file of one extension.
///
/// @param path the path
/// @param stem the map's stem
/// @param extension the extension, including the dot
/// @return true when the path is maps/<stem><extension>
bool own_map_file(std::string_view path, std::string_view stem, std::string_view extension) {
    return same_ascii(path, std::string("maps/") + std::string(stem) + std::string(extension));
}

/// Tells whether a path is a map file whose stem is not known yet.
///
/// @param path the path
/// @return true for maps/<name>.ota, .tnt, .crt, .txt or .tdf
bool maps_companion(std::string_view path) {
    if (!under_folder(path, "maps") || path.find('/', 5) != std::string_view::npos)
        return false;
    return ends_ascii(path, ".ota") || ends_ascii(path, ".tnt") || ends_ascii(path, ".crt") ||
           ends_ascii(path, ".txt") || ends_ascii(path, ".tdf");
}

/// Tells whether a path is one a map may list.
///
/// Its own `maps/<stem>.ota` or `maps/<stem>.tnt`, a feature TDF, a feature
/// animation or a 3DO model. A Kingdoms map may also list its own scenario
/// `maps/<stem>.crt`, its description `maps/<stem>.txt`, its per-map override
/// `maps/<stem>.tdf`, and terrain pictures `terrain/<8 hex digits>.jpg`.
/// Extensions are compared without regard to case.
///
/// @param path the path
/// @param stem the map's stem
/// @param kingdoms whether the pack's games are Kingdoms
/// @return true when the path is one of those
bool allowed_map_file(std::string_view path, std::string_view stem, bool kingdoms) {
    if (own_map_file(path, stem, ".ota") || own_map_file(path, stem, ".tnt"))
        return true;
    if (kingdoms && (own_map_file(path, stem, ".crt") || own_map_file(path, stem, ".txt") ||
                     own_map_file(path, stem, ".tdf") || terrain_picture(path)))
        return true;
    return feature_or_model(path);
}

/// Reads a map's files, reporting every broken rule of every path.
///
/// @param node the files value
/// @param index the map's index
/// @param stem the map's stem, when it is valid
/// @param stem_known whether `stem` passed its rule
/// @param kingdoms whether the pack's games are Kingdoms
/// @param[out] files the paths, including those that broke a rule
/// @param[in,out] problems the problems
void read_files(
    const oamod::Node& node,
    std::size_t index,
    std::string_view stem,
    bool stem_known,
    bool kingdoms,
    std::vector<std::string>& files,
    std::vector<Problem>& problems
) {
    const std::string key = "maps[" + std::to_string(index) + "].files";
    if (node.kind != oamod::NodeKind::sequence) {
        add_problem(problems, node.position, key, "files must be a list of paths");
        return;
    }
    if (node.children.size() < least_files_per_map || node.children.size() > most_files_per_map) {
        add_problem(
            problems,
            node.position,
            key,
            "files must list " + std::to_string(least_files_per_map) + " to " +
                std::to_string(most_files_per_map) + " paths (it lists " +
                std::to_string(node.children.size()) + ")"
        );
    }
    bool saw_ota = false;
    bool saw_tnt = false;
    const std::string ota = std::string{"maps/"} + std::string{stem} + ".ota";
    const std::string tnt = std::string{"maps/"} + std::string{stem} + ".tnt";
    std::vector<std::string> seen;
    for (std::size_t file_index = 0; file_index < node.children.size(); ++file_index) {
        const oamod::Node& item = node.children[file_index];
        const std::string file_key = key + "[" + std::to_string(file_index) + "]";
        if (item.kind != oamod::NodeKind::string) {
            add_problem(problems, item.position, file_key, "a file must be a path");
            continue;
        }
        files.push_back(item.text);
        path_shape(item.text, file_key, item.position, problems);
        const bool allowed =
            stem_known ? allowed_map_file(item.text, stem, kingdoms)
                       : (feature_or_model(item.text) ||
                          (kingdoms && (terrain_picture(item.text) || maps_companion(item.text))));
        if (!allowed) {
            add_problem(
                problems,
                item.position,
                file_key,
                item.text +
                    (kingdoms ? " is not this map's own OTA, TNT, scenario, description or "
                                "override, a terrain picture, a feature TDF, a feature animation "
                                "or a 3DO model"
                              : " is not this map's own OTA or TNT, a feature TDF, a feature "
                                "animation or a 3DO model")
            );
        }
        if (stem_known && same_ascii(item.text, ota))
            saw_ota = true;
        if (stem_known && same_ascii(item.text, tnt))
            saw_tnt = true;
        const std::string fold = folded(item.text);
        bool repeated = false;
        for (const std::string& earlier : seen) {
            if (earlier == fold) {
                repeated = true;
                break;
            }
        }
        if (repeated) {
            add_problem(
                problems, item.position, file_key, "a map lists this file twice, ignoring case"
            );
        } else {
            seen.push_back(fold);
        }
    }
    if (!stem_known)
        return;
    if (!saw_ota)
        add_problem(problems, node.position, key, "files must list " + ota);
    if (!saw_tnt)
        add_problem(problems, node.position, key, "files must list " + tnt);
}

/// Reads one map entry, in source or package use.
///
/// @param entry the entry
/// @param index its index in maps
/// @param use whether the entry must be complete
/// @param id the pack's id, when it is a valid pack id
/// @param id_known whether `id` passed its rule
/// @param kingdoms whether the pack's games are Kingdoms
/// @param[in,out] manifest the manifest being filled
/// @param[in,out] stems the folded stems already accepted, so a repeat is reported
/// @param[in,out] problems the problems
void read_map(
    const oamod::Node& entry,
    std::size_t index,
    ManifestUse use,
    std::string_view id,
    bool id_known,
    bool kingdoms,
    Manifest& manifest,
    std::vector<std::string>& stems,
    std::vector<Problem>& problems
) {
    const std::string prefix = "maps[" + std::to_string(index) + "]";
    if (entry.kind != oamod::NodeKind::mapping) {
        add_problem(problems, entry.position, prefix, "a map must be a mapping");
        return;
    }
    refuse_unknown_keys(entry, map_keys, prefix, problems);
    const bool package = use == ManifestUse::package;
    MapEntry map;
    bool stem_known = false;
    const oamod::Node* stem = oamod::find_entry(entry, "stem");
    const std::string stem_key = prefix + ".stem";
    if (stem == nullptr || stem->kind != oamod::NodeKind::string || !valid_stem(stem->text)) {
        add_problem(
            problems,
            stem != nullptr ? stem->position : entry.position,
            stem_key,
            "stem must be 1 to " + std::to_string(most_stem_bytes) +
                " bytes of letters, digits, space and the marks _ - . ' ( ), not starting or "
                "ending with a space or a dot"
        );
    } else {
        map.stem = stem->text;
        stem_known = true;
        const std::string fold = folded(stem->text);
        bool repeated = false;
        for (const std::string& earlier : stems) {
            if (earlier == fold) {
                repeated = true;
                break;
            }
        }
        if (repeated) {
            add_problem(
                problems, stem->position, stem_key, "stem repeats " + stem->text + ", ignoring case"
            );
        } else {
            stems.push_back(fold);
        }
        if (id_known) {
            const std::string game_name = pack_map_name(stem->text, id);
            if (!map_name_fits(game_name)) {
                add_problem(
                    problems,
                    stem->position,
                    stem_key,
                    game_name + " is " + std::to_string(game_name.size()) +
                        " bytes; a map's name must fit in " + std::to_string(most_map_name_bytes) +
                        " bytes to travel in the battle room and in saved games"
                );
            }
        }
    }

    const auto require_or_read = [&](std::string_view name, bool required) -> const oamod::Node* {
        const oamod::Node* node = oamod::find_entry(entry, name);
        if (node == nullptr && required) {
            add_problem(
                problems,
                entry.position,
                prefix + "." + std::string{name},
                std::string{name} + " is required"
            );
        }
        return node;
    };

    if (const oamod::Node* title = require_or_read("name", package))
        one_line_text(*title, prefix + ".name", most_title_characters, problems, map.title);
    if (const oamod::Node* description = oamod::find_entry(entry, "description")) {
        const std::string key = prefix + ".description";
        if (description->kind != oamod::NodeKind::string) {
            add_problem(problems, description->position, key, "description must be a string");
        } else {
            map.description = description->text;
            if (!one_line(description->text))
                add_problem(problems, description->position, key, "description must be one line");
            if (description->text.size() > most_description_bytes) {
                add_problem(
                    problems,
                    description->position,
                    key,
                    "description must be at most " + std::to_string(most_description_bytes) +
                        " bytes (it has " + std::to_string(description->text.size()) + ")"
                );
            }
        }
    }
    if (const oamod::Node* players = require_or_read("players", package)) {
        const std::string key = prefix + ".players";
        int64_t number = 0;
        if (players->kind != oamod::NodeKind::number ||
            !oamod::integer_value(players->number, number) || number < least_players ||
            number > most_players) {
            add_problem(
                problems,
                players->position,
                key,
                "players must be an integer from " + std::to_string(least_players) + " to " +
                    std::to_string(most_players)
            );
        } else {
            map.players = static_cast<int32_t>(number);
        }
    }
    if (const oamod::Node* size = require_or_read("size", package)) {
        const std::string key = prefix + ".size";
        if (size->kind != oamod::NodeKind::string || !map_size(size->text)) {
            add_problem(
                problems,
                size->position,
                key,
                "size must be <width>x<height>, each side an integer from 1 to " +
                    std::to_string(most_map_side)
            );
        } else {
            map.size = size->text;
        }
    }
    if (const oamod::Node* preview = oamod::find_entry(entry, "preview"))
        read_preview(*preview, prefix + ".preview", map.preview, problems);
    if (const oamod::Node* files = require_or_read("files", package))
        read_files(*files, index, map.stem, stem_known, kingdoms, map.files, problems);
    manifest.maps.push_back(std::move(map));
}

/// Reads the author block.
///
/// @param node the author value
/// @param[out] author the author
/// @param[in,out] problems the problems
void read_author(const oamod::Node& node, Author& author, std::vector<Problem>& problems) {
    if (node.kind != oamod::NodeKind::mapping) {
        add_problem(
            problems,
            node.position,
            "author",
            "author must be an object with a name and an optional email"
        );
        return;
    }
    refuse_unknown_keys(node, author_keys, "author", problems);
    const oamod::Node* name = oamod::find_entry(node, "name");
    if (name == nullptr || name->kind != oamod::NodeKind::string || name->text.empty() ||
        name->text.size() > most_author_name_bytes) {
        add_problem(
            problems,
            name != nullptr ? name->position : node.position,
            "author.name",
            "author.name must be a string of 1 to " + std::to_string(most_author_name_bytes) +
                " bytes"
        );
    } else {
        author.name = name->text;
    }
    const oamod::Node* email = oamod::find_entry(node, "email");
    if (email == nullptr)
        return;
    if (email->kind != oamod::NodeKind::string || !email_address(email->text)) {
        add_problem(
            problems,
            email->position,
            "author.email",
            "author.email must be an e-mail address such as name@example.com"
        );
    } else {
        author.email = email->text;
    }
}

/// Reads the packaging block.
///
/// @param node the packaging value
/// @param[out] packaging the packaging
/// @param[in,out] problems the problems
void read_packaging(const oamod::Node& node, Packaging& packaging, std::vector<Problem>& problems) {
    if (node.kind != oamod::NodeKind::mapping) {
        add_problem(
            problems,
            node.position,
            "packaging",
            "packaging must be an object with a revision, a date and a packager"
        );
        return;
    }
    refuse_unknown_keys(node, packaging_keys, "packaging", problems);
    const oamod::Node* revision = oamod::find_entry(node, "revision");
    int64_t number = 0;
    if (revision == nullptr || revision->kind != oamod::NodeKind::number ||
        !oamod::integer_value(revision->number, number) || number < least_revision ||
        number > most_revision) {
        add_problem(
            problems,
            revision != nullptr ? revision->position : node.position,
            "packaging.revision",
            "packaging.revision must be an integer from " + std::to_string(least_revision) +
                " to " + std::to_string(most_revision)
        );
    } else {
        packaging.revision = number;
    }
    const oamod::Node* date = oamod::find_entry(node, "date");
    if (date == nullptr || date->kind != oamod::NodeKind::string || !calendar_date(date->text)) {
        add_problem(
            problems,
            date != nullptr ? date->position : node.position,
            "packaging.date",
            "packaging.date must be an ISO 8601 date, YYYY-MM-DD"
        );
    } else {
        packaging.date = date->text;
    }
    const oamod::Node* packager = oamod::find_entry(node, "packager");
    if (packager == nullptr || packager->kind != oamod::NodeKind::string ||
        character_count(packager->text) < 1 ||
        character_count(packager->text) > most_packager_characters) {
        const std::size_t count = packager != nullptr && packager->kind == oamod::NodeKind::string
                                      ? character_count(packager->text)
                                      : 0;
        add_problem(
            problems,
            packager != nullptr ? packager->position : node.position,
            "packaging.packager",
            "packaging.packager must be 1 to " + std::to_string(most_packager_characters) +
                " characters (it has " + std::to_string(count) + ")"
        );
    } else {
        packaging.packager = packager->text;
    }
}

/// Reads the requires block's base. The engine requirement is read apart, by
/// the shared package-key rules.
///
/// @param node the requires value
/// @param[in,out] manifest receives the base game and the mod
/// @param[in,out] problems the problems
/// @return the block when it is a mapping, so the engine key can be read from it
const oamod::Node*
read_requires(const oamod::Node& node, Manifest& manifest, std::vector<Problem>& problems) {
    if (node.kind != oamod::NodeKind::mapping) {
        add_problem(problems, node.position, "requires", "requires takes base, engine and mod");
        return nullptr;
    }
    refuse_unknown_keys(node, requires_keys, "requires", problems);
    if (const oamod::Node* mod = oamod::find_entry(node, "mod"))
        read_mod_need(*mod, manifest.requires_mod, problems);
    const oamod::Node* base_node = oamod::find_entry(node, "base");
    if (base_node == nullptr)
        return &node;
    if (base_node->kind != oamod::NodeKind::string ||
        !oa::data::content_bundles::known_requires_base(base_node->text)) {
        add_problem(
            problems, base_node->position, "requires.base", "requires.base must name a base game"
        );
    } else {
        manifest.requires_base = base_node->text;
    }
    return &node;
}

/// Reads the header and the maps.
///
/// @param root the document
/// @param use whether a map entry must be complete
/// @param[out] manifest the manifest
/// @param[in,out] problems the problems
void read_document_manifest(
    const oamod::Node& root, ManifestUse use, Manifest& manifest, std::vector<Problem>& problems
) {
    refuse_unknown_keys(root, manifest_keys, {}, problems);
    const oamod::Node* format = oamod::find_entry(root, "oamap");
    int64_t format_number = 0;
    if (format == nullptr || format->kind != oamod::NodeKind::number ||
        !oamod::integer_value(format->number, format_number) || format_number != format_version) {
        add_problem(
            problems,
            format != nullptr ? format->position : root.position,
            "oamap",
            "oamap must be " + std::to_string(format_version)
        );
    } else {
        manifest.format = format_number;
    }

    const oamod::Node* id = oamod::find_entry(root, "id");
    bool id_known = false;
    if (id == nullptr || id->kind != oamod::NodeKind::string || !valid_pack_id(id->text)) {
        add_problem(
            problems,
            id != nullptr ? id->position : root.position,
            "id",
            "id must be 1 to " + std::to_string(most_id_bytes) + " bytes of lower-case kebab-case"
        );
    } else {
        manifest.id = id->text;
        id_known = true;
    }

    if (const oamod::Node* name = oamod::find_entry(root, "name"))
        one_line_text(*name, "name", most_pack_name_characters, problems, manifest.name);
    else
        add_problem(problems, root.position, "name", "name is required");

    if (const oamod::Node* version = oamod::find_entry(root, "version"))
        one_line_text(*version, "version", most_version_characters, problems, manifest.version);
    else
        add_problem(problems, root.position, "version", "version is required");

    if (const oamod::Node* description = oamod::find_entry(root, "description")) {
        if (description->kind != oamod::NodeKind::string) {
            add_problem(
                problems, description->position, "description", "description must be a string"
            );
        } else {
            manifest.description = description->text;
            if (!one_line(description->text)) {
                add_problem(
                    problems, description->position, "description", "description must be one line"
                );
            }
            const std::size_t count = character_count(description->text);
            if (count > most_pack_description_characters) {
                add_problem(
                    problems,
                    description->position,
                    "description",
                    "description must be at most " +
                        std::to_string(most_pack_description_characters) + " characters (it has " +
                        std::to_string(count) + ")"
                );
            }
        }
    }

    if (const oamod::Node* author = oamod::find_entry(root, "author"))
        read_author(*author, manifest.author, problems);
    else
        add_problem(problems, root.position, "author", "author is required");

    if (const oamod::Node* packaging = oamod::find_entry(root, "packaging"))
        read_packaging(*packaging, manifest.packaging, problems);
    else
        add_problem(problems, root.position, "packaging", "packaging is required");

    const oamod::Node* requires_node = oamod::find_entry(root, "requires");
    const oamod::Node* requires_block = nullptr;
    if (requires_node != nullptr)
        requires_block = read_requires(*requires_node, manifest, problems);

    oamod::PackageKeys keys;
    std::vector<oamod::KeyProblem> key_problems;
    oamod::read_package_keys(root, requires_block, keys, key_problems);
    for (const oamod::KeyProblem& problem : key_problems) {
        add_problem(problems, problem.position, problem.path, problem.message);
    }
    manifest.homepage = std::move(keys.homepage);
    manifest.tags = std::move(keys.tags);
    manifest.requires_engine = std::move(keys.requires_engine);

    oa::data::content_bundles::ContentNeeds needs;
    std::vector<oamod::KeyProblem> need_problems;
    oa::data::content_bundles::read_content_needs(
        root,
        requires_block,
        oa::data::content_bundles::GamesWhenOmitted::default_game,
        needs,
        need_problems
    );
    for (const oamod::KeyProblem& problem : need_problems)
        add_problem(problems, problem.position, problem.path, problem.message);
    // A pack for the other title is still a valid manifest. The map lists
    // grey it while this game is the other one; reading the file does not.
    manifest.supported_games = std::move(needs.supported_games);
    manifest.supported_games_written = needs.games_written;
    manifest.required_expansions = std::move(needs.required_expansions);

    const oamod::Node* maps = oamod::find_entry(root, "maps");
    if (const oamod::Node* campaign = oamod::find_entry(root, "campaign")) {
        if (maps != nullptr)
            add_problem(
                problems,
                campaign->position,
                "campaign",
                "a pack lists maps or a campaign, not both"
            );
        read_campaign(
            *campaign,
            use,
            manifest.id,
            kingdoms_pack(manifest.supported_games),
            manifest.campaign.emplace(),
            problems
        );
        return;
    }
    if (const oamod::Node* mod =
            requires_block != nullptr ? oamod::find_entry(*requires_block, "mod") : nullptr)
        add_problem(problems, mod->position, "requires.mod", "only a campaign may require a mod");
    // A folder may leave the index out. The packer then writes one entry per map.
    if (maps == nullptr && use == ManifestUse::source)
        return;
    if (maps == nullptr || maps->kind != oamod::NodeKind::sequence) {
        add_problem(
            problems,
            maps != nullptr ? maps->position : root.position,
            "maps",
            "maps must be a list of 1 to " + std::to_string(most_maps) + " maps"
        );
        return;
    }
    if (maps->children.empty() || maps->children.size() > most_maps) {
        add_problem(
            problems,
            maps->position,
            "maps",
            "maps must list 1 to " + std::to_string(most_maps) + " maps (it lists " +
                std::to_string(maps->children.size()) + ")"
        );
    }
    std::vector<std::string> stems;
    const bool kingdoms = kingdoms_pack(manifest.supported_games);
    for (std::size_t index = 0; index < maps->children.size(); ++index) {
        read_map(
            maps->children[index],
            index,
            use,
            manifest.id,
            id_known,
            kingdoms,
            manifest,
            stems,
            problems
        );
    }
}

} // namespace

std::vector<std::string> listed_files(const Manifest& manifest) {
    std::vector<std::string> files;
    const auto add = [&files](const std::vector<std::string>& more) {
        files.insert(files.end(), more.begin(), more.end());
    };
    for (const MapEntry& map : manifest.maps)
        add(map.files);
    if (manifest.campaign) {
        add(manifest.campaign->files);
        for (const Mission& mission : manifest.campaign->missions)
            add(mission.files);
    }
    return files;
}

std::vector<std::string> listed_pictures(const Manifest& manifest) {
    std::vector<std::string> pictures;
    for (const MapEntry& map : manifest.maps)
        if (!map.preview.empty())
            pictures.push_back(map.preview);
    if (manifest.campaign && !manifest.campaign->picture.empty())
        pictures.push_back(manifest.campaign->picture);
    return pictures;
}

bool kingdoms_pack(std::span<const std::string> games) {
    if (games.empty())
        return false;
    const oa::platform::GameIdentity& kingdoms = oa::platform::kingdoms();
    for (const std::string& id : games) {
        const oa::platform::GameIdentity* game = oa::platform::find_game(id);
        if (game != &kingdoms)
            return false;
        if (id != kingdoms.id && id != kingdoms.demo_bundle_id)
            return false;
    }
    return true;
}

bool read_manifest(
    std::span<const uint8_t> bytes,
    ManifestUse use,
    Manifest& manifest,
    std::vector<Problem>& problems
) {
    oamod::Node root;
    oamod::ReadError error{};
    std::vector<Problem> found;
    if (!oamod::read_document(bytes, root, error)) {
        add_problem(found, error.position, "document", oamod::rule_message(error.rule));
    } else {
        Manifest read;
        read_document_manifest(root, use, read, found);
        if (found.empty()) {
            manifest = std::move(read);
            return true;
        }
    }
    problems.insert(problems.end(), found.begin(), found.end());
    return false;
}

std::string describe(const Problem& problem) {
    return std::string{manifest_file} + ":" + std::to_string(problem.line) + ":" +
           std::to_string(problem.column) + ": " + problem.key + ": " + problem.message;
}

} // namespace oa::data::map_pack
