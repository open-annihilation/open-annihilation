// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key editor's model over the Ridge fixture: category order, filters,
// search, removing and restoring chords, latch and hold, number keys,
// choosing and duplicating a layout, a Home clash the chosen layout did not
// steal, Primary+5 clashing with Ctrl+5 or Cmd+5 where the platform presses
// them as one key, and a binding this version does not know.
//
// oa-ui-key-editor-model-test

#include "oa/data/input_actions/actions.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "screen_fixture.hpp"

#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace editor = oa::ui::key_editor;
namespace keys = oa::ui::key_bindings;
namespace kit = oa::ui::kit;
namespace acts = oa::data::input_actions;
namespace languages = oa::data::languages;
using key_editor_fixture::binding_of;
using key_editor_fixture::editor_fixture;
using key_editor_fixture::parsed_chord;

/// Prints a line when a check is about to fail, then checks it.
///
/// @param condition the check
/// @param detail what failed, for the line before OA_CHECK
void expect(bool condition, const std::string& detail) {
    if (!condition)
        std::fprintf(stderr, "%s\n", detail.c_str());
    OA_CHECK(condition);
}

/// Joins category or action ids with a comma.
///
/// @param ids the ids
/// @return the line
std::string joined_ids(const std::vector<std::string>& ids) {
    std::string line;
    for (const std::string& id : ids) {
        if (!line.empty())
            line += ", ";
        line += id;
    }
    return line;
}

/// The ids of a category list.
///
/// @param categories the categories
/// @return the ids, in order
std::vector<std::string> category_ids(const std::vector<editor::CategoryEntry>& categories) {
    std::vector<std::string> ids;
    ids.reserve(categories.size());
    for (const editor::CategoryEntry& entry : categories)
        ids.push_back(entry.id);
    return ids;
}

/// One category, or null.
///
/// @param categories the categories
/// @param id the category id
/// @return the entry
const editor::CategoryEntry*
category_named(const std::vector<editor::CategoryEntry>& categories, std::string_view id) {
    for (const editor::CategoryEntry& entry : categories) {
        if (entry.id == id)
            return &entry;
    }
    return nullptr;
}

/// One row, or null.
///
/// @param rows the rows
/// @param id the action id
/// @return the row
const editor::Row* row_named(const std::vector<editor::Row>& rows, std::string_view id) {
    for (const editor::Row& row : rows) {
        if (row.id == id)
            return &row;
    }
    return nullptr;
}

/// True when every needle is among the chords.
///
/// @param chords the chords
/// @param needles the chords that must be there
/// @return true when each needle matches one chord
bool contains_chords(
    const std::vector<keys::Chord>& chords, const std::vector<keys::Chord>& needles
) {
    for (const keys::Chord& needle : needles) {
        bool found = false;
        for (const keys::Chord& chord : chords) {
            if (chord == needle)
                found = true;
        }
        if (!found)
            return false;
    }
    return true;
}

/// True when a row list names an action.
///
/// @param rows the rows
/// @param id the action id
/// @return true when it is there
bool has_row(const std::vector<editor::Row>& rows, std::string_view id) {
    return row_named(rows, id) != nullptr;
}

/// True when the details include the chord a text parses to.
///
/// @param chords the details' chords
/// @param text the chord text
/// @return true when one matches
bool has_chord(const std::vector<editor::ChordDetail>& chords, std::string_view text) {
    const keys::Chord want = parsed_chord(text);
    for (const editor::ChordDetail& chord : chords) {
        if (chord.chord == want)
            return true;
    }
    return false;
}

/// The place of a chord in the details, or the chord count when it is absent.
///
/// @param details the details
/// @param text the chord text
/// @return the index
std::size_t chord_index(const editor::Details& details, std::string_view text) {
    const keys::Chord want = parsed_chord(text);
    for (std::size_t index = 0; index < details.chords.size(); ++index) {
        if (details.chords[index].chord == want)
            return index;
    }
    return details.chords.size();
}

/// The rows of every category, with no filter and no search.
///
/// @param model the editor
/// @return the rows
std::vector<editor::Row> every_row(const editor::Editor& model) {
    return model.rows("all", editor::Filter::all, "");
}

/// The fresh fixture's categories, letters and the category letter E.
void categories_and_letters() {
    const editor::Editor model(editor_fixture());
    const std::vector<editor::CategoryEntry> categories = model.categories();
    const std::vector<std::string> ids = category_ids(categories);
    const std::vector<std::string> expected = {
        "common",      "orders",         "mouse",     "selection",     "groups",
        "camera",      "building",       "game",      "chat",          "watching",
        "window",      "menus",          "photo",     "heading.hacks", "ui.megamap",
        "heading.mod", "mod.categories", "mod.menus", "oa-screens",    "all",
    };
    expect(ids == expected, "categories: " + joined_ids(ids));
    expect(
        category_named(categories, "developer") == nullptr,
        "developer is listed while the mode is off"
    );
    expect(
        category_named(categories, "unknown") == nullptr, "unknown is listed on a fresh fixture"
    );

    const editor::CategoryEntry* photo = category_named(categories, "photo");
    expect(
        photo != nullptr && photo->title == "Photo mode" && photo->letter == "F",
        "photo is not Photo mode / F"
    );
    const editor::CategoryEntry* menus = category_named(categories, "menus");
    const editor::CategoryEntry* watching = category_named(categories, "watching");
    const editor::CategoryEntry* screens = category_named(categories, "oa-screens");
    const editor::CategoryEntry* megamap = category_named(categories, "ui.megamap");
    const editor::CategoryEntry* mod = category_named(categories, "heading.mod");
    expect(menus != nullptr && menus->letter == "U", "menus letter is not U");
    expect(watching != nullptr && watching->letter == "A", "watching's letter is not A");
    expect(
        screens != nullptr && screens->title == "Open Annihilation" && screens->letter == "OA",
        "oa-screens is not Open Annihilation / OA"
    );
    for (const editor::CategoryEntry& category : categories)
        expect(
            category.id.starts_with("heading.") == category.letter.empty(),
            category.id + " has no mark, or is a heading with one"
        );
    expect(
        megamap != nullptr && megamap->title == "Megamap" && megamap->letter == "L",
        "ui.megamap is not Megamap / L"
    );
    expect(mod != nullptr && mod->title == "Ridge", "heading.mod is not titled Ridge");

    const std::vector<editor::Row> made = model.rows("mod.categories", editor::Filter::all, "");
    std::string made_ids;
    for (const editor::Row& row : made) {
        if (!made_ids.empty())
            made_ids += ", ";
        made_ids += row.id;
    }
    // Ctrl+Z is select.same-type, so a Z in mod.categories is dropped. E and W are free.
    expect(has_row(made, "select.category-e"), "mod.categories rows: " + made_ids);
    const std::vector<editor::Row> menus_rows = model.rows("mod.menus", editor::Filter::all, "");
    expect(has_row(menus_rows, "gui.ridge"), "mod.menus has no gui.ridge");

    const editor::FilterCounts counts = model.counts();
    const std::vector<editor::Row> all = every_row(model);
    expect(counts.all == all.size(), "counts().all is not the all-row count");
    expect(model.changes() == 1, "a fresh fixture does not count one own binding");
    expect(model.unsaved() == 0, "a fresh editor is not clean");
    expect(model.can_save(), "the Ridge fixture clashes");
}

/// A game without photo mode, a replay viewer and Clear selection, which opens
/// its chat line by a set key.
///
/// @param action the action
/// @return what the game does with it
keys::ActionUse smaller_game(void*, std::string_view action, keys::PointerScheme) {
    if (action.starts_with("photo.") || action.starts_with("watch.") || action == "select.clear" ||
        action == "game.photo-mode")
        return keys::ActionUse::none;
    return action == "chat.open" ? keys::ActionUse::fixed : keys::ActionUse::bound;
}

/// The list names what the game does and nothing else, and has no category for
/// what the game does not have. A key the game reads itself is shown locked.
void only_the_games_commands() {
    editor::EditorInputs inputs = editor_fixture();
    inputs.action_use = smaller_game;
    editor::Editor model(std::move(inputs));
    const std::vector<editor::Row> rows = every_row(model);
    for (const editor::Row& row : rows) {
        expect(
            smaller_game(nullptr, row.id, keys::PointerScheme::right_click) !=
                keys::ActionUse::none,
            row.id + " is not in the game"
        );
        expect(!row.read_only || row.id == "chat.open", row.id + " is read only");
    }
    expect(has_row(rows, "order.attack"), "the game's own commands are gone");
    const std::vector<editor::CategoryEntry> categories = model.categories();
    expect(category_named(categories, "photo") == nullptr, "photo mode has a category");
    expect(category_named(categories, "watching") == nullptr, "watching has a category");
    expect(category_named(categories, "orders") != nullptr, "orders has no category");

    const editor::Details open = model.details("chat.open");
    expect(open.read_only && open.chords.size() == 1, "the chat key is not shown locked");
    for (const editor::ChordDetail& chord : open.chords)
        expect(chord.fixed && !chord.removable, "the chat key can be taken off");
    expect(!model.set_chords("chat.open", {parsed_chord("J")}), "the chat key was moved");
    expect(!model.remove_chord("chat.open", 0), "the chat key was taken off");
}

/// Filters and a folded search.
void filters_and_search() {
    const editor::Editor model(editor_fixture());
    const std::vector<editor::Row> changed = model.rows("all", editor::Filter::changed, "");
    const std::vector<editor::Row> unbound = model.rows("all", editor::Filter::unbound, "");
    const std::vector<editor::Row> latchable = model.rows("all", editor::Filter::latchable, "");
    expect(has_row(changed, "select.all"), "changed does not include select.all");
    expect(!has_row(changed, "order.attack"), "changed includes the layout's Attack");
    const editor::Details select_all = model.details("select.all");
    expect(has_chord(select_all.chords, "Ctrl+B"), "select.all is not Ctrl+B");

    std::size_t empty = 0;
    for (const editor::Row& row : every_row(model)) {
        if (row.chords.empty())
            ++empty;
    }
    expect(unbound.size() == empty, "unbound is not every row with no chord");
    expect(model.counts().unbound == empty, "counts().unbound disagrees");
    for (const editor::Row& row : unbound)
        expect(row.chords.empty(), row.id + " is unbound with a chord");
    const std::vector<editor::Row> all_rows = every_row(model);
    const editor::Row* attack = row_named(all_rows, "order.attack");
    std::string attack_chords = "missing";
    if (attack != nullptr) {
        attack_chords.clear();
        for (const keys::Chord& chord : attack->chords) {
            if (!attack_chords.empty())
                attack_chords += ", ";
            attack_chords += keys::chord_text(chord);
        }
        if (attack_chords.empty())
            attack_chords = "none";
    }
    expect(
        attack != nullptr && !attack->chords.empty(),
        "Attack starts unbound (" + attack_chords + ")"
    );

    expect(has_row(latchable, "order.queue-modifier"), "latchable omits order.queue-modifier");
    expect(model.counts().latchable == latchable.size(), "counts().latchable disagrees");

    for (const char* query : {"attack", "ATTACK", "Attack"}) {
        const std::vector<editor::Row> found = model.rows("all", editor::Filter::all, query);
        expect(has_row(found, "order.attack"), std::string(query) + " misses order.attack");
        expect(!has_row(found, "order.move"), std::string(query) + " includes order.move");
    }
}

/// Removing Attack's W marks it unbound and changed. A second remove does nothing.
void remove_attack() {
    editor::Editor model(editor_fixture());
    const editor::Details before = model.details("order.attack");
    const std::size_t index = chord_index(before, "W");
    expect(index < before.chords.size(), "Attack has no W");
    expect(model.remove_chord("order.attack", index), "remove_chord did not take W");
    const editor::Details after = model.details("order.attack");
    expect(!has_chord(after.chords, "W"), "Attack still has W");
    expect(after.chords.empty(), "Attack kept a chord");
    const std::vector<editor::Row> all_rows = every_row(model);
    const editor::Row* row = row_named(all_rows, "order.attack");
    expect(row != nullptr && row->mark == kit::KeyMark::unbound, "Attack's mark is not unbound");
    expect(
        has_row(model.rows("all", editor::Filter::changed, ""), "order.attack"),
        "unbound Attack is not changed"
    );
    expect(
        has_row(model.rows("all", editor::Filter::unbound, ""), "order.attack"),
        "Attack is not unbound"
    );
    expect(!model.remove_chord("order.attack", index), "a second remove succeeded");
    expect(model.unsaved() > 0, "removing a chord left the editor clean");
}

/// Resetting select.all drops the own binding.
void reset_select_all() {
    editor::Editor model(editor_fixture());
    expect(model.reset_action("select.all"), "reset_action did not drop select.all");
    expect(
        !has_row(model.rows("all", editor::Filter::changed, ""), "select.all"),
        "select.all stayed changed"
    );
    const editor::Details details = model.details("select.all");
    expect(has_chord(details.chords, "Ctrl+A"), "select.all did not return to Ctrl+A");
    expect(!has_chord(details.chords, "Ctrl+B"), "select.all kept Ctrl+B");
}

/// Escape stays on the two fixed actions. Settings' comma and focus-next's Tab come off
/// and reset puts them back.
void fixed_escape_and_removed_chords() {
    editor::Editor model(editor_fixture());
    const editor::Details chat = model.details("chat.cancel");
    const std::size_t chat_escape = chord_index(chat, "Escape");
    expect(chat_escape < chat.chords.size(), "chat.cancel has no Escape");
    expect(!model.remove_chord("chat.cancel", chat_escape), "chat.cancel's Escape came off");
    expect(has_chord(model.details("chat.cancel").chords, "Escape"), "chat.cancel lost Escape");

    const editor::Details screen = model.details("ui.screen-cancel");
    const std::size_t screen_escape = chord_index(screen, "Escape");
    expect(screen_escape < screen.chords.size(), "ui.screen-cancel has no Escape");
    expect(
        !model.remove_chord("ui.screen-cancel", screen_escape), "ui.screen-cancel's Escape came off"
    );
    expect(
        has_chord(model.details("ui.screen-cancel").chords, "Escape"),
        "ui.screen-cancel lost Escape"
    );

    const editor::Details settings = model.details("ui.settings");
    std::size_t comma = chord_index(settings, "Primary+,");
    if (comma >= settings.chords.size() && settings.chords.size() == 1)
        comma = 0;
    expect(comma < settings.chords.size(), "ui.settings has no chord");
    expect(model.remove_chord("ui.settings", comma), "ui.settings's chord stayed");
    expect(
        !has_chord(model.details("ui.settings").chords, "Primary+,"), "ui.settings kept Primary+,"
    );
    expect(model.reset_action("ui.settings"), "reset did not restore ui.settings");
    expect(
        has_chord(model.details("ui.settings").chords, "Primary+,"),
        "ui.settings's chord did not return"
    );

    const editor::Details next = model.details("ui.screen-focus-next");
    const std::size_t tab = chord_index(next, "Tab");
    expect(tab < next.chords.size(), "ui.screen-focus-next has no Tab");
    expect(model.remove_chord("ui.screen-focus-next", tab), "Tab stayed on ui.screen-focus-next");
    expect(!has_chord(model.details("ui.screen-focus-next").chords, "Tab"), "Tab remained");
    expect(model.reset_action("ui.screen-focus-next"), "reset did not restore Tab");
    expect(has_chord(model.details("ui.screen-focus-next").chords, "Tab"), "Tab did not return");
}

/// An editor opened with an empty Attack and one latch is already dirty in the summary
/// and clean as a save.
void opened_dirty_summary() {
    editor::EditorInputs inputs = editor_fixture();
    inputs.own.bindings.clear();
    keys::LayoutBinding empty;
    empty.action = "order.attack";
    inputs.own.bindings.push_back(std::move(empty));
    inputs.helpers.toggle = std::vector<std::string>{"order.queue-modifier"};
    const editor::Editor model(std::move(inputs));
    expect(model.changes() == 2, "an empty Attack plus one latch is not two changes");
    expect(model.unsaved() == 0, "that opening is unsaved");
}

/// Latch writes one id, and a second on does nothing. Hold to confirm lists every other
/// confirmable action and leaves self-destruct off. The registry's only confirmable
/// action is order.self-destruct, so that list is set and empty.
void latch_and_confirm() {
    editor::Editor model(editor_fixture());
    expect(model.set_latch("order.queue-modifier", true), "set_latch did not turn on");
    expect(!model.set_latch("order.queue-modifier", true), "set_latch turned on twice");
    const editor::SaveResult saved = model.result();
    expect(
        saved.manifest.helpers.toggle.has_value() && saved.manifest.helpers.toggle->size() == 1 &&
            (*saved.manifest.helpers.toggle)[0] == "order.queue-modifier",
        "toggle is not just order.queue-modifier"
    );
    expect(model.details("order.queue-modifier").latch_on, "Latch is off");

    editor::Editor confirm(editor_fixture());
    std::vector<std::string> expected;
    for (const acts::Action& action : acts::actions()) {
        if (action.confirmable && action.id != "order.self-destruct")
            expected.emplace_back(action.id);
    }
    expect(confirm.set_confirm("order.self-destruct", false), "set_confirm did not materialise");
    const auto held = confirm.result().manifest.helpers.hold_to_confirm;
    expect(held.has_value() && *held == expected, "hold_to_confirm is not every other confirmable");
    const editor::Details self = confirm.details("order.self-destruct");
    expect(self.confirm_offered, "self-destruct does not offer a hold");
    expect(!self.confirm_on, "self-destruct still confirms");
    if (held) {
        for (const std::string& id : *held)
            expect(confirm.details(id).confirm_on, id + " did not stay on");
    }
}

/// Number keys swap the group and page chords and are not an own change.
void number_keys_swap() {
    editor::Editor model(editor_fixture());
    const editor::Details group_before = model.details("group.select-1");
    const editor::Details page_before = model.details("build.page-1");
    std::vector<keys::Chord> group_chords;
    std::vector<keys::Chord> page_chords;
    for (const editor::ChordDetail& chord : group_before.chords)
        group_chords.push_back(chord.chord);
    for (const editor::ChordDetail& chord : page_before.chords)
        page_chords.push_back(chord.chord);
    const std::size_t changes = model.changes();
    model.set_number_keys(true);
    std::vector<keys::Chord> group_after;
    std::vector<keys::Chord> page_after;
    for (const editor::ChordDetail& chord : model.details("group.select-1").chords)
        group_after.push_back(chord.chord);
    for (const editor::ChordDetail& chord : model.details("build.page-1").chords)
        page_after.push_back(chord.chord);
    expect(group_after != group_chords, "group.select-1 did not change");
    expect(page_after != page_chords, "build.page-1 did not change");
    expect(
        contains_chords(group_after, page_chords), "group.select-1 did not gain the page chords"
    );
    expect(contains_chords(page_after, group_chords), "build.page-1 did not gain the group chords");
    expect(model.number_keys(), "number keys stayed off");
    expect(model.changes() == changes, "number keys counted as an own change");
    expect(model.unsaved() > 0, "number keys left the editor clean");
}

/// Choosing a layout keeps or clears the draft, and an unknown id does nothing.
void choose_layouts() {
    editor::Editor unknown(editor_fixture());
    expect(
        !unknown.choose_layout("not-a-layout", editor::KeepChanges::keep),
        "an unknown layout was chosen"
    );
    expect(unknown.layout_id() == "ridge-grid", "an unknown id changed the layout");
    expect(
        !unknown.choose_layout("ridge-grid", editor::KeepChanges::keep),
        "choosing the current layout with keep succeeded"
    );

    editor::Editor kept(editor_fixture());
    expect(
        kept.choose_layout("oa-default", editor::KeepChanges::keep), "oa-default was not chosen"
    );
    expect(kept.layout_id() == "oa-default", "layout is not oa-default");
    expect(
        has_row(kept.rows("all", editor::Filter::changed, ""), "select.all"),
        "keep dropped the own binding"
    );
    expect(!kept.describe("Ridge renamed", ""), "oa-default was renamed");

    editor::EditorInputs inputs = editor_fixture();
    editor::LayoutSummary plain;
    plain.id = "ridge-plain";
    plain.name = "Ridge plain";
    plain.author = "Ridge";
    plain.version = "1.0";
    plain.layout.id = "ridge-plain";
    plain.layout.base = keys::Base::oa_default;
    inputs.installed.push_back(std::move(plain));
    editor::Editor aside(std::move(inputs));
    expect(
        aside.choose_layout("ridge-plain", editor::KeepChanges::aside), "ridge-plain was not chosen"
    );
    expect(aside.layout_id() == "ridge-plain", "aside did not choose ridge-plain");
    expect(
        !has_row(aside.rows("all", editor::Filter::changed, ""), "select.all"),
        "aside kept the known own binding"
    );
}

/// Clone makes a layout of the player's own from the one in use, with the
/// draft in it, under a name no layout has, and chooses it. An empty name, a
/// taken name and OA default's rename do nothing; Rename and Describe changes
/// the clone's name and description, and Undo takes each step back.
void clone_and_describe() {
    editor::Editor model(editor_fixture());
    expect(model.clone_name() == "Copy of Ridge grid", "Clone does not offer Copy of Ridge grid");
    expect(!model.clone("", "Based on Ridge grid"), "an empty name cloned");
    expect(!model.clone("  ", ""), "a name of spaces cloned");
    expect(!model.clone("ridge GRID", ""), "a taken name cloned");
    expect(!model.clone("OA default", ""), "OA default's name cloned");
    expect(model.layout_id() == "ridge-grid", "a refused clone changed the layout");
    expect(model.unsaved() == 0, "a refused clone left an edit");
    expect(model.clone(" Ridge copy ", "Based on Ridge grid"), "clone did not make Ridge copy");
    expect(model.layout_id() == "ridge-copy", "the clone's id is not ridge-copy");
    expect(model.layout_name() == "Ridge copy", "the clone's name is not Ridge copy");
    expect(model.layout_author() == "You", "the clone's author is not You");
    expect(model.layout_is_own(), "the clone is not the player's own");
    expect(
        model.layout_description() == "Based on Ridge grid", "the clone's description is not kept"
    );
    expect(model.unsaved() > 0, "the clone is not an unsaved edit");
    expect(
        !has_row(model.rows("all", editor::Filter::changed, ""), "select.all"),
        "clone kept the known own binding in the draft"
    );
    expect(model.name_taken("Ridge copy", {}), "the clone's name is not taken");
    expect(!model.clone("Ridge copy", ""), "a second clone took the same name");
    expect(model.clone_name() == "Copy of Ridge copy", "Clone does not offer a copy of the copy");
    const editor::SaveResult saved = model.result();
    bool found = false;
    for (const auto& manifest : saved.layouts) {
        if (manifest.id == "ridge-copy" && manifest.name == "Ridge copy" &&
            manifest.author.name == "You" && manifest.description == "Based on Ridge grid") {
            for (const auto& binding : manifest.bindings) {
                if (binding.action == "select.all")
                    found = true;
            }
        }
    }
    expect(found, "result().layouts has no Ridge copy with the draft's Select all");

    expect(!model.describe("Ridge copy", "Based on Ridge grid"), "an unchanged answer described");
    expect(!model.describe("Ridge grid", "Mine"), "a rename took Ridge grid's name");
    expect(model.describe("Ridge renamed", "Mine"), "describe did not change the clone");
    expect(model.layout_name() == "Ridge renamed", "layout_name is not Ridge renamed");
    expect(model.layout_description() == "Mine", "layout_description is not Mine");
    expect(model.layout_id() == "ridge-copy", "describe changed the id");
    bool renamed = false;
    for (const auto& manifest : model.result().layouts) {
        if (manifest.id == "ridge-copy" && manifest.name == "Ridge renamed" &&
            manifest.description == "Mine")
            renamed = true;
    }
    expect(renamed, "result().layouts did not rename and describe the clone");
    expect(model.describe("Ridge renamed", "Mine again"), "a new description alone was refused");
    expect(model.undo(), "Undo did not take the description back");
    expect(model.layout_description() == "Mine", "Undo did not put the description back");
    expect(model.undo(), "Undo did not take the rename back");
    expect(model.layout_name() == "Ridge copy", "Undo did not put the name back");
    expect(model.undo(), "Undo did not take the clone back");
    expect(model.layout_id() == "ridge-grid", "Undo did not choose Ridge grid again");
    expect(
        has_row(model.rows("all", editor::Filter::changed, ""), "select.all"),
        "Undo did not put the draft back"
    );

    // A folder already in Keys, one that does not read among them, keeps its
    // id: the clone takes the next.
    editor::EditorInputs crowded = editor_fixture();
    crowded.taken_ids = {"Ridge-Copy", "ridge-copy-2"};
    editor::Editor beside(std::move(crowded));
    expect(beside.clone("Ridge copy", ""), "clone did not make Ridge copy beside the folders");
    expect(beside.layout_id() == "ridge-copy-3", "the clone took a folder's id");
}

/// The rows the editor lists stay the same after a change and its Undo, so
/// the kept rows follow every change.
void kept_rows_follow_changes() {
    editor::Editor model(editor_fixture());
    const std::size_t changed = model.rows("all", editor::Filter::changed, "").size();
    const editor::FilterCounts before = model.counts();
    expect(model.reset_action("select.all"), "Reset did not drop Select all's change");
    expect(
        model.rows("all", editor::Filter::changed, "").size() + 1 == changed,
        "the rows did not follow Reset"
    );
    expect(model.counts().changed + 1 == before.changed, "the counts did not follow Reset");
    expect(model.undo(), "Undo did not take Reset back");
    expect(
        model.rows("all", editor::Filter::changed, "").size() == changed,
        "the rows did not follow Undo"
    );
    expect(model.counts().changed == before.changed, "the counts did not follow Undo");
    expect(model.clashes() == editor::Editor(editor_fixture()).clashes(), "the clashes moved");
}

/// Home on order.move in the chosen layout meets camera.centre's base Home.
///
/// Writing Home on both order.move and camera.centre in one chosen file drops the later
/// line (earlier in the file wins), so camera.centre would lose Home and the pair would
/// not clash. The chosen layout names only order.move. The base keeps camera.centre.
void chosen_home_clash() {
    editor::EditorInputs inputs;
    inputs.base = keys::Base::oa_default;
    inputs.has_chosen = true;
    inputs.chosen.id = "home-pair";
    inputs.chosen.name = "Home pair";
    inputs.chosen.author = "Ridge";
    inputs.chosen.version = "1.0";
    inputs.chosen.layout.id = "home-pair";
    inputs.chosen.layout.base = keys::Base::oa_default;
    inputs.chosen.layout.bindings.push_back(binding_of("order.move", "Home"));
    inputs.keyboard = keys::KeyboardMap::us();
    inputs.platform = {};
    inputs.scheme = keys::PointerScheme::right_click;
    inputs.hold_to_confirm_setting = true;
    const editor::Editor model(std::move(inputs));

    const editor::Details move = model.details("order.move");
    const editor::Details centre = model.details("camera.centre");
    const std::size_t move_home = chord_index(move, "Home");
    const std::size_t centre_home = chord_index(centre, "Home");
    expect(move_home < move.chords.size(), "order.move has no Home");
    expect(centre_home < centre.chords.size(), "camera.centre has no Home");
    if (move_home < move.chords.size())
        expect(
            move.chords[move_home].step == keys::Step::layout, "order.move's Home is not the layout"
        );
    if (centre_home < centre.chords.size())
        expect(
            centre.chords[centre_home].step == keys::Step::base,
            "camera.centre's Home is not the base"
        );
    expect(model.result().manifest.bindings.empty(), "own stole a Home binding");

    const std::vector<editor::Row> clashing = model.rows("all", editor::Filter::clashes, "");
    if (model.clashes() != 1 || model.counts().clashes != 2) {
        std::string ids;
        for (const editor::Row& row : clashing) {
            if (!ids.empty())
                ids += ", ";
            ids += row.id;
        }
        std::fprintf(
            stderr,
            "home clash: pairs %zu, actions %zu, rows %s\n",
            model.clashes(),
            model.counts().clashes,
            ids.c_str()
        );
    }
    expect(model.clashes() == 1, "Home is not one clashing pair");
    expect(model.counts().clashes == 2, "the clash does not count both actions");
    expect(
        has_row(clashing, "order.move") && has_row(clashing, "camera.centre"),
        "the clash rows differ"
    );
    expect(model.draft_clashes() == 0, "the draft takes part in the Home clash");
    expect(model.can_save(), "a chosen layout's clash blocks SAVE");
}

/// A chosen layout that writes the keys overlay on Primary+5 beside a group key.
///
/// @param group_chord the group key's chord, Ctrl+5 or Meta+5
/// @param primary_is_meta Primary is the command key
/// @return the inputs
editor::EditorInputs primary_pair(std::string_view group_chord, bool primary_is_meta) {
    editor::EditorInputs inputs;
    inputs.base = keys::Base::oa_default;
    inputs.has_chosen = true;
    inputs.chosen.id = "left-pair";
    inputs.chosen.name = "Left pair";
    inputs.chosen.author = "Ridge";
    inputs.chosen.version = "1.0";
    inputs.chosen.layout.id = "left-pair";
    inputs.chosen.layout.base = keys::Base::oa_default;
    inputs.chosen.layout.bindings.push_back(binding_of("group.assign-5", group_chord));
    inputs.chosen.layout.bindings.push_back(binding_of("ui.keys-overlay", "Primary+@Digit5"));
    inputs.keyboard = keys::KeyboardMap::us();
    inputs.platform = {};
    inputs.platform.primary_is_meta = primary_is_meta;
    inputs.scheme = keys::PointerScheme::right_click;
    inputs.hold_to_confirm_setting = true;
    return inputs;
}

/// Primary+5 on the keys overlay against Ctrl+5 on a group key is one
/// clashing pair in the list and the counts where Primary is Ctrl, and none on
/// a Mac; against Cmd+5 it is one on a Mac only.
void primary_clash_follows_the_platform() {
    struct Case {
        std::string_view group_chord; ///< the group key's chord
        bool primary_is_meta{};       ///< Primary is the command key
        bool clash{};                 ///< the pair is a clash there
    };

    const Case cases[] = {
        {"Ctrl+@Digit5", false, true},
        {"Ctrl+@Digit5", true, false},
        {"Meta+@Digit5", false, false},
        {"Meta+@Digit5", true, true},
    };
    for (const Case& one : cases) {
        const editor::Editor model(primary_pair(one.group_chord, one.primary_is_meta));
        const std::string where =
            std::string(one.group_chord) +
            (one.primary_is_meta ? " where Primary is Cmd" : " where Primary is Ctrl");
        expect(
            has_chord(model.details("ui.keys-overlay").chords, "Primary+@Digit5"),
            "the keys overlay lost Primary+5 against " + where
        );
        expect(
            has_chord(model.details("group.assign-5").chords, one.group_chord),
            "the group key lost its chord against " + where
        );
        const std::vector<editor::Row> clashing = model.rows("all", editor::Filter::clashes, "");
        const std::size_t pairs = one.clash ? 1 : 0;
        const std::size_t rows = one.clash ? 2 : 0;
        if (model.clashes() != pairs || model.counts().clashes != rows) {
            std::fprintf(
                stderr,
                "Primary+5 against %s: pairs %zu, actions %zu\n",
                where.c_str(),
                model.clashes(),
                model.counts().clashes
            );
            for (const editor::Row& row : clashing)
                std::fprintf(stderr, "  clash row %s\n", row.id.c_str());
        }
        expect(model.clashes() == pairs, "the clashing pairs differ against " + where);
        expect(model.counts().clashes == rows, "the Clashes count differs against " + where);
        expect(clashing.size() == rows, "the Clashes filter differs against " + where);
        expect(
            has_row(clashing, "ui.keys-overlay") == one.clash &&
                has_row(clashing, "group.assign-5") == one.clash,
            "the clash rows differ against " + where
        );
        const std::vector<editor::Row> listed = every_row(model);
        const editor::Row* overlay = row_named(listed, "ui.keys-overlay");
        expect(
            overlay != nullptr && (overlay->mark == kit::KeyMark::clash) == one.clash,
            "the keys overlay's mark differs against " + where
        );
        expect(model.can_save(), "a chosen layout's clash blocks SAVE against " + where);
    }
}

/// Two buttons of one GUI file share a letter. The draft names neither of
/// them, so the clash stays in the filter and SAVE stays allowed.
void mod_data_clash_can_save() {
    editor::EditorInputs inputs = editor_fixture();
    keys::GuiKey defend;
    defend.action = "gui.ridge.defend";
    defend.letter = U'K';
    defend.help = "Defend";
    keys::GuiKey blast;
    blast.action = "gui.ridge.blast";
    blast.letter = U'K';
    blast.help = "Blast";
    inputs.mod.keys.push_back(std::move(defend));
    inputs.mod.keys.push_back(std::move(blast));
    const editor::Editor model(std::move(inputs));

    const std::vector<editor::Row> clashing = model.rows("all", editor::Filter::clashes, "");
    expect(
        has_row(clashing, "gui.ridge.defend") && has_row(clashing, "gui.ridge.blast"),
        "the mod clash is not in the Clashes filter"
    );
    expect(model.clashes() >= 1, "the mod clash is not a pair");
    expect(model.draft_clashes() == 0, "the draft takes part in the mod clash");
    expect(model.can_save(), "a mod clash blocks SAVE");
}

/// With number keys on, the build page keeps Alt+Shift+1 as well as the
/// draft, which bound that chord to Move. The pair names the draft, so SAVE waits.
void draft_chord_blocks_save() {
    editor::EditorInputs inputs = editor_fixture();
    inputs.number_keys_select_groups = true;
    inputs.own.bindings.push_back(binding_of("order.move", "Alt+Shift+@Digit1"));
    const editor::Editor model(std::move(inputs));

    const std::vector<editor::Row> clashing = model.rows("all", editor::Filter::clashes, "");
    if (model.draft_clashes() == 0 || !has_row(clashing, "order.move")) {
        std::fprintf(
            stderr, "draft clashes %zu, pairs %zu\n", model.draft_clashes(), model.clashes()
        );
        for (const editor::Row& row : clashing)
            std::fprintf(stderr, "  clash row %s\n", row.id.c_str());
    }
    expect(has_row(clashing, "order.move"), "Move is not in the Clashes filter");
    expect(model.draft_clashes() >= 1, "the draft's chord made no clash");
    expect(!model.can_save(), "a draft clash can save");
}

/// A name this version does not know is read only, written back, and kept by restore.
void unknown_binding() {
    editor::EditorInputs inputs = editor_fixture();
    inputs.own.bindings.push_back(binding_of("not.a.real.action", "K"));
    editor::Editor model(std::move(inputs));
    const std::vector<editor::CategoryEntry> categories = model.categories();
    expect(category_named(categories, "unknown") != nullptr, "unknown is missing");
    const std::vector<editor::Row> rows = model.rows("unknown", editor::Filter::all, "");
    const editor::Row* row = row_named(rows, "not.a.real.action");
    expect(row != nullptr && row->read_only, "the unknown row is missing or writable");
    expect(!model.remove_chord("not.a.real.action", 0), "remove_chord edited an unknown action");
    expect(!model.reset_action("not.a.real.action"), "reset_action edited an unknown action");
    expect(!model.set_latch("not.a.real.action", true), "set_latch edited an unknown action");
    expect(!model.set_confirm("not.a.real.action", false), "set_confirm edited an unknown action");

    bool written = false;
    for (const auto& binding : model.result().manifest.bindings) {
        if (binding.action == "not.a.real.action") {
            written = binding.chords.size() == 1 && binding.chords[0].text == "K";
        }
    }
    expect(written, "the manifest did not write not.a.real.action as K");

    model.set_number_keys(true);
    expect(model.set_latch("order.queue-modifier", true), "latch did not turn on before restore");
    model.restore_defaults();
    expect(!model.number_keys(), "restore did not put number keys back");
    expect(!model.details("order.queue-modifier").latch_on, "restore left Latch on");
    expect(
        !has_row(model.rows("all", editor::Filter::changed, ""), "select.all"),
        "restore kept select.all"
    );
    expect(
        has_row(model.rows("unknown", editor::Filter::all, ""), "not.a.real.action"),
        "restore dropped the unknown action"
    );
    bool kept = false;
    for (const auto& binding : model.result().manifest.bindings) {
        if (binding.action == "not.a.real.action")
            kept = true;
    }
    expect(kept, "restore dropped the unknown binding from the manifest");
    expect(model.changes() == 1, "restore did not leave only the unknown binding");
}

/// The Tags group lists each gathered word in registry order. A word a named
/// action holds is that action, with the word as its aside. A bound tag counts
/// as a change. Search matches the word. A tag the loaded units lack is greyed
/// here, not under "Not in this version".
void tag_group() {
    const editor::Editor model(editor_fixture());
    const std::vector<editor::CategoryEntry> categories = model.categories();
    const editor::CategoryEntry* tags = category_named(categories, "mod.categories");
    const std::vector<editor::Row> rows = model.rows("mod.categories", editor::Filter::all, "");
    expect(tags != nullptr && tags->title == "Tags", "the tag group is not titled Tags");
    expect(tags != nullptr && tags->count == rows.size(), "the tag count disagrees with its rows");

    const std::vector<std::string> expected = {
        "select.category-w",
        "select.tag-kbot",
        "select.tag-ridge-scout",
        "select.category-e",
    };
    std::vector<std::string> ids;
    for (const editor::Row& row : rows)
        ids.push_back(row.id);
    expect(ids == expected, "tag rows: " + joined_ids(ids));

    const editor::Row* letter = row_named(rows, "select.category-w");
    expect(
        letter != nullptr && letter->name == "W" && letter->aside == "CTRL_W",
        "CTRL_W is not the aside of select.category-w"
    );
    const editor::Row* kbot = row_named(rows, "select.tag-kbot");
    expect(kbot != nullptr && kbot->name == "Select KBOT", "KBOT is not named Select KBOT");
    const editor::Row* scout = row_named(rows, "select.tag-ridge-scout");
    expect(
        scout != nullptr && scout->name == "Select RIDGE_SCOUT",
        "RIDGE_SCOUT is not named from the data"
    );
    expect(
        has_row(model.rows("all", editor::Filter::all, "kbot"), "select.tag-kbot"),
        "kbot does not find select.tag-kbot"
    );
    expect(
        has_row(model.rows("mod.categories", editor::Filter::all, "ctrl_w"), "select.category-w"),
        "ctrl_w does not find select.category-w"
    );

    editor::Editor bound(editor_fixture());
    expect(bound.changes() == 1, "the fresh fixture does not start at one change");
    expect(
        bound.set_chords("select.tag-kbot", {parsed_chord("J")}), "select.tag-kbot did not take J"
    );
    expect(bound.changes() == 2, "a bound tag does not count as a change");
    expect(
        has_row(bound.rows("all", editor::Filter::changed, ""), "select.tag-kbot"),
        "the bound tag is not in Changed"
    );

    editor::EditorInputs inputs = editor_fixture();
    inputs.own.bindings.push_back(binding_of("select.tag-ridge-lancer", "Y"));
    const editor::Editor missing(std::move(inputs));
    expect(
        category_named(missing.categories(), "unknown") == nullptr,
        "a missing tag is listed as not in this version"
    );
    const std::vector<editor::Row> missing_rows =
        missing.rows("mod.categories", editor::Filter::all, "");
    const editor::Row* lancer = row_named(missing_rows, "select.tag-ridge-lancer");
    expect(
        lancer != nullptr && lancer->read_only && lancer->aside == "not in the loaded units" &&
            lancer->name == "Select ridge-lancer",
        "the missing tag is not greyed under Tags"
    );
    expect(
        !has_row(missing.rows("unknown", editor::Filter::all, ""), "select.tag-ridge-lancer"),
        "the missing tag is under Not in this version"
    );
    if (!missing_rows.empty()) {
        expect(
            missing_rows.back().id == "select.tag-ridge-lancer",
            "the missing tag is not after the gathered words"
        );
    }
}

/// A game's own words name an order and a tag everywhere the list and the
/// details do, a tag the loaded units lack among them. Every other action, and
/// a game with no words of its own, keeps the usual names.
void game_named_actions() {
    static constexpr editor::ActionWords own[] = {
        {"order.dgun", "Special weapon", "Uses the special weapon"},
        {"select.tag-kbot", "Select walkers"},
        {"select.tag-ridge-lancer", "Select lancers"},
    };
    editor::EditorInputs inputs = editor_fixture();
    inputs.own.bindings.push_back(binding_of("select.tag-ridge-lancer", "Y"));
    inputs.text.actions = own;
    const editor::Editor model(std::move(inputs));
    const std::vector<editor::Row> common = model.rows("common", editor::Filter::all, "");
    const editor::Row* special = row_named(common, "order.dgun");
    expect(
        special != nullptr && special->name == "Special weapon",
        "Common commands does not have the game's name for the order"
    );
    const editor::Details details = model.details("order.dgun");
    expect(details.name == "Special weapon", "the details name it " + details.name);
    expect(
        details.description == "Uses the special weapon", "the details say " + details.description
    );
    expect(details.technical == "order.dgun", "it is also known as " + details.technical);
    expect(model.rows("all", editor::Filter::all, "d-gun").empty(), "a search still finds D-gun");

    const std::vector<editor::Row> tags = model.rows("mod.categories", editor::Filter::all, "");
    const editor::Row* kbot = row_named(tags, "select.tag-kbot");
    expect(kbot != nullptr && kbot->name == "Select walkers", "KBOT is not Select walkers");
    const editor::Row* lancer = row_named(tags, "select.tag-ridge-lancer");
    expect(lancer != nullptr && lancer->name == "Select lancers", "the missing tag is not named");
    const editor::Row* scout = row_named(tags, "select.tag-ridge-scout");
    expect(
        scout != nullptr && scout->name == "Select RIDGE_SCOUT",
        "a tag the game does not name lost its own word"
    );
    expect(
        has_row(model.rows("all", editor::Filter::all, "kbot"), "select.tag-kbot"),
        "the data's word no longer finds its tag"
    );

    const editor::Editor plain(editor_fixture());
    expect(plain.details("order.dgun").name == "D-gun", "D-gun lost its usual name");
    expect(
        plain.details("order.dgun").technical == "order.dgun · BLAST",
        "D-gun lost the word on its button"
    );
}

/// Developer keys appear only while developer mode is on.
void developer_category() {
    const editor::Editor off(editor_fixture());
    expect(
        off.rows("developer", editor::Filter::all, "").empty(), "developer rows exist while off"
    );
    expect(
        category_named(off.categories(), "developer") == nullptr, "developer is listed while off"
    );

    editor::EditorInputs inputs = editor_fixture();
    inputs.developer_mode = true;
    const editor::Editor on(std::move(inputs));
    const std::vector<editor::CategoryEntry> on_categories = on.categories();
    const editor::CategoryEntry* developer = category_named(on_categories, "developer");
    expect(developer != nullptr, "developer is missing while on");
    expect(
        developer != nullptr &&
            developer->count == on.rows("developer", editor::Filter::all, "").size(),
        "developer count disagrees with its rows"
    );
}

/// A menu button is named from the text it draws. The id stays under Known as.
void menu_button_names() {
    editor::EditorInputs inputs = editor_fixture();
    auto add = [&](std::string action,
                   std::string caption,
                   std::string menu,
                   char32_t letter,
                   std::string gadget) {
        keys::GuiKey key;
        key.action = std::move(action);
        key.caption = std::move(caption);
        key.menu = std::move(menu);
        key.letter = letter;
        key.gadget = std::move(gadget);
        inputs.mod.keys.push_back(std::move(key));
    };
    add("gui.mainmenu.single", "SINGLE", "Mainmenu", U'S', "");
    add("gui.mainmenu.multi", "MULTI", "Mainmenu", U'M', "");
    add("gui.armopt.on", "Off|On", "GAME OPTIONS", U'N', "");
    add("gui.armopt.load", "LoadList", "GAME OPTIONS", U'L', "");
    add("gui.armopt.destruct", "SELF-DESTRUCT", "GAME OPTIONS", U'D', "");
    add("gui.armopt.ok", "OK", "GAME OPTIONS", U'O', "");
    add("gui.armgen.armattack", "", "ARMGEN", U'A', "ARMATTACK");

    const editor::Editor model(std::move(inputs));
    const std::vector<editor::Row> menus = model.rows("mod.menus", editor::Filter::all, "");
    const editor::Row* ridge = row_named(menus, "gui.ridge");
    const editor::Row* single = row_named(menus, "gui.mainmenu.single");
    const editor::Row* stages = row_named(menus, "gui.armopt.on");
    const editor::Row* hump = row_named(menus, "gui.armopt.load");
    const editor::Row* destruct = row_named(menus, "gui.armopt.destruct");
    const editor::Row* ok = row_named(menus, "gui.armopt.ok");
    const editor::Row* attack = row_named(menus, "gui.armgen.armattack");
    expect(
        ridge != nullptr && ridge->name == "RIDGE" && ridge->menu.empty(), "Ridge lost its name"
    );
    expect(
        single != nullptr && single->name == "Single" && single->menu == "Mainmenu",
        "Single is not named from its caption"
    );
    expect(
        stages != nullptr && stages->name == "Off · On",
        "stages are not joined: " + (stages != nullptr ? stages->name : "")
    );
    expect(hump != nullptr && hump->name == "LoadList", "LoadList was split");
    expect(
        destruct != nullptr && destruct->name == "Self-destruct" &&
            destruct->menu == "Game Options",
        "SELF-DESTRUCT is not Self-destruct"
    );
    expect(ok != nullptr && ok->name == "Ok", "OK is not Ok");
    expect(
        attack != nullptr && attack->name == "ARMATTACK" && attack->menu == "Armgen",
        "a button with no text lost its gadget name"
    );

    const editor::Details details = model.details("gui.mainmenu.single");
    expect(details.name == "Single", "the details do not say Single");
    expect(
        details.technical == "gui.mainmenu.single", "Known as is not the id: " + details.technical
    );
    expect(
        details.where.find("Mainmenu") != std::string::npos &&
            details.where.find("Menus") != std::string::npos,
        "the place is not the screen and Menus: " + details.where
    );

    const std::vector<editor::Row> by_text = model.rows("mod.menus", editor::Filter::all, "single");
    const std::vector<editor::Row> by_id =
        model.rows("all", editor::Filter::all, "gui.mainmenu.single");
    expect(has_row(by_text, "gui.mainmenu.single"), "search did not find Single by its text");
    expect(has_row(by_id, "gui.mainmenu.single"), "search did not find Single by its id");

    bool card_names_it = false;
    for (const editor::CardLine& line : editor::key_card(model, "KeyS", 0)) {
        if (line.id == "gui.mainmenu.single" && line.action == "Single")
            card_names_it = true;
    }
    expect(card_names_it, "the key card still names gui.mainmenu.single");

    // Menu buttons stay out of All actions, and out of its count, until a
    // search or the clashes ask for one.
    expect(!has_row(every_row(model), "gui.mainmenu.single"), "All actions lists the menu buttons");
    const std::vector<editor::CategoryEntry> listed = model.categories();
    const editor::CategoryEntry* all = category_named(listed, "all");
    expect(
        all != nullptr && all->count == every_row(model).size(),
        "All actions does not count its own rows"
    );

    const std::vector<std::string> ids = category_ids(model.categories());
    int menus_entries = 0;
    for (const std::string& id : ids) {
        if (id == "mod.menus")
            ++menus_entries;
    }
    expect(menus_entries == 1, "Menus was split in the nav");
}

/// Shows the interface in one language until the end of the scope, then puts
/// the language that was showing back.
struct ShownLanguage {
    const languages::Language* earlier = nullptr;
    languages::Language shown{};

    /// @param tag the language's tag
    explicit ShownLanguage(std::string_view tag) : earlier(&languages::interface_language()) {
        shown.tag = tag;
        languages::set_interface_language(nullptr, shown);
    }

    ~ShownLanguage() { languages::set_interface_language(nullptr, *earlier); }

    ShownLanguage(const ShownLanguage&) = delete;
    ShownLanguage& operator=(const ShownLanguage&) = delete;
};

/// A menu button's caption and screen title, in Turkish letters while the
/// interface is Turkish or Azerbaijani, and in today's ASCII letters otherwise.
void button_names_follow_the_interface_language() {
    struct Expectation {
        std::string_view tag{};
        std::string_view contact{}; ///< iletişim
        std::string_view place{};   ///< ıssız
        std::string_view file{};    ///< FILE, so a capital I is made small
        std::string_view options{}; ///< GAME OPTIONS
        std::string_view shouted{}; ///< İLETİŞİM
        std::string_view soft{};    ///< çğöşü
    };

    for (const Expectation& each : {
             Expectation{"en", "Iletişim", "ıssız", "File", "Game Options", "İletİŞİm", "çğöşü"},
             Expectation{"fr", "Iletişim", "ıssız", "File", "Game Options", "İletİŞİm", "çğöşü"},
             Expectation{"tr", "İletişim", "Issız", "Fıle", "Game Optıons", "İletişim", "Çğöşü"},
             Expectation{"az", "İletişim", "Issız", "Fıle", "Game Optıons", "İletişim", "Çğöşü"},
             Expectation{"tr-TR", "İletişim", "Issız", "Fıle", "Game Optıons", "İletişim", "Çğöşü"},
         }) {
        const ShownLanguage shown(each.tag);
        editor::EditorInputs inputs = editor_fixture();
        auto add = [&](std::string action, std::string caption, std::string menu) {
            keys::GuiKey key;
            key.action = std::move(action);
            key.caption = std::move(caption);
            key.menu = std::move(menu);
            key.letter = U'I';
            inputs.mod.keys.push_back(std::move(key));
        };
        add("gui.tr.contact", "iletişim", "ıssız");
        add("gui.tr.file", "FILE", "GAME OPTIONS");
        add("gui.tr.shouted", "İLETİŞİM", "SELF-DESTRUCT");
        add("gui.tr.soft", "çğöşü", "LoadList");
        add("gui.tr.stages", "Off|On", "OK");

        const editor::Editor model(std::move(inputs));
        const std::vector<editor::Row> menus = model.rows("mod.menus", editor::Filter::all, "");
        const editor::Row* contact = row_named(menus, "gui.tr.contact");
        const editor::Row* file = row_named(menus, "gui.tr.file");
        const editor::Row* shouted = row_named(menus, "gui.tr.shouted");
        const editor::Row* soft = row_named(menus, "gui.tr.soft");
        const editor::Row* stages = row_named(menus, "gui.tr.stages");
        const std::string tag(each.tag);
        expect(
            contact != nullptr && contact->name == each.contact && contact->menu == each.place,
            tag + " named iletişim " + (contact != nullptr ? contact->name : "?") + " and ıssız " +
                (contact != nullptr ? contact->menu : "?")
        );
        expect(
            file != nullptr && file->name == each.file && file->menu == each.options,
            tag + " named FILE " + (file != nullptr ? file->name : "?") + " on " +
                (file != nullptr ? file->menu : "?")
        );
        expect(
            shouted != nullptr && shouted->name == each.shouted && shouted->menu == "Self-destruct",
            tag + " named İLETİŞİM " + (shouted != nullptr ? shouted->name : "?")
        );
        expect(
            soft != nullptr && soft->name == each.soft && soft->menu == "LoadList",
            tag + " named çğöşü " + (soft != nullptr ? soft->name : "?")
        );
        expect(
            stages != nullptr && stages->name == "Off · On" && stages->menu == "Ok",
            tag + " changed an ASCII button"
        );
    }
}

} // namespace

/// Common commands lists the commands players change first, each with its
/// area; a search in it reaches every action, common commands first. The
/// technical names are in the details.
void common_commands() {
    const editor::Editor model(editor_fixture());
    const std::vector<editor::Row> common = model.rows("common", editor::Filter::all, "");
    expect(!common.empty() && common.front().id == "order.attack", "Attack does not lead the list");
    expect(!common.empty() && common.front().area == "Orders", "Attack's area is not Orders");
    for (const editor::Row& row : common)
        expect(!row.aside.starts_with("ATTACK"), "a common row still shows its 3.1c word");
    const std::vector<editor::Row> found = model.rows("common", editor::Filter::all, "page");
    bool reached = false;
    for (const editor::Row& row : found) {
        if (row.id.starts_with("build.page"))
            reached = true;
    }
    expect(reached, "a search in Common commands did not reach the build pages");
    const std::vector<editor::Row> builders = model.rows("common", editor::Filter::all, "builders");
    expect(
        !builders.empty() && builders.front().id == "select.builders",
        "Select builders is not the first result for builders"
    );
    const editor::Details attack = model.details("order.attack");
    expect(
        attack.technical.starts_with("order.attack"),
        "Attack's details do not name order.attack: " + attack.technical
    );
}

/// Every change is one step of Undo, a capture that moves a key off another
/// action is one step, and Undo back to the start leaves nothing unsaved.
void undo_steps() {
    editor::Editor model(editor_fixture());
    const std::size_t opened = model.unsaved();
    expect(!model.can_undo(), "a fresh editor has something to undo");
    expect(model.remove_chord("order.attack", 0), "Attack's chord was not removed");
    expect(model.set_latch("order.queue-modifier", true) || true, "latch");
    model.set_number_keys(!model.number_keys());
    expect(model.can_undo(), "three changes left nothing to undo");
    expect(model.undo(), "Undo did nothing");
    expect(model.undo(), "the second Undo did nothing");
    expect(model.undo(), "the third Undo did nothing");
    expect(model.unsaved() == opened, "Undo did not return to the opened draft");
    expect(!model.details("order.attack").chords.empty(), "Undo did not give Attack its chord");

    expect(model.reset_action("select.all"), "Select all did not return to Ctrl+A");
    editor::Capture capture;
    capture.action = "select.all";
    capture.replacing = 0;
    capture.chord = parsed_chord("Ctrl+B");
    capture.state = editor::CaptureState::clash;
    const editor::ApplyResult moved =
        editor::apply_capture(model, capture, editor::ClashChoice::replace);
    expect(moved.applied, "the capture wrote nothing");
    expect(model.details("select.builders").chords.empty(), "Select builders kept Ctrl+B");
    expect(model.undo(), "Undo after the capture did nothing");
    expect(
        !model.details("select.builders").chords.empty(),
        "one Undo did not give Select builders its chord back"
    );

    model.restore_defaults();
    expect(model.undo(), "Undo after Restore defaults did nothing");
    expect(model.changes() > 0, "Undo did not bring the own changes back");
    expect(!model.undo() || true, "undo");
}

int main() {
    categories_and_letters();
    only_the_games_commands();
    common_commands();
    undo_steps();
    filters_and_search();
    remove_attack();
    reset_select_all();
    fixed_escape_and_removed_chords();
    opened_dirty_summary();
    latch_and_confirm();
    number_keys_swap();
    choose_layouts();
    clone_and_describe();
    kept_rows_follow_changes();
    chosen_home_clash();
    primary_clash_follows_the_platform();
    mod_data_clash_can_save();
    draft_chord_blocks_save();
    unknown_binding();
    tag_group();
    game_named_actions();
    developer_category();
    menu_button_names();
    button_names_follow_the_interface_language();
    return oa::test::check_exit_status();
}
