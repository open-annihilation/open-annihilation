// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every command the key editor offers in Total Annihilation is one the game
// answers. The key tables record what the running game did with a key, a
// button or a turn (native-key-table and its companions play them). A command
// they show no effect for has to be asked for by name in the code that reads
// the keys.
//
// app-action-use SOURCE-DIRECTORY

#include "action_use.hpp"

#include "oa/data/input_actions/actions.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_editor/model.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace actions = oa::data::input_actions;
namespace editor = oa::ui::key_editor;
namespace fs = std::filesystem;
namespace keys = oa::ui::key_bindings;

/// What works a command: a key, a mouse button or a turn of the wheel.
enum class By { key, button, wheel };

std::string text_of(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

/// The commands a played row changed something for, with what worked them.
std::set<std::pair<std::string, By>> observed(const fs::path& tables) {
    std::set<std::pair<std::string, By>> found;
    for (const char* name : {"base.tsv", "hacks.tsv", "new-actions/new-actions.tsv"}) {
        std::istringstream rows(text_of(tables / name));
        for (std::string line; std::getline(rows, line);) {
            std::vector<std::string> cells;
            std::istringstream row(line);
            for (std::string cell; std::getline(row, cell, '\t');)
                cells.push_back(cell);
            if (cells.size() != 4 || cells[0] == "row" || cells[3] == "none")
                continue;
            const std::string_view input = cells[2];
            const By by = input.starts_with("key") || input.starts_with("hold") ? By::key
                          : input.starts_with("wheel")                          ? By::wheel
                                                                                : By::button;
            found.emplace(cells[0].substr(0, cells[0].find(':')), by);
        }
    }
    return found;
}

/// The code that reads the player's keys and buttons, without the checks,
/// which press them, and the hook, which this test is about.
std::vector<std::string> readers(const fs::path& source) {
    std::vector<fs::path> files{
        source / "src/totala/app/console_actions.cpp",
        source / "src/ui/oa-layer/src/oa_layer.cpp",
        source / "src/ui/oa-layer/src/library_screen.cpp",
        source / "src/ui/key-bindings/src/pointer_keys.cpp",
        source / "src/app/shell/src/battle_camera_roles.cpp",
    };
    for (const auto& entry : fs::directory_iterator(source / "src/totala/app")) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with("runtime") && name.ends_with(".cpp") &&
            name.find("_check") == std::string::npos && name.find("_test") == std::string::npos &&
            name != "runtime_game_surface.cpp")
            files.push_back(entry.path());
    }
    std::vector<std::string> texts;
    for (const fs::path& file : files) {
        texts.push_back(text_of(file));
        OA_CHECK(!texts.back().empty());
    }
    return texts;
}

/// Reports whether the readers ask for a command: by its id, by its id up to
/// the number, or by the order panel button it presses.
bool read(const std::vector<std::string>& texts, const actions::Action& action) {
    if (!action.gadget.empty())
        return true;
    std::string stem(action.id);
    while (!stem.empty() && std::isdigit(static_cast<unsigned char>(stem.back())) != 0)
        stem.pop_back();
    return std::ranges::any_of(texts, [&](const std::string& text) {
        return text.find('"' + std::string(action.id) + '"') != std::string::npos ||
               (stem != action.id && text.find('"' + stem + '"') != std::string::npos);
    });
}

/// Everything Total Annihilation can offer: every hack and Developer Mode on.
editor::EditorInputs everything() {
    editor::EditorInputs inputs;
    inputs.developer_mode = true;
    for (const auto hack : actions::hack_ids())
        inputs.hacks_on.emplace_back(hack);
    inputs.action_use = [](void*, std::string_view id) { return oa::app::action_use(id); };
    return inputs;
}

keys::Chord chord_of(const char* text) {
    keys::ChordError error;
    const auto chord = keys::parse_chord(text, error);
    OA_CHECK(chord.has_value());
    return chord.value_or(keys::Chord{});
}

void every_offer_is_answered(const fs::path& source) {
    const auto played = observed(source / "src/totala/app/key-table");
    const auto texts = readers(source);
    OA_CHECK(played.size() > 100);
    const editor::Editor stock(everything());
    std::size_t offered = 0;
    std::size_t effects = 0;
    for (const auto& row : stock.rows("all", editor::Filter::all, "")) {
        const auto* action = actions::find(row.id);
        if (row.read_only || action == nullptr)
            continue;
        ++offered;
        // What the editor takes for the command is what has to work it.
        bool taken = false;
        bool answered = true;
        for (const auto& [text, by] :
             {std::pair{action->kind == actions::Kind::modifier ? "Shift" : "J", By::key},
              std::pair{"MouseBack", By::button},
              std::pair{"WheelUp", By::wheel}}) {
            editor::Editor draft(stock);
            std::vector<keys::Chord> chords{chord_of(text)};
            for (const auto& held : stock.details(row.id).chords)
                if (held.fixed)
                    chords.push_back(held.chord);
            if (!draft.set_chords(row.id, std::move(chords)))
                continue;
            taken = true;
            const bool device =
                action->kind == actions::Kind::pointer || action->kind == actions::Kind::wheel;
            // The readers of a mouse or wheel command look at no key.
            const bool named = read(texts, *action) && !(device && by == By::key);
            const bool seen = played.contains({row.id, by});
            effects += seen ? 1 : 0;
            // A command a key works may take a button or a turn as well.
            answered = answered && (seen || named || (!device && by != By::key));
        }
        if (!taken || !answered)
            std::fprintf(stderr, "%s is offered and nothing answers it\n", row.id.c_str());
        OA_CHECK(taken && answered);
    }
    std::printf("%zu commands offered, %zu with an effect on record\n", offered, effects);
    OA_CHECK(offered > 250);
}

/// The two double clicks on the map take a mouse button, clash as other
/// commands do and come back from a pasted layout.
void map_gestures() {
    const editor::Editor stock(everything());
    for (const char* id : {"megamap.jump", "pointer.select-type-on-screen"}) {
        editor::Editor draft(stock);
        OA_CHECK(!stock.details(id).id.empty());
        OA_CHECK(!draft.set_chords(id, {chord_of("J")}));
        OA_CHECK(!draft.set_chords(id, {chord_of("WheelUp")}));
        OA_CHECK(draft.set_chords(id, {chord_of("MouseBack:double")}));
        const bool listed =
            std::ranges::any_of(editor::mouse_table(draft, draft.scheme()), [&](const auto& row) {
                return row.action == id;
            });
        OA_CHECK(listed);

        const std::string text = "# oakeys bindings, base oa-default\n" + std::string(id) +
                                 ": [\"MouseBack:double\", J]\n";
        editor::Editor pasted(stock);
        const auto preview = editor::paste_preview(
            pasted, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}
        );
        OA_CHECK(preview.rows.size() == 1 && preview.changes == 1);
        // The key is left out, and the player is told.
        OA_CHECK(preview.problems.size() == 1);
        editor::apply_paste(pasted, preview);
        const auto chords = pasted.details(id).chords;
        OA_CHECK(chords.size() == 1 && chords.front().chord == chord_of("MouseBack:double"));
    }
    // Another command of the map on the same double click meets it.
    keys::Layout own;
    for (const char* id : {"pointer.select-type-on-screen", "pointer.pan"})
        own.bindings.push_back({.action = id, .chords = {chord_of("MouseBack:double")}});
    const auto inputs = everything();
    keys::ResolveInput input;
    input.action_use = inputs.action_use;
    input.hacks_on = inputs.hacks_on;
    input.own = &own;
    OA_CHECK(std::ranges::any_of(keys::shadows(keys::resolve(input), input), [](const auto& one) {
        return one.winner == "pointer.select-type-on-screen" && one.shadowed == "pointer.pan";
    }));
}

/// A saved layout that gives Select a key loads, keeps it through other
/// edits, and takes no second one.
void a_saved_key_stays() {
    auto inputs = everything();
    inputs.own.bindings.push_back(
        {.action = "pointer.select", .chords = {chord_of("J"), chord_of("MouseLeft")}}
    );
    editor::Editor saved(std::move(inputs));
    OA_CHECK(saved.details("pointer.select").chords.size() == 2);
    OA_CHECK(!saved.set_chords("pointer.select", {chord_of("J"), chord_of("K")}));
    OA_CHECK(saved.set_chords("pointer.select", {chord_of("J"), chord_of("MouseBack")}));
    OA_CHECK(saved.set_chords("pointer.select", {chord_of("MouseLeft")}));
    OA_CHECK(!saved.set_chords("pointer.select", {chord_of("J")}));
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    every_offer_is_answered(argv[1]);
    map_gestures();
    a_saved_key_stays();
    return oa::test::check_exit_status();
}
