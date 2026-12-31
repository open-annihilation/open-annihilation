// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' own key table in the key editor: what the editor is given of
// Keys.tdf, and the file a save writes, byte for byte.
//
// oa-kingdoms-app-key-table-test             a small table
// oa-kingdoms-app-key-table-test --installed the installed game's

#include "key_table.hpp"
#include "match_keys.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/key_codes.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace app = oa::kingdoms::app;
namespace console = oa::kingdoms::ui::console;
namespace editor = oa::ui::key_editor;
namespace fs = std::filesystem;
namespace keys = oa::ui::key_bindings;
namespace misc = oa::kingdoms::data::defs_misc;
namespace screens_options = oa::kingdoms::ui::screens_options;

keys::Chord chord_of(std::string_view text) {
    keys::ChordError error;
    return keys::parse_chord(text, error).value();
}

std::string bytes_of(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void put(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

/// The command a key has, or empty.
std::string command_on(const std::vector<editor::TableKey>& table, std::string_view chord) {
    const auto key = std::ranges::find(table, chord_of(chord), &editor::TableKey::chord);
    return key == table.end() ? std::string{} : key->command;
}

/// The name of a command only the table has, or empty when it is not listed.
std::string name_of(const editor::GameTable& table, std::string_view id) {
    const auto found = std::ranges::find(table.commands, id, &keys::GameCommand::id);
    return found == table.commands.end() ? std::string{} : found->name;
}

/// A game folder and a player's, as the game's store has them.
struct Folders {
    fs::path root{oa::test::make_scratch_directory("kingdoms-key-table")};
    fs::path game{root / "game"};
    fs::path player{root / "player" / "keys" / "Keys.tdf"};

    Folders() { fs::create_directories(game); }

    ~Folders() {
        std::error_code error;
        fs::remove_all(root, error);
    }

    Folders(const Folders&) = delete;
    Folders& operator=(const Folders&) = delete;

    [[nodiscard]] oa::AssetStore store() const {
        return oa::AssetStore(std::vector<fs::path>{player.parent_path(), game});
    }
};

constexpr std::string_view installed_text = "// The keys\r\n"
                                            "[CUSTOMKEYS]\r\n"
                                            "\t{\r\n"
                                            "\tLOWER_M=UnitCommand Move; // go\r\n"
                                            "\tCTRL_S=NextTrack;\r\n"
                                            "\tF4=StopTrack, ClearChat;\r\n"
                                            "\tLOWER_J=;\r\n"
                                            "\tALT_5=nexttrack;\r\n"
                                            "\t}\r\n";

/// Commands the registry knows are its actions. The others are listed once
/// each, with the captions of the language, and keep their text on each key.
void reads_the_table() {
    const Folders folders;
    put(folders.game / "gamedata" / "keys.tdf", installed_text);
    put(folders.game / "translate" / "keys.tdf",
        "[NextTrack]{german=Spiel speichern;}[StopTrack]{german=\xdc"
        "bersicht;}");
    const auto table = app::read_key_table(folders.store(), folders.player, "German");
    OA_CHECK(table.commands.size() == 2);
    OA_CHECK(name_of(table, "NextTrack") == "Spiel speichern");
    // The installed fonts' code page is told as UTF-8.
    OA_CHECK(
        name_of(table, "StopTrack, ClearChat") == "\xc3\x9c"
                                                  "bersicht, ClearChat"
    );
    OA_CHECK(table.installed == table.now && table.now.size() == 4);
    OA_CHECK(command_on(table.now, "M") == "UnitCommand Move");
    const auto move = std::ranges::find(table.now, chord_of("M"), &editor::TableKey::chord);
    OA_CHECK(move != table.now.end() && move->action == "order.move");
    const auto other = std::ranges::find(table.now, chord_of("Alt+5"), &editor::TableKey::chord);
    OA_CHECK(other != table.now.end() && other->action == "NextTrack");
    OA_CHECK(command_on(table.now, "Alt+5") == "nexttrack");
    OA_CHECK(
        name_of(app::read_key_table(folders.store(), folders.player, "english"), "NextTrack") ==
        "NextTrack"
    );

    // The player's file is the whole table, and Reset goes on being the game's.
    put(folders.player, "[CUSTOMKEYS]{LOWER_J=Logo;}");
    const auto own = app::read_key_table(folders.store(), folders.player, "english");
    OA_CHECK(own.now.size() == 1 && command_on(own.now, "J") == "Logo");
    OA_CHECK(own.installed == table.installed && own.commands.size() == 3);
    // A mod's or the original's loose file is the game's.
    put(folders.game / "Keys.tdf", "[CUSTOMKEYS]{LOWER_K=PrevTrack;}");
    const auto loose = app::read_key_table(folders.store(), folders.player, "english");
    OA_CHECK(loose.now == own.now);
    OA_CHECK(loose.installed.size() == 1 && command_on(loose.installed, "K") == "PrevTrack");
    // A file that is no key file leaves the battle the installed keys.
    put(folders.player, "this is not a key file\n");
    const auto broken = app::read_key_table(folders.store(), folders.player, "english");
    OA_CHECK(command_on(broken.now, "Ctrl+S") == "NextTrack");
}

/// The press of a chord as the battle is given it. A letter's key carries the
/// small letter.
keys::InputEvent press_of(const keys::Chord& chord) {
    keys::InputEvent press;
    press.kind = keys::InputKind::key;
    press.down = true;
    press.modifiers = chord.modifiers;
    press.scancode = chord.scancode;
    if (chord.kind == keys::TriggerKind::named) {
        const auto named = std::ranges::find(
            keys::named_keys(), static_cast<keys::NamedKey>(chord.named), &keys::NamedKeySpec::id
        );
        OA_CHECK(named != keys::named_keys().end());
        press.key_code = named->key_code;
    } else {
        const bool letter = chord.character >= 'A' && chord.character <= 'Z';
        press.key_code = letter ? chord.character - U'A' + U'a' : chord.character;
    }
    return press;
}

/// Every key of the table is another chord, and the battle numbers a press of
/// it as the table does.
void every_key_has_its_chord() {
    misc::KeyCommands schema;
    OA_CHECK(misc::read_key_commands({}, &schema));
    std::vector<keys::Chord> seen;
    for (const auto& key : schema.bindings) {
        const auto chord = app::table_chord(key.code);
        if (!chord)
            continue;
        OA_CHECK(std::ranges::find(seen, *chord) == seen.end());
        seen.push_back(*chord);
        const auto held = [&](keys::Modifier modifier) {
            return (chord->modifiers & modifier) != 0;
        };
        OA_CHECK(
            screens_options::battle_binding_code(
                app::table_key(press_of(*chord), keys::KeyboardMap::us()),
                held(keys::Modifier::shift),
                held(keys::Modifier::ctrl),
                held(keys::Modifier::alt)
            ) == key.code
        );
    }
    OA_CHECK(seen.size() > 300);
}

/// A change replaces its key's value and no other byte.
void writes_the_changes() {
    const Folders folders;
    put(folders.game / "gamedata" / "keys.tdf", installed_text);
    const std::vector<editor::TableKey> changes{
        {chord_of("J"), "NextTrack", "NextTrack"},
        {chord_of("Ctrl+S"), {}, {}},
        // Neither has a key to lose, so neither is added to the file.
        {chord_of("K"), {}, {}},
        {chord_of("Shift+F6"), {}, {}},
        {chord_of("Alt+1"), "NextTrack", "NextTrack"},
        {chord_of("Ctrl+K"), "NextTrack", "NextTrack"},
    };
    std::string expected =
        "// The keys\r\n"
        "[CUSTOMKEYS]\r\n"
        "\t{\r\n"
        "\tLOWER_M=UnitCommand Move; // go\r\n"
        "\tCTRL_S= ;\r\n"
        "\tF4=StopTrack, ClearChat;\r\n"
        "\tLOWER_J= NextTrack;\r\n"
        "\tALT_5=nexttrack;\r\n"
        "\t\n\tUPPER_J = NextTrack;\n\tCTRL_K = NextTrack;\n\tCTRLSHIFT_K = NextTrack;"
        "\n\tALT_1 = NextTrack;}\r\n";
    OA_CHECK(!app::write_key_table(folders.store(), folders.player, changes));
    OA_CHECK(bytes_of(folders.player) == expected);
    // The order the changes come in makes no other file.
    const fs::path other = folders.root / "other" / "Keys.tdf";
    OA_CHECK(!app::write_key_table(
        folders.store(), other, std::vector<editor::TableKey>(changes.rbegin(), changes.rend())
    ));
    OA_CHECK(bytes_of(other) == expected);
    // The next change starts from the player's file, not from the game's.
    OA_CHECK(!app::write_key_table(
        folders.store(), folders.player, std::vector<editor::TableKey>{{chord_of("J"), {}, {}}}
    ));
    for (const std::string key : {"LOWER_J= ", "UPPER_J = "}) {
        const std::string given = key + "NextTrack;";
        expected.replace(expected.find(given), given.size(), key + ";");
    }
    OA_CHECK(bytes_of(folders.player) == expected);
}

/// A file the game cannot read is left alone, and a chord the table has no
/// row for writes nothing.
void refuses_what_it_cannot_write() {
    const Folders folders;
    const std::vector<editor::TableKey> change{{chord_of("J"), "NextTrack", "NextTrack"}};
    OA_CHECK(
        app::write_key_table(folders.store(), folders.player, change) ==
        "Could not save the key file."
    );
    put(folders.game / "gamedata" / "keys.tdf", installed_text);
    for (const std::string_view unusable : {"no key file\n", "[OTHER]{LOWER_J=;}"}) {
        put(folders.player, unusable);
        OA_CHECK(app::key_table_problem(folders.player) == "Could not read the key file.");
        OA_CHECK(
            app::write_key_table(folders.store(), folders.player, change) ==
            "Could not read the key file."
        );
        OA_CHECK(bytes_of(folders.player) == unusable);
    }
    put(folders.player, installed_text);
    OA_CHECK(!app::key_table_problem(folders.player));
    fs::remove(folders.player);
    OA_CHECK(!app::key_table_problem(folders.player));
    const std::vector<editor::TableKey> meta{{chord_of("Meta+J"), "NextTrack", "NextTrack"}};
    OA_CHECK(app::write_key_table(folders.store(), folders.player, meta).has_value());
    OA_CHECK(app::write_key_table(folders.store(), {}, change).has_value());
    OA_CHECK(!fs::exists(folders.player));
}

/// A Keys.tdf can be taken into a layout: one entry for each action, with all its
/// keys, and one without an action for a command only the table has.
void imports_a_table() {
    const auto read = app::import_key_table(
        "[CUSTOMKEYS]{LOWER_J=UnitCommand Move;"
        "UPPER_J=UnitCommand Move;CTRL_J=UnitCommand Move;"
        "LOWER_H=NextTrack;LOWER_U=;}"
    );
    OA_CHECK(read && read->keys.size() == 2);
    for (const auto& key : read->keys) {
        if (key.action.empty())
            OA_CHECK(key.source_line == "H = NextTrack");
        else
            OA_CHECK(key.action == "order.move" && key.chords.size() == 2);
    }
    OA_CHECK(!app::import_key_table("[Settings]\nKeyCode=88\n"));
}

/// The installed game's table: the editor has every key a battle has, and a
/// save that changes one key changes one line of the file.
void installed_table() {
    const auto game = oa::test::require_kingdoms_game_directory("the installed key table");
    const Folders folders;
    oa::AssetStore store(std::vector<fs::path>{folders.player.parent_path(), game});
    (void)store.discover(oa::kingdoms_discovery_plan());
    const auto battle = std::make_unique<console::UnitKeys>();
    console::tdf_load_keys(*battle, store);
    const auto table = app::read_key_table(store, folders.player, "english");
    // One key for the two rows of a letter.
    const auto rows = app::table_rows(*battle);
    const auto capitals = std::ranges::count_if(rows, &app::TableRow::capital);
    OA_CHECK(capitals > 20);
    OA_CHECK(
        table.now.size() + static_cast<std::size_t>(capitals) == battle->count &&
        table.installed == table.now
    );
    OA_CHECK(
        !name_of(table, "CopyUnitToClipboard").empty() && name_of(table, "UnitCommand Move").empty()
    );
    for (const auto& command : table.commands)
        OA_CHECK(!command.name.empty());
    const auto german = app::read_key_table(store, folders.player, "German");
    OA_CHECK(german.commands.size() == table.commands.size());

    const std::vector<editor::TableKey> change{
        {chord_of("B"), "CopyUnitToClipboard", "CopyUnitToClipboard"}
    };
    OA_CHECK(!app::write_key_table(store, folders.player, change));
    store.mark_loose_shadows();
    const auto now = app::read_key_table(store, folders.player, "english");
    OA_CHECK(command_on(now.now, "B") == "CopyUnitToClipboard" && now.installed == table.installed);
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string_view(argv[1]) == "--installed") {
        installed_table();
    } else {
        imports_a_table();
        reads_the_table();
        every_key_has_its_chord();
        writes_the_changes();
        refuses_what_it_cannot_write();
    }
    return oa::test::check_exit_status();
}
