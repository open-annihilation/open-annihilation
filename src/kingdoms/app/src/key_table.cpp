// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "key_table.hpp"

#include "match_keys.hpp"
#include "menu_controls.hpp"

#include "oa/base/text/encoding.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {
namespace fs = std::filesystem;
namespace misc = data::defs_misc;
namespace languages = data::languages;
namespace editor = oa::ui::key_editor;
namespace keys = oa::ui::key_bindings;
using oa::data::languages::interface_text;

constexpr const char* loose_name = "Keys.tdf";
constexpr const char* installed_name = "gamedata/keys.tdf";

/// The game's captions in one language.
class Captions {
  public:

    /// @param store the game's files
    /// @param language the game's word for the language
    Captions(const AssetStore& store, const char* language)
        : loaded_(languages::load_translation_table(&table_, store, language)) {}

    ~Captions() { languages::translation_table_free(&table_); }

    Captions(const Captions&) = delete;
    Captions& operator=(const Captions&) = delete;

    /// Returns a word of a command as the game shows it.
    ///
    /// @param word the word
    /// @return its caption in UTF-8, or the word itself when it has none
    [[nodiscard]] std::string caption(const std::string& word) const {
        if (!loaded_)
            return word;
        const std::string_view shown = languages::translate(&table_, word.c_str());
        if (ui::language::modern_fonts_shown())
            return std::string(shown);
        std::string text;
        for (const char byte : shown)
            base::text::append_utf8(
                text, base::text::code_page_character(static_cast<uint8_t>(byte))
            );
        return text;
    }

  private:

    languages::TranslationTable table_{};
    bool loaded_{};
};

/// Names a key's commands as the game's own key list does: word by word.
///
/// @param captions the game's captions
/// @param commands the commands, as the table writes them
/// @return the name
std::string command_name(const Captions& captions, std::string_view commands) {
    constexpr std::string_view gaps = " \t\r\n,";
    std::string name;
    for (;;) {
        const auto start = commands.find_first_not_of(gaps);
        if (start == std::string_view::npos)
            return name;
        if (!name.empty())
            name += commands.substr(0, start).find(',') != std::string_view::npos ? ", " : " ";
        commands.remove_prefix(start);
        const auto word = commands.substr(0, commands.find_first_of(gaps));
        name += captions.caption(std::string(word));
        commands.remove_prefix(word.size());
    }
}

/// Returns a file's text, or an empty one when the store has none.
std::string text_of(const std::optional<AssetData>& file) {
    if (!file)
        return {};
    return {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()};
}

/// Returns the player's file, an empty text when there is none, or nothing
/// when it cannot be read.
std::optional<std::string> player_text(const fs::path& player) {
    std::error_code error;
    if (!fs::is_regular_file(player, error))
        return std::string{};
    std::ifstream input(player, std::ios::binary);
    if (!input)
        return std::nullopt;
    return std::string{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

/// Tells whether a text is a key file, and reads it.
bool read_section(std::string_view text, misc::KeyCommands& commands) {
    return !text.empty() && misc::read_key_commands(text, &commands) && commands.section_present;
}

/// Reads the table as the game has it without the player's file: a mod's or
/// the installation's.
misc::KeyCommands installed_commands(const AssetStore& store, const fs::path& player) {
    std::vector<fs::path> folders;
    for (const auto& folder : store.loose_roots()) {
        std::error_code error;
        if (!fs::equivalent(folder, player.parent_path(), error))
            folders.push_back(folder);
    }
    misc::KeyCommands commands;
    if (!folders.empty()) {
        const AssetStore others(std::move(folders));
        if (read_section(
                text_of(others.read_if_present(loose_name, LoosePolicy::prefer_loose)), commands
            ))
            return commands;
    }
    commands = {};
    (void)read_section(text_of(store.read_if_present(installed_name)), commands);
    return commands;
}

/// Returns the action a command is in the table, and lists the command when it
/// is one only the table has. A command written in other capitals is the same.
///
/// @param table the table
/// @param text the command
/// @param action the action it is, or the command itself
/// @param captions the game's captions
/// @return the action's id
std::string listed_action(
    editor::GameTable& table,
    const std::string& text,
    const std::string& action,
    const Captions& captions
) {
    if (action != text)
        return action;
    for (const auto& known : table.commands)
        if (same_name(known.id, text))
            return known.id;
    table.commands.push_back({text, command_name(captions, text)});
    return text;
}

} // namespace

editor::GameTable
read_key_table(const AssetStore& store, const fs::path& player, const char* language) {
    const Captions captions(store, language);
    editor::GameTable table;
    auto installed = installed_commands(store, player);
    if (installed.bindings.empty())
        (void)misc::read_key_commands({}, &installed);
    std::ranges::sort(installed.bindings, {}, &misc::KeyBinding::code);
    for (const auto& key : installed.bindings) {
        const auto chord = table_chord(key.code);
        if (!chord)
            continue;
        table.keys.push_back(*chord);
        if (key.command_set)
            table.installed.push_back(
                {*chord,
                 listed_action(table, key.command, command_action(key.command), captions),
                 key.command}
            );
    }
    const auto battle = std::make_unique<ui::console::UnitKeys>();
    ui::console::tdf_load_keys(*battle, store);
    for (const auto& row : table_rows(*battle))
        table.now.push_back(
            {row.chord, listed_action(table, row.text, row.action, captions), row.text}
        );
    return table;
}

std::optional<std::string> key_table_problem(const fs::path& player) {
    const auto own = player_text(player);
    misc::KeyCommands commands;
    if (own && (own->empty() || read_section(*own, commands)))
        return std::nullopt;
    return std::string(interface_text("Could not read the key file."));
}

std::optional<std::string> write_key_table(
    const AssetStore& store, const fs::path& player, std::span<const editor::TableKey> changed
) {
    if (auto problem = key_table_problem(player))
        return problem;
    const std::string not_written(interface_text("Could not save the key file."));
    std::string text = player_text(player).value_or(std::string{});
    if (text.empty())
        text = misc::installed_key_text(store);
    misc::KeyCommands commands;
    if (player.empty() || !read_section(text, commands))
        return not_written;
    // In the order of the game's keys, so that the ones a file does not have
    // yet are always added alike.
    std::size_t known = 0;
    for (const auto& key : commands.bindings) {
        const auto change =
            std::ranges::find(changed, table_chord(key.code), [](const editor::TableKey& one) {
                return std::optional(one.chord);
            });
        if (change == changed.end())
            continue;
        ++known;
        if (change->command.empty() && !key.command_set)
            continue;
        if (!misc::write_key_command(text, key.name, change->command))
            return not_written;
    }
    if (known != changed.size())
        return not_written;
    const std::span bytes(reinterpret_cast<const uint8_t*>(text.data()), text.size());
    if (!oa::platform::replace_file(player, bytes, nullptr))
        return not_written;
    return std::nullopt;
}

} // namespace oa::kingdoms::app
