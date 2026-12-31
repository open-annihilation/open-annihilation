// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every command the key editor offers in Total Annihilation is one the game
// answers, in each pointer scheme. The key tables record what the running game
// did with a key, a button or a turn (native-key-table and its companions play
// them). A mouse or wheel command passes only when a layout moved it and the
// game answered it there, and no longer where it was. Another command the
// tables show no effect for has to be asked for by name in the code that reads
// the keys.
//
// app-action-use SOURCE-DIRECTORY

#include "action_use.hpp"

#include "oa/data/input_actions/actions.hpp"
#include "oa/formats/oakeys/manifest.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/layout_file.hpp"
#include "oa/ui/key_editor/model.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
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
    std::ifstream file(path); // As text, since a checkout may end its lines with CRLF.
    return {std::istreambuf_iterator<char>(file), {}};
}

/// The parts of a line between a mark.
std::vector<std::string> cells_of(const std::string& line, char mark) {
    std::vector<std::string> cells;
    std::istringstream row(line);
    for (std::string cell; std::getline(row, cell, mark);)
        cells.push_back(cell);
    return cells;
}

keys::Chord chord_of(const std::string& text) {
    keys::ChordError error;
    const auto chord = keys::parse_chord(text, error);
    OA_CHECK(chord.has_value());
    return chord.value_or(keys::Chord{});
}

/// The commands a played row changed something for, with what worked them.
std::set<std::pair<std::string, By>> observed(const fs::path& tables) {
    std::set<std::pair<std::string, By>> found;
    for (const char* name : {"base.tsv", "hacks.tsv", "new-actions/new-actions.tsv"}) {
        std::istringstream rows(text_of(tables / name));
        for (std::string line; std::getline(rows, line);) {
            const auto cells = cells_of(line, '\t');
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

/// The chord a table's button, drag or wheel row plays.
///
/// @param input the row's input
/// @return the chord, or nothing for a key's row and an edge of the screen
std::optional<keys::Chord> played_chord(const std::string& input) {
    const auto words = cells_of(input, ' ');
    if (words.size() < 3 || words[2].starts_with("edge-"))
        return std::nullopt;
    std::string trigger;
    if (words[0] == "wheel")
        trigger = words[1] == "up" ? "WheelUp" : "WheelDown";
    else if (words[1] == "six" || words[1] == "seven")
        trigger = words[1] == "six" ? "Mouse6" : "Mouse7";
    else if (words[0] == "button" || words[0] == "drag")
        trigger =
            "Mouse" +
            std::string(
                1, static_cast<char>(std::toupper(static_cast<unsigned char>(words[1].front())))
            ) +
            words[1].substr(1);
    else
        return std::nullopt;
    std::string held;
    for (std::size_t at = 3; at < words.size(); ++at) {
        if (words[at] == "ctrl")
            held += "Ctrl+";
        else if (words[at] == "alt")
            held += "Alt+";
        else if (words[at] == "shift")
            held += "Shift+";
        else if (words[at] == "clicks=2")
            trigger += ":double";
    }
    return chord_of(held + trigger);
}

/// What the tables under a layout of their own show of the mouse and wheel
/// commands, in one pointer scheme.
struct Moved {
    std::set<std::string> answers; ///< they answered a chord the default does not give them
    std::set<std::string> stays;   ///< they still answered a default chord the layout took away
    std::set<std::string> stops;   ///< a default chord the layout took away did nothing
};

/// Reads the tables played with a layout that moves mouse commands.
///
/// @param tables the folder of the key tables
/// @param scheme the pointer scheme
/// @return what they show
Moved moved_commands(const fs::path& tables, keys::PointerScheme scheme) {
    const std::string other = scheme == keys::PointerScheme::left_click ? "interface=right-click"
                                                                        : "interface=left-click";
    Moved shown;
    for (const auto& [folder, name] :
         {std::pair{"swapped-buttons", "swapped-buttons.tsv"},
          std::pair{"minimap-buttons", "minimap-buttons.tsv"},
          std::pair{"moved-mouse", "moved-mouse.tsv"},
          std::pair{"moved-mouse", "hacks.tsv"}}) {
        oa::formats::oakeys::Manifest manifest;
        keys::Layout layout;
        std::vector<oa::formats::oakeys::Problem> faults;
        std::vector<keys::LayoutProblem> problems;
        const std::string text = text_of(tables / folder / "oakeys.yaml");
        OA_CHECK(
            oa::formats::oakeys::read_manifest(
                {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, manifest, faults
            )
        );
        OA_CHECK(keys::layout_from_manifest(manifest, nullptr, layout, problems));
        std::istringstream rows(text_of(tables / folder / name));
        for (std::string line; std::getline(rows, line);) {
            const auto cells = cells_of(line, '\t');
            if (cells.size() != 4 || cells[0] == "row" || cells[1].find(other) != std::string::npos)
                continue;
            const std::string id = cells[0].substr(0, cells[0].find(':'));
            const auto* action = actions::find(id);
            const auto chord = played_chord(cells[2]);
            const auto bound = std::ranges::find_if(layout.bindings, [&](const auto& binding) {
                return binding.action == id;
            });
            if (action == nullptr || !chord || bound == layout.bindings.end())
                continue;
            // The row's chord is one the layout gives the command, with any
            // other modifier held as well.
            const auto same_trigger = [&](const keys::Chord& one) {
                return one.kind == chord->kind && one.button == chord->button &&
                       one.wheel == chord->wheel;
            };
            const bool given = std::ranges::any_of(bound->chords, [&](const keys::Chord& one) {
                return same_trigger(one) && one.gesture == chord->gesture &&
                       (one.modifiers & chord->modifiers) == one.modifiers;
            });
            auto defaults = action->defaults;
            if (scheme == keys::PointerScheme::left_click && !action->left_click_default.empty())
                defaults = {&action->left_click_default, 1};
            const bool stock = std::ranges::any_of(defaults, [&](std::string_view text) {
                const auto one = chord_of(std::string(text));
                return action->kind == actions::Kind::wheel ? one == *chord : same_trigger(one);
            });
            // The left button is the one a command without a default would
            // answer on by mistake: the select button's.
            const bool left = action->defaults.empty() && chord->button == 1;
            // On the button the layout gives Select or Command, a command
            // may only have followed that one.
            const bool followed = std::ranges::any_of(layout.bindings, [&](const auto& binding) {
                return (binding.action == "pointer.select" ||
                        binding.action == "pointer.command") &&
                       binding.action != id && std::ranges::any_of(binding.chords, same_trigger);
            });
            const bool effect = cells[3] != "none";
            if (id == "pointer.command" && given && effect)
                OA_CHECK(cells[3].starts_with("order="));
            if (given && !stock && !left && !followed && effect)
                shown.answers.insert(id);
            // An `:old` row plays the button the default gives the command.
            if (!given && (stock || left) && cells[0].find(":old") != std::string::npos)
                (effect ? shown.stays : shown.stops).insert(id);
        }
    }
    return shown;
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
    for (const auto& entry : fs::directory_iterator(source / "src/app/brain-lab-desk/src"))
        files.push_back(entry.path());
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

/// Everything Total Annihilation can offer: Developer Mode and, unless they
/// are left out, every hack on. A hack's command takes the place of one of the
/// game's own.
editor::EditorInputs
everything(keys::PointerScheme scheme = keys::PointerScheme::right_click, bool hacks = true) {
    editor::EditorInputs inputs;
    inputs.scheme = scheme;
    inputs.developer_mode = true;
    if (hacks)
        for (const auto hack : actions::hack_ids())
            inputs.hacks_on.emplace_back(hack);
    inputs.action_use = [](void*, std::string_view id, keys::PointerScheme used) {
        return oa::app::action_use(id, used);
    };
    return inputs;
}

void every_offer_is_answered(const fs::path& source, keys::PointerScheme scheme, bool hacks) {
    const auto played = observed(source / "src/totala/app/key-table");
    const Moved moved = moved_commands(source / "src/totala/app/key-table", scheme);
    const auto texts = readers(source);
    OA_CHECK(played.size() > 100);
    const editor::Editor stock(everything(scheme, hacks));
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
            // A mouse or wheel command has to answer where a layout put it,
            // and no longer where the default has it. The name in the code is
            // no proof: a reader may take the default button for it.
            // No building of the game's own turns with Rotate wheel.
            if ((action->kind == actions::Kind::pointer || action->kind == actions::Kind::wheel) &&
                row.id != "build.rotate-wheel") {
                answered = answered && by != By::key && moved.answers.contains(row.id) &&
                           moved.stops.contains(row.id) && !moved.stays.contains(row.id);
                ++effects;
                continue;
            }
            const bool seen = played.contains({row.id, by});
            effects += seen ? 1 : 0;
            // A command a key works may take a button or a turn as well.
            answered = answered && (seen || by != By::key || read(texts, *action));
        }
        if (!taken || !answered)
            std::fprintf(stderr, "%s is offered and nothing answers it\n", row.id.c_str());
        OA_CHECK(taken && answered);
    }
    std::printf("%zu commands offered, %zu with an effect on record\n", offered, effects);
    OA_CHECK(offered > (hacks ? 250 : 200));
}

/// Mouse look is offered in the left-click interface alone: in the right-click
/// one no button starts it.
void mouse_look_where_it_works() {
    const auto offered = [](const editor::Editor& model) {
        return std::ranges::any_of(model.rows("all", editor::Filter::all, ""), [](const auto& row) {
            return row.id == "pointer.mouse-look";
        });
    };
    editor::Editor model(everything());
    OA_CHECK(!offered(model));
    model.set_scheme(keys::PointerScheme::left_click);
    OA_CHECK(offered(model));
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
    for (const bool hacks : {true, false}) {
        every_offer_is_answered(argv[1], keys::PointerScheme::right_click, hacks);
        every_offer_is_answered(argv[1], keys::PointerScheme::left_click, hacks);
    }
    mouse_look_where_it_works();
    map_gestures();
    a_saved_key_stays();
    return oa::test::check_exit_status();
}
