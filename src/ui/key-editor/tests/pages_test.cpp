// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The three pages of Keys in the bundled fonts, in English and in French, on
// windows of 640x480, 1920x1080 and 2560x1080 at interface sizes of 100% and
// 200%: no line of text meets another, a key, a button or the footer; no
// words are cut; every category has one line and one mark; the lists show
// whole rows however far they are scrolled; the keyboard is as wide as its
// page and Esc and Pause are whole; and the mouse table says what a double
// click does.
//
// oa-ui-key-editor-pages-test INTERFACE_TDF

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "oa/ui/key_editor/screen.hpp"
#include "oa/ui/kit/keys.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "screen_fixture.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

namespace kit = oa::ui::kit;
namespace editor = oa::ui::key_editor;
namespace keys = oa::ui::key_bindings;
namespace languages = oa::data::languages;
namespace text_font = oa::platform::text_font;
using key_editor_fixture::has_room;

/// One window a page is laid out for.
struct Window {
    int32_t width{};         ///< its width, in pixels
    int32_t height{};        ///< its height, in pixels
    int32_t scale_percent{}; ///< the scale the interface size gives there
};

/// The windows the pages are read on. A 640x480 window stays at 100% at any
/// interface size: its dialog would not fit twice as large.
constexpr Window windows[] = {
    {640, 480, 100},
    {1920, 1080, 100},
    {1920, 1080, 150},
    {1920, 1080, 200},
    {2560, 1080, 100},
    {2560, 1080, 200},
};

/// The editor as Kingdoms opens it: no mod named, tags, and more menu
/// buttons than there are other actions.
///
/// @return the editor
editor::Editor crowded_editor() {
    editor::EditorInputs inputs;
    inputs.keyboard = keys::KeyboardMap::us();
    inputs.scheme = keys::PointerScheme::left_click;
    inputs.hacks_on = {"ui.megamap", "ui.whiteboard"};
    inputs.developer_mode = true;
    // Kingdoms' tags and its names for them.
    namespace words = editor::words;
    static constexpr editor::ActionWords own[] = {
        {"order.dgun", words::special_weapon, words::special_weapon_does},
        {"select.tag-attack", words::select_attackers},
        {"select.tag-ballistic", words::select_ballistic},
        {"select.tag-boat", words::select_boats},
        {"select.tag-builder", words::select_builder_units},
        {"select.tag-factory", words::select_factory_units},
        {"select.tag-fly", words::select_flying},
        {"select.tag-magic", words::select_magic},
        {"select.tag-melee", words::select_melee},
        {"select.tag-monarch", words::select_monarch},
        {"select.tag-naval", words::select_naval},
        {"select.tag-troops", words::select_troops},
    };
    inputs.text.actions = own;
    inputs.mod.tags = {
        "ATTACK",
        "BALLISTIC",
        "BOAT",
        "BUILDER",
        "FACTORY",
        "FLY",
        "MAGIC",
        "MELEE",
        "Monarch",
        "NAVAL",
        "TROOPS"
    };
    for (int number = 0; number < 150; ++number) {
        keys::GuiKey key;
        key.action = "gui.screen.button-" + std::to_string(number);
        key.caption = "Button " + std::to_string(number);
        key.menu = "Screen";
        key.letter = U'B';
        inputs.mod.keys.push_back(std::move(key));
    }
    // Kingdoms gives an order a second chord with Shift.
    keys::LayoutBinding attack = key_editor_fixture::binding_of("order.attack", "Shift+A");
    attack.chords.push_back(key_editor_fixture::parsed_chord("A"));
    inputs.own.bindings.push_back(std::move(attack));
    // And most tags one that adds to the selection.
    for (const auto& [tag, letter] :
         {std::pair{"ballistic", "R"},
          {"builder", "B"},
          {"factory", "F"},
          {"magic", "G"},
          {"melee", "E"}}) {
        keys::LayoutBinding both = key_editor_fixture::binding_of(
            std::string("select.tag-") + tag, std::string("Ctrl+") + letter
        );
        both.chords.push_back(
            key_editor_fixture::parsed_chord(std::string("Ctrl+Shift+") + letter)
        );
        inputs.own.bindings.push_back(std::move(both));
    }
    inputs.text.shown = [](void*, std::string_view english) {
        return std::string(languages::interface_text(english));
    };
    return editor::Editor(std::move(inputs));
}

/// The part of a text item its letters take: from the top of a tall letter
/// to the foot of a tail, about the capitals its rectangle centres.
///
/// @param item the text
/// @param fonts the fonts, in the modern look
/// @return the letters' rectangle, in points
kit::Rect letters_of(const kit::Item& item, const kit::Fonts& fonts) {
    const kit::Metrics& metrics = kit::metrics_of(fonts.size_class);
    const int32_t size =
        item.font == kit::FontRole::regular ? metrics.label_size : metrics.small_size;
    const int32_t width = kit::text_width(fonts, item.font, item.text);
    int32_t x = item.rect.x;
    if (item.align == kit::Align::centre)
        x += (item.rect.width - width) / 2;
    else if (item.align == kit::Align::right)
        x += item.rect.width - width;
    const int32_t middle = item.rect.y * 2 + item.rect.height;
    // The tallest letter stands 39 hundredths of the size over the middle of
    // a capital, and a tail hangs 55 under it.
    const int32_t top = (middle * 50 - size * 39 + 50) / 100;
    const int32_t foot = (middle * 50 + size * 55) / 100;
    return {x, top, width, foot - top};
}

/// Lists what covers or cuts a line of text: another line, a part drawn
/// after it that does not hold it, and an ellipsis.
///
/// @param list the display list
/// @param fonts the fonts it was laid out in
/// @return a line for each problem
std::vector<std::string> unreadable_lines(const kit::DisplayList& list, const kit::Fonts& fonts) {
    std::vector<std::string> problems;
    const auto meet = [](const kit::Rect& one, const kit::Rect& other) {
        return has_room(kit::intersect(one, other));
    };
    for (std::size_t at = 0; at < list.items.size(); ++at) {
        const kit::Item& item = list.items[at];
        // A part's own words are fitted to it, with an ellipsis where they
        // are too long.
        std::string fitted;
        if (const auto* button = std::get_if<kit::ButtonLook>(&item.look))
            fitted = button->caption;
        else if (const auto* pill = std::get_if<kit::PillLook>(&item.look))
            fitted = pill->text;
        else if (const auto* choice = std::get_if<kit::ChoiceLook>(&item.look))
            fitted = choice->text;
        if (fitted.ends_with("..."))
            problems.push_back("\"" + fitted + "\" is cut");
        if (item.role != kit::Role::text || item.text.empty())
            continue;
        const kit::Rect letters = letters_of(item, fonts);
        if (item.text.ends_with("..."))
            problems.push_back("\"" + item.text + "\" is cut");
        for (std::size_t later = at + 1; later < list.items.size(); ++later) {
            const kit::Item& other = list.items[later];
            const bool words = other.role == kit::Role::text;
            const bool covers =
                other.role == kit::Role::fill || other.role == kit::Role::button ||
                other.role == kit::Role::keycap || other.role == kit::Role::chord_chip ||
                other.role == kit::Role::pill || other.role == kit::Role::field ||
                other.role == kit::Role::choice || other.role == kit::Role::keyboard;
            if (words && !other.text.empty() && meet(letters, letters_of(other, fonts)))
                problems.push_back("\"" + item.text + "\" meets \"" + other.text + "\"");
            if (covers && meet(letters, other.rect))
                problems.push_back("\"" + item.text + "\" is covered by a part drawn after it");
        }
        // A part drawn before a line holds the whole of it, or none.
        for (std::size_t earlier = 0; earlier < at; ++earlier) {
            const kit::Item& other = list.items[earlier];
            if (other.role != kit::Role::keycap && other.role != kit::Role::chord_chip &&
                other.role != kit::Role::button)
                continue;
            if (meet(letters, other.rect) && !kit::wholly_in(item.rect, other.rect))
                problems.push_back("\"" + item.text + "\" lies over the edge of a key");
        }
    }
    return problems;
}

/// Lists the rows whose name runs under their keys.
///
/// @param list the display list
/// @param fonts the fonts it was laid out in
/// @return a line for each
std::vector<std::string> covered_names(const kit::DisplayList& list, const kit::Fonts& fonts) {
    std::vector<std::string> problems;
    const kit::Metrics& metrics = kit::metrics_of(fonts.size_class);
    for (const kit::Item& row : list.items) {
        const auto* look = std::get_if<kit::ListRowLook>(&row.look);
        if (look == nullptr)
            continue;
        const int32_t end = row.rect.x + metrics.list_row_inset + look->lead +
                            kit::text_width(fonts, kit::FontRole::regular, look->title);
        for (const kit::Item& chip : list.items) {
            if (chip.role == kit::Role::chord_chip && kit::wholly_in(chip.rect, row.rect) &&
                chip.rect.x < end)
                problems.push_back("\"" + look->title + "\" runs under its keys");
        }
    }
    return problems;
}

/// Prints each problem and fails the check when there are any.
///
/// @param problems the problems
/// @param where the page they belong to
void expect_none(const std::vector<std::string>& problems, const std::string& where) {
    for (const std::string& problem : problems)
        std::fprintf(stderr, "%s: %s\n", where.c_str(), problem.c_str());
    OA_CHECK(problems.empty());
}

/// Lists the rows of a list that are cut, and a list that does not end on a
/// whole row.
///
/// @param list the display list
/// @param first what the names of the rows start with
/// @param port the list's control; its rows lie inside it
/// @return a line for each
std::vector<std::string>
cut_rows(const kit::DisplayList& list, std::string_view first, std::string_view port) {
    std::vector<std::string> problems;
    const kit::Control* view = kit::control_of(list, kit::control_named(list, port));
    if (view == nullptr)
        return {std::string(port) + " is not shown"};
    int32_t row_h = 0;
    for (const kit::Control& control : list.controls) {
        if (!std::string_view(control.name).starts_with(first))
            continue;
        row_h = control.rect.height;
        if (!kit::wholly_in(control.rect, view->rect))
            problems.push_back(control.name + " leaves its list");
    }
    if (row_h == 0)
        return {"no row of " + std::string(first)};
    if (view->rect.height % row_h != 0)
        problems.push_back(std::string(port) + " ends in the middle of a row");
    for (const kit::Item& item : list.items) {
        if (item.role == kit::Role::list_row && kit::wholly_in(item.rect, view->rect) &&
            item.rect.height != row_h)
            problems.push_back("a row is " + std::to_string(item.rect.height) + " points high");
    }
    return problems;
}

/// The Commands page: whole rows at both ends of the list, and at Large a
/// nav of one line and one mark a category.
///
/// @param model the editor
/// @param frame the frame
/// @param fonts the fonts
/// @param where the case
void commands_page(
    const editor::Editor& model,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    const std::string& where
) {
    const std::vector<editor::CategoryEntry> categories = model.categories();
    std::vector<std::string> met;
    for (const editor::CategoryEntry& category : categories) {
        if (category.id.starts_with("heading."))
            continue;
        editor::ScreenState state;
        state.category = category.id;
        state.selected = "order.attack";
        // Somewhere no row starts.
        state.list_scroll = 101;
        const kit::DisplayList list = editor::editor_layout(model, state, frame, fonts);
        const std::string page = where + " " + category.id;
        expect_none(unreadable_lines(list, fonts), page);
        if (category.count > 0)
            expect_none(cut_rows(list, "key-editor.row.", "key-editor.list"), page);
        if (frame.size_class != kit::SizeClass::large)
            continue;
        const std::string name = "key-editor.nav." + category.id;
        const kit::Control* entry = kit::control_of(list, kit::control_named(list, name));
        if (entry == nullptr)
            std::fprintf(stderr, "%s: the chosen category is not in the nav\n", page.c_str());
        OA_CHECK(entry != nullptr);
        if (entry == nullptr)
            continue;
        met.push_back(category.id);
        int marks = 0;
        int titles = 0;
        for (const kit::Item& item : list.items) {
            if (!kit::wholly_in(item.rect, entry->rect))
                continue;
            if (item.role == kit::Role::keycap)
                ++marks;
            if (item.role == kit::Role::text && item.text == category.title)
                ++titles;
        }
        if (marks != 1 || titles != 1)
            std::fprintf(stderr, "%s: %d marks and %d whole titles\n", page.c_str(), marks, titles);
        OA_CHECK(marks == 1 && titles == 1);
        OA_CHECK(!category.letter.empty());
    }
    if (frame.size_class == kit::SizeClass::large)
        OA_CHECK(met.size() > 15);
}

/// The names of the actions with the longest ones: each is whole beside its keys.
///
/// @param model the editor
/// @param frame the frame
/// @param fonts the fonts
/// @param where the case
void whole_names(
    const editor::Editor& model,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    const std::string& where
) {
    for (const char* category : {"common", "selection", "mod.categories"}) {
        for (const int32_t scroll : {0, 100, 200, 300, 400}) {
            editor::ScreenState state;
            state.category = category;
            state.list_scroll = scroll;
            const kit::DisplayList list = editor::editor_layout(model, state, frame, fonts);
            expect_none(covered_names(list, fonts), where + " " + category);
        }
    }
}

/// The Keyboard page: the picture is as wide as the page, to a point a
/// quarter of a key, and what a key does is read under it.
///
/// @param model the editor
/// @param frame the frame
/// @param fonts the fonts
/// @param where the case
void keyboard_page(
    const editor::Editor& model,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    const std::string& where
) {
    for (const char* code : {"Escape", "KeyA", "Pause", "Digit1"}) {
        editor::ScreenState state;
        state.view = editor::View::keyboard;
        state.focus_code = code;
        state.selected = "order.guard";
        const kit::DisplayList list = editor::editor_layout(model, state, frame, fonts);
        const std::string page = where + " keyboard " + code;
        expect_none(unreadable_lines(list, fonts), page);
        const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
        const int32_t page_w =
            editor::window_size(frame).x - metrics.edge - metrics.window_padding * 2;
        for (const kit::Item& item : list.items) {
            if (item.role != kit::Role::keyboard)
                continue;
            if (item.rect.width + kit::keyboard_size().x <= page_w)
                std::fprintf(
                    stderr,
                    "%s: the keyboard is %d of %d points wide\n",
                    page.c_str(),
                    item.rect.width,
                    page_w
                );
            OA_CHECK(item.rect.width + kit::keyboard_size().x > page_w);
        }
    }
}

/// The Mouse page: whole rows wherever the table is scrolled, as high as the
/// Commands page's, every role reached, and the double click in words.
///
/// @param model the editor
/// @param frame the frame
/// @param fonts the fonts
/// @param where the case
/// @param double_click what the double click's row says
void mouse_page(
    const editor::Editor& model,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    const std::string& where,
    std::string_view double_click
) {
    editor::ScreenState commands;
    const kit::DisplayList listed = editor::editor_layout(model, commands, frame, fonts);
    int32_t row_h = 0;
    for (const kit::Control& control : listed.controls) {
        if (std::string_view(control.name).starts_with("key-editor.row."))
            row_h = control.rect.height;
    }
    std::vector<std::string> met;
    bool said = false;
    for (int32_t scroll = 0; scroll < 960; scroll += 107) {
        editor::ScreenState state;
        state.view = editor::View::mouse;
        state.mouse_scroll = scroll;
        const kit::DisplayList list = editor::editor_layout(model, state, frame, fonts);
        const std::string page = where + " mouse at " + std::to_string(scroll);
        expect_none(unreadable_lines(list, fonts), page);
        for (const kit::Control& control : list.controls) {
            if (!std::string_view(control.name).starts_with("key-editor.mouse-table."))
                continue;
            if (control.rect.height != row_h)
                std::fprintf(
                    stderr, "%s: a row is %d points high\n", page.c_str(), control.rect.height
                );
            OA_CHECK(control.rect.height == row_h);
            if (std::find(met.begin(), met.end(), control.name) == met.end())
                met.push_back(control.name);
        }
        for (const kit::Item& item : list.items) {
            if (item.role == kit::Role::text && item.text == double_click)
                said = true;
        }
    }
    const std::size_t roles = editor::mouse_table(model, model.scheme()).size();
    if (met.size() != roles)
        std::fprintf(stderr, "%s: %zu of %zu roles\n", where.c_str(), met.size(), roles);
    OA_CHECK(met.size() == roles);
    if (!said)
        std::fprintf(stderr, "%s: no row says the double click\n", where.c_str());
    OA_CHECK(said);
}

/// The footer, with nothing changed and with edits to save: its buttons are
/// inside the window, clear of one another, and their words whole.
///
/// @param frame the frame
/// @param fonts the fonts
/// @param where the case
void footer(const kit::Frame& frame, const kit::Fonts& fonts, const std::string& where) {
    editor::Editor model = crowded_editor();
    for (const bool edited : {false, true}) {
        if (edited) {
            // Twelve, for a count of two figures.
            for (const char* id :
                 {"order.move",
                  "order.stop",
                  "order.patrol",
                  "order.guard",
                  "order.load",
                  "order.unload",
                  "order.cloak",
                  "game.pause",
                  "game.menu",
                  "game.speed-up",
                  "game.speed-down",
                  "camera.next-unit"})
                OA_CHECK(model.set_chords(id, {}));
            OA_CHECK(model.unsaved() == 12 && model.can_save());
        }
        const kit::DisplayList list = editor::editor_layout(model, {}, frame, fonts);
        const kit::Point window = editor::window_size(frame);
        int32_t end = 0;
        for (const std::string_view name :
             {editor::name_undo, editor::name_more, editor::name_cancel, editor::name_save}) {
            const kit::ControlId id = kit::control_named(list, name);
            const kit::Control* control = kit::control_of(list, id);
            std::string caption;
            for (const kit::Item& item : list.items) {
                const auto* look = std::get_if<kit::ButtonLook>(&item.look);
                if (look != nullptr && item.control == id)
                    caption = look->caption;
            }
            const bool whole =
                control != nullptr && !caption.empty() && !caption.ends_with("...") &&
                control->rect.x >= end && control->rect.x + control->rect.width <= window.x &&
                kit::text_width(fonts, kit::FontRole::small, caption) <= control->rect.width;
            if (!whole)
                std::fprintf(
                    stderr,
                    "%s, %s: %s shows \"%s\"\n",
                    where.c_str(),
                    edited ? "edited" : "unchanged",
                    std::string(name).c_str(),
                    caption.c_str()
                );
            OA_CHECK(whole);
            if (control != nullptr)
                end = control->rect.x + control->rect.width;
        }
    }
}

/// Reads a file whole.
///
/// @param path the file
/// @return its bytes; empty when it cannot be read
std::string read_file(const char* path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

} // namespace

int main(int argc, char** argv) {
    languages::InterfaceText catalogue;
    OA_CHECK(argc == 2 && catalogue.add(read_file(argv[1])));
    auto stack = text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(stack != nullptr);
    if (stack == nullptr)
        return oa::test::check_exit_status();
    kit::Fonts fonts = key_editor_fixture::block_fonts();
    fonts.modern = &*stack;

    for (const char* tag : {"de", "es", "it"}) {
        const languages::Language* language = languages::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (language == nullptr)
            continue;
        languages::set_interface_language(&catalogue, *language);
        const editor::Editor model = crowded_editor();
        for (const Window& window : windows) {
            const kit::Frame frame =
                key_editor_fixture::frame_for(window.width, window.height, window.scale_percent);
            fonts.size_class = frame.size_class;
            const std::string where = std::string(tag) + " " + std::to_string(window.width) + "x" +
                                      std::to_string(window.height) + " at " +
                                      std::to_string(window.scale_percent);
            whole_names(model, frame, fonts, where);
            footer(frame, fonts, where);
        }
    }

    const std::pair<const char*, const char*> spoken[] = {
        {"en", "Double-click: select all of that type"},
        {"fr", "Double clic : sélectionner tout ce type"},
    };
    for (const auto& [tag, double_click] : spoken) {
        const languages::Language* language = languages::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (language == nullptr)
            continue;
        languages::set_interface_language(&catalogue, *language);
        const editor::Editor model = crowded_editor();
        for (const Window& window : windows) {
            const kit::Frame frame =
                key_editor_fixture::frame_for(window.width, window.height, window.scale_percent);
            fonts.size_class = frame.size_class;
            const std::string where = std::string(tag) + " " + std::to_string(window.width) + "x" +
                                      std::to_string(window.height) + " at " +
                                      std::to_string(window.scale_percent) + "%";
            whole_names(model, frame, fonts, where);
            footer(frame, fonts, where);
            commands_page(model, frame, fonts, where);
            keyboard_page(model, frame, fonts, where);
            mouse_page(model, frame, fonts, where, double_click);
        }
    }
    languages::set_interface_language(nullptr, languages::english());
    return oa::test::check_exit_status();
}
