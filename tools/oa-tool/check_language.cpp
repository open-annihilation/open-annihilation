// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "check_language.hpp"

#include "oa/base/text/encoding.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <set>
#include <system_error>

namespace oa::tool {
namespace {

namespace fs = std::filesystem;
namespace json = oa::formats::json;
namespace languages = oa::data::languages;
namespace tdf = oa::formats::tdf;

/// Total Annihilation's table of texts.
constexpr std::string_view totala_texts = "gamedata/translate.tdf";
/// The folder of Kingdoms' tables of texts.
constexpr std::string_view kingdoms_texts = "translate";

/// A text of the game data in UTF-8, as a pack's tables are.
std::string utf8_of(std::string_view text) {
    std::string converted;
    for (const char byte : text) {
        oa::base::text::append_utf8(
            converted, oa::base::text::code_page_character(static_cast<unsigned char>(byte))
        );
    }
    return converted;
}

/// Mounts every archive of a game folder. The order does not matter: only
/// which texts there are is asked.
///
/// @param store the store over the folder
/// @param game_dir the folder
void mount_archives(oa::AssetStore& store, const fs::path& game_dir) {
    static constexpr std::string_view kinds[] = {".hpi", ".ufo", ".ccx", ".gp3"};
    std::vector<fs::path> archives;
    std::error_code failure;
    for (fs::directory_iterator entry(game_dir, failure), end; !failure && entry != end;
         entry.increment(failure)) {
        std::string kind = oa::platform::path_to_utf8(entry->path().extension());
        std::ranges::transform(kind, kind.begin(), [](char letter) {
            return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
        });
        if (std::ranges::find(kinds, kind) != std::end(kinds))
            archives.push_back(entry->path());
    }
    std::ranges::sort(archives);
    for (const fs::path& archive : archives)
        store.mount(archive);
}

/// Reads one table of the game data.
///
/// @param store the game
/// @param path the table
/// @param[out] document receives it
/// @return false when it is not there or does not parse
bool read_table(const oa::AssetStore& store, std::string_view path, tdf::OwnedDocument& document) {
    const auto file = store.read_if_present(path, oa::LoosePolicy::prefer_loose);
    return file &&
           document.parse({reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()});
}

/// Adds the names of a table's sections.
void add_sections(
    const oa::AssetStore& store, std::string_view path, std::set<std::string>& names
) {
    tdf::OwnedDocument document;
    if (!read_table(store, path, document))
        return;
    for (uint32_t index = 0; index < tdf::child_count(document.root()); ++index)
        names.insert(utf8_of(tdf::child_at(document.root(), index)->name));
}

/// Writes one kind of text: how many there are, how many the pack gives, and the others.
template <class Covers>
void write_kind(
    json::JsonWriter& writer,
    std::string_view kind,
    const std::set<std::string>& names,
    const Covers& covers
) {
    std::vector<const std::string*> missing;
    for (const std::string& name : names) {
        if (!covers(name))
            missing.push_back(&name);
    }
    writer.key(kind);
    writer.begin_object();
    writer.key("count");
    writer.integer(static_cast<int64_t>(names.size()));
    writer.key("covered");
    writer.integer(static_cast<int64_t>(names.size() - missing.size()));
    writer.key("missing");
    writer.begin_array();
    for (const std::string* name : missing)
        writer.string(*name);
    writer.end_array();
    writer.end_object();
}

/// Writes how much of Total Annihilation's texts a pack gives.
void write_totala(
    const languages::LanguagePack& pack, const oa::AssetStore& store, json::JsonWriter& writer
) {
    std::set<std::string> texts;
    add_sections(store, totala_texts, texts);
    write_kind(writer, "texts", texts, [&](const std::string& text) {
        return pack.translation(text) != nullptr;
    });
    std::set<std::string> units;
    for (const std::string& path : store.list_effective("units", ".fbi")) {
        tdf::OwnedDocument document;
        if (!read_table(store, path, document) || tdf::child_count(document.root()) == 0)
            continue;
        if (const char* name = tdf::find_value(tdf::child_at(document.root(), 0), "UnitName"))
            units.insert(utf8_of(name));
    }
    write_kind(writer, "units", units, [&](const std::string& unit) {
        return pack.units().contains(unit);
    });
}

/// Writes how much of Kingdoms' texts a pack gives.
void write_kingdoms(
    const languages::LanguagePack& pack,
    const ReadPackFile& read_file,
    const oa::AssetStore& store,
    const std::vector<std::string>& tables,
    json::JsonWriter& writer
) {
    std::set<std::string> texts;
    for (const std::string& table : tables)
        add_sections(store, table, texts);
    write_kind(writer, "texts", texts, [&](const std::string& id) {
        return pack.kingdoms_texts().contains(id);
    });
    std::set<std::string> briefings;
    for (const std::string& path : store.list_effective("missions", ".txt"))
        briefings.insert(utf8_of(path));
    write_kind(writer, "briefings", briefings, [&](const std::string& path) {
        const auto text = read_file("files/" + path);
        return text && !text->empty();
    });
}

} // namespace

void write_language_coverage(
    const languages::PackManifest& manifest,
    const ReadPackFile& read_file,
    const fs::path& game_dir,
    json::JsonWriter& writer,
    std::vector<std::string>& problems
) {
    languages::LanguagePack pack(manifest);
    for (const languages::PackTable table : languages::pack_tables) {
        const std::string file(languages::pack_table_file(table));
        const auto bytes = read_file(file);
        std::string error;
        if (bytes && !pack.add(table, *bytes, &error))
            problems.push_back(file + " does not read: " + error);
    }
    try {
        oa::AssetStore store(game_dir);
        mount_archives(store, game_dir);
        const std::vector<std::string> tables =
            store.list_effective_recursive(kingdoms_texts, ".tdf");
        const bool totala =
            store.read_if_present(totala_texts, oa::LoosePolicy::prefer_loose).has_value();
        if (tables.empty() && !totala) {
            problems.emplace_back("the game folder holds no texts of either game");
            return;
        }
        writer.key("coverage");
        writer.begin_object();
        writer.key("game");
        writer.string(tables.empty() ? "totala" : "kingdoms");
        if (tables.empty())
            write_totala(pack, store, writer);
        else
            write_kingdoms(pack, read_file, store, tables, writer);
        writer.end_object();
    } catch (const std::exception& error) {
        problems.push_back(std::string("the game folder does not read: ") + error.what());
    }
}

} // namespace oa::tool
