// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// `oa-tool kingdoms-mod`: readies a folder of community files as a Kingdoms
// mod. The folder gets an empty signature key, so its unsigned archives
// mount, and each side a race brings is added to the end of the side list.

#include "arguments.hpp"
#include "command.hpp"
#include "files.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/platform/files.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace oa::tool {
namespace {

namespace fs = std::filesystem;
namespace tdf = oa::formats::tdf;

/// The game's list of sides.
constexpr std::string_view side_list = "gamedata/sidedata.tdf";
/// What a computer player builds on a map that names no profile of its own.
constexpr std::string_view default_ai = "ai/default.txt";
/// The key file an empty copy of which turns the signature check off.
constexpr std::string_view key_file = "Kingdoms.key";
/// What a side's section is called before its number.
constexpr std::string_view side_word = "SIDE";
/// The most sides the game reads.
constexpr std::size_t most_sides = 16;

constexpr OptionSpec options[] = {
    {"game-dir", true, false},
    {"side", true, true},
    {"ai", true, true},
};

/// One section of a side file, as it is written there.
struct SideSection {
    std::size_t name_at{};  ///< where the section's name starts, after its '['
    std::size_t name_end{}; ///< where that name ends, at its ']'
    std::string_view name;  ///< the section's name
};

/// Tells whether a section is SIDE and a number.
///
/// @param name the section's name
/// @return true for SIDE0, SIDE12 and the like, in any case
bool numbered_side(std::string_view name) {
    if (name.size() <= side_word.size() ||
        !oa::base::text::iequals(name.substr(0, side_word.size()), side_word))
        return false;
    return name.find_first_not_of("0123456789", side_word.size()) == std::string_view::npos;
}

/// Finds the sections at the top of a file. Comments and nested sections are passed over.
///
/// @param text the file
/// @return each section, in file order
std::vector<SideSection> top_sections(std::string_view text) {
    std::vector<SideSection> sections;
    int depth = 0;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::string_view rest = text.substr(at);
        if (rest.starts_with("//")) {
            at = text.find('\n', at);
            if (at == std::string_view::npos)
                break;
        } else if (rest.starts_with("/*")) {
            at = text.find("*/", at + 2);
            if (at == std::string_view::npos)
                break;
            ++at;
        } else if (text[at] == '{') {
            ++depth;
        } else if (text[at] == '}') {
            --depth;
        } else if (text[at] == '[' && depth == 0) {
            const std::size_t end = text.find(']', at);
            if (end == std::string_view::npos)
                break;
            sections.push_back({at + 1, end, text.substr(at + 1, end - at - 1)});
            at = end;
        }
        ++at;
    }
    return sections;
}

/// Views a file's bytes as text.
std::string_view text_of(std::span<const uint8_t> bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

/// Reads a side file.
///
/// @param text the file
/// @param what the file's name, for a refusal
/// @param[out] document receives it
/// @throws Failure when it does not parse
void parse_sides(std::string_view text, const std::string& what, tdf::OwnedDocument& document) {
    if (!document.parse(text))
        throw Failure(what + " is not a side file");
}

/// The section of one side of a list.
///
/// @param document the list
/// @param number the side's number
/// @return the section, or null when the list has no such side
const tdf::Block* side_at(const tdf::OwnedDocument& document, std::size_t number) {
    const std::string section = std::string(side_word) + std::to_string(number);
    return tdf::find_child(document.root(), section.c_str());
}

/// A key of a side's section, or empty text when it is absent.
std::string side_value(const tdf::Block* side, const char* key) {
    const char* value = tdf::find_value(side, key);
    return value == nullptr ? std::string() : std::string(value);
}

/// The names of the sides a list gives the game: SIDE0 on, until a number is missing.
///
/// @param document the list
/// @return the names, in side order
std::vector<std::string> side_names(const tdf::OwnedDocument& document) {
    std::vector<std::string> names;
    while (const tdf::Block* side = side_at(document, names.size()))
        names.push_back(side_value(side, "name"));
    return names;
}

/// A file the mod's folder holds loose, or else the game's own.
///
/// @param folder the mod's folder
/// @param game the game's files; opened when it is first needed
/// @param game_dir the game folder
/// @param path the file
/// @return its text
/// @throws Failure when neither holds it
std::string own_or_games(
    const fs::path& folder,
    std::optional<oa::AssetStore>& game,
    const fs::path& game_dir,
    std::string_view path
) {
    const oa::AssetStore own(folder);
    auto file = own.read_if_present(path, oa::LoosePolicy::prefer_loose);
    if (!file) {
        if (!game) {
            game.emplace(game_dir);
            game->discover(oa::kingdoms_discovery_plan());
        }
        file = game->read_if_present(path);
    }
    if (!file)
        throw Failure("neither the mod nor the game holds " + std::string(path));
    return std::string(text_of(file->bytes));
}

/// Writes a loose file of the mod.
void write_own(const fs::path& folder, std::string_view path, std::string_view text) {
    const fs::path file = folder / fs::path(path);
    std::error_code failure;
    fs::create_directories(file.parent_path(), failure);
    write_file(file, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

/// Adds every side of one file to the end of a list.
///
/// @param[in,out] list the list's text
/// @param file the file whose sides are added
/// @param[in,out] output receives a line for each side
/// @throws Failure when the file holds no side, a side the list has, or more than fit
void add_sides(std::string& list, const std::string& file, Output& output) {
    const auto bytes = read_file(oa::platform::path_from_utf8(file));
    const std::string_view text = text_of(bytes);
    tdf::OwnedDocument document;
    parse_sides(text, file, document);
    tdf::OwnedDocument before;
    parse_sides(list, std::string(side_list), before);
    std::vector<std::string> names = side_names(before);
    std::string added;
    std::size_t copied = 0;
    bool any = false;
    for (const SideSection& section : top_sections(text)) {
        if (!numbered_side(section.name))
            continue;
        any = true;
        const tdf::Block* side =
            tdf::find_child(document.root(), std::string(section.name).c_str());
        const std::string name = side_value(side, "name");
        for (const std::string& known : names) {
            if (oa::base::text::iequals(known, name))
                throw Failure(file + ": the side list already holds " + name);
        }
        if (names.size() == most_sides) {
            throw Failure(
                file + ": the side list is full; the game reads " + std::to_string(most_sides)
            );
        }
        added.append(text.substr(copied, section.name_at - copied));
        added += std::string(side_word) + std::to_string(names.size());
        copied = section.name_end;
        output.out << "side " << names.size() << ": " << name << '\n';
        names.push_back(name);
    }
    if (!any)
        throw Failure(file + " holds no side");
    added.append(text.substr(copied));
    list += "\r\n" + added + "\r\n";
}

/// Checks that every side added starts with a unit the mod or the game holds.
///
/// @param folder the mod's folder
/// @param game_dir the game folder
/// @param list the side list's text
/// @param first the first side added
/// @throws Failure when a side's section or its commander's unit file is not there
void check_commanders(
    const fs::path& folder, const fs::path& game_dir, const std::string& list, std::size_t first
) {
    tdf::OwnedDocument document;
    parse_sides(list, std::string(side_list), document);
    oa::AssetStore store(std::vector<fs::path>{folder, game_dir});
    store.discover(oa::kingdoms_discovery_plan());
    const std::size_t count = side_names(document).size();
    for (std::size_t number = first; number < count; ++number) {
        const tdf::Block* side = side_at(document, number);
        const std::string commander = side_value(side, "commander");
        if (commander.empty() || !store.read_if_present("units/" + commander + ".fbi")) {
            throw Failure(
                "side " + side_value(side, "name") + " starts with '" + commander +
                "', and no file holds that unit"
            );
        }
    }
}

} // namespace

int run_kingdoms_mod(std::span<const std::string> arguments, Output& output) {
    std::string problem;
    const auto parsed = parse_arguments(arguments, options, problem);
    const std::string* game = parsed ? parsed->value("game-dir") : nullptr;
    if (parsed && parsed->positional.size() != 1)
        problem = "names one mod folder";
    else if (parsed && game == nullptr)
        problem = "needs --game-dir";
    if (!problem.empty()) {
        output.err << "oa-tool kingdoms-mod: " << problem << "\nrun 'oa-tool help kingdoms-mod'\n";
        return exit_usage;
    }
    const fs::path folder = oa::platform::path_from_utf8(parsed->positional.front());
    const fs::path game_dir = oa::platform::path_from_utf8(*game);
    std::error_code failure;
    if (!fs::is_directory(folder, failure))
        throw Failure(parsed->positional.front() + " is not a folder");
    if (!oa::inspect_kingdoms_install(game_dir).present)
        throw Failure(*game + " does not hold Kingdoms");

    write_own(folder, key_file, {});
    output.out << "signature check: off\n";

    std::optional<oa::AssetStore> store;
    if (const auto sides = parsed->values.find("side"); sides != parsed->values.end()) {
        std::string list = own_or_games(folder, store, game_dir, side_list);
        tdf::OwnedDocument before;
        parse_sides(list, std::string(side_list), before);
        const std::size_t first = side_names(before).size();
        for (const std::string& file : sides->second)
            add_sides(list, file, output);
        check_commanders(folder, game_dir, list, first);
        write_own(folder, side_list, list);
    }
    if (const auto profiles = parsed->values.find("ai"); profiles != parsed->values.end()) {
        std::string profile = own_or_games(folder, store, game_dir, default_ai);
        for (const std::string& file : profiles->second) {
            const auto bytes = read_file(oa::platform::path_from_utf8(file));
            profile.append("\r\n").append(text_of(bytes)).append("\r\n");
        }
        write_own(folder, default_ai, profile);
        output.out << "computer players: " << profiles->second.size() << " added\n";
    }
    return exit_done;
}

} // namespace oa::tool
