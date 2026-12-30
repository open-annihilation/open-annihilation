// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A game's own key table in the editor: its commands are listed as actions,
// their keys go to the table and not to the layout, a key the table cannot
// hold is refused, clashes are settled as any other, and Reset, Restore
// Defaults and Undo put the table's keys back.
//
// oa-ui-key-editor-table-test

#include "oa/test/check.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "oa/ui/key_editor/screen.hpp"
#include "screen_fixture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

namespace editor = oa::ui::key_editor;
namespace keys = oa::ui::key_bindings;
namespace kit = oa::ui::kit;
using key_editor_fixture::binding_of;
using key_editor_fixture::fonts;
using key_editor_fixture::frame_for;
using key_editor_fixture::parsed_chord;

/// A key of the table.
///
/// @param chord the key
/// @param command the command, which is the action too unless one is named
/// @param action the action of the registry the command is
/// @return the key
editor::TableKey
row(std::string_view chord, std::string command, std::optional<std::string> action = {}) {
    return {parsed_chord(chord), action ? std::move(*action) : command, command};
}

/// The keys every test's table has: two commands of its own, on three keys,
/// and one the registry knows. Briefing has no key.
///
/// @return the table
editor::GameTable small_table() {
    editor::GameTable table;
    table.title = "The table";
    table.commands = {{"SaveGame", "Save the game"}, {"fsr", "Frame rate"}, {"Briefing", "Brief"}};
    for (const std::string_view key : {"Ctrl+S", "(", "9", "F5", "W", "Z", "M", "Ctrl+M"})
        table.keys.push_back(parsed_chord(key));
    table.installed = {
        row("Ctrl+S", "SaveGame"),
        row("(", "SaveGame"),
        row("F5", "fsr"),
        row("M", "Go", "order.move"),
    };
    table.now = table.installed;
    return table;
}

/// The inputs of an editor on such a table and no layout.
///
/// @param table the table
/// @return the inputs
editor::EditorInputs inputs_of(editor::GameTable table) {
    editor::EditorInputs inputs;
    inputs.table = std::move(table);
    return inputs;
}

/// The chords an action has, one after another.
///
/// @param model the editor
/// @param id the action
/// @return the chords' texts
std::string chords_of(const editor::Editor& model, std::string_view id) {
    std::string line;
    for (const editor::ChordDetail& one : model.details(id).chords)
        line += keys::chord_text(one.chord) + " ";
    return line;
}

/// What a save writes into the table, one change after another.
///
/// @param model the editor
/// @return the changes
std::string saved(const editor::Editor& model) {
    std::string line;
    for (const editor::TableKey& key : model.result().table)
        line += keys::chord_text(key.chord) + "=" + key.command + ";";
    return line;
}

/// A finished capture of one key.
///
/// @param model the editor
/// @param id the action
/// @param chord the key
/// @param replacing the chord it stands in for; none adds one
/// @return the capture
editor::Capture captured(
    const editor::Editor& model,
    std::string id,
    std::string_view chord,
    std::optional<std::size_t> replacing = {}
) {
    editor::Capture capture;
    capture.action = std::move(id);
    capture.replacing = replacing;
    capture.chord = parsed_chord(chord);
    const editor::CaptureStatus status = editor::capture_status(model, capture);
    capture.state = status.refused ? editor::CaptureState::refused
                    : status.clash ? editor::CaptureState::clash
                                   : editor::CaptureState::complete;
    return capture;
}

/// The table's commands are one category, with their names and keys, and a
/// search finds them. A game without such a table has no such category.
void lists_the_commands() {
    const editor::Editor model(inputs_of(small_table()));
    const std::vector<editor::Row> rows =
        model.rows(editor::table_category, editor::Filter::all, "");
    OA_CHECK(rows.size() == 3);
    OA_CHECK(rows.size() == 3 && rows[0].name == "Save the game" && !rows[0].read_only);
    OA_CHECK(chords_of(model, "SaveGame") == "Ctrl+S ( ");
    OA_CHECK(chords_of(model, "Briefing").empty());
    OA_CHECK(model.rows("all", editor::Filter::all, "fsr").size() == 1);
    const editor::Details save = model.details("SaveGame");
    OA_CHECK(save.from == "The table" && save.where == "The table · while playing");
    OA_CHECK(save.technical == "SaveGame" && save.base == "Ctrl+S, (, from The table");
    OA_CHECK(model.details("order.stop").from == "OA default");
    OA_CHECK(chords_of(model, "order.move") == "M ");
    std::size_t titled = 0;
    for (const editor::CategoryEntry& entry : model.categories())
        titled +=
            entry.id == editor::table_category && entry.title == "The table" && entry.count == 3;
    OA_CHECK(titled == 1);

    const editor::Editor other{editor::EditorInputs{}};
    for (const editor::CategoryEntry& entry : other.categories())
        OA_CHECK(entry.id != editor::table_category);
    OA_CHECK(!other.of_table("SaveGame") && !other.table_key(parsed_chord("W")));
}

/// A key given to a command, or taken off it, is a change of the table alone.
void changes_go_to_the_table() {
    editor::Editor model(inputs_of(small_table()));
    OA_CHECK(model.unsaved() == 0 && saved(model).empty());
    const editor::Capture w = captured(model, "SaveGame", "W");
    OA_CHECK(w.state == editor::CaptureState::complete);
    OA_CHECK(editor::apply_capture(model, w, editor::ClashChoice::replace).applied);
    OA_CHECK(chords_of(model, "SaveGame") == "Ctrl+S ( W ");
    OA_CHECK(saved(model) == "W=SaveGame;");
    OA_CHECK(model.result().manifest.bindings.empty() && model.unsaved() == 1);
    OA_CHECK(model.remove_chord("SaveGame", 0));
    OA_CHECK(saved(model) == "W=SaveGame;Ctrl+S=;");
    OA_CHECK(model.rows("all", editor::Filter::changed, "").size() == 1);
    OA_CHECK(model.undo() && saved(model) == "W=SaveGame;");
    OA_CHECK(model.undo() && saved(model).empty() && !model.can_undo());
    // The registry's action goes on being the layout's.
    OA_CHECK(model.set_chords("order.move", {parsed_chord("Z")}));
    OA_CHECK(saved(model).empty() && model.result().manifest.bindings.size() == 1);
}

/// What the table has no row for is refused, and a symbol is the key Shift
/// types it on.
void refuses_what_the_table_cannot_hold() {
    editor::Editor model(inputs_of(small_table()));
    for (const std::string_view refused :
         {"W:hold", "W:double", "Mouse4", "WheelUp", "Alt+W", "Meta+W", "Shift+W", "@KeyW", "L"}) {
        const editor::Capture capture = captured(model, "SaveGame", refused);
        const editor::CaptureStatus status = editor::capture_status(model, capture);
        OA_CHECK(status.refused && !status.ok_enabled);
        OA_CHECK(status.line == "Choose another key");
        OA_CHECK(!editor::apply_capture(model, capture, editor::ClashChoice::replace).applied);
        OA_CHECK(!model.set_chords("SaveGame", {parsed_chord(refused)}));
    }
    OA_CHECK(model.unsaved() == 0);
    // The registry's actions take them as before.
    OA_CHECK(model.takes("order.stop", parsed_chord("Alt+W")));

    OA_CHECK(model.table_key(parsed_chord("Shift+9")) == parsed_chord("("));
    OA_CHECK(model.table_key(parsed_chord("Primary+M")) == parsed_chord("Ctrl+M"));
    const editor::Capture taken = captured(model, "fsr", "Shift+9");
    OA_CHECK(taken.state == editor::CaptureState::clash);
    OA_CHECK(editor::capture_status(model, taken).clash->b == "SaveGame");
    OA_CHECK(editor::apply_capture(model, taken, editor::ClashChoice::replace).applied);
    OA_CHECK(saved(model) == "(=fsr;");
}

/// The table's own keys and the layout's meet as two actions' keys do: the
/// capture asks, Replace moves the key, Swap exchanges two, and a pair the
/// draft holds is settled for either side.
void settles_clashes() {
    // The table's row takes the key from the registry's action in the table.
    editor::Editor model(inputs_of(small_table()));
    const editor::Capture move = captured(model, "SaveGame", "M");
    OA_CHECK(move.state == editor::CaptureState::clash);
    OA_CHECK(editor::apply_capture(model, move, editor::ClashChoice::replace).applied);
    OA_CHECK(saved(model) == "M=SaveGame;" && chords_of(model, "order.move").empty());
    OA_CHECK(model.result().manifest.bindings.empty() && model.draft_takes().empty());
    // Reset returns the key to the action that had it.
    OA_CHECK(model.reset_action("SaveGame"));
    OA_CHECK(saved(model).empty() && chords_of(model, "order.move") == "M ");

    // A default of the registry the table does not name.
    OA_CHECK(chords_of(model, "order.stop") == "S ");
    OA_CHECK(model.set_chords("order.stop", {parsed_chord("Z")}));
    const editor::Capture z = captured(model, "fsr", "Z");
    OA_CHECK(editor::apply_capture(model, z, editor::ClashChoice::replace).applied);
    OA_CHECK(chords_of(model, "order.stop").empty() && chords_of(model, "fsr") == "F5 Z ");
    OA_CHECK(model.result().manifest.bindings.size() == 1);
    OA_CHECK(model.undo() && chords_of(model, "order.stop") == "Z ");

    // Swapped with a layout's key, and with one of the table's.
    const editor::Capture swap = captured(model, "fsr", "Z", 0);
    OA_CHECK(editor::apply_capture(model, swap, editor::ClashChoice::swap).applied);
    OA_CHECK(chords_of(model, "order.stop") == "F5 " && chords_of(model, "fsr") == "Z ");
    const editor::Capture own = captured(model, "fsr", "Shift+9", 0);
    OA_CHECK(editor::apply_capture(model, own, editor::ClashChoice::swap).applied);
    OA_CHECK(chords_of(model, "fsr") == "( " && chords_of(model, "SaveGame") == "Ctrl+S Z ");

    // A layout's action that takes a key of the table writes both.
    editor::Editor other(inputs_of(small_table()));
    const editor::Capture stop = captured(other, "order.stop", "Primary+S");
    OA_CHECK(stop.state == editor::CaptureState::clash);
    OA_CHECK(editor::apply_capture(other, stop, editor::ClashChoice::replace).applied);
    OA_CHECK(saved(other) == "Ctrl+S=;" && chords_of(other, "SaveGame") == "( ");
    const editor::Capture symbol = captured(other, "order.stop", "Shift+9");
    OA_CHECK(symbol.state == editor::CaptureState::clash);

    // A layout saved before took the key: the pair is shown, does not hold
    // Save back, and goes to either side.
    for (const editor::Settle side : {editor::Settle::keep_here, editor::Settle::keep_there}) {
        editor::EditorInputs inputs = inputs_of(small_table());
        inputs.own.bindings.push_back(binding_of("order.stop", "Ctrl+S"));
        editor::Editor held(std::move(inputs));
        OA_CHECK(chords_of(held, "SaveGame") == "( " && held.can_save());
        const std::optional<keys::Clash> pair = held.draft_clash("SaveGame");
        OA_CHECK(pair && pair->b == "order.stop");
        if (!pair)
            continue;
        OA_CHECK(editor::settle(held, *pair, side));
        OA_CHECK(!held.draft_clash("SaveGame"));
        const bool kept = side == editor::Settle::keep_here;
        OA_CHECK(chords_of(held, "SaveGame") == (kept ? "Ctrl+S ( " : "( "));
        OA_CHECK(chords_of(held, "order.stop") == (kept ? "S " : "Ctrl+S "));
        OA_CHECK(saved(held) == (kept ? "" : "Ctrl+S=;"));
    }
}

/// Restore Defaults puts back a table the player changed before, with each
/// key's own command, and a key past the fourth outlives a change.
void restores_the_table() {
    editor::GameTable table = small_table();
    table.now = {row("F5", "SaveGame"), row("Z", "fsr"), row("M", "Go there", "order.move")};
    editor::Editor model(inputs_of(table));
    OA_CHECK(model.unsaved() == 0);
    OA_CHECK(model.rows("all", editor::Filter::changed, "").size() == 3);
    OA_CHECK(model.reset_action("fsr"));
    OA_CHECK(saved(model) == "F5=fsr;Z=;");
    model.restore_defaults();
    OA_CHECK(model.rows("all", editor::Filter::changed, "").empty());
    OA_CHECK(saved(model) == "Ctrl+S=SaveGame;(=SaveGame;F5=fsr;M=Go;Z=;");

    table = small_table();
    for (const std::string_view key : {"9", "W", "Z"})
        table.now.push_back(row(key, "SaveGame"));
    editor::Editor full(inputs_of(table));
    OA_CHECK(chords_of(full, "SaveGame") == "Ctrl+S ( 9 W ");
    OA_CHECK(full.remove_chord("SaveGame", 0));
    OA_CHECK(chords_of(full, "SaveGame") == "( 9 W Z " && saved(full) == "Ctrl+S=;");
}

/// A key of the table that the chosen layout gives another action stays in the
/// table when the command's other keys change, and goes when the player gives
/// the key to that action.
void keeps_a_key_the_layout_took() {
    editor::LayoutSummary layout;
    layout.id = "stops";
    layout.name = "Stops";
    layout.layout.bindings.push_back(binding_of("order.stop", "Ctrl+S"));
    editor::EditorInputs inputs = inputs_of(small_table());
    inputs.installed = {layout};
    inputs.has_chosen = true;
    inputs.chosen = layout;
    editor::Editor model(std::move(inputs));
    OA_CHECK(chords_of(model, "SaveGame") == "( " && chords_of(model, "order.stop") == "Ctrl+S ");
    const editor::Capture added = captured(model, "SaveGame", "F5");
    OA_CHECK(editor::apply_capture(model, added, editor::ClashChoice::replace).applied);
    OA_CHECK(saved(model) == "F5=SaveGame;");
    OA_CHECK(model.remove_chord("SaveGame", 0));
    OA_CHECK(saved(model) == "F5=SaveGame;(=;");

    // Settled for the layout's action, the key leaves the table too.
    editor::EditorInputs both = inputs_of(small_table());
    both.own.bindings.push_back(binding_of("order.stop", "Ctrl+S"));
    editor::Editor held(std::move(both));
    const editor::Capture other = captured(held, "order.move", "Ctrl+S");
    OA_CHECK(other.state == editor::CaptureState::clash);
    OA_CHECK(editor::apply_capture(held, other, editor::ClashChoice::replace).applied);
    OA_CHECK(saved(held) == "Ctrl+S=;" && !held.draft_clash("SaveGame"));
    OA_CHECK(chords_of(held, "order.move") == "M Ctrl+S ");
}

/// The list, the card and the capture show a command of the table at every
/// size.
void draws_the_table() {
    const editor::Editor model(inputs_of(small_table()));
    for (const kit::Frame& frame :
         {frame_for(1280, 720, 100), frame_for(1920, 1080, 100), frame_for(640, 480, 100)}) {
        editor::ScreenState state;
        state.category = editor::table_category;
        const auto says = [&](std::string_view text) {
            const kit::DisplayList list = editor::editor_layout(model, state, frame, fonts());
            for (const kit::Item& item : list.items) {
                if (item.text.find(text) != std::string::npos)
                    return true;
                for (const std::string& line : item.lines)
                    if (line.find(text) != std::string::npos)
                        return true;
            }
            return false;
        };
        OA_CHECK(says("Save the game") && says("Frame rate") && says("Brief"));
        state.selected = "SaveGame";
        state.prompt = editor::Prompt::capture;
        state.capture = captured(model, "SaveGame", "Alt+W");
        OA_CHECK(says("Choose another key"));
    }
}

/// A name too long for its row ends before the row's keys.
void a_long_name_ends_before_the_keys() {
    editor::GameTable table = small_table();
    table.commands[0].name = std::string(200, 'W');
    const editor::Editor model(inputs_of(table));
    for (const kit::Frame& frame :
         {frame_for(1280, 720, 100), frame_for(1920, 1080, 100), frame_for(640, 480, 100)}) {
        editor::ScreenState state;
        state.category = editor::table_category;
        const kit::DisplayList list = editor::editor_layout(model, state, frame, fonts());
        bool found = false;
        for (const kit::Item& item : list.items) {
            const auto* look = std::get_if<kit::ListRowLook>(&item.look);
            if (look == nullptr || !look->title.starts_with("WWW"))
                continue;
            found = true;
            const int32_t end = item.rect.x + kit::metrics_of(frame.size_class).list_row_inset +
                                look->lead +
                                kit::text_width(fonts(), kit::FontRole::regular, look->title);
            int32_t keys_at = item.rect.x + item.rect.width;
            for (const kit::Item& chip : list.items)
                if (std::holds_alternative<kit::ChordChipLook>(chip.look) &&
                    chip.rect.y >= item.rect.y && chip.rect.y < item.rect.y + item.rect.height &&
                    chip.rect.x > item.rect.x)
                    keys_at = std::min(keys_at, chip.rect.x);
            OA_CHECK(keys_at < item.rect.x + item.rect.width && end <= keys_at);
            OA_CHECK(look->title.size() < table.commands[0].name.size());
        }
        OA_CHECK(found);
    }
}

} // namespace

int main() {
    lists_the_commands();
    changes_go_to_the_table();
    refuses_what_the_table_cannot_hold();
    settles_clashes();
    restores_the_table();
    keeps_a_key_the_layout_took();
    draws_the_table();
    a_long_name_ends_before_the_keys();
    return oa::test::check_exit_status();
}
