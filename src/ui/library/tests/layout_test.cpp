// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's screens over the fixture of fifteen packages, laid out with
// a synthetic font at Compact, Regular and Large, and at the windows of
// 640x480 (1x), 1920x1080 (2x) and 2560x1440 (2x). At each frame: every
// part lies inside the window; no two controls meet, nor their press areas;
// every action of the selected entry is a control (Compact: on its details
// page, MORE's open); UPDATE ALL is one on the Updates tab, over its list,
// and CLOSE on the list; Compact's details
// page has BACK instead, and no breadcrumb. The header's
// refresh icon is present and SETTINGS is not a footer button; Tab
// follows the declared order and the arrows reach every control that takes
// the focus; the names are step 8's and unique; every text fits, and the
// Rules fact is shown whole. Games comes first. Active has no catalogue
// search and no filters, and its tiles are top-aligned, with UNLOAD MOD on
// the mod tile. Its maps search sits on the MAPS heading.
// Then the keys, the controller's
// buttons, the pointer, a finger, the wheel and typing, each changing the
// model as the screen promises, no press on a row getting anything, and a
// row's download arrow and up-arrow pressed as GET and UPDATE.
//
// The synthetic font's glyph for byte b is 2 + b % 4 columns by 8 rows.

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/formats/content_needs.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/mod_questions.hpp"
#include "oa/ui/library/replays.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/library/use_question.hpp"
#include "screen_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <iostream>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

using oa::formats::content_needs::developer_units_id;

namespace kit = oa::ui::kit;
namespace lib = oa::ui::library;
namespace renderer = oa::ui::frontend_renderer;
namespace fixture = screen_fixture;

/// The synthetic font of the kit's tests, for both roles.
///
/// @return the fonts
kit::Fonts block_fonts() {
    renderer::TextFont font;
    font.font.nominal_height = 8;
    constexpr uint8_t ink_index = 1;
    for (int byte = 0; byte < 256; ++byte) {
        const auto width = static_cast<uint16_t>(2 + byte % 4);
        constexpr uint16_t height = 8;
        const auto count = static_cast<std::size_t>(width) * height;
        std::vector<uint8_t> pixels(count, ink_index);
        std::vector<uint8_t> coverage(count, 1);
        font.font.glyphs[static_cast<std::size_t>(byte)] =
            oa::formats::fnt::Glyph{width, height, 0, 0, std::move(pixels), std::move(coverage)};
    }
    font.ink[ink_index] = static_cast<uint16_t>(renderer::blend_opaque);
    return {font, font, {}, {}};
}

/// The fonts every layout here is measured in.
///
/// @return the fonts
const kit::Fonts& fonts() {
    static const kit::Fonts loaded = block_fonts();
    return loaded;
}

/// Prints each problem a check found, and fails the check when there are any.
///
/// @param problems the problems
/// @param where the frame or case they belong to
/// @param file the check's file
/// @param line the check's line
void expect_none(
    const std::vector<std::string>& problems, const std::string& where, const char* file, int line
) {
    for (const std::string& problem : problems)
        std::fprintf(stderr, "%s:%d: %s: %s\n", file, line, where.c_str(), problem.c_str());
    if (!problems.empty())
        ++oa::test::failed_checks();
}

#define OA_EXPECT_NONE(problems, where) expect_none((problems), (where), __FILE__, __LINE__)

/// Returns the fixture's Library with Ridge, the update that changes the rules, selected.
///
/// @return the Library
lib::Library with_ridge() {
    lib::Library library = fixture::fixture_library();
    lib::select(library, fixture::ridge_id());
    return library;
}

/// Lays the Library out in the synthetic font.
///
/// @param library the model
/// @param state the screen's state
/// @param frame the frame
/// @return the display list
kit::DisplayList
laid_out(const lib::Library& library, const lib::ScreenState& state, const kit::Frame& frame) {
    return lib::library_layout(library, state, frame, fonts(), kit::olive_tones);
}

/// Returns an entry's place in the list shown, so a state can bring its row
/// into view (ScreenState::reveal_row).
///
/// @param library the Library
/// @param key the entry's key
/// @return the place; -1 when the list does not show it
int32_t place_of(const lib::Library& library, std::string_view key) {
    for (int32_t place = 0; place < static_cast<int32_t>(library.visible.size()); ++place) {
        const lib::Entry& entry = library.entries[library.visible[static_cast<std::size_t>(place)]];
        if (entry.id.key == key)
            return place;
    }
    return -1;
}

/// Returns a control's number by its name, or no_control.
///
/// @param list the display list
/// @param name the name
/// @return the number
kit::ControlId id_of(const kit::DisplayList& list, std::string_view name) {
    return kit::control_named(list, name);
}

/// Returns a control's centre.
///
/// @param control the control
/// @return the point
kit::Point centre_of(const kit::Control& control) {
    const kit::Rect area = fixture::press_area(control);
    return {area.x + area.width / 2, area.y + area.height / 2};
}

/// Tells whether a name starts with a prefix.
///
/// @param name the name
/// @param prefix the prefix
/// @return true when it does
bool starts(std::string_view name, std::string_view prefix) {
    return name.substr(0, prefix.size()) == prefix;
}

/// Tells whether two controls are the list and one of its rows or a row's
/// state icon, or a row and its own state icon: the rows lie in the list
/// that holds them and each icon in its row, the only controls that meet.
///
/// @param a a control
/// @param b another
/// @return true for the list and a row or an icon, and a row and its icon
bool list_and_row(const kit::Control& a, const kit::Control& b) {
    const auto pair = [](const kit::Control& outer, const kit::Control& inner) {
        if (outer.name == "library.list" && starts(inner.name, "library.row."))
            return true;
        return starts(outer.name, "library.row.") &&
               (inner.name == outer.name + ".get" || inner.name == outer.name + ".update");
    };
    return pair(a, b) || pair(b, a);
}

/// Lists the pairs of controls whose press areas meet. A clip hides the rest
/// of a control, so two rectangles that meet only outside what is shown do
/// not count.
///
/// @param list the display list
/// @return a line for each pair
std::vector<std::string> meeting_controls(const kit::DisplayList& list) {
    std::vector<std::string> problems;
    for (std::size_t a = 0; a < list.controls.size(); ++a) {
        for (std::size_t b = a + 1; b < list.controls.size(); ++b) {
            const kit::Control& first = list.controls[a];
            const kit::Control& second = list.controls[b];
            if (list_and_row(first, second))
                continue;
            // The Export dialog, the sign-in and share questions and the use
            // question are drawn over the Library, and their shade covers the
            // window. A control of the dialog meets what is behind it, and the
            // shade meets everything. Two controls of the same question still
            // count when they meet.
            const auto shade = [](const kit::Control& control) {
                return control.name == "library.export.block" ||
                       control.name == "library.use.block" ||
                       control.name == "library.sign-in.block" ||
                       control.name == "library.share.block";
            };
            const auto dialog_control = [](const kit::Control& control) {
                return starts(control.name, "library.export.") ||
                       starts(control.name, "library.sign-in.") ||
                       starts(control.name, "library.share.");
            };
            if (shade(first) || shade(second) || dialog_control(first) != dialog_control(second))
                continue;
            if (fixture::has_room(
                    kit::intersect(fixture::press_area(first), fixture::press_area(second))
                ))
                problems.push_back(first.name + " meets " + second.name);
        }
    }
    return problems;
}

/// Returns the place a control's name gives it in the declared order: the
/// tabs, the search, the filters, UPDATE ALL over the list and the list,
/// the details' actions and a map's From link, the Registries tab's rows,
/// then the footer's buttons, Refresh and the close mark.
///
/// @param name the name
/// @return the place, or -1 for a name of none
int declared_place(std::string_view name) {
    if (starts(name, "library.tab."))
        return 0;
    if (name == "library.search")
        return 1;
    if (starts(name, "library.filter.") || name == "library.tags" ||
        starts(name, "library.replays.filter."))
        return 2;
    if (name == "library.action.update-all" || name == "library.list" ||
        name == "library.replays.kind" || name == "library.replays.sort" ||
        name == "library.replays.planet" || name == "library.action.try-again")
        return 3;
    // Sign in and Sign out sit on the source row, over the filters, so they
    // share that place rather than the card's actions.
    if (name == "library.action.sign-in" || name == "library.action.sign-out" ||
        starts(name, "library.replays.source."))
        return 2;
    if (starts(name, "library.games.") || name == "library.action" ||
        starts(name, "library.action.") || name == "library.active.unload" ||
        name == "library.active.search" || name == "library.active.change" ||
        name == "library.active.language.change" || name == "library.active.mod.change" ||
        name == "library.active.keys.change" || starts(name, "library.active.expansion.") ||
        starts(name, "library.active.from.") || starts(name, "library.detail.tag."))
        return 4;
    if (starts(name, "library.registry."))
        return 5;
    if (name == "library.add-registry" || name == "library.details" || name == "library.close" ||
        name == "library.back")
        return 6;
    if (name == "library.refresh")
        return 7;
    if (name == "library.close-x")
        return 8;
    // A question replaces Tab's order, so its controls are one place and
    // run top to bottom within it. It never shares an order with the close mark.
    if (starts(name, "library.export.") || starts(name, "library.sign-in.") ||
        starts(name, "library.share."))
        return 8;
    return -1;
}

/// Returns the control a stop is judged by: itself, or a group's first part.
/// The first part stays put when the focus moves, so a lower pill does not
/// change the order.
///
/// @param list the display list
/// @param id the stop
/// @return the control; null when the stop has none
const kit::Control* order_control(const kit::DisplayList& list, kit::ControlId id) {
    if (const kit::Control* control = kit::control_of(list, id))
        return control;
    for (const kit::Composite& composite : list.composites)
        if (composite.id == id && !composite.parts.empty())
            return kit::control_of(list, composite.parts.front());
    return nullptr;
}

/// Lists how Tab's order differs from the declared one. Every control that
/// takes the focus is one stop or a part of exactly one group whose id is a
/// stop. The stops run by place, and within a place top to bottom and left
/// to right, a group judged by its first part. The arrows, from the first
/// stop's landing and along each group, reach every one of them.
///
/// @param list the display list
/// @return a line for each difference
std::vector<std::string> order_problems(const kit::DisplayList& list) {
    std::vector<std::string> problems;
    std::set<kit::ControlId> takes_focus;
    for (const kit::Control& control : list.controls)
        if (control.enabled && control.focusable)
            takes_focus.insert(control.id);
    std::set<kit::ControlId> group_ids;
    std::set<kit::ControlId> parts;
    for (const kit::Composite& composite : list.composites) {
        if (!group_ids.insert(composite.id).second)
            problems.push_back(composite.name + " repeats a stop");
        for (const kit::ControlId part : composite.parts) {
            if (!parts.insert(part).second)
                problems.push_back("a part is in two groups");
            if (takes_focus.count(part) == 0)
                problems.push_back("a group holds a control that does not take the focus");
        }
    }
    std::set<kit::ControlId> covered = parts;
    std::set<kit::ControlId> seen_stops;
    for (const kit::ControlId id : list.tab_order) {
        if (!seen_stops.insert(id).second)
            problems.push_back("a stop is listed twice");
        if (group_ids.count(id) != 0) {
            if (kit::control_of(list, id) != nullptr)
                problems.push_back("a group is also a control");
            continue;
        }
        if (!covered.insert(id).second)
            problems.push_back("a part is also its own stop");
        if (takes_focus.count(id) == 0)
            problems.push_back("Tab stops on a control that does not take the focus");
    }
    if (covered != takes_focus)
        problems.emplace_back("Tab's order is not every control that takes the focus, once");
    const kit::Control* previous = nullptr;
    for (const kit::ControlId id : list.tab_order) {
        const kit::Control* control = order_control(list, id);
        if (control == nullptr) {
            problems.emplace_back("Tab stops on a control the list lacks");
            continue;
        }
        const int place = declared_place(control->name);
        if (place < 0)
            problems.push_back(control->name + " is in no declared place");
        if (previous != nullptr) {
            const int before = declared_place(previous->name);
            const bool later_place = place > before;
            const bool same_place_after =
                place == before &&
                (control->rect.y > previous->rect.y ||
                 (control->rect.y == previous->rect.y && control->rect.x > previous->rect.x));
            if (!later_place && !same_place_after)
                problems.push_back(control->name + " follows " + previous->name);
        }
        previous = control;
    }
    if (list.tab_order.empty())
        return problems;
    const kit::ControlId start = kit::composite_landing(list, list.tab_order.front());
    std::set<kit::ControlId> reached{start};
    std::deque<kit::ControlId> waiting{start};
    while (!waiting.empty()) {
        const kit::ControlId from = waiting.front();
        waiting.pop_front();
        for (const kit::Direction direction :
             {kit::Direction::up,
              kit::Direction::down,
              kit::Direction::left,
              kit::Direction::right}) {
            const kit::ControlId next = kit::focus_toward(list, from, direction);
            if (next != kit::no_control && reached.insert(next).second)
                waiting.push_back(next);
            const kit::AxisMove along = kit::move_along(list, from, direction);
            if (along.step == kit::AxisStep::moved && reached.insert(along.part).second)
                waiting.push_back(along.part);
        }
    }
    for (const kit::ControlId id : takes_focus)
        if (reached.count(id) == 0)
            problems.push_back("the arrows do not reach " + kit::control_of(list, id)->name);
    return problems;
}

/// Tells whether a name is one step 8 of the screen's design names.
///
/// @param name the name
/// @return true when it is
bool designed_name(const std::string& name) {
    static const std::regex pattern(
        "library\\.(tab\\.(games|active|replays|mods|maps|mutators|brains|keys|languages|"
        "graphics|updates|registries|"
        "scroll-left|scroll-right)|"
        "games\\.(lock|verification|(totala|totala-demo|kingdoms|kingdoms-demo)\\.(name|state|play|"
        "locate|install|cancel))|"
        "search|filter|"
        "filter\\.(all|new|installed|updates|this-month|older|kept|imported|tag-[a-z0-9-]+)|"
        "tag\\.[a-z0-9-]+|tags|tags\\.[a-z0-9-]"
        "+|detail\\.tag\\.[a-z0-9-]+|"
        "list|row\\.[a-z0-9-]+(\\.[a-z0-9-]+)?(\\.(get|update))?|action|"
        "action\\.(get|update|update-all|cancel|retry|roll-back|play-now|switch-off|"
        "check-with-mod|use-by-default|open-in-brain-lab|use|edit-keys|uninstall|open-folder|"
        "homepage|watch|keep|"
        "turn-on-recording|open-replay-file|download|browse-core-prime|export|delete|"
        "sign-in|sign-out|share|open-shared)|"
        "replays\\.(kind|sort|status|planet)(\\.[a-z0-9-]+)?|"
        "replays\\.source\\.(computer|core-prime)|"
        "replays\\.sign-in\\.secure|"
        "sign-in\\.(handle|password|note|submit|cancel|block)|"
        "share\\.(title|public|unlisted|submit|cancel|note|block)|"
        "replays\\.filter\\.(latest|longest|downloads|planet)|"
        "details|back|refresh|close-x|close|status|queue|note(-[0-9]+)?|from|rules|keys\\.picture|"
        "fact\\.[a-z0-9-]+|"
        "use\\.(keep|aside|block|moves|saved|helpers|for\\.(game|mod)|helper\\.[a-z0-9.-]+)|"
        "active\\.(mod|language|base|expansions|lock|(keys|language|mod)\\.change|keys|unload|"
        "change|search|"
        "map\\.[1-9][0-9]*|from\\.[1-9][0-9]*|"
        "expansion\\.[a-z0-9-]+(\\.(get|cancel|retry))?)|"
        "add-registry|registries\\.(note|notice)|"
        "registry\\.[a-z0-9-]+(\\.(remove|add-mirror|key|refresh|address|refreshed))?|"
        "export\\.(format(\\.(oademo|tad))?|oa-sectors(\\.(off|on))?|where|choose|export|cancel|"
        "show-folder|close|note|block|up|use|more|previous|warnings\\.(more|previous)|"
        "folder\\.[a-z0-9-]+|warning\\.[0-9]+))"
        "|prompt\\.(use|cancel)"
    );
    return std::regex_match(name, pattern);
}

/// The labels: lines a journey reads, which take nothing.
constexpr std::array<std::string_view, 13> label_names{
    "library.status",
    "library.replays.status",
    "library.queue",
    "library.note",
    "library.from",
    "library.rules",
    "library.active.mod",
    "library.active.language",
    "library.active.base",
    "library.active.expansions",
    "library.active.lock",
    "library.registries.note",
    "library.registries.notice",
};

/// Lists what is wrong with the controls' names: the kit's rules, step 8's
/// names, and the labels' kind.
///
/// @param list the display list
/// @return a line for each fault
std::vector<std::string> name_problems(const kit::DisplayList& list) {
    std::vector<std::string> problems;
    const std::string kit_problem = kit::name_problem(list);
    if (!kit_problem.empty())
        problems.push_back(kit_problem);
    for (const kit::Control& control : list.controls)
        if (!designed_name(control.name))
            problems.push_back(control.name + " is not one of the screen's names");
    std::set<std::string> listed;
    for (const kit::AutomationEntry& entry : kit::automation_parts(list, {}))
        if (!listed.insert(entry.name).second)
            problems.push_back(entry.name + " is listed twice to automation");
    for (const std::string_view name : label_names) {
        const kit::Control* label = fixture::named(list, name);
        if (label == nullptr)
            continue;
        if (label->kind != kit::ControlKind::area || label->enabled || label->focusable)
            problems.push_back(std::string(name) + " takes a press, a key or Tab");
    }
    // A replay's facts are labels too: each reads as one line and takes nothing.
    for (const kit::Control& control : list.controls)
        if (starts(control.name, "library.fact.") &&
            (control.kind != kit::ControlKind::area || control.enabled || control.focusable))
            problems.push_back(control.name + " takes a press, a key or Tab");
    for (const kit::Control& control : list.controls)
        if (starts(control.name, "library.export.warning.") &&
            (control.kind != kit::ControlKind::area || control.enabled || control.focusable))
            problems.push_back(control.name + " takes a press, a key or Tab");
    for (const kit::Control& control : list.controls)
        if (control.name != "library.active.unload" && control.name != "library.active.search" &&
            control.name != "library.active.change" &&
            control.name != "library.active.keys.change" &&
            control.name != "library.active.language.change" &&
            control.name != "library.active.mod.change" &&
            !starts(control.name, "library.active.from.") &&
            !starts(control.name, "library.active.expansion.") &&
            starts(control.name, "library.active.") &&
            (control.kind != kit::ControlKind::area || control.enabled || control.focusable))
            problems.push_back(control.name + " takes a press, a key or Tab");
    return problems;
}

/// Returns the fact of a label.
///
/// @param library the model
/// @param entry the entry
/// @param label the long label, in English
/// @return the fact
std::optional<lib::Fact>
fact_of(const lib::Library& library, const lib::Entry& entry, std::string_view label) {
    for (const lib::Fact& fact : lib::facts(library, entry))
        if (fact.long_label == label)
            return fact;
    return std::nullopt;
}

/// Returns the words of the text items that lie in a rectangle, top to
/// bottom, joined by spaces.
///
/// @param list the display list
/// @param box the rectangle
/// @return the words
std::string words_in(const kit::DisplayList& list, const kit::Rect& box) {
    std::string words;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::text || !kit::wholly_in(item.rect, box))
            continue;
        if (!words.empty())
            words += ' ';
        words += item.text;
    }
    return words;
}

/// Lists how the selected entry's Rules and From facts are not shown whole.
///
/// A mod or a mutator shows Rules. A brain does not: the design's facts stop
/// at From, so a Rules fact on a brain is the fault.
///
/// @param library the model, with an entry selected
/// @param list the display list showing its details
/// @param long_form the details show the long values
/// @return a line for each fault
std::vector<std::string>
whole_fact_problems(const lib::Library& library, const kit::DisplayList& list, bool long_form) {
    std::vector<std::string> problems;
    const lib::Entry* entry = lib::selected_entry(library);
    if (entry == nullptr)
        return {"nothing is selected"};
    const std::optional<lib::Fact> rules = fact_of(library, *entry, "Rules");
    const kit::Control* rules_label = fixture::named(list, "library.rules");
    if (entry->id.kind == lib::Kind::brain) {
        if (rules || rules_label != nullptr)
            problems.emplace_back("a brain shows a Rules fact");
    } else if (!rules || rules_label == nullptr) {
        problems.emplace_back("the Rules fact is not shown");
    } else {
        const std::string& value = long_form ? rules->long_value : rules->short_value;
        if (rules_label->text != value)
            problems.push_back(
                "library.rules reads \"" + rules_label->text + "\", not \"" + value + "\""
            );
        if (words_in(list, rules_label->rect) != value)
            problems.push_back(
                "the Rules fact shows \"" + words_in(list, rules_label->rect) + "\""
            );
    }
    const std::optional<lib::Fact> from = fact_of(library, *entry, "From");
    const kit::Control* from_label = fixture::named(list, "library.from");
    if (!from || from_label == nullptr)
        problems.emplace_back("the From fact is not shown");
    else if (from_label->text != from->long_value)
        problems.push_back("library.from reads \"" + from_label->text + "\"");
    return problems;
}

/// Counts the rows a list shows, leaving their state icons out.
///
/// @param list the display list
/// @return how many
std::size_t row_count(const kit::DisplayList& list) {
    return static_cast<std::size_t>(
        std::count_if(list.controls.begin(), list.controls.end(), [](const kit::Control& control) {
            return starts(control.name, "library.row.") &&
                   control.kind == kit::ControlKind::list_item;
        })
    );
}

/// Returns the word an action's button is named by.
///
/// @param action the action
/// @return the word
std::string_view word_of(lib::Action action) {
    switch (action) {
    case lib::Action::get:
        return "get";
    case lib::Action::update:
        return "update";
    case lib::Action::cancel:
        return "cancel";
    case lib::Action::retry:
        return "retry";
    case lib::Action::roll_back:
        return "roll-back";
    case lib::Action::play_now:
        return "play-now";
    case lib::Action::uninstall:
        return "uninstall";
    case lib::Action::open_folder:
        return "open-folder";
    case lib::Action::homepage:
        return "homepage";
    case lib::Action::use_now:
        return "use-now";
    case lib::Action::check_with_mod:
        return "check-with-mod";
    case lib::Action::use_by_default:
        return "use-by-default";
    case lib::Action::open_brain_lab:
        return "open-in-brain-lab";
    case lib::Action::get_with:
        return "get-with";
    case lib::Action::use_layout:
        return "use";
    case lib::Action::edit_keys:
        return "edit-keys";
    default:
        return "other";
    }
}

/// Checks a frame's layouts: the list page, the details at Regular and
/// Returns the first text item that shows these words.
///
/// @param list the display list
/// @param text the words
/// @return the item; null when none shows them
const kit::Item* text_item(const kit::DisplayList& list, std::string_view text) {
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::text && item.text == text)
            return &item;
    return nullptr;
}

/// The text items that show a title, in reading order.
///
/// One item when the card holds the title on one line. Several when the
/// card wraps it: each is the next slice of the title, and together, with
/// the spaces the wrap dropped, they are the title again. Empty when the
/// title is not all there.
///
/// @param list the display list
/// @param title the title
/// @return the items; empty when they do not join back to the title
std::vector<const kit::Item*> title_lines_of(const kit::DisplayList& list, std::string_view title) {
    if (const kit::Item* exact = text_item(list, title))
        return {exact};
    std::vector<const kit::Item*> lines;
    std::string_view rest = title;
    std::size_t start = 0;
    while (!rest.empty()) {
        const kit::Item* best = nullptr;
        std::size_t best_at = start;
        for (std::size_t index = start; index < list.items.size(); ++index) {
            const kit::Item& item = list.items[index];
            if (item.role != kit::Role::text || item.text.empty() || item.text.size() > rest.size())
                continue;
            if (rest.compare(0, item.text.size(), item.text) != 0)
                continue;
            const bool done = item.text.size() == rest.size();
            const bool word = !done && rest[item.text.size()] == ' ';
            // A word wider than the line is broken between characters. That
            // slice has no space of its own, and the title continues inside
            // the word.
            const bool broken =
                !done && rest[item.text.size()] != ' ' && item.text.find(' ') == std::string::npos;
            if (!done && !word && !broken)
                continue;
            if (best == nullptr || item.text.size() > best->text.size()) {
                best = &item;
                best_at = index;
            }
        }
        if (best == nullptr)
            return {};
        lines.push_back(best);
        rest.remove_prefix(best->text.size());
        if (!rest.empty() && rest.front() == ' ')
            rest.remove_prefix(1);
        start = best_at + 1;
    }
    return lines;
}

/// Returns the smallest tile that holds a text item, by its outline: a tile's
/// colours are the playing game's.
///
/// @param list the display list
/// @param text the item
/// @return the outline; null when none holds it
const kit::Item* tile_around(const kit::DisplayList& list, const kit::Item& text) {
    const kit::Item* found = nullptr;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::outline)
            continue;
        if (text.rect.x < item.rect.x || text.rect.y < item.rect.y)
            continue;
        if (text.rect.x >= item.rect.x + item.rect.width)
            continue;
        if (text.rect.y >= item.rect.y + item.rect.height)
            continue;
        if (found == nullptr || item.rect.height < found->rect.height)
            found = &item;
    }
    return found;
}

/// Tells whether a layout shows a chip with these words.
///
/// @param list the display list
/// @param text the chip's words
/// @return true when one does
bool shows_chip(const kit::DisplayList& list, std::string_view text) {
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::chip && item.text == text)
            return true;
    return false;
}

/// Tells whether a layout shows a pill with these words.
///
/// @param list the display list
/// @param text the pill's words
/// @return true when one does
bool shows_pill(const kit::DisplayList& list, std::string_view text) {
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::pill && item.text == text)
            return true;
    return false;
}

/// Large or the details page at Compact, and the Updates tab.
///
/// @param named the frame
void check_frame(const fixture::NamedFrame& named) {
    const kit::Frame& frame = named.frame;
    const bool compact = frame.size_class == kit::SizeClass::compact;
    const kit::Point window = lib::window_size(frame);
    OA_CHECK(window.x <= frame.area.width && window.y <= frame.area.height);

    lib::Library library = with_ridge();
    lib::ScreenState state;
    const kit::DisplayList list = laid_out(library, state, frame);
    OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " list");
    OA_EXPECT_NONE(meeting_controls(list), named.name + " list");
    OA_EXPECT_NONE(order_problems(list), named.name + " list");
    OA_EXPECT_NONE(name_problems(list), named.name + " list");
    OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " list");
    OA_CHECK(fixture::named(list, "library.refresh") != nullptr);
    OA_CHECK(fixture::named(list, "library.settings") == nullptr);
    OA_CHECK(fixture::named(list, "library.close") != nullptr);
    OA_CHECK(fixture::named(list, "library.list") != nullptr);
    OA_CHECK(fixture::named(list, "library.queue") != nullptr);

    const lib::Entry* ridge = lib::find_entry(library, fixture::ridge_id());
    OA_CHECK(ridge != nullptr);
    if (ridge == nullptr)
        return;
    const std::vector<lib::ActionButton> actions = lib::entry_actions(library, *ridge);
    OA_CHECK(actions.size() == 6);
    if (!compact) {
        for (const lib::ActionButton& action : actions)
            OA_CHECK(
                fixture::named(list, "library.action." + std::string(word_of(action.action))) !=
                nullptr
            );
        OA_EXPECT_NONE(whole_fact_problems(library, list, true), named.name + " details");
        OA_CHECK(fixture::named(list, "library.status") != nullptr);
        OA_CHECK(fixture::named(list, "library.note") != nullptr);
    } else {
        // Compact's details are a page of their own: the first three actions,
        // and MORE ▾ holding the rest.
        lib::open_details(library);
        lib::ScreenState page_state;
        page_state.details_page = true;
        const kit::DisplayList page = laid_out(library, page_state, frame);
        const kit::Control* back = fixture::named(page, "library.back");
        OA_CHECK(back != nullptr && back->text == "Back");
        OA_CHECK(fixture::named(page, "library.close") == nullptr);
        for (const kit::Control& control : page.controls)
            OA_CHECK(control.text.find("‹") == std::string::npos);
        OA_EXPECT_NONE(fixture::outside_window(page, window), named.name + " details page");
        OA_EXPECT_NONE(meeting_controls(page), named.name + " details page");
        OA_EXPECT_NONE(order_problems(page), named.name + " details page");
        OA_EXPECT_NONE(name_problems(page), named.name + " details page");
        OA_EXPECT_NONE(fixture::texts_not_fitting(page, fonts()), named.name + " details page");
        OA_EXPECT_NONE(whole_fact_problems(library, page, false), named.name + " details page");
        OA_CHECK(fixture::named(page, "library.status") != nullptr);
        OA_CHECK(fixture::named(page, "library.note") != nullptr);
        for (std::size_t index = 0; index < 3; ++index)
            OA_CHECK(
                fixture::named(
                    page, "library.action." + std::string(word_of(actions[index].action))
                ) != nullptr
            );
        OA_CHECK(fixture::named(page, "library.action") != nullptr);
        page_state.menu = lib::MenuKind::more;
        const kit::DisplayList more = laid_out(library, page_state, frame);
        for (const lib::ActionButton& action : actions)
            OA_CHECK(
                fixture::named(more, "library.action." + std::string(word_of(action.action))) !=
                nullptr
            );
        OA_EXPECT_NONE(name_problems(more), named.name + " details page, MORE open");
        OA_EXPECT_NONE(
            fixture::outside_window(more, window), named.name + " details page, MORE open"
        );
        OA_EXPECT_NONE(
            fixture::texts_not_fitting(more, fonts()), named.name + " details page, MORE open"
        );
    }

    lib::Library updates = with_ridge();
    lib::set_tab(updates, lib::Tab::updates);
    const kit::DisplayList updates_list = laid_out(updates, state, frame);
    const kit::Control* update_all = fixture::named(updates_list, "library.action.update-all");
    OA_CHECK(update_all != nullptr && update_all->enabled);
    // UPDATE ALL sits over the list, which holds the updates and nothing to
    // filter them by.
    const kit::Control* updates_pane = fixture::named(updates_list, "library.list");
    OA_CHECK(
        updates_pane != nullptr && update_all != nullptr &&
        update_all->rect.y + update_all->rect.height <= updates_pane->rect.y
    );
    for (const std::string_view word : {"all", "new", "installed", "updates"})
        OA_CHECK(fixture::named(updates_list, "library.filter." + std::string(word)) == nullptr);
    OA_CHECK(fixture::named(updates_list, "library.tags") == nullptr);
    OA_CHECK(fixture::named(updates_list, "library.refresh") != nullptr);
    OA_CHECK(fixture::named(updates_list, "library.settings") == nullptr);
    OA_CHECK(fixture::named(updates_list, "library.close") != nullptr);
    OA_EXPECT_NONE(fixture::outside_window(updates_list, window), named.name + " updates");
    OA_EXPECT_NONE(meeting_controls(updates_list), named.name + " updates");
    OA_EXPECT_NONE(order_problems(updates_list), named.name + " updates");
    OA_EXPECT_NONE(name_problems(updates_list), named.name + " updates");
    OA_EXPECT_NONE(fixture::texts_not_fitting(updates_list, fonts()), named.name + " updates");
    const kit::Control* updates_tab = fixture::named(updates_list, "library.tab.updates");
    // Updates counts the updates that can be installed.
    const std::string updates_count = std::to_string(lib::update_count(library));
    OA_CHECK(updates_tab != nullptr && updates_tab->text == "Updates (" + updates_count + ")");

    // The Active tab: no catalogue search, no filters and no list.
    // Its lines are labels. Tab reaches the tabs, UNLOAD MOD, CHANGE… on
    // the layout in use, the maps search, each map's From link while that
    // link shows, and the footer's buttons.
    lib::Library active = with_ridge();
    lib::set_tab(active, lib::Tab::active);
    const kit::DisplayList active_list = laid_out(active, state, frame);
    OA_EXPECT_NONE(fixture::outside_window(active_list, window), named.name + " active");
    OA_EXPECT_NONE(meeting_controls(active_list), named.name + " active");
    OA_EXPECT_NONE(order_problems(active_list), named.name + " active");
    OA_EXPECT_NONE(name_problems(active_list), named.name + " active");
    OA_EXPECT_NONE(fixture::texts_not_fitting(active_list, fonts()), named.name + " active");
    const kit::Control* active_tab = fixture::named(active_list, "library.tab.active");
    const kit::Control* mods_tab = fixture::named(active_list, "library.tab.mods");
    OA_CHECK(active_tab != nullptr && active_tab->checked && active_tab->text == "Active");
    OA_CHECK(mods_tab != nullptr && active_tab != nullptr && active_tab->rect.y < mods_tab->rect.y);
    for (const std::string_view absent :
         {"library.search",
          "library.filter.all",
          "library.list",
          "library.details",
          "library.action.update-all"})
        OA_CHECK(fixture::named(active_list, absent) == nullptr);
    for (const kit::ControlId id : active_list.tab_order) {
        const kit::Control* stop = kit::control_of(active_list, id);
        if (stop == nullptr) {
            const kit::Composite* group = nullptr;
            for (const kit::Composite& composite : active_list.composites)
                if (composite.id == id)
                    group = &composite;
            OA_CHECK(group != nullptr);
            if (group == nullptr)
                continue;
            for (const kit::ControlId part : group->parts) {
                const kit::Control* control = kit::control_of(active_list, part);
                OA_CHECK(
                    control != nullptr && (starts(control->name, "library.tab.") ||
                                           starts(control->name, "library.active.expansion."))
                );
            }
            continue;
        }
        OA_CHECK(
            stop->name == "library.close" || stop->name == "library.close-x" ||
            stop->name == "library.refresh" || stop->name == "library.active.unload" ||
            stop->name == "library.active.search" || stop->name == "library.active.change" ||
            stop->name == "library.active.language.change" ||
            stop->name == "library.active.keys.change" || starts(stop->name, "library.active.from.")
        );
    }
    const kit::Control* mod_line = fixture::named(active_list, "library.active.mod");
    OA_CHECK(mod_line != nullptr && mod_line->text == "Highland 0.4.0");
    const kit::Control* language_line = fixture::named(active_list, "library.active.language");
    OA_CHECK(language_line != nullptr && language_line->text == "Polski 1.0");
    // Folded title, then pack: Atoll, Ridgeline, Twin Rivers. On Compact, and
    // on Regular's least window once seven expansions are offered, the tiles
    // leave the maps off the page. Scrolling brings every map into view. Once
    // the page is scrolled as far as it goes, four rows fit under the heading.
    lib::ScreenState at_maps;
    kit::DisplayList maps_list = laid_out(active, at_maps, frame);
    for (int32_t step = 0; step < 80; ++step) {
        const kit::Control* sample = fixture::named(maps_list, "library.active.map.1");
        const kit::Item* twin = text_item(maps_list, "Twin Rivers");
        if (sample != nullptr && twin != nullptr && twin->rect.y >= sample->clip.y &&
            twin->rect.y + twin->rect.height <= sample->clip.y + sample->clip.height)
            break;
        const int32_t before = at_maps.maps_scroll;
        at_maps.maps_scroll = before + kit::compact_metrics.small_line;
        maps_list = laid_out(active, at_maps, frame);
        if (at_maps.maps_scroll == before)
            break;
    }
    const kit::Control* first_map = fixture::named(maps_list, "library.active.map.1");
    OA_CHECK(first_map != nullptr && first_map->text == "Atoll · 6 players · 20x20");
    if (compact && first_map != nullptr) {
        const kit::Item* atoll_line = text_item(maps_list, "Atoll");
        const kit::Item* twin_line = text_item(maps_list, "Twin Rivers");
        OA_CHECK(atoll_line != nullptr && twin_line != nullptr);
        const int32_t clip_bottom = first_map->clip.y + first_map->clip.height;
        if (atoll_line != nullptr && twin_line != nullptr) {
            OA_CHECK(atoll_line->rect.y >= first_map->clip.y);
            OA_CHECK(twin_line->rect.y + twin_line->rect.height <= clip_bottom);
        }
        // The page, once the maps are in it, holds four compact rows under the heading.
        OA_CHECK(
            first_map->clip.height >= kit::compact_metrics.control_height +
                                          kit::compact_metrics.space +
                                          4 * kit::compact_metrics.small_line
        );
    }
    lib::ScreenState at_end = at_maps;
    static_cast<void>(lib::library_key(active, at_end, maps_list, kit::Key::end));
    const kit::DisplayList end_list =
        at_end.maps_scroll == at_maps.maps_scroll ? maps_list : laid_out(active, at_end, frame);
    const kit::Control* last_map = fixture::named(end_list, "library.active.map.3");
    OA_CHECK(last_map != nullptr && last_map->text == "Twin Rivers · 2 players · 12x12");
    OA_CHECK(fixture::named(end_list, "library.active.map.4") == nullptr);
    if (compact && last_map != nullptr) {
        const kit::Item* end_heading = nullptr;
        for (const kit::Item& item : end_list.items)
            if (item.role == kit::Role::heading && item.text == "MAPS")
                end_heading = &item;
        OA_CHECK(end_heading != nullptr);
        if (end_heading != nullptr) {
            const int32_t below = last_map->clip.y + last_map->clip.height -
                                  (end_heading->rect.y + end_heading->rect.height);
            OA_CHECK(below >= 4 * kit::compact_metrics.small_line);
        }
    }
    // The three tiles: the kit's card face, the mod's facts, and the language's.
    if (mod_line != nullptr) {
        OA_CHECK(!mod_line->enabled && !mod_line->focusable);
        bool face = false;
        bool border = false;
        // The label stops above UNLOAD MOD, so the tile is at least as tall.
        for (const kit::Item& item : active_list.items) {
            if (item.rect.x != mod_line->rect.x || item.rect.y != mod_line->rect.y ||
                item.rect.width != mod_line->rect.width || item.rect.height < mod_line->rect.height)
                continue;
            if (item.role == kit::Role::fill && item.colour == kit::colour::list_selected)
                face = true;
            if (item.role == kit::Role::outline && item.colour == kit::colour::control_border)
                border = true;
        }
        OA_CHECK(face && border);
    }
    OA_CHECK(shows_pill(active_list, "Playing"));
    OA_CHECK(!shows_chip(active_list, "Playing"));
    const kit::Control* unload = fixture::named(active_list, "library.active.unload");
    OA_CHECK(unload != nullptr && unload->enabled && unload->text == "Unload mod");
    if (mod_line != nullptr && unload != nullptr)
        OA_CHECK(unload->rect.y >= mod_line->rect.y + mod_line->rect.height);
    const kit::Item* mod_title = text_item(active_list, "Highland");
    const kit::Item* language_title = text_item(active_list, "Polski");
    const kit::Item* base_name = text_item(active_list, "Total Annihilation");
    if (mod_title != nullptr && mod_line != nullptr)
        OA_CHECK(mod_title->rect.y == mod_line->rect.y + kit::metrics_of(frame.size_class).row_gap);
    // Row one is the base game beside the language. Row two is the mod.
    if (base_name != nullptr && language_title != nullptr)
        OA_CHECK(base_name->rect.y == language_title->rect.y);
    if (mod_title != nullptr && base_name != nullptr)
        OA_CHECK(mod_title->rect.y > base_name->rect.y);
    OA_CHECK(text_item(active_list, "by the Highland team") != nullptr);
    OA_CHECK(text_item(active_list, "0.4.0 (rev 1)") != nullptr);
    OA_CHECK(text_item(active_list, "Polish") != nullptr);
    OA_CHECK(text_item(active_list, "1.0 (rev 2)") != nullptr);
    OA_CHECK(text_item(active_list, "Coverage 92%") != nullptr);
    const kit::Item* atoll = text_item(maps_list, "Atoll");
    const kit::Item* ridgeline = text_item(maps_list, "Ridgeline");
    OA_CHECK(atoll != nullptr);
    if (ridgeline == nullptr) {
        // A small window, and Regular's maps pane under Kit 2's taller
        // shell, show fewer maps at once; scrolling brings the rest.
        if (compact && atoll != nullptr)
            OA_CHECK(atoll->rect.height == kit::compact_metrics.small_line);
        OA_CHECK(text_item(end_list, "Twin Rivers") != nullptr);
    }
    if (atoll != nullptr && ridgeline != nullptr) {
        if (frame.size_class == kit::SizeClass::large) {
            OA_CHECK(atoll->rect.y == ridgeline->rect.y && atoll->rect.x < ridgeline->rect.x);
        } else {
            OA_CHECK(atoll->rect.y < ridgeline->rect.y && atoll->rect.x == ridgeline->rect.x);
        }
        if (compact) {
            OA_CHECK(atoll->rect.height == kit::compact_metrics.small_line);
            OA_CHECK(ridgeline->rect.height == kit::compact_metrics.small_line);
        }
    }
    // Island Hopping holds Atoll alone, so its title is the link and the
    // tile has no From line. Core Map Pack holds two, so those keep From.
    const kit::Control* from_atoll = fixture::named(maps_list, "library.active.from.1");
    const kit::Control* from_ridge = fixture::named(maps_list, "library.active.from.2");
    const kit::Control* from_twin = fixture::named(maps_list, "library.active.from.3");
    OA_CHECK(text_item(maps_list, "From Island Hopping") == nullptr);
    if (from_atoll != nullptr) {
        OA_CHECK(from_atoll->kind == kit::ControlKind::link);
        OA_CHECK(from_atoll->text == "Atoll");
        OA_CHECK(from_atoll->enabled && from_atoll->focusable);
        if (atoll != nullptr)
            OA_CHECK(from_atoll->rect.y == atoll->rect.y && from_atoll->rect.x == atoll->rect.x);
        if (first_map != nullptr) {
            if (compact) {
                // One line: the title is the link, and the players and size
                // follow it on that same line.
                OA_CHECK(
                    from_atoll->rect.y == first_map->rect.y &&
                    from_atoll->rect.x < first_map->rect.x
                );
            } else {
                OA_CHECK(from_atoll->rect.y < first_map->rect.y);
            }
        }
    }
    if (from_ridge != nullptr) {
        OA_CHECK(from_ridge->text == "From Core Map Pack");
        if (ridgeline != nullptr) {
            if (compact)
                OA_CHECK(
                    from_ridge->rect.y == ridgeline->rect.y &&
                    from_ridge->rect.x > ridgeline->rect.x
                );
            else
                OA_CHECK(from_ridge->rect.y > ridgeline->rect.y);
        }
    }
    if (from_twin != nullptr)
        OA_CHECK(from_twin->text == "From Core Map Pack");
    else {
        const kit::Control* from_end = fixture::named(end_list, "library.active.from.3");
        OA_CHECK(from_end != nullptr && from_end->text == "From Core Map Pack");
    }
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    const kit::Item* atoll_tile = atoll != nullptr ? tile_around(maps_list, *atoll) : nullptr;
    const kit::Item* ridge_tile =
        ridgeline != nullptr ? tile_around(maps_list, *ridgeline) : nullptr;
    if (atoll_tile != nullptr && ridge_tile != nullptr) {
        const int32_t side = metrics.list_row_badge + 2 * metrics.card_inset;
        const auto tile_height = [&](int32_t lines) {
            return metrics.row_gap + std::max(side, lines) + metrics.row_gap;
        };
        // The players line hint_gap under the title's line, and a From line
        // a hint's step under the players line, as Settings spaces a row's
        // label and its hints, with at least hint_gap clear between them.
        const int32_t step = std::max(
            metrics.small_line + (kit::modern_look(fonts()) ? metrics.tall_hint_line_gap : 0),
            metrics.small_line + metrics.hint_gap
        );
        const int32_t atoll_height =
            tile_height(metrics.regular_line + metrics.hint_gap + metrics.small_line);
        const int32_t ridge_height =
            tile_height(metrics.regular_line + metrics.hint_gap + step + metrics.small_line);
        if (frame.size_class == kit::SizeClass::large) {
            // Side by side, the row takes the taller tile.
            OA_CHECK(atoll_tile->rect.height == ridge_tile->rect.height);
            OA_CHECK(atoll_tile->rect.height == ridge_height);
        } else {
            OA_CHECK(atoll_tile->rect.height == atoll_height);
            OA_CHECK(ridge_tile->rect.height == ridge_height);
            OA_CHECK(atoll_height < ridge_height);
        }
    }
    // Row one is the language. Row two is the mod, in the same column.
    if (mod_line != nullptr && language_line != nullptr) {
        OA_CHECK(
            language_line->rect.y < mod_line->rect.y && language_line->rect.x == mod_line->rect.x
        );
    }
}

/// Checks every frame.
void every_frame_holds_its_invariants() {
    for (const fixture::NamedFrame& named : fixture::frames())
        check_frame(named);
}

/// Regular shows more rows than Compact. Every class has the section list.
void larger_classes_show_more() {
    const lib::Library library = with_ridge();
    const lib::ScreenState state;
    const std::vector<fixture::NamedFrame> all = fixture::frames();
    const kit::DisplayList compact = laid_out(library, state, all[0].frame);
    const kit::DisplayList regular = laid_out(library, state, all[1].frame);
    const kit::DisplayList large = laid_out(library, state, all[2].frame);
    OA_CHECK(row_count(regular) > row_count(compact));
    OA_CHECK(row_count(compact) >= 1);
    const auto has_nav = [](const kit::DisplayList& list) {
        return std::any_of(list.items.begin(), list.items.end(), [](const kit::Item& item) {
            return item.role == kit::Role::nav;
        });
    };
    OA_CHECK(has_nav(large) && has_nav(regular) && has_nav(compact));
    const kit::Control* all_entry = fixture::named(large, "library.filter.all");
    OA_CHECK(all_entry != nullptr && all_entry->kind == kit::ControlKind::tab);
    OA_CHECK(fixture::named(regular, "library.filter.all") != nullptr);
    OA_CHECK(fixture::named(compact, "library.filter.all") != nullptr);
    // The tabs keep their full names. The tabs are the first stop, entered
    // at Games, and the close mark is last, after the footer.
    OA_CHECK(!compact.tab_order.empty());
    const kit::Control* first_part = order_control(compact, compact.tab_order.front());
    OA_CHECK(first_part != nullptr && first_part->name == "library.tab.games");
    const kit::Control* last_stop = kit::control_of(compact, compact.tab_order.back());
    OA_CHECK(last_stop != nullptr && last_stop->name == "library.close-x");
    const kit::Control* languages = fixture::named(compact, "library.tab.languages");
    OA_CHECK(languages != nullptr && languages->text == "Languages (7)");
    const kit::Control* updates = fixture::named(compact, "library.tab.updates");
    OA_CHECK(
        updates != nullptr &&
        updates->text == "Updates (" + std::to_string(lib::update_count(library)) + ")"
    );
}

/// Languages lists each built-in language ahead of the packs. A built-in
/// row's chip says "Built in", and the language in use says "In use".
/// USE NOW is in the tab order; a pack that is not installed has GET only.
void built_in_languages_show_on_the_list() {
    lib::Library library = fixture::fixture_library();
    lib::set_tab(library, lib::Tab::languages);
    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[1].frame);
    bool deutsch = false;
    for (const kit::Item& item : list.items) {
        const auto* row = std::get_if<kit::ListRowLook>(&item.look);
        if (row == nullptr || row->title != "Deutsch")
            continue;
        bool german = false;
        for (const std::string& line : row->lines)
            german = german || line == "German";
        deutsch = row->chip.has_value() && row->chip->text == "Built in" &&
                  !row->chip->icon.has_value() && german;
    }
    OA_CHECK(deutsch);
    const kit::Control* deutsch_row = fixture::named(list, "library.row.language-de");
    OA_CHECK(deutsch_row != nullptr && deutsch_row->text == "Deutsch");

    lib::select(library, lib::built_in_language_id("de"));
    const kit::DisplayList details = laid_out(library, {}, fixture::frames()[1].frame);
    const kit::Control* use_now = fixture::named(details, "library.action.use-now");
    OA_CHECK(use_now != nullptr && use_now->text == "Use now" && use_now->enabled);
    if (use_now != nullptr)
        OA_CHECK(
            std::find(details.tab_order.begin(), details.tab_order.end(), use_now->id) !=
            details.tab_order.end()
        );
    bool told = false;
    for (const kit::Item& item : details.items)
        told = told || (item.role == kit::Role::text && item.text == "Menus and game text.");
    OA_CHECK(told);
    OA_CHECK(text_item(details, "German") == nullptr);
    lib::open_details(library);
    lib::ScreenState page;
    page.details_page = true;
    const auto compact = laid_out(library, page, fixture::frames()[0].frame);
    for (const auto* view : {&details, &compact}) {
        OA_CHECK(std::any_of(view->items.begin(), view->items.end(), [](const kit::Item& item) {
            const auto* chip = std::get_if<kit::ChipLook>(&item.look);
            return chip && chip->text == "Built in" && chip->state == kit::ChipState::tag;
        }));
    }
    lib::close_details(library);
    OA_CHECK(fixture::named(details, "library.action.get") == nullptr);
    OA_CHECK(fixture::named(details, "library.action.uninstall") == nullptr);

    lib::select(library, {std::string(fixture::added), lib::Kind::language, "pl"});
    const kit::DisplayList in_use = laid_out(library, {}, fixture::frames()[1].frame);
    bool marked = false;
    for (const kit::Item& item : in_use.items) {
        const auto* chip = std::get_if<kit::ChipLook>(&item.look);
        marked = marked || (chip != nullptr && chip->text == "In use" && !chip->icon.has_value());
    }
    OA_CHECK(marked);
    OA_CHECK(fixture::named(in_use, "library.action.use-now") == nullptr);

    lib::select(library, {std::string(fixture::core), lib::Kind::language, "pt-BR"});
    const kit::DisplayList listed = laid_out(library, {}, fixture::frames()[1].frame);
    OA_CHECK(fixture::named(listed, "library.action.get") != nullptr);
    OA_CHECK(fixture::named(listed, "library.action.use-now") == nullptr);
}

/// A row reads its entry's name, and a row's chip says its state.
void rows_name_their_entries() {
    const lib::Library library = with_ridge();
    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[1].frame);
    const kit::Control* base = fixture::named(list, "library.row.base-game");
    OA_CHECK(
        base != nullptr && base->text == "No Mod" && base->kind == kit::ControlKind::list_item &&
        !base->checked
    );
    OA_CHECK(
        !library.visible.empty() && library.entries[library.visible.front()].id.key == "@base-game"
    );
    const kit::Control* ridge = fixture::named(list, "library.row.fixture-core.ridge");
    OA_CHECK(
        ridge != nullptr && ridge->text == "Ridge" && ridge->kind == kit::ControlKind::list_item
    );
    OA_CHECK(ridge != nullptr && ridge->checked);
    // Kit 2's rows are taller, so Frontier's is brought into view.
    lib::ScreenState frontier_state;
    frontier_state.reveal_row = place_of(library, "frontier");
    const kit::DisplayList lower = laid_out(library, frontier_state, fixture::frames()[1].frame);
    const kit::Control* frontier = fixture::named(lower, "library.row.example-mods.frontier");
    OA_CHECK(frontier != nullptr && !frontier->checked);
    const kit::Control* pane = fixture::named(list, "library.list");
    OA_CHECK(pane != nullptr && pane->kind == kit::ControlKind::list && pane->text.empty());
    OA_CHECK(lib::badge_letters("Ridge") == "RID");
    OA_CHECK(lib::badge_letters("TA Zero") == "TZ");
    OA_CHECK(lib::badge_letters("Star of the Sea Pack") == "SOT");
    OA_CHECK(lib::badge_letters("ab") == "AB");
    OA_CHECK(lib::badge_letters("Português (Brasil)") == "PB");
    OA_CHECK(lib::badge_letters("Português (Portugal)") == "PP");
    OA_CHECK(lib::badge_letters("(TA) Desert Pack") == "TDP");
    OA_CHECK(lib::badge_letters("(TA_F)Coma") == "TFC");
    OA_CHECK(lib::badge_letters("(BT)Zedtop Hotsprings") == "BZH");
}

/// A mod of the player's own, which no listing describes, shows its
/// manifest's description in the details.
void an_own_mods_details_show_its_description() {
    lib::Inputs inputs = fixture::fixture_inputs();
    lib::Installed own;
    own.kind = lib::Kind::mod;
    own.key = "own-description";
    own.folder = "own-description";
    own.name = "Own Description";
    own.version = "1.0";
    own.description = "A mod of the player's own.";
    inputs.installed.push_back(own);
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mods);
    lib::select(library, {"", lib::Kind::mod, "own-description"});
    OA_CHECK(library.selected.has_value());
    for (const fixture::NamedFrame& named : fixture::frames()) {
        if (named.frame.size_class == kit::SizeClass::compact)
            continue;
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        bool shown = false;
        for (const kit::Item& item : list.items)
            shown = shown ||
                    (item.role == kit::Role::text && item.text == "A mod of the player's own.");
        if (!shown)
            std::fprintf(stderr, "%s: the description is not in the details\n", named.name.c_str());
        OA_CHECK(shown);
    }
}

/// An empty list says why, and a list the last fetch could not refresh says so above it.
void empty_and_offline_lists_say_why() {
    lib::Library library = with_ridge();
    lib::set_query(library, "zzz");
    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[0].frame);
    bool found = false;
    for (const kit::Item& item : list.items)
        found = found || (item.role == kit::Role::text && item.text == "Nothing matches \"zzz\".");
    OA_CHECK(found);
    OA_CHECK(row_count(list) == 0);

    lib::Inputs inputs = fixture::fixture_inputs();
    inputs.offline = true;
    lib::Library offline;
    lib::refresh(offline, std::move(inputs));
    lib::set_tab(offline, lib::Tab::mods);
    const kit::DisplayList offline_list = laid_out(offline, {}, fixture::frames()[0].frame);
    bool noted = false;
    for (const kit::Item& item : offline_list.items)
        noted = noted ||
                (item.role == kit::Role::text &&
                 item.text == "Showing the list from 4 min ago. OA couldn't reach the registries.");
    OA_CHECK(noted);
    bool marked = false;
    for (const kit::Item& item : offline_list.items)
        marked = marked || (item.role == kit::Role::text && item.text == "offline" &&
                            item.colour == kit::colour::lock);
    OA_CHECK(marked);
    OA_EXPECT_NONE(fixture::outside_window(offline_list, {480, 324}), "offline");
    OA_EXPECT_NONE(meeting_controls(offline_list), "offline");

    // No registry and no package: Mods still starts with the base game, so
    // the empty-list line is not shown.
    lib::Library none;
    lib::refresh(none, {});
    lib::set_tab(none, lib::Tab::mods);
    const kit::DisplayList none_list = laid_out(none, {}, fixture::frames()[0].frame);
    const kit::Control* base_row = fixture::named(none_list, "library.row.base-game");
    OA_CHECK(base_row != nullptr && base_row->text == "No Mod" && base_row->checked);
    bool told = false;
    for (const kit::Item& item : none_list.items)
        told =
            told || (item.role == kit::Role::text &&
                     item.text == "Nothing here yet. Turn a registry on in Settings › Downloads.");
    OA_CHECK(!told);
}

/// Returns a state whose focus shows on a named control.
///
/// @param list the display list
/// @param name the control's name
/// @return the state
lib::ScreenState focused_on(const kit::DisplayList& list, std::string_view name) {
    lib::ScreenState state;
    state.interaction.focused = id_of(list, name);
    state.interaction.focus_shown = true;
    return state;
}

/// Enter on the list opens the details page at Compact, and moves the focus
/// to the first enabled action at Regular.
void enter_opens_details_or_reaches_the_actions() {
    const std::vector<fixture::NamedFrame> all = fixture::frames();
    lib::Library library = with_ridge();
    kit::DisplayList list = laid_out(library, {}, all[0].frame);
    lib::ScreenState state = focused_on(list, "library.list");
    lib::ScreenResult result = lib::library_key(library, state, list, kit::Key::enter);
    OA_CHECK(result.redraw && !result.action);
    OA_CHECK(library.details_open && state.details_page);
    list = laid_out(library, state, all[0].frame);
    OA_CHECK(fixture::named(list, "library.back") != nullptr);
    OA_CHECK(state.interaction.focused == id_of(list, "library.action.update"));

    lib::Library wide = with_ridge();
    kit::DisplayList wide_list = laid_out(wide, {}, all[1].frame);
    lib::ScreenState wide_state = focused_on(wide_list, "library.list");
    result = lib::library_key(wide, wide_state, wide_list, kit::Key::enter);
    OA_CHECK(result.redraw && !result.action);
    OA_CHECK(!wide.details_open);
    OA_CHECK(wide_state.interaction.focused == id_of(wide_list, "library.action.update"));
}

/// Escape clears a search that has the focus, else leaves the details page,
/// else closes.
void escape_clears_leaves_or_closes() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Library library = with_ridge();
    kit::DisplayList list = laid_out(library, {}, compact);
    lib::ScreenState state = focused_on(list, "library.search");
    OA_CHECK(lib::library_text(library, state, list, "ri").redraw);
    OA_CHECK(library.query == "ri" && state.search.text == "ri");
    list = laid_out(library, state, compact);
    lib::ScreenResult result = lib::library_key(library, state, list, kit::Key::escape);
    OA_CHECK(!result.action && library.query.empty() && state.search.text.empty());

    lib::select(library, fixture::ridge_id());
    lib::open_details(library);
    state = {};
    state.details_page = true;
    list = laid_out(library, state, compact);
    result = lib::library_key(library, state, list, kit::Key::escape);
    OA_CHECK(!result.action && !library.details_open && !state.details_page);

    list = laid_out(library, state, compact);
    result = lib::library_key(library, state, list, kit::Key::escape);
    OA_CHECK(result.action == lib::Action::close);
}

/// Ctrl+Tab and Ctrl+Shift+Tab, and the controller's RB and LB, change tabs
/// both ways round.
void tab_commands_change_tabs() {
    lib::Library library = with_ridge();
    lib::ScreenState state;
    const kit::Frame regular = fixture::frames()[1].frame;
    kit::DisplayList list = laid_out(library, state, regular);
    OA_CHECK(lib::library_command(library, state, list, lib::ScreenCommand::next_tab).redraw);
    OA_CHECK(library.tab == lib::Tab::maps);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::previous_tab));
    OA_CHECK(library.tab == lib::Tab::mods);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::previous_tab));
    OA_CHECK(library.tab == lib::Tab::replays);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::previous_tab));
    OA_CHECK(library.tab == lib::Tab::active);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::previous_tab));
    OA_CHECK(library.tab == lib::Tab::games);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::previous_tab));
    OA_CHECK(library.tab == lib::Tab::registries);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::next_tab));
    OA_CHECK(library.tab == lib::Tab::games);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::next_tab));
    OA_CHECK(library.tab == lib::Tab::active);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::next_tab));
    OA_CHECK(library.tab == lib::Tab::replays);
    list = laid_out(library, state, regular);
    static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::next_tab));
    OA_CHECK(library.tab == lib::Tab::mods);
}

/// The controller's X asks for the selected entry's first action when it is
/// GET, UPDATE, CANCEL or RETRY and enabled; Y gives the search the focus;
/// B leaves the details page, else closes.
void controller_buttons() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Library library = with_ridge();
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, compact);
    lib::ScreenResult result =
        lib::library_command(library, state, list, lib::ScreenCommand::first_action);
    OA_CHECK(result.action == lib::Action::update && result.entry == fixture::ridge_id());

    lib::select(library, {std::string(fixture::added), lib::Kind::mod, "hollow"});
    result = lib::library_command(library, state, list, lib::ScreenCommand::first_action);
    OA_CHECK(!result.action);
    lib::select(library, {std::string(fixture::core), lib::Kind::mod, "bastion"});
    result = lib::library_command(library, state, list, lib::ScreenCommand::first_action);
    OA_CHECK(!result.action);
    lib::select(library, {std::string(fixture::core), lib::Kind::mod, "ta-zero"});
    result = lib::library_command(library, state, list, lib::ScreenCommand::first_action);
    OA_CHECK(result.action == lib::Action::cancel);

    result = lib::library_command(library, state, list, lib::ScreenCommand::find);
    list = laid_out(library, state, compact);
    OA_CHECK(
        state.interaction.focus_shown && state.interaction.focused == id_of(list, "library.search")
    );
    OA_CHECK(lib::focused_field(state, list).has_value());

    lib::select(library, fixture::ridge_id());
    lib::open_details(library);
    state = {};
    state.details_page = true;
    list = laid_out(library, state, compact);
    result = lib::library_command(library, state, list, lib::ScreenCommand::back);
    OA_CHECK(!result.action && !library.details_open && !state.details_page);
    list = laid_out(library, state, compact);
    result = lib::library_command(library, state, list, lib::ScreenCommand::back);
    OA_CHECK(result.action == lib::Action::close);
}

/// On the list, Up and Down move the selection and keep the focus; past the
/// last row the focus leaves the list. Page Down moves by the rows shown,
/// Home and End go to the ends, and the list scrolls to keep the selection.
void list_keys_move_the_selection() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Library library = fixture::fixture_library();
    kit::DisplayList list = laid_out(library, {}, compact);
    lib::ScreenState state = focused_on(list, "library.list");
    const kit::ControlId pane = state.interaction.focused;
    const auto selected_place = [&library]() {
        for (std::size_t place = 0; place < library.visible.size(); ++place)
            if (library.entries[library.visible[place]].id == *library.selected)
                return place;
        return library.visible.size();
    };
    OA_CHECK(selected_place() == 0);
    OA_CHECK(lib::library_key(library, state, list, kit::Key::down).redraw);
    OA_CHECK(selected_place() == 1 && state.interaction.focused == pane);
    const std::size_t shown_rows = row_count(list);
    list = laid_out(library, state, compact);
    static_cast<void>(lib::library_key(library, state, list, kit::Key::page_down));
    OA_CHECK(selected_place() == 1 + shown_rows);
    OA_CHECK(state.list_scroll > 0);
    list = laid_out(library, state, compact);
    static_cast<void>(lib::library_key(library, state, list, kit::Key::home));
    OA_CHECK(selected_place() == 0 && state.list_scroll == 0);
    list = laid_out(library, state, compact);
    static_cast<void>(lib::library_key(library, state, list, kit::Key::end));
    OA_CHECK(selected_place() + 1 == library.visible.size());
    list = laid_out(library, state, compact);
    OA_CHECK(
        fixture::named(list, "library.row.fixture-core.quarry") != nullptr || row_count(list) > 0
    );
    static_cast<void>(lib::library_key(library, state, list, kit::Key::down));
    OA_CHECK(selected_place() + 1 == library.visible.size());
    OA_CHECK(state.interaction.focused != pane);
    // Left and Right move by where controls sit, never along Tab's order.
    lib::select(library, fixture::ridge_id());
    list = laid_out(library, state, fixture::frames()[1].frame);
    state = focused_on(list, "library.list");
    static_cast<void>(lib::library_key(library, state, list, kit::Key::right));
    // Right lands in the details beside the list: a tag pill, or an action
    // in the bar at the details' foot.
    const kit::Control* focused = kit::control_of(list, state.interaction.focused);
    OA_CHECK(
        focused != nullptr &&
        (starts(focused->name, "library.action.") || starts(focused->name, "library.detail."))
    );
}

/// The Library opens as the game does: the tab's search is focused and the
/// ring is shown before the layout, and focus_opened leaves that focus.
/// Tab and Shift+Tab move on from the search. Typing at open searches.
void the_screen_opens_on_its_search() {
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::mods);
    lib::ScreenState state;
    lib::focus_tab_search(library, state);
    const kit::DisplayList list = laid_out(library, state, regular);
    const kit::Control* search = fixture::named(list, "library.search");
    OA_CHECK(search != nullptr);
    if (search == nullptr)
        return;
    OA_CHECK(state.interaction.focused == search->id && state.interaction.focus_shown);
    const kit::ControlId kept = state.interaction.focused;
    kit::focus_opened(state.interaction, list, false);
    OA_CHECK(state.interaction.focused == kept && state.interaction.focus_shown);
    bool drawn = false;
    for (const kit::Item& item : list.items)
        if (const auto* look = std::get_if<kit::SearchLook>(&item.look))
            if (look->focused)
                drawn = true;
    OA_CHECK(drawn);

    const auto at = std::find(list.tab_order.begin(), list.tab_order.end(), search->id);
    OA_CHECK(at != list.tab_order.end());
    if (at == list.tab_order.end() || list.tab_order.empty())
        return;
    const kit::ControlId next = kit::next_in_tab_order(list, search->id, true);
    const kit::ControlId previous = kit::next_in_tab_order(list, search->id, false);
    std::ignore = lib::library_key(library, state, list, kit::Key::tab);
    OA_CHECK(state.interaction.focused == next && state.interaction.focus_shown);

    lib::Library backing = with_ridge();
    lib::set_tab(backing, lib::Tab::mods);
    lib::ScreenState back;
    lib::focus_tab_search(backing, back);
    const kit::DisplayList back_list = laid_out(backing, back, regular);
    kit::focus_opened(back.interaction, back_list, false);
    std::ignore = lib::library_key(backing, back, back_list, kit::Key::back_tab);
    OA_CHECK(back.interaction.focused == previous && back.interaction.focus_shown);

    lib::Library typed_library = with_ridge();
    lib::set_tab(typed_library, lib::Tab::mods);
    lib::ScreenState typed;
    lib::focus_tab_search(typed_library, typed);
    const kit::DisplayList typed_list = laid_out(typed_library, typed, regular);
    kit::focus_opened(typed.interaction, typed_list, false);
    OA_CHECK(lib::library_text(typed_library, typed, typed_list, "ridge").redraw);
    OA_CHECK(typed_library.query == "ridge");
    OA_CHECK(typed.search.text == "ridge");
}

lib::ScreenResult click(
    lib::Library& library,
    lib::ScreenState& state,
    const kit::DisplayList& list,
    std::string_view name,
    int32_t finger_reach = 0
);

/// A click in the search, a pointer move and then typing leave the text in
/// the field, and the field is still drawn focused.
void a_pointer_move_keeps_the_search() {
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::mods);
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, regular);
    std::ignore = click(library, state, list, "library.search");
    const kit::Control* search = fixture::named(list, "library.search");
    OA_CHECK(search != nullptr);
    if (search == nullptr)
        return;
    const kit::Point away{search->rect.x + search->rect.width + 24, search->rect.y + 4};
    std::ignore = lib::library_pointer(library, state, list, lib::PointerKind::move, 0, away, 0);
    OA_CHECK(lib::library_text(library, state, list, "ridge").redraw);
    OA_CHECK(library.query == "ridge");
    OA_CHECK(state.search.text == "ridge");
    list = laid_out(library, state, regular);
    bool drawn = false;
    for (const kit::Item& item : list.items)
        if (const auto* look = std::get_if<kit::SearchLook>(&item.look))
            if (look->focused && look->field.text == "ridge")
                drawn = true;
    OA_CHECK(drawn);
}

/// Tab and Shift+Tab follow the declared order.
void tab_follows_the_declared_order() {
    lib::Library library = with_ridge();
    const kit::Frame large = fixture::frames()[2].frame;
    kit::DisplayList list = laid_out(library, {}, large);
    lib::ScreenState state;
    std::vector<kit::ControlId> visited;
    for (std::size_t step = 0; step < list.tab_order.size(); ++step) {
        static_cast<void>(lib::library_key(library, state, list, kit::Key::tab));
        visited.push_back(state.interaction.focused);
        list = laid_out(library, state, large);
    }
    // A state that has not been given the search walks from the first stop,
    // so the first Tab lands on the second and a full cycle ends on the
    // first. A group is entered at the part the keys return to.
    std::vector<kit::ControlId> opened_walk;
    if (!list.tab_order.empty()) {
        for (std::size_t index = 1; index < list.tab_order.size(); ++index)
            opened_walk.push_back(kit::composite_landing(list, list.tab_order[index]));
        opened_walk.push_back(kit::composite_landing(list, list.tab_order.front()));
    }
    OA_CHECK(visited == opened_walk);
    OA_CHECK(state.interaction.focus_shown);
    OA_CHECK(state.interaction.focused == kit::composite_landing(list, list.tab_order.front()));
    static_cast<void>(lib::library_key(library, state, list, kit::Key::back_tab));
    OA_CHECK(state.interaction.focused == list.tab_order.back());

    // The orders, by name: Compact's list page and its details page, and
    // Regular's ends. A group is named once.
    const auto names_of = [](const kit::DisplayList& laid) {
        std::vector<std::string> names;
        for (const kit::ControlId id : laid.tab_order) {
            if (const kit::Control* control = kit::control_of(laid, id))
                names.push_back(control->name);
            else
                for (const kit::Composite& composite : laid.composites)
                    if (composite.id == id)
                        names.push_back(composite.name);
        }
        return names;
    };
    const kit::Frame compact = fixture::frames()[0].frame;
    const std::vector<std::string> compact_order{
        "library.tabs",
        "library.search",
        "library.tags",
        "library.filters",
        "library.list",
        "library.details",
        "library.close",
        "library.close-x",
    };
    OA_CHECK(names_of(laid_out(library, {}, compact)) == compact_order);
    lib::open_details(library);
    lib::ScreenState page;
    page.details_page = true;
    const std::vector<std::string> page_order{
        "library.detail-tags",
        "library.action.update",
        "library.action.play-now",
        "library.action.roll-back",
        "library.action",
        "library.back",
        "library.close-x",
    };
    OA_CHECK(names_of(laid_out(library, page, compact)) == page_order);
    lib::close_details(library);
    const std::vector<std::string> regular =
        names_of(laid_out(library, {}, fixture::frames()[1].frame));
    const std::vector<std::string> regular_end{
        "library.list",
        "library.detail-tags",
        "library.action.update",
        "library.action.play-now",
        "library.action.roll-back",
        "library.action.uninstall",
        "library.action.open-folder",
        "library.action.homepage",
        "library.close",
        "library.close-x",
    };
    OA_CHECK(regular.size() == regular_end.size() + 4);
    OA_CHECK(std::equal(regular_end.rbegin(), regular_end.rend(), regular.rbegin()));
    OA_CHECK(
        regular.size() > 4 && regular[0] == "library.tabs" && regular[1] == "library.search" &&
        regular[2] == "library.filters" && regular[3] == "library.tags"
    );
}

/// Presses a control with the pointer: a press and a release at its centre.
///
/// @param library the model
/// @param state the screen's state
/// @param list the display list
/// @param name the control's name
/// @param finger_reach 0 for a mouse, else a finger's reach
/// @return what the release asked of the host
lib::ScreenResult click(
    lib::Library& library,
    lib::ScreenState& state,
    const kit::DisplayList& list,
    std::string_view name,
    int32_t finger_reach
) {
    const kit::Control* control = fixture::named(list, name);
    OA_CHECK(control != nullptr);
    if (control == nullptr)
        return {};
    const kit::Point at = centre_of(*control);
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::down, 1, at, finger_reach)
    );
    return lib::library_pointer(library, state, list, lib::PointerKind::up, 1, at, finger_reach);
}

/// Checks the four games, target sizes, switching lock and installation
/// through the same controls a pointer, keyboard or pad presses.
void games_are_the_first_section() {
    for (const auto& frame : fixture::frames()) {
        lib::Library library;
        auto& rows = library.inputs.games.rows;
        rows[0].installed = true;
        rows[0].playing = true;
        rows[0].version = "3.1c";
        rows[2].installed = true;
        rows[2].version = "4.0BB";
        lib::ScreenState state;
        lib::focus_tab_search(library, state);
        const auto lay_out = [&]() {
            auto list = laid_out(library, state, frame.frame);
            OA_EXPECT_NONE(
                fixture::outside_window(list, lib::window_size(frame.frame)), frame.name
            );
            OA_EXPECT_NONE(meeting_controls(list), frame.name);
            OA_EXPECT_NONE(order_problems(list), frame.name);
            OA_EXPECT_NONE(name_problems(list), frame.name);
            OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), frame.name);
            return list;
        };
        // With Kingdoms running, Right on Games leads to Play even
        // when the title bar has a wide Refresh button.
        library.inputs.can_check = true;
        library.text.shown = [](void*, std::string_view text) -> std::string_view {
            return text == "Refresh" ? "Auffrischen" : text;
        };
        rows[0].playing = false;
        rows[2].playing = true;
        const auto kingdoms = lay_out();
        OA_CHECK(lib::library_key(library, state, kingdoms, kit::Key::right).redraw);
        OA_CHECK(state.interaction.focused == id_of(kingdoms, "library.games.totala.play"));
        rows[0].playing = true;
        rows[2].playing = false;
        library.inputs.can_check = false;
        library.text = {};
        lib::focus_tab_search(library, state);
        auto list = lay_out();
        const auto control = [&](std::string_view name) {
            const auto* found = fixture::named(list, name);
            OA_CHECK(found != nullptr);
            return found == nullptr ? kit::Control{} : *found;
        };
        int32_t cards_end = 0;
        for (const kit::Item& item : list.items) {
            const auto* face = std::get_if<kit::ButtonLook>(&item.look);
            if (face != nullptr && face->style == kit::ButtonStyle::inset)
                cards_end = std::max(cards_end, item.rect.y + item.rect.height);
        }
        const int32_t footer = control("library.close").rect.y;
        OA_CHECK(
            cards_end < footer &&
            footer - cards_end < kit::metrics_of(frame.frame.size_class).control_height
        );
        OA_CHECK(control("library.tab.games").checked);
        OA_CHECK(state.interaction.focused == id_of(list, "library.tab.games"));
        OA_CHECK(!lib::focused_field(state, list));
        OA_CHECK(fixture::named(list, "library.search") == nullptr);
        OA_CHECK(fixture::named(list, "library.details") == nullptr);
        OA_CHECK(fixture::named(list, "library.filter.all") == nullptr);
        OA_CHECK(fixture::named(list, "library.games.totala.play") == nullptr);
        OA_CHECK(shows_pill(list, "Playing"));
        OA_CHECK(control("library.games.totala.state").text == "Playing · 3.1c");
        OA_CHECK(control("library.games.kingdoms.state").text == "Installed · 4.0BB");
        OA_CHECK(control("library.games.kingdoms-demo.state").text == "Not installed");
        constexpr std::array names{
            "Total Annihilation",
            "Total Annihilation Demo",
            "Total Annihilation: Kingdoms",
            "Total Annihilation: Kingdoms Demo"
        };
        int32_t previous = 0;
        std::size_t index = 0;
        for (const auto* id : {"totala", "totala-demo", "kingdoms", "kingdoms-demo"}) {
            const auto name = control("library.games." + std::string(id) + ".name");
            OA_CHECK(name.text == names[index]);
            OA_CHECK(words_in(list, name.rect) == names[index]);
            OA_CHECK(!name.focusable && !name.enabled && name.rect.y > previous);
            previous = name.rect.y;
            ++index;
        }
        constexpr std::array actions{
            "library.games.totala-demo.install",
            "library.games.kingdoms.play",
            "library.games.kingdoms-demo.install"
        };
        for (const auto* name : actions) {
            const auto button = control(name);
            OA_CHECK(button.enabled && button.focusable);
            OA_CHECK(button.rect.width >= 44 && button.rect.height >= 44);
            const auto& metrics = kit::metrics_of(frame.frame.size_class);
            OA_CHECK(std::any_of(list.items.begin(), list.items.end(), [&](const auto& item) {
                const auto* look = std::get_if<kit::ButtonLook>(&item.look);
                return item.control == button.id && look && look->font == kit::FontRole::regular &&
                       look->style == kit::ButtonStyle::plain &&
                       item.rect.height == metrics.control_height &&
                       item.rect.width >= 2 * metrics.control_height &&
                       item.rect.y + item.rect.height / 2 == button.rect.y + button.rect.height / 2;
            }));
            OA_CHECK(kit::hit(list, {button.rect.x, button.rect.y}) == button.id);
            OA_CHECK(button.label.starts_with(button.text + " · Total Annihilation"));
            OA_CHECK(!button.description.empty());
        }
        OA_CHECK(lib::library_key(library, state, list, kit::Key::tab).redraw);
        OA_CHECK(state.interaction.focused == id_of(list, actions[0]));
        OA_CHECK(lib::library_key(library, state, list, kit::Key::down).redraw);
        OA_CHECK(
            lib::library_key(library, state, list, kit::Key::enter).game ==
            lib::slot_of(oa::platform::GameId::kingdoms, false)
        );
        OA_CHECK(
            click(library, state, list, actions[0], 12).game ==
            lib::slot_of(oa::platform::GameId::totala, true)
        );
        OA_CHECK(
            click(library, state, list, actions[2]).game ==
            lib::slot_of(oa::platform::GameId::kingdoms, true)
        );
        // The second press of a double click finds Cancel where Install was.
        const auto twice = centre_of(control(actions[2]));
        rows[3].installing = true;
        rows[3].percent = 37;
        list = lay_out();
        OA_CHECK(control("library.games.kingdoms-demo.state").text == "Downloading · 37%");
        OA_CHECK(std::any_of(list.items.begin(), list.items.end(), [](const auto& item) {
            const auto* bar = std::get_if<kit::ProgressLook>(&item.look);
            return bar != nullptr && bar->done == 37 && bar->whole == 100;
        }));
        OA_CHECK(!control(actions[0]).enabled && !control(actions[1]).enabled);
        OA_CHECK(
            click(library, state, list, "library.games.kingdoms-demo.cancel", 12).game ==
            lib::slot_of(oa::platform::GameId::kingdoms, true)
        );
        for (const int32_t reach : {0, 12}) {
            OA_CHECK(kit::hit(list, twice) == id_of(list, "library.games.kingdoms-demo.cancel"));
            for (const uint8_t clicks : {uint8_t{2}, uint8_t{3}, uint8_t{1}}) {
                for (const auto kind : {lib::PointerKind::down, lib::PointerKind::up}) {
                    const auto result =
                        lib::library_pointer(library, state, list, kind, 1, twice, reach, clicks);
                    const bool cancels = clicks == 1 && kind == lib::PointerKind::up;
                    OA_CHECK(result.game.has_value() == cancels);
                }
            }
        }
        rows[3].status = "Enter this code on the verification page.";
        rows[3].verification = "downloads.example.net/verify · HXQ7-4KP2";
        list = lay_out();
        OA_CHECK(control("library.games.verification").text == rows[3].verification);
        const auto point = centre_of(control("library.games.kingdoms-demo.cancel"));
        std::ignore =
            lib::library_pointer(library, state, list, lib::PointerKind::down, 1, point, 0);
        rows[3] = {};
        rows[3].installed = true;
        list = lay_out();
        OA_CHECK(
            !lib::library_pointer(library, state, list, lib::PointerKind::up, 1, point, 0).game
        );
        rows[3] = {};
        rows[3].error = "Core Prime is unavailable.";
        list = lay_out();
        OA_CHECK(control("library.games.kingdoms-demo.state").text == "Core Prime is unavailable.");
        OA_CHECK(control(actions[2]).enabled);
        rows[3] = {};
        library.inputs.in_match = true;
        list = lay_out();
        OA_CHECK(control("library.games.lock").text == "Switch games from the main menu.");
        for (const auto* name : actions) {
            OA_CHECK(!control(name).enabled);
            OA_CHECK(!click(library, state, list, name, 12).game);
        }
        library.inputs.in_match = false;
        rows[2] = {};
        rows[1].installed = true;
        list = lay_out();
        OA_CHECK(control("library.games.kingdoms.state").text == "Files not found");
        OA_CHECK(
            click(library, state, list, "library.games.kingdoms.locate").game ==
            lib::slot_of(oa::platform::GameId::kingdoms, false)
        );
        OA_CHECK(
            click(library, state, list, "library.games.totala-demo.play").game ==
            lib::slot_of(oa::platform::GameId::totala, true)
        );
        // From a demo to its own full game, the other game is not what closes.
        using Slot = lib::GameSlot;
        const auto lead = [](Slot target, Slot from) {
            lib::Library played;
            played.inputs.games.rows[static_cast<std::size_t>(from)].playing = true;
            return lib::switch_game_question(played, target).lead;
        };
        for (const auto from :
             {lib::slot_of(oa::platform::GameId::kingdoms, false),
              lib::slot_of(oa::platform::GameId::kingdoms, true)})
            OA_CHECK(lead(lib::slot_of(oa::platform::GameId::totala, false), from)
                         .starts_with("Kingdoms closes."));
        for (const auto from :
             {lib::slot_of(oa::platform::GameId::totala, false),
              lib::slot_of(oa::platform::GameId::totala, true)})
            OA_CHECK(lead(lib::slot_of(oa::platform::GameId::kingdoms, false), from)
                         .starts_with("Total Annihilation closes."));
        OA_CHECK(
            lead(
                lib::slot_of(oa::platform::GameId::totala, false),
                lib::slot_of(oa::platform::GameId::totala, true)
            ) == "Total Annihilation"
        );
        OA_CHECK(
            lead(
                lib::slot_of(oa::platform::GameId::kingdoms, false),
                lib::slot_of(oa::platform::GameId::kingdoms, true)
            ) == "Total Annihilation: Kingdoms"
        );
        for (const auto from :
             {lib::slot_of(oa::platform::GameId::totala, false),
              lib::slot_of(oa::platform::GameId::totala, true),
              lib::slot_of(oa::platform::GameId::kingdoms, false),
              lib::slot_of(oa::platform::GameId::kingdoms, true)}) {
            OA_CHECK(
                lead(lib::slot_of(oa::platform::GameId::totala, true), from) ==
                "The current game will close and Total Annihilation Demo will start."
            );
            OA_CHECK(
                lead(lib::slot_of(oa::platform::GameId::kingdoms, true), from) ==
                "The current game will close and Total Annihilation: Kingdoms Demo will start."
            );
        }
        library.inputs.games.only_section = true;
        library.inputs.games.command_line_chose = true;
        list = lay_out();
        OA_CHECK(!control("library.games.kingdoms.locate").enabled);
        OA_CHECK(fixture::named(list, "library.tab.active") == nullptr);
        OA_CHECK(fixture::named(list, "library.refresh") == nullptr);
        OA_CHECK(!lib::library_command(library, state, list, lib::ScreenCommand::next_tab).redraw);
        OA_CHECK(library.tab == lib::Tab::games);
    }
}

/// A running game that is none of the four has its own card above theirs: its
/// name and that it is playing, and no button. The four move down for it,
/// keep their buttons and none of them is said to play.
void a_game_without_a_row_is_the_one_playing() {
    for (const auto& size : fixture::frames()) {
        lib::Library library = with_ridge();
        lib::set_tab(library, lib::Tab::games);
        library.inputs.games = {};
        for (lib::GameRow& row : library.inputs.games.rows)
            row.installed = true;
        lib::ScreenState state;
        const kit::DisplayList four = laid_out(library, state, size.frame);
        OA_CHECK(fixture::named(four, "library.games.towers.name") == nullptr);
        library.inputs.games.running = {"towers", "Two towers"};
        const kit::DisplayList list = laid_out(library, state, size.frame);
        const kit::Control* name = fixture::named(list, "library.games.towers.name");
        const kit::Control* status = fixture::named(list, "library.games.towers.state");
        const kit::Control* first = fixture::named(list, "library.games.totala.name");
        const kit::Control* play = fixture::named(list, "library.games.totala.play");
        OA_CHECK(name != nullptr && status != nullptr && first != nullptr && play != nullptr);
        if (name == nullptr || status == nullptr || first == nullptr || play == nullptr)
            continue;
        OA_CHECK(name->text == "Two towers");
        OA_CHECK(status->text == "Playing");
        OA_CHECK(status->rect.y + status->rect.height <= first->rect.y);
        OA_CHECK(fixture::named(list, "library.games.towers.play") == nullptr);
        const kit::Control* last = fixture::named(list, "library.games.kingdoms-demo.state");
        const kit::Control* close = fixture::named(list, "library.close");
        OA_CHECK(last != nullptr && close != nullptr);
        if (last != nullptr && close != nullptr)
            OA_CHECK(last->rect.y + last->rect.height <= close->rect.y);
    }
}

/// At Compact, with no mod played, a click on the base-game row opens its
/// details on Back. A pointer move hides the ring, and Return still presses
/// Back.
void a_move_after_a_click_presses_back() {
    lib::Inputs inputs = fixture::fixture_inputs();
    for (lib::Installed& package : inputs.installed)
        package.playing = false;
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mods);
    lib::ScreenState state;
    lib::focus_tab_search(library, state);
    const kit::Frame compact = fixture::frames()[0].frame;
    kit::DisplayList list = laid_out(library, state, compact);
    std::ignore = click(library, state, list, "library.row.base-game");
    if (!library.details_open || !state.details_page)
        std::fprintf(stderr, "the base-game row did not open its details\n");
    OA_CHECK(library.details_open && state.details_page);
    OA_CHECK(state.interaction.focus_shown);
    list = laid_out(library, state, compact);
    const kit::Control* focused = kit::control_of(list, state.interaction.focused);
    if (focused == nullptr || focused->name != "library.back") {
        std::fprintf(
            stderr,
            "the details focused \"%s\"\n",
            focused != nullptr ? focused->name.c_str() : "nothing"
        );
    }
    OA_CHECK(focused != nullptr && focused->name == "library.back");
    const kit::ControlId back = state.interaction.focused;
    std::ignore =
        lib::library_pointer(library, state, list, lib::PointerKind::move, 0, kit::Point{4, 4}, 0);
    OA_CHECK(state.interaction.focus_shown && state.interaction.pointer_hid_ring);
    OA_CHECK(state.interaction.focused == back);
    std::ignore = lib::library_key(library, state, list, kit::Key::enter);
    if (library.details_open || state.details_page)
        std::fprintf(stderr, "return after the move did not press Back\n");
    OA_CHECK(!library.details_open && !state.details_page);
    // The page Back returns to lists the focused control, so a screen reader
    // hears where the keys now act.
    list = laid_out(library, state, compact);
    OA_CHECK(kit::control_of(list, state.interaction.focused) != nullptr);
}

/// A click, a double click or a tap on a row selects it and gets nothing; at
/// Compact it opens the row's details page. An action's button asks for its
/// action, and a label takes no press.
void pressing_rows_selects_and_never_gets() {
    const std::vector<fixture::NamedFrame> all = fixture::frames();
    lib::Library library = with_ridge();
    lib::ScreenState state;
    // Kit 2's rows are taller, so Frontier's is brought into view.
    state.reveal_row = place_of(library, "frontier");
    kit::DisplayList list = laid_out(library, state, all[1].frame);
    const lib::EntryId frontier{std::string(fixture::added), lib::Kind::mod, "frontier"};
    lib::ScreenResult result = click(library, state, list, "library.row.example-mods.frontier");
    OA_CHECK(!result.action && library.selected == frontier);
    list = laid_out(library, state, all[1].frame);
    result = click(library, state, list, "library.row.example-mods.frontier");
    OA_CHECK(!result.action && library.selected == frontier);
    result = click(library, state, list, "library.row.example-mods.frontier", 12);
    OA_CHECK(!result.action && library.selected == frontier && !library.details_open);

    list = laid_out(library, state, all[1].frame);
    result = click(library, state, list, "library.action.cancel");
    OA_CHECK(result.action == lib::Action::cancel && result.entry == frontier);
    const kit::Control* status = fixture::named(list, "library.status");
    OA_CHECK(status != nullptr && kit::hit(list, centre_of(*status)) != status->id);

    lib::Library small = with_ridge();
    lib::ScreenState small_state;
    small_state.reveal_row = place_of(small, "cinder");
    kit::DisplayList small_list = laid_out(small, small_state, all[0].frame);
    const lib::EntryId cinder{std::string(fixture::core), lib::Kind::mod, "cinder"};
    result = click(small, small_state, small_list, "library.row.fixture-core.cinder");
    OA_CHECK(!result.action && small.selected == cinder);
    OA_CHECK(small.details_open && small_state.details_page);
    small_list = laid_out(small, small_state, all[0].frame);
    OA_CHECK(fixture::named(small_list, "library.back") != nullptr);
    result = click(small, small_state, small_list, "library.back");
    OA_CHECK(!result.action && !small.details_open);
    small_list = laid_out(small, small_state, all[0].frame);
    result = click(small, small_state, small_list, "library.close");
    OA_CHECK(result.action == lib::Action::close);
    // The header's refresh icon asks for nothing until a registry can be
    // asked, and nothing while the registries are being asked.
    const kit::Control* refresh_off = fixture::named(small_list, "library.refresh");
    OA_CHECK(refresh_off != nullptr && !refresh_off->enabled && refresh_off->text == "Refresh");
    result = click(small, small_state, small_list, "library.refresh");
    OA_CHECK(!result.action);
    OA_CHECK(
        lib::library_command(small, small_state, small_list, lib::ScreenCommand::refresh).action ==
        std::nullopt
    );
    small.inputs.can_check = true;
    small_list = laid_out(small, small_state, all[0].frame);
    const kit::Control* refresh_on = fixture::named(small_list, "library.refresh");
    OA_CHECK(refresh_on != nullptr && refresh_on->enabled && refresh_on->text == "Refresh");
    result = click(small, small_state, small_list, "library.refresh");
    OA_CHECK(result.action == lib::Action::check_now);
    OA_CHECK(
        lib::library_command(small, small_state, small_list, lib::ScreenCommand::refresh).action ==
        lib::Action::check_now
    );
    small.inputs.checking = true;
    small_state.refresh_turn = 2;
    small_list = laid_out(small, small_state, all[0].frame);
    const kit::Control* refreshing = fixture::named(small_list, "library.refresh");
    OA_CHECK(refreshing != nullptr && !refreshing->enabled && refreshing->text == "Refreshing");
    result = click(small, small_state, small_list, "library.refresh");
    OA_CHECK(!result.action);
    bool turning = false;
    for (const kit::Item& item : small_list.items) {
        if (item.role != kit::Role::button || refreshing == nullptr ||
            item.control != refreshing->id)
            continue;
        const auto* look = std::get_if<kit::ButtonLook>(&item.look);
        turning = look != nullptr && look->mark == kit::ButtonMark::refresh && look->turning &&
                  look->turn == 2;
    }
    OA_CHECK(turning);
}

/// A row's state icon: a circled up-arrow pressed as UPDATE and a download
/// arrow pressed as GET, each a button named after its row with the word it
/// replaces as its text, enabled only while that button is, at every size
/// class. A press on one asks for its action for its row's entry and
/// selects it; a blocked or queued one takes no press, which reaches the
/// row instead. An installed row's circled check is no control.
void row_icons_are_get_and_update() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::Library library = with_ridge();
        lib::ScreenState state;
        kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Control* row = fixture::named(list, "library.row.fixture-core.ridge");
        const kit::Control* update = fixture::named(list, "library.row.fixture-core.ridge.update");
        OA_CHECK(row != nullptr && update != nullptr);
        if (row == nullptr || update == nullptr)
            continue;
        OA_CHECK(update->kind == kit::ControlKind::button && update->enabled);
        OA_CHECK(update->text == "Update" && !update->focusable);
        OA_CHECK(kit::wholly_in(update->rect, row->rect));
        OA_CHECK(update->rect.width >= 2 * kit::compact_metrics.state_icon_side);
        OA_CHECK(kit::hit(list, centre_of(*update)) == update->id);
        OA_CHECK(fixture::named(list, "library.row.fixture-core.bastion.get") == nullptr);
        OA_CHECK(fixture::named(list, "library.row.fixture-core.bastion.update") == nullptr);
    }

    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = fixture::fixture_library();
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, regular);
    lib::ScreenResult result = click(library, state, list, "library.row.fixture-core.ridge.update");
    OA_CHECK(result.action == lib::Action::update && result.entry == fixture::ridge_id());
    OA_CHECK(library.selected == fixture::ridge_id() && !library.details_open);

    // A blocked update: dimmed, listed, and no press; a press there selects the row.
    const lib::EntryId ironclad{std::string(fixture::core), lib::Kind::mod, "ironclad"};
    list = laid_out(library, state, regular);
    const kit::Control* blocked = fixture::named(list, "library.row.fixture-core.ironclad.update");
    OA_CHECK(blocked != nullptr && !blocked->enabled && blocked->text == "Update");
    if (blocked != nullptr) {
        const kit::Point at = centre_of(*blocked);
        static_cast<void>(
            lib::library_pointer(library, state, list, lib::PointerKind::down, 1, at, 0)
        );
        result = lib::library_pointer(library, state, list, lib::PointerKind::up, 1, at, 0);
        OA_CHECK(!result.action && library.selected == ironclad);
    }

    // GET: one that can act asks for it; one blocked by missing hacks, and
    // one already queued, take no press.
    lib::set_query(library, "quarry");
    list = laid_out(library, state, regular);
    const kit::Control* get = fixture::named(list, "library.row.fixture-core.quarry.get");
    OA_CHECK(get != nullptr && get->enabled && get->text == "Get");
    const lib::EntryId quarry{std::string(fixture::core), lib::Kind::mod, "quarry"};
    result = click(library, state, list, "library.row.fixture-core.quarry.get");
    OA_CHECK(result.action == lib::Action::get && result.entry == quarry);
    for (const std::string_view key : {"hollow", "frontier"}) {
        lib::set_query(library, key);
        list = laid_out(library, state, regular);
        const std::string name = "library.row.example-mods." + std::string(key) + ".get";
        const kit::Control* off = fixture::named(list, name);
        OA_CHECK(off != nullptr && !off->enabled);
        if (off != nullptr)
            OA_CHECK(kit::hit(list, centre_of(*off)) != off->id);
    }
}

/// The wheel scrolls the pane under the pointer; a finger's drag in the
/// list scrolls it and selects nothing.
void wheel_and_drag_scroll() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Library library = with_ridge();
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, compact);
    const kit::Control* pane = fixture::named(list, "library.list");
    OA_CHECK(pane != nullptr);
    if (pane == nullptr)
        return;
    const kit::Point inside = centre_of(*pane);
    OA_CHECK(lib::library_wheel(library, state, list, inside, -1.0F).redraw);
    OA_CHECK(state.list_scroll > 0);
    const int32_t scrolled = state.list_scroll;
    OA_CHECK(!lib::library_wheel(library, state, list, {2, 2}, -1.0F).redraw);
    OA_CHECK(state.list_scroll == scrolled);

    state = {};
    list = laid_out(library, state, compact);
    const std::optional<lib::EntryId> before = library.selected;
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::down, 1, inside, 12)
    );
    static_cast<void>(lib::library_pointer(
        library, state, list, lib::PointerKind::move, 0, {inside.x, inside.y - 40}, 12
    ));
    OA_CHECK(state.list_scroll > 0);
    const lib::ScreenResult result = lib::library_pointer(
        library, state, list, lib::PointerKind::up, 1, {inside.x, inside.y - 40}, 12
    );
    OA_CHECK(!result.action && library.selected == before && !library.details_open);
}

/// Returns the fixture's Library with Ridge selected, with forty tags so
/// that its details scroll at every size class, and a dozen more
/// registries, so that the Registries tab scrolls too.
///
/// @return the Library
lib::Library with_long_details() {
    lib::Inputs inputs = fixture::fixture_inputs();
    for (lib::Listing& listing : inputs.listings) {
        if (listing.key != "ridge")
            continue;
        for (int32_t index = 1; index <= 40; ++index)
            listing.tags.push_back("balance-" + std::to_string(index));
    }
    const lib::Registry example = inputs.registries.back();
    for (int32_t index = 1; index <= 12; ++index) {
        lib::Registry extra = example;
        extra.id = "extra-" + std::to_string(index);
        extra.name = "Extra " + std::to_string(index);
        extra.title = extra.name;
        inputs.registries.push_back(std::move(extra));
    }
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mods);
    lib::select(library, fixture::ridge_id());
    return library;
}

/// Returns the scroll bar of a pane: the list's lies in the list's pane, and
/// the details' is the rightmost bar.
///
/// @param list the display list
/// @param pane the list or the details
/// @return the bar's item; null while that pane shows none
const kit::Item* pane_bar(const kit::DisplayList& list, lib::Pane pane) {
    const kit::Control* rows = fixture::named(list, "library.list");
    const kit::Item* found = nullptr;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::scroll_bar)
            continue;
        if (pane == lib::Pane::list) {
            if (rows != nullptr && kit::contains(rows->rect, {item.rect.x, item.rect.y}))
                return &item;
        } else if (found == nullptr || item.rect.x > found->rect.x) {
            found = &item;
        }
    }
    return found;
}

/// Returns a scroll bar's look.
///
/// @param bar the bar's item
/// @return the look; a look with no thumb when the item has none
kit::ScrollBarLook bar_look(const kit::Item& bar) {
    const auto* look = std::get_if<kit::ScrollBarLook>(&bar.look);
    return look != nullptr ? *look : kit::ScrollBarLook{};
}

/// Drags a pane's scroll bar the ways a player does, and checks that each
/// scrolls that pane alone, draws the bar held while it is held, and
/// presses nothing: the mouse on the thumb, down and back above the well;
/// the mouse at the well's foot, which takes the thumb to the foot; and a
/// finger on the thumb.
///
/// @param[in,out] library the model
/// @param start the screen's state, scrolled to the top
/// @param frame the frame
/// @param pane the pane whose bar is dragged
/// @param scroll how far that pane is scrolled
/// @param where what a failure names
void drag_pane_bar(
    lib::Library& library,
    const lib::ScreenState& start,
    const kit::Frame& frame,
    lib::Pane pane,
    int32_t lib::ScreenState::* scroll,
    const std::string& where
) {
    lib::ScreenState state = start;
    kit::DisplayList list = laid_out(library, state, frame);
    const kit::Item* bar = pane_bar(list, pane);
    if (bar == nullptr) {
        std::fprintf(stderr, "%s: no scroll bar\n", where.c_str());
        ++oa::test::failed_checks();
        return;
    }
    const kit::Rect well = bar->rect;
    const kit::Rect thumb = bar_look(*bar).thumb;
    OA_CHECK(!bar_look(*bar).hot);
    const std::optional<lib::EntryId> selected = library.selected;
    const bool details_open = library.details_open;
    const bool details_page = state.details_page;
    const int32_t list_scroll = state.list_scroll;
    const int32_t details_scroll = state.details_scroll;

    // The mouse on the thumb holds the bar and scrolls nothing yet.
    const kit::Point grip{thumb.x + thumb.width / 2, thumb.y + thumb.height / 2};
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::down, 1, grip, 0)
    );
    OA_CHECK(state.bar_held == pane);
    OA_CHECK(state.*scroll == start.*scroll);
    // Down the well, the thumb follows the pointer.
    static_cast<void>(lib::library_pointer(
        library, state, list, lib::PointerKind::move, 0, {grip.x, grip.y + 20}, 0
    ));
    OA_CHECK(state.*scroll > start.*scroll);
    if (pane == lib::Pane::list)
        OA_CHECK(state.details_scroll == details_scroll);
    else
        OA_CHECK(state.list_scroll == list_scroll);
    list = laid_out(library, state, frame);
    bar = pane_bar(list, pane);
    OA_CHECK(bar != nullptr);
    if (bar == nullptr)
        return;
    OA_CHECK(bar_look(*bar).hot);
    const int32_t moved = bar_look(*bar).thumb.y - thumb.y;
    if (std::abs(moved - 20) > 1)
        std::fprintf(stderr, "%s: the thumb moved %d rows for 20\n", where.c_str(), moved);
    OA_CHECK(std::abs(moved - 20) <= 1);
    // Above the well, the pane is back at its top.
    static_cast<void>(lib::library_pointer(
        library, state, list, lib::PointerKind::move, 0, {grip.x, well.y - 40}, 0
    ));
    OA_CHECK(state.*scroll == 0);
    lib::ScreenResult result = lib::library_pointer(
        library, state, list, lib::PointerKind::up, 1, {grip.x, well.y - 40}, 0
    );
    OA_CHECK(state.bar_held == lib::Pane::none);
    OA_CHECK(!result.action);
    OA_CHECK(library.selected == selected && library.details_open == details_open);
    OA_CHECK(state.details_page == details_page);

    // The mouse at the well's foot takes the thumb to the foot.
    list = laid_out(library, state, frame);
    const kit::Point foot{grip.x, well.y + well.height - 2};
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::down, 1, foot, 0)
    );
    result = lib::library_pointer(library, state, list, lib::PointerKind::up, 1, foot, 0);
    OA_CHECK(!result.action);
    list = laid_out(library, state, frame);
    bar = pane_bar(list, pane);
    OA_CHECK(bar != nullptr);
    if (bar == nullptr)
        return;
    const kit::Rect at_foot = bar_look(*bar).thumb;
    OA_CHECK(at_foot.y + at_foot.height == well.y + well.height - 1);
    const int32_t deepest = state.*scroll;
    OA_CHECK(deepest > 0);

    // A finger takes hold of the thumb as the mouse does.
    const kit::Point finger{at_foot.x + at_foot.width / 2, at_foot.y + at_foot.height / 2};
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::down, 1, finger, 12)
    );
    OA_CHECK(state.bar_held == pane);
    static_cast<void>(lib::library_pointer(
        library, state, list, lib::PointerKind::move, 0, {finger.x, finger.y - 20}, 12
    ));
    result = lib::library_pointer(
        library, state, list, lib::PointerKind::up, 1, {finger.x, finger.y - 20}, 12
    );
    OA_CHECK(state.*scroll > 0 && state.*scroll < deepest);
    OA_CHECK(!result.action && library.selected == selected);
}

/// Every pane's scroll bar can be dragged, by the mouse and by a finger: the
/// list's at Compact, the details' at Regular, the Compact details page's
/// and the Registries tab's. The Active tab's maps bar is
/// active_maps_fill_scroll_and_filter's.
void pane_scroll_bars_drag() {
    const kit::Frame compact = fixture::frames()[0].frame;
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = with_long_details();
    drag_pane_bar(
        library, {}, compact, lib::Pane::list, &lib::ScreenState::list_scroll, "Compact list"
    );
    drag_pane_bar(
        library,
        {},
        regular,
        lib::Pane::details,
        &lib::ScreenState::details_scroll,
        "Regular details"
    );
    lib::open_details(library);
    lib::ScreenState page;
    page.details_page = true;
    drag_pane_bar(
        library,
        page,
        compact,
        lib::Pane::details,
        &lib::ScreenState::details_scroll,
        "Compact details page"
    );
    lib::set_tab(library, lib::Tab::registries);
    drag_pane_bar(
        library,
        {},
        compact,
        lib::Pane::details,
        &lib::ScreenState::details_scroll,
        "Compact Registries"
    );
}

/// Typing searches as it is typed, and Backspace takes a character back.
void typing_searches() {
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = with_ridge();
    kit::DisplayList list = laid_out(library, {}, regular);
    lib::ScreenState state = focused_on(list, "library.search");
    OA_CHECK(lib::library_text(library, state, list, "f").redraw);
    OA_CHECK(library.query == "f");
    OA_CHECK(lib::library_text(library, state, list, "r").redraw);
    OA_CHECK(library.query == "fr");
    OA_CHECK(
        !library.visible.empty() && library.entries[library.visible.front()].id.key == "frontier"
    );
    OA_CHECK(lib::library_key(library, state, list, kit::Key::backspace).redraw);
    OA_CHECK(library.query == "f");
    lib::ScreenState elsewhere;
    OA_CHECK(!lib::library_text(library, elsewhere, list, "x").redraw);
    OA_CHECK(library.query == "f");
}

/// Returns the nav entry a named control draws, or null.
///
/// @param list the display list
/// @param name the control's name
/// @return the entry; null when that control draws none
const kit::NavEntry* nav_named(const kit::DisplayList& list, std::string_view name) {
    const kit::Control* control = fixture::named(list, name);
    if (control == nullptr)
        return nullptr;
    for (const kit::Item& item : list.items) {
        const auto* look = std::get_if<kit::NavLook>(&item.look);
        if (look == nullptr)
            continue;
        for (const kit::NavEntry& entry : look->entries)
            if (entry.rect.x == control->rect.x && entry.rect.y == control->rect.y &&
                entry.rect.width == control->rect.width &&
                entry.rect.height == control->rect.height)
                return &entry;
    }
    return nullptr;
}

/// Returns the pill a named control draws, or null.
///
/// @param list the display list
/// @param name the control's name
/// @return the pill; null when that control draws none
const kit::PillLook* pill_named(const kit::DisplayList& list, std::string_view name) {
    const kit::Control* control = fixture::named(list, name);
    if (control == nullptr)
        return nullptr;
    for (const kit::Item& item : list.items) {
        if (item.control != control->id || item.role != kit::Role::pill)
            continue;
        return std::get_if<kit::PillLook>(&item.look);
    }
    return nullptr;
}

/// Opens a drop-down and chooses one of its items.
///
/// @param library the model
/// @param state the screen's state
/// @param frame the frame
/// @param field the drop-down's name
/// @param word the item's word
/// @return true when the item was there to press
bool choose(
    lib::Library& library,
    lib::ScreenState& state,
    const kit::Frame& frame,
    std::string_view field,
    std::string_view word
) {
    static_cast<void>(click(library, state, laid_out(library, state, frame), field));
    const kit::DisplayList open = laid_out(library, state, frame);
    const std::string item = std::string(field) + "." + std::string(word);
    if (fixture::named(open, item) == nullptr)
        return false;
    static_cast<void>(click(library, state, open, item));
    return true;
}

/// The filters stand over the list at every size, and the tags in a
/// drop-down after them. The section list holds the tabs alone. A filter
/// reads its count in brackets, the open one is the filled pill, and a press
/// chooses it. A tag under the description chooses that tag too, and All in
/// the drop-down lets it go.
void filters_and_tags() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Frame& frame = named.frame;
        lib::Library library = with_ridge();
        lib::ScreenState state;
        kit::DisplayList list = laid_out(library, state, frame);
        const kit::Control* pane = fixture::named(list, "library.list");
        const kit::Control* tags = fixture::named(list, "library.tags");
        const kit::Control* last_tab = fixture::named(list, "library.tab.registries");
        OA_CHECK(pane != nullptr && tags != nullptr && last_tab != nullptr);
        if (pane == nullptr || tags == nullptr || last_tab == nullptr)
            continue;
        for (const auto& [word, text] :
             {std::pair<std::string_view, std::string>{"all", "All (12)"},
              {"new", "New (3)"},
              {"installed", lib::filter_caption(library, lib::Filter::installed)},
              {"updates", lib::filter_caption(library, lib::Filter::updates)}}) {
            const std::string name = "library.filter." + std::string(word);
            const kit::Control* filter = fixture::named(list, name);
            const kit::PillLook* look = pill_named(list, name);
            OA_CHECK(filter != nullptr && look != nullptr);
            if (filter == nullptr || look == nullptr)
                continue;
            // Whole, over the list and right of the tabs, never under them.
            OA_CHECK(filter->text == text && look->text == text);
            OA_CHECK(filter->rect.y + filter->rect.height <= pane->rect.y);
            OA_CHECK(filter->rect.x > last_tab->rect.x + last_tab->rect.width);
            OA_CHECK(filter->checked == (word == "all"));
            OA_CHECK((look->state == kit::PillState::active) == (word == "all"));
        }
        OA_CHECK(tags->rect.y + tags->rect.height <= pane->rect.y);
        OA_EXPECT_NONE(name_problems(list), named.name + " filters");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " filters");

        static_cast<void>(click(library, state, list, "library.filter.installed"));
        OA_CHECK(lib::shown_filter(library) == lib::Filter::installed);
        // Each tab keeps its own: Updates still opens on Updates, and Mods
        // keeps Installed.
        lib::set_tab(library, lib::Tab::updates);
        OA_CHECK(lib::shown_filter(library) == lib::Filter::updates);
        lib::set_tab(library, lib::Tab::mods);
        OA_CHECK(lib::shown_filter(library) == lib::Filter::installed);
        lib::set_filter(library, lib::Filter::all);

        OA_CHECK(choose(library, state, frame, "library.tags", "balance"));
        OA_CHECK(library.tag == "balance");
        list = laid_out(library, state, frame);
        const kit::ChoiceLook* field = nullptr;
        tags = fixture::named(list, "library.tags");
        for (const kit::Item& item : list.items)
            if (tags != nullptr && item.control == tags->id)
                if (const auto* look = std::get_if<kit::ChoiceLook>(&item.look))
                    field = look;
        OA_CHECK(field != nullptr && field->text == "balance");
        OA_CHECK(choose(library, state, frame, "library.tags", "all"));
        OA_CHECK(library.tag.empty());
        if (frame.size_class == kit::SizeClass::compact)
            continue;
        // The details' tag chooses and lets go as the drop-down does.
        list = laid_out(library, state, frame);
        const kit::PillLook* detail = pill_named(list, "library.detail.tag.balance");
        OA_CHECK(detail != nullptr && detail->state == kit::PillState::tag);
        static_cast<void>(click(library, state, list, "library.detail.tag.balance"));
        OA_CHECK(library.tag == "balance");
        list = laid_out(library, state, frame);
        static_cast<void>(click(library, state, list, "library.detail.tag.balance"));
        OA_CHECK(library.tag.empty());
        list = laid_out(library, state, frame);
        static_cast<void>(click(library, state, list, "library.filter.new"));
        OA_CHECK(lib::shown_filter(library) == lib::Filter::newest);
        OA_CHECK(
            !library.visible.empty() &&
            library.entries[library.visible.front()].id.key == "dunes" &&
            library.visible.size() == 3
        );
    }
}

/// Tells whether a drawn text starts with a prefix.
///
/// @param list the display list
/// @param prefix the prefix
/// @return true when one text does
bool text_starts(const kit::DisplayList& list, std::string_view prefix) {
    for (const kit::Item& item : list.items) {
        if (item.role == kit::Role::text && item.text.compare(0, prefix.size(), prefix) == 0)
            return true;
    }
    return false;
}

/// With no mod played the base game and No Mod are tiles, the language says
/// it is built in, and the maps tile says there are none. Compact, Regular
/// and Large keep the same four tiles.
void active_base_game_is_a_tile() {
    const std::vector<fixture::NamedFrame> all = fixture::frames();
    lib::Inputs inputs = fixture::fixture_inputs();
    for (lib::Installed& held : inputs.installed)
        held.playing = false;
    inputs.language = {};
    inputs.map_packs.clear();
    inputs.content.source = "from GOG for macOS";
    inputs.content.files_differ = 0;
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::active);
    for (const fixture::NamedFrame& named : {all[0], all[1], all[2]}) {
        lib::ScreenState state;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " base game");
        OA_EXPECT_NONE(meeting_controls(list), named.name + " base game");
        OA_EXPECT_NONE(order_problems(list), named.name + " base game");
        OA_EXPECT_NONE(name_problems(list), named.name + " base game");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " base game");
        const kit::Control* mod = fixture::named(list, "library.active.mod");
        OA_CHECK(mod != nullptr && mod->text == "No Mod");
        OA_CHECK(mod != nullptr && !mod->enabled && !mod->focusable);
        OA_CHECK(text_item(list, "No Mod") != nullptr);
        // Its line is whole, on as many lines as the tile needs.
        std::string about;
        for (const kit::Item& item : list.items)
            if (mod != nullptr && item.role == kit::Role::text && item.text != "No Mod" &&
                item.font == kit::FontRole::small && kit::wholly_in(item.rect, mod->rect))
                about += (about.empty() ? "" : " ") + item.text;
        OA_CHECK(about.ends_with("Total Annihilation as it was made"));
        OA_CHECK(text_item(list, "Total Annihilation") != nullptr);
        OA_CHECK(text_item(list, "TA") != nullptr);
        const kit::Control* languages = fixture::named(list, "library.tab.languages");
        const kit::Control* registries = fixture::named(list, "library.tab.registries");
        OA_CHECK(languages != nullptr && registries != nullptr);
        if (languages != nullptr)
            OA_CHECK(languages->text.starts_with("Languages ("));
        if (registries != nullptr)
            OA_CHECK(registries->text.starts_with("Registries ("));
        OA_CHECK(text_item(list, "All files match") != nullptr);
        OA_CHECK(text_starts(list, "3.1c"));
        const kit::Control* change = fixture::named(list, "library.active.change");
        OA_CHECK(change != nullptr && change->enabled && change->text == "Change…");
        const kit::Control* expansions = fixture::named(list, "library.active.expansions");
        OA_CHECK(expansions != nullptr && expansions->text == "EXPANSIONS · 0 OF 7 ON");
        OA_CHECK(text_starts(list, "Core Contingency needs"));
        const kit::Control* add = fixture::named(list, "library.active.expansion.campaign");
        OA_CHECK(add != nullptr && add->text.find("Add from…") != std::string::npos);
        OA_CHECK(!shows_pill(list, "Playing"));
        OA_CHECK(!shows_chip(list, "Playing"));
        OA_CHECK(!shows_chip(list, "Built in"));
        OA_CHECK(shows_pill(list, "Built in"));
        OA_CHECK(fixture::named(list, "library.active.unload") == nullptr);
        const kit::Item* game_title = text_item(list, "Total Annihilation");
        const kit::Item* language_title = text_item(list, "English");
        const kit::Item* mod_title = text_item(list, "No Mod");
        if (game_title != nullptr && language_title != nullptr)
            OA_CHECK(game_title->rect.y == language_title->rect.y);
        if (mod_title != nullptr && game_title != nullptr)
            OA_CHECK(mod_title->rect.y > game_title->rect.y);
        const kit::Control* base = fixture::named(list, "library.active.base");
        OA_CHECK(base != nullptr && base->text == "Total Annihilation · 3.1c");
        if (base != nullptr && game_title != nullptr)
            OA_CHECK(
                game_title->rect.y == base->rect.y + kit::metrics_of(named.frame.size_class).row_gap
            );
        OA_CHECK(text_item(list, "No map packs are installed.") != nullptr);
        OA_CHECK(fixture::named(list, "library.active.map.1") == nullptr);
    }
}

std::string hover_card_words(const kit::DisplayList& list);

/// CHANGE… opens the base game chooser over the Library.
void the_base_chooser_names_its_rows() {
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = fixture::fixture_library();
    lib::set_tab(library, lib::Tab::active);
    OA_CHECK(lib::open_base_chooser(library).opened);
    lib::ScreenState state;
    const kit::DisplayList list = laid_out(library, state, regular);
    const kit::Control* demo = fixture::named(list, "library.base.totala-demo");
    const kit::Control* cancel = fixture::named(list, "library.base.cancel");
    const kit::Control* use = fixture::named(list, "library.base.use");
    OA_CHECK(demo != nullptr && demo->enabled);
    OA_CHECK(cancel != nullptr && cancel->text == "Cancel");
    OA_CHECK(use != nullptr && use->text == "Use this game");
    OA_CHECK(
        use && cancel && use->rect.height == kit::regular_metrics.control_height &&
        cancel->rect.height == use->rect.height
    );
    OA_CHECK(text_item(list, "Base game") != nullptr);
    OA_CHECK(text_item(list, "Not added") != nullptr || shows_pill(list, "Not added"));
    lib::mark_base_game(library, "totala-demo");
    const kit::DisplayList marked = laid_out(library, state, regular);
    OA_CHECK(text_starts(marked, "Choosing another base game"));
    state.interaction.focused = id_of(marked, "library.base.totala-demo");
    static_cast<void>(lib::library_key(library, state, marked, kit::Key::escape));
    OA_CHECK(!library.chooser.open);
    OA_CHECK(state.interaction.focused == id_of(list, "library.active.change"));
}

/// UNLOAD MOD asks for SWITCH OFF of the mod being played, which is the
/// question the host asks before it plays no mod, and it is off during a game.
void unload_mod_asks_switch_off() {
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::active);
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, regular);
    const kit::Control* unload = fixture::named(list, "library.active.unload");
    OA_CHECK(unload != nullptr && unload->enabled);
    if (unload == nullptr)
        return;
    const lib::EntryId highland{std::string(fixture::core), lib::Kind::mod, "highland"};
    const lib::ScreenResult pressed = click(library, state, list, "library.active.unload");
    OA_CHECK(pressed.action == lib::Action::switch_off && pressed.entry == highland);
    OA_CHECK(pressed.entry != fixture::ridge_id());
    state.interaction.focus_shown = true;
    state.interaction.focused = unload->id;
    const lib::ScreenResult keyed = lib::library_key(library, state, list, kit::Key::enter);
    OA_CHECK(keyed.action == lib::Action::switch_off && keyed.entry == highland);
    const kit::Question asked = lib::switch_off_question();
    OA_CHECK(asked.title == "SWITCH MOD");
    OA_CHECK(asked.buttons.size() == 2 && asked.buttons[1].id == lib::switch_button_id);

    library.inputs.in_match = true;
    list = laid_out(library, state, regular);
    const kit::Control* during = fixture::named(list, "library.active.unload");
    OA_CHECK(during != nullptr && !during->enabled);
    if (during != nullptr) {
        OA_CHECK(
            std::find(list.tab_order.begin(), list.tab_order.end(), during->id) ==
            list.tab_order.end()
        );
    }
    const lib::ScreenResult blocked = click(library, state, list, "library.active.unload");
    OA_CHECK(!blocked.action);

    library.inputs.in_match = false;
    library.inputs.mod_from_command_line = true;
    lib::select(library, highland);
    state = {};
    list = laid_out(library, state, regular);
    const kit::Control* chosen = fixture::named(list, "library.active.unload");
    OA_CHECK(chosen != nullptr && !chosen->enabled);
    if (chosen == nullptr)
        return;
    const lib::ScreenResult refused = click(library, state, list, "library.active.unload");
    OA_CHECK(!refused.action);
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::move, 1, centre_of(*chosen), 0)
    );
    // A disabled button is skipped by hit. Resting on UNLOAD MOD still
    // makes it the pointer's control, which is what shows its card, as a
    // rest on the disabled SWITCH OFF is what its note belongs to.
    OA_CHECK(state.interaction.hovered == chosen->id);
    list = laid_out(library, state, regular);
    OA_CHECK(
        hover_card_words(list).find("The command line chose this run's mod.") != std::string::npos
    );
}

/// The Active tab's mod and language take no press. With more maps than fit
/// under the tiles, Compact scrolls the page as one, by the wheel, a finger,
/// the page keys, the scroll bar and the right stick, until at least four
/// map rows are in view. Focusing a map link scrolls that row into view.
void active_tab_takes_nothing_and_scrolls() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Inputs inputs = fixture::fixture_inputs();
    lib::InstalledMaps many;
    many.name = "Many Maps";
    for (int32_t index = 1; index <= 40; ++index)
        many.maps.push_back({"Map " + std::to_string(index), 2, "16x16"});
    inputs.map_packs.push_back(std::move(many));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::active);
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, compact);
    OA_EXPECT_NONE(fixture::outside_window(list, {480, 324}), "active, many maps");
    OA_EXPECT_NONE(meeting_controls(list), "active, many maps");
    OA_EXPECT_NONE(name_problems(list), "active, many maps");
    OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), "active, many maps");
    OA_CHECK(fixture::named(list, "library.active.map.43") == nullptr);
    const bool has_bar =
        std::any_of(list.items.begin(), list.items.end(), [](const kit::Item& item) {
            return item.role == kit::Role::scroll_bar;
        });
    OA_CHECK(has_bar);

    // A press on a line does nothing.
    const kit::Control* mod_line = fixture::named(list, "library.active.mod");
    OA_CHECK(mod_line != nullptr);
    if (mod_line == nullptr)
        return;
    const kit::Point on_line = centre_of(*mod_line);
    OA_CHECK(kit::hit(list, on_line) != mod_line->id);
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::down, 1, on_line, 0)
    );
    const lib::ScreenResult pressed =
        lib::library_pointer(library, state, list, lib::PointerKind::up, 1, on_line, 0);
    OA_CHECK(!pressed.action && !library.selected && library.tab == lib::Tab::active);

    // The wheel over the mod scrolls the page, and so does a finger, and the
    // tiles move up with it. Page Down, End and Home scroll the same page.
    const int32_t mod_top = mod_line->rect.y;
    OA_CHECK(lib::library_wheel(library, state, list, on_line, -1.0F).redraw);
    OA_CHECK(state.maps_scroll > 0);
    list = laid_out(library, state, compact);
    const kit::Control* mod_after = fixture::named(list, "library.active.mod");
    OA_CHECK(mod_after != nullptr && mod_after->rect.y < mod_top);
    state.maps_scroll = 0;
    list = laid_out(library, state, compact);
    static_cast<void>(
        lib::library_pointer(library, state, list, lib::PointerKind::down, 1, on_line, 8)
    );
    static_cast<void>(lib::library_pointer(
        library, state, list, lib::PointerKind::move, 0, {on_line.x, on_line.y - 24}, 8
    ));
    OA_CHECK(state.maps_scroll > 0);
    static_cast<void>(lib::library_pointer(
        library, state, list, lib::PointerKind::up, 1, {on_line.x, on_line.y - 24}, 8
    ));
    list = laid_out(library, state, compact);
    static_cast<void>(lib::library_key(library, state, list, kit::Key::home));
    OA_CHECK(state.maps_scroll == 0);
    list = laid_out(library, state, compact);
    int32_t shown_rows = 0;
    for (int32_t step = 0; step < 8 && shown_rows < 4; ++step) {
        if (!lib::library_key(library, state, list, kit::Key::page_down).redraw && step > 0)
            break;
        list = laid_out(library, state, compact);
        shown_rows = 0;
        for (const kit::Control& control : list.controls) {
            if (control.name.rfind("library.active.map.", 0) == 0) {
                const kit::Rect shown = kit::intersect(control.rect, control.clip);
                if (shown.height >= kit::compact_metrics.small_line)
                    ++shown_rows;
            }
        }
    }
    OA_CHECK(state.maps_scroll > 0);
    OA_CHECK(shown_rows >= 4);
    static_cast<void>(lib::library_key(library, state, list, kit::Key::end));
    const int32_t bottom = state.maps_scroll;
    list = laid_out(library, state, compact);
    OA_CHECK(fixture::named(list, "library.active.map.43") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.map.1") == nullptr);
    const kit::Control* last_map = fixture::named(list, "library.active.map.43");
    OA_CHECK(last_map != nullptr);
    if (last_map == nullptr)
        return;
    OA_CHECK(!lib::library_wheel(library, state, list, centre_of(*last_map), -1.0F).redraw);
    OA_CHECK(state.maps_scroll == bottom);
    OA_EXPECT_NONE(fixture::outside_window(list, {480, 324}), "active, scrolled");
    // The right stick scrolls them too. Leaving the tab does not clear the
    // maps search, and the details scroll of the next tab starts at its top.
    OA_CHECK(lib::library_stick(library, state, list, 1.0F).redraw);
    OA_CHECK(state.maps_scroll < bottom);
    list = laid_out(library, state, compact);

    // The maps search, while only part of it shows, is scrolled wholly into
    // view when the focus moves onto it. A map link keeps the whole line, so
    // the same scroll brings that line in once the focus reaches it.
    lib::ScreenState partial;
    kit::DisplayList partial_list;
    const kit::Control* partial_search = nullptr;
    for (int32_t step = 0; step < 120 && partial_search == nullptr; ++step) {
        partial.maps_scroll = step * 4;
        partial_list = laid_out(library, partial, compact);
        const kit::Control* search = fixture::named(partial_list, "library.active.search");
        if (search == nullptr || !search->focusable)
            continue;
        const kit::Rect shown = kit::intersect(search->rect, search->clip);
        if (shown.height > 0 && shown.height < search->rect.height)
            partial_search = search;
    }
    OA_CHECK(partial_search != nullptr);
    if (partial_search != nullptr) {
        const kit::ControlId search_id = partial_search->id;
        kit::ControlId before_focus = kit::no_control;
        for (const kit::ControlId id : partial_list.tab_order) {
            if (id == search_id)
                break;
            before_focus = id;
        }
        OA_CHECK(before_focus != kit::no_control);
        partial.interaction.focus_shown = true;
        partial.interaction.focused = before_focus;
        const int32_t before_scroll = partial.maps_scroll;
        OA_CHECK(lib::library_key(library, partial, partial_list, kit::Key::tab).redraw);
        OA_CHECK(partial.interaction.focused == search_id);
        OA_CHECK(partial.maps_scroll != before_scroll);
        partial_list = laid_out(library, partial, compact);
        const kit::Control* shown_search = kit::control_of(partial_list, search_id);
        OA_CHECK(
            shown_search != nullptr && shown_search->clip.height > 0 &&
            kit::wholly_in(shown_search->rect, shown_search->clip)
        );
        kit::ControlId link = kit::no_control;
        bool passed_search = false;
        for (const kit::ControlId id : partial_list.tab_order) {
            if (!passed_search) {
                passed_search = id == search_id;
                continue;
            }
            const kit::Control* control = kit::control_of(partial_list, id);
            if (control != nullptr && control->name.rfind("library.active.from.", 0) == 0) {
                link = id;
                break;
            }
        }
        if (link != kit::no_control && shown_search != nullptr) {
            partial.interaction.focused = search_id;
            OA_CHECK(lib::library_key(library, partial, partial_list, kit::Key::tab).redraw);
            OA_CHECK(partial.interaction.focused == link);
            partial_list = laid_out(library, partial, compact);
            const kit::Control* shown_link = kit::control_of(partial_list, link);
            OA_CHECK(
                shown_link != nullptr && shown_link->clip.height > 0 &&
                kit::wholly_in(shown_link->rect, shown_link->clip)
            );
        }
    }

    static_cast<void>(click(library, state, list, "library.tab.mods"));
    OA_CHECK(library.tab == lib::Tab::mods && state.details_scroll == 0);
}

/// On Compact the expansions hint wraps, and every word of it is drawn.
void compact_expansions_hint_wraps() {
    lib::Inputs inputs;
    inputs.content.base_id = "totala";
    inputs.content.copied = {"campaign"};
    inputs.content.enabled = {"campaign"};
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::active);
    OA_CHECK(lib::press_expansion(library, "campaign").kind == lib::ContentPressKind::redraw);
    const std::string hint = lib::active_content(library).hint;
    OA_CHECK(hint == "Campaign turns off when the Library closes.");
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::ScreenState state;
    const kit::DisplayList list = laid_out(library, state, compact);
    OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), "expansions hint");
    std::string joined;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::text || hint.find(item.text) == std::string::npos)
            continue;
        if (!joined.empty())
            joined.push_back(' ');
        joined += item.text;
    }
    OA_CHECK(joined == hint);
}

/// On Compact's details page the page keys and the arrows never change the
/// entry it shows.
/// Compact's details page has no breadcrumb. BACK returns to the list and
/// keeps its tab, filter, search, scroll and row. The list's button is
/// CLOSE. Escape follows the button. Regular and Large keep CLOSE.
void compact_back_returns_to_the_same_list() {
    const std::vector<fixture::NamedFrame> all = fixture::frames();
    lib::Library library = with_ridge();
    lib::set_filter(library, lib::Filter::installed);
    lib::set_query(library, "ridge");
    lib::select(library, fixture::ridge_id());
    lib::ScreenState state;
    state.search.text = library.query;
    state.list_scroll = 28;
    const lib::EntryId kept = *library.selected;
    lib::open_details(library);
    state.details_page = true;
    const kit::Frame compact = all[0].frame;
    kit::DisplayList page = laid_out(library, state, compact);
    OA_CHECK(fixture::named(page, "library.close") == nullptr);
    const kit::Control* back = fixture::named(page, "library.back");
    OA_CHECK(back != nullptr && back->text == "Back");
    for (const kit::Item& item : page.items)
        OA_CHECK(item.text.find("‹") == std::string::npos);
    lib::ScreenResult result = click(library, state, page, "library.back");
    OA_CHECK(!result.action && !library.details_open && !state.details_page);
    OA_CHECK(library.tab == lib::Tab::mods);
    OA_CHECK(lib::shown_filter(library) == lib::Filter::installed);
    OA_CHECK(library.query == "ridge" && state.search.text == "ridge");
    OA_CHECK(state.list_scroll == 28 && library.selected == kept);

    kit::DisplayList list = laid_out(library, state, compact);
    const kit::Control* close = fixture::named(list, "library.close");
    OA_CHECK(close != nullptr && close->text == "Close");
    OA_CHECK(fixture::named(list, "library.back") == nullptr);
    result = lib::library_key(library, state, list, kit::Key::escape);
    OA_CHECK(result.action == lib::Action::close);
    OA_CHECK(library.query == "ridge" && library.selected == kept);

    lib::open_details(library);
    state.details_page = true;
    page = laid_out(library, state, compact);
    result = lib::library_key(library, state, page, kit::Key::escape);
    OA_CHECK(!result.action && !library.details_open && !state.details_page);
    OA_CHECK(state.list_scroll == 28 && library.selected == kept && library.query == "ridge");

    for (const fixture::NamedFrame& named : all) {
        if (named.frame.size_class == kit::SizeClass::compact)
            continue;
        lib::Library wide = with_ridge();
        lib::open_details(wide);
        lib::ScreenState wide_state;
        wide_state.details_page = true;
        const kit::DisplayList laid = laid_out(wide, wide_state, named.frame);
        const kit::Control* wide_close = fixture::named(laid, "library.close");
        OA_CHECK(wide_close != nullptr && wide_close->text == "Close");
        OA_CHECK(fixture::named(laid, "library.back") == nullptr);
        result = lib::library_key(wide, wide_state, laid, kit::Key::escape);
        OA_CHECK(result.action == lib::Action::close && wide.details_open);
    }
}

void details_page_keeps_its_entry() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Library library = with_ridge();
    lib::open_details(library);
    lib::ScreenState state;
    state.details_page = true;
    for (const kit::Key pressed :
         {kit::Key::page_down,
          kit::Key::end,
          kit::Key::page_up,
          kit::Key::home,
          kit::Key::down,
          kit::Key::down,
          kit::Key::up}) {
        const kit::DisplayList list = laid_out(library, state, compact);
        static_cast<void>(lib::library_key(library, state, list, pressed));
        OA_CHECK(library.selected == fixture::ridge_id());
        OA_CHECK(library.details_open && state.details_page);
    }
}

/// Returns the words of every hover card, each title, aside and block line
/// joined so a line the card split still reads as one.
///
/// @param list the display list
/// @return the words; empty when no card shows
std::string hover_card_words(const kit::DisplayList& list) {
    std::string card;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::hover_card)
            continue;
        const auto* look = std::get_if<kit::HoverCardLook>(&item.look);
        if (look == nullptr)
            continue;
        card += look->title;
        card += look->aside;
        for (const std::string& line : look->block)
            card += line;
    }
    return card;
}

/// Tells whether a registry row shows the turning refresh mark beside REFRESH.
///
/// @param list the display list
/// @return true when that mark is turning
bool row_refresh_turning(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::button || item.control != kit::no_control)
            continue;
        const auto* look = std::get_if<kit::ButtonLook>(&item.look);
        if (look != nullptr && look->mark == kit::ButtonMark::refresh && look->turning &&
            !look->enabled)
            return true;
    }
    return false;
}

/// A registry's name never breaks inside a word to make room for its
/// controls: in a language whose Refresh is long, on a narrow card, the name
/// has the card's width and the controls stand under it.
void a_registrys_name_keeps_its_words_whole() {
    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::registries);
    library.text.shown = [](void* /*context*/, std::string_view english) -> std::string_view {
        return english == lib::words::registry_refresh
                   ? "Paketverzeichnis jetzt neu von der Quelle laden"
                   : english;
    };
    const std::string title = "Core Prime - Official Open Annihilation Packages";
    for (lib::Registry& registry : library.inputs.registries)
        if (registry.id == fixture::core)
            registry.title = title;
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const std::vector<const kit::Item*> lines = title_lines_of(list, title);
        OA_CHECK(!lines.empty());
        std::string joined;
        for (const kit::Item* line : lines) {
            if (!joined.empty())
                joined += ' ';
            joined += line->text;
        }
        OA_CHECK(joined == title);
        const kit::Control* refresh = fixture::named(list, "library.registry.fixture-core.refresh");
        OA_CHECK(refresh != nullptr);
        if (named.frame.size_class == kit::SizeClass::compact && refresh != nullptr &&
            !lines.empty())
            OA_CHECK(refresh->rect.y >= lines.back()->rect.y + lines.back()->rect.height);
    }
}

/// The Registries tab lists every registry. ADD REGISTRY… sits at the top
/// right, above the cards. Each card shows its refresh time, a key icon and
/// REFRESH beside the switch; REMOVE and ADD MIRROR… only for one the player
/// added, and a neutral Built in pill on the title's line for one that ships
/// with the game. It has no search. The heading is the title, and the note
/// keeps the short name.
void registries_tab_lists_every_registry() {
    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::registries);
    const std::string core_title = "Fixture Core - Sample packages";
    const std::string core_description = "A sample registry, including the made-up mod Ridge.";
    for (lib::Registry& registry : library.inputs.registries) {
        if (registry.id != fixture::core)
            continue;
        registry.title = core_title;
        registry.description = core_description;
    }
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " registries");
        OA_EXPECT_NONE(name_problems(list), named.name + " registries");
        OA_EXPECT_NONE(order_problems(list), named.name + " registries");
        OA_CHECK(fixture::named(list, "library.tab.registries") != nullptr);
        const kit::Control* registries_tab = fixture::named(list, "library.tab.registries");
        if (registries_tab != nullptr)
            OA_CHECK(registries_tab->text.starts_with("Registries ("));
        OA_CHECK(fixture::named(list, "library.search") == nullptr);
        OA_CHECK(fixture::named(list, "library.registry.fixture-core") != nullptr);
        OA_CHECK(fixture::named(list, "library.registry.fixture-core.remove") == nullptr);
        OA_CHECK(fixture::named(list, "library.registry.fixture-core.add-mirror") == nullptr);
        OA_CHECK(fixture::named(list, "library.registry.example-mods") != nullptr);
        OA_CHECK(fixture::named(list, "library.registry.example-mods.remove") != nullptr);
        OA_CHECK(fixture::named(list, "library.registry.example-mods.add-mirror") != nullptr);
        OA_CHECK(fixture::named(list, "library.add-registry") != nullptr);
        OA_CHECK(fixture::named(list, "library.registries.note") != nullptr);
        OA_CHECK(fixture::named(list, "library.details") == nullptr);
        const kit::Metrics& metrics = kit::metrics_of(named.frame.size_class);
        const kit::Control* add = fixture::named(list, "library.add-registry");
        const kit::Control* core_row = fixture::named(list, "library.registry.fixture-core");
        const kit::Control* core_key = fixture::named(list, "library.registry.fixture-core.key");
        const kit::Control* core_refresh =
            fixture::named(list, "library.registry.fixture-core.refresh");
        const kit::Control* core_when =
            fixture::named(list, "library.registry.fixture-core.refreshed");
        OA_CHECK(add != nullptr && core_row != nullptr);
        if (add != nullptr && core_row != nullptr) {
            // The shell keeps two spaces round its parts.
            OA_CHECK(add->rect.x + add->rect.width == window.x - metrics.edge - 2 * metrics.space);
            OA_CHECK(add->rect.y + add->rect.height <= core_row->rect.y);
        }
        OA_CHECK(core_key != nullptr && core_key->text.empty());
        OA_CHECK(core_refresh != nullptr && core_refresh->enabled);
        OA_CHECK(core_when != nullptr && core_when->text == "Never refreshed");
        OA_CHECK(fixture::named(list, "library.registry.fixture-core.address") == nullptr);
        OA_CHECK(
            core_key != nullptr && core_refresh != nullptr && core_row != nullptr &&
            !fixture::has_room(kit::intersect(core_key->rect, core_refresh->rect)) &&
            !fixture::has_room(kit::intersect(core_refresh->rect, core_row->rect))
        );
        OA_CHECK(shows_pill(list, "Built in"));
        OA_CHECK(!shows_chip(list, "Built in"));
        // The card may wrap the title. The lines are the title again.
        const std::vector<const kit::Item*> core_title_lines = title_lines_of(list, core_title);
        OA_CHECK(!core_title_lines.empty());
        OA_CHECK(text_item(list, core_description) != nullptr);
        OA_CHECK(
            core_key != nullptr && core_key->rect.width == metrics.state_icon_side &&
            core_key->rect.height == metrics.state_icon_side
        );
        const kit::Item* built_in_pill = nullptr;
        int built_in_pills = 0;
        bool key_icon = false;
        for (const kit::Item& item : list.items) {
            if (item.role == kit::Role::pill && item.text == "Built in") {
                built_in_pill = &item;
                ++built_in_pills;
            }
            if (core_key != nullptr && item.role == kit::Role::chip &&
                item.control == core_key->id) {
                const auto* chip = std::get_if<kit::ChipLook>(&item.look);
                key_icon = chip != nullptr && chip->icon == kit::StateIcon::key;
            }
        }
        OA_CHECK(built_in_pills == 1);
        OA_CHECK(key_icon);
        const kit::Item* core_title_item =
            core_title_lines.empty() ? nullptr : core_title_lines.front();
        OA_CHECK(built_in_pill != nullptr && core_row != nullptr && core_title_item != nullptr);
        if (built_in_pill != nullptr && core_title_item != nullptr && core_key != nullptr) {
            const auto* pill_look = std::get_if<kit::PillLook>(&built_in_pill->look);
            OA_CHECK(pill_look != nullptr && pill_look->state == kit::PillState::tag);
            // Under the name, where it starts, with the key after it.
            const kit::Rect& last_title = core_title_lines.back()->rect;
            OA_CHECK(built_in_pill->rect.y >= last_title.y + last_title.height);
            OA_CHECK(built_in_pill->rect.x == core_title_item->rect.x);
            OA_CHECK(built_in_pill->rect.x + built_in_pill->rect.width <= core_key->rect.x);
        }
        std::vector<kit::Rect> cards;
        for (const kit::Item& item : list.items) {
            if (item.role == kit::Role::outline && item.colour == kit::colour::control_border &&
                item.rect.width > metrics.list_row_badge)
                cards.push_back(item.rect);
        }
        std::sort(cards.begin(), cards.end(), [](const kit::Rect& left, const kit::Rect& right) {
            return left.y < right.y;
        });
        OA_CHECK(cards.size() == library.inputs.registries.size());
        for (std::size_t card_index = 1; card_index < cards.size(); ++card_index)
            OA_CHECK(
                cards[card_index].y ==
                cards[card_index - 1].y + cards[card_index - 1].height + metrics.card_gap
            );
        const kit::Control* note = fixture::named(list, "library.registries.note");
        OA_CHECK(note != nullptr && note->text.find("Fixture Core") != std::string::npos);
        OA_CHECK(note != nullptr && note->text.find(core_title) == std::string::npos);
        if (note != nullptr && !cards.empty())
            OA_CHECK(note->rect.y >= cards.back().y + cards.back().height);
        const kit::Control* added_key = fixture::named(list, "library.registry.example-mods.key");
        const kit::Control* added_refresh =
            fixture::named(list, "library.registry.example-mods.refresh");
        const kit::Control* added_when =
            fixture::named(list, "library.registry.example-mods.refreshed");
        OA_CHECK(added_key != nullptr && added_key->text.empty());
        OA_CHECK(added_refresh != nullptr && added_refresh->enabled);
        OA_CHECK(added_when != nullptr && added_when->text == "Never refreshed");
    }

    const kit::Frame regular = fixture::frames()[1].frame;
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, regular);
    const lib::ScreenResult removed =
        click(library, state, list, "library.registry.example-mods.remove");
    OA_CHECK(removed.action == lib::Action::remove_registry && removed.registry == fixture::added);
    list = laid_out(library, state, regular);
    const lib::ScreenResult mirror =
        click(library, state, list, "library.registry.example-mods.add-mirror");
    OA_CHECK(mirror.action == lib::Action::add_mirror && mirror.registry == fixture::added);
    list = laid_out(library, state, regular);
    const lib::ScreenResult add = click(library, state, list, "library.add-registry");
    OA_CHECK(add.action == lib::Action::add_registry && add.registry.empty());

    // A press anywhere on the switch flips it. On, its knob lies at the
    // track's right, and a press there asks for Off, as one at the track's
    // left does; Off, its knob lies at the left, and a press there asks for
    // On, as one at the right does. Space flips it too.
    const auto press_switch = [&](const kit::DisplayList& shown, bool right) {
        const kit::Control* found = fixture::named(shown, "library.registry.fixture-core");
        OA_CHECK(found != nullptr);
        if (found == nullptr)
            return lib::ScreenResult{};
        const kit::Rect track = kit::switch_track(found->rect);
        const int32_t radius = track.height / 2;
        const kit::Point at{
            right ? track.x + track.width - radius : track.x + radius, track.y + radius
        };
        static_cast<void>(
            lib::library_pointer(library, state, shown, lib::PointerKind::down, 1, at, 0)
        );
        return lib::library_pointer(library, state, shown, lib::PointerKind::up, 1, at, 0);
    };
    for (const bool right : {true, false}) {
        const lib::ScreenResult turned = press_switch(list, right);
        OA_CHECK(
            turned.action == lib::Action::set_registry && turned.registry == fixture::core &&
            !turned.registry_on
        );
    }
    for (lib::Registry& registry : library.inputs.registries)
        if (registry.id == fixture::core)
            registry.on = false;
    {
        const kit::DisplayList off_list = laid_out(library, state, regular);
        for (const bool right : {false, true}) {
            const lib::ScreenResult turned = press_switch(off_list, right);
            OA_CHECK(
                turned.action == lib::Action::set_registry && turned.registry == fixture::core &&
                turned.registry_on
            );
        }
    }
    for (lib::Registry& registry : library.inputs.registries)
        if (registry.id == fixture::core)
            registry.on = true;
    list = laid_out(library, state, regular);
    state = focused_on(list, "library.registry.fixture-core");
    const lib::ScreenResult keyed = lib::library_key(library, state, list, kit::Key::space);
    OA_CHECK(
        keyed.action == lib::Action::set_registry && keyed.registry == fixture::core &&
        !keyed.registry_on
    );

    // A registry with no key still has the icon. Resting on it shows that.
    lib::ScreenState bare_state;
    kit::DisplayList bare_list = laid_out(library, bare_state, regular);
    const kit::Control* bare_key = fixture::named(bare_list, "library.registry.fixture-core.key");
    OA_CHECK(bare_key != nullptr);
    if (bare_key != nullptr) {
        static_cast<void>(lib::library_pointer(
            library, bare_state, bare_list, lib::PointerKind::move, 0, centre_of(*bare_key), 0
        ));
        bare_list = laid_out(library, bare_state, regular);
        OA_CHECK(
            hover_card_words(bare_list).find("Signing keybuilt inNo signing key") !=
            std::string::npos
        );
        OA_EXPECT_NONE(
            fixture::outside_window(bare_list, lib::window_size(regular)), "empty key tooltip"
        );
    }

    // The address, the refresh time and the signing keys, and REFRESH.
    lib::Library with_keys = library;
    const std::string first_fingerprint = "7001 · af50 · b971 · 5bb4";
    const std::string second_fingerprint = "1111 · 2222 · 3333 · 4444";
    const std::string first_public = std::string("ed25519:") + std::string(200, 'A');
    const std::string second_public = "ed25519:BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB";
    for (lib::Registry& registry : with_keys.inputs.registries) {
        if (registry.id != fixture::added)
            continue;
        registry.address = "http://maps.example.org/oa/registry.yaml";
        registry.checked_ago = 5 * 60;
        lib::SigningKey first_key;
        first_key.fingerprint = first_fingerprint;
        first_key.public_key = first_public;
        lib::SigningKey second_key;
        second_key.fingerprint = second_fingerprint;
        second_key.public_key = second_public;
        registry.keys = {first_key, second_key};
    }
    lib::ScreenState key_state;
    kit::DisplayList key_list = laid_out(with_keys, key_state, regular);
    const kit::Control* address = fixture::named(key_list, "library.registry.example-mods.address");
    const kit::Control* when = fixture::named(key_list, "library.registry.example-mods.refreshed");
    const kit::Control* icon = fixture::named(key_list, "library.registry.example-mods.key");
    OA_CHECK(address != nullptr && address->text == "http://maps.example.org/oa/registry.yaml");
    OA_CHECK(when != nullptr && when->text == "Refreshed 5 min ago");
    OA_CHECK(
        icon != nullptr && icon->text.find(first_fingerprint) != std::string::npos &&
        icon->text.find(second_fingerprint) != std::string::npos
    );
    if (icon != nullptr) {
        static_cast<void>(lib::library_pointer(
            with_keys, key_state, key_list, lib::PointerKind::move, 0, centre_of(*icon), 0
        ));
        key_list = laid_out(with_keys, key_state, regular);
        const std::string card = hover_card_words(key_list);
        OA_CHECK(card.find("Signing keys") != std::string::npos);
        OA_CHECK(card.find("added by you") != std::string::npos);
        OA_CHECK(card.find(first_fingerprint) != std::string::npos);
        OA_CHECK(card.find(first_public) != std::string::npos);
        OA_CHECK(card.find(second_fingerprint) != std::string::npos);
        OA_CHECK(card.find(second_public) != std::string::npos);
        OA_EXPECT_NONE(fixture::outside_window(key_list, lib::window_size(regular)), "key tooltip");
    }
    lib::ScreenState focused = focused_on(key_list, "library.registry.example-mods.key");
    focused.interaction.hovered = id_of(key_list, "library.registry.fixture-core.key");
    const std::string focused_card = hover_card_words(laid_out(with_keys, focused, regular));
    OA_CHECK(focused_card.find(first_public) != std::string::npos);
    OA_CHECK(focused_card.find("added by you") != std::string::npos);
    OA_CHECK(focused_card.find("built in") == std::string::npos);
    const lib::ScreenResult key_press =
        click(with_keys, key_state, key_list, "library.registry.example-mods.key");
    OA_CHECK(!key_press.action);
    const lib::ScreenResult asked =
        click(with_keys, key_state, key_list, "library.registry.example-mods.refresh");
    OA_CHECK(asked.action == lib::Action::refresh_registry && asked.registry == fixture::added);

    for (lib::Registry& registry : with_keys.inputs.registries) {
        if (registry.id != fixture::added)
            continue;
        registry.on = false;
    }
    kit::DisplayList off_list = laid_out(with_keys, key_state, regular);
    const kit::Control* off_refresh =
        fixture::named(off_list, "library.registry.example-mods.refresh");
    OA_CHECK(off_refresh != nullptr && !off_refresh->enabled);
    OA_EXPECT_NONE(order_problems(off_list), "registry off");
    const lib::ScreenResult off_press =
        click(with_keys, key_state, off_list, "library.registry.example-mods.refresh");
    OA_CHECK(!off_press.action);

    for (lib::Registry& registry : with_keys.inputs.registries) {
        if (registry.id != fixture::added)
            continue;
        registry.on = true;
        registry.refreshing = true;
    }
    const kit::DisplayList spinning = laid_out(with_keys, {}, regular);
    const kit::Control* busy = fixture::named(spinning, "library.registry.example-mods.refresh");
    OA_CHECK(busy != nullptr && !busy->enabled);
    OA_CHECK(row_refresh_turning(spinning));
    OA_CHECK(!row_refresh_turning(laid_out(library, {}, regular)));
    OA_EXPECT_NONE(order_problems(spinning), "registry refreshing");
    const lib::ScreenResult busy_press =
        click(with_keys, key_state, spinning, "library.registry.example-mods.refresh");
    OA_CHECK(!busy_press.action);

    library.inputs.in_match = true;
    list = laid_out(library, state, regular);
    OA_CHECK(fixture::named(list, "library.add-registry") == nullptr);
    OA_CHECK(fixture::named(list, "library.registry.example-mods.add-mirror") == nullptr);
    OA_CHECK(fixture::named(list, "library.registry.example-mods.remove") != nullptr);
}

/// Returns the header refresh icon's look.
///
/// @param list the display list
/// @return the look; none when the icon is absent
const kit::ButtonLook* header_refresh_look(const kit::DisplayList& list) {
    const kit::Control* control = fixture::named(list, "library.refresh");
    if (control == nullptr)
        return nullptr;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::button || item.control != control->id)
            continue;
        return std::get_if<kit::ButtonLook>(&item.look);
    }
    return nullptr;
}

/// Returns the refresh mark drawn beside a registry's REFRESH, which is not
/// itself a control.
///
/// @param list the display list
/// @return the mark; none when that registry shows the arrow with no mark
const kit::ButtonLook* row_refresh_look(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::button || item.control != kit::no_control)
            continue;
        const auto* look = std::get_if<kit::ButtonLook>(&item.look);
        if (look != nullptr && look->mark == kit::ButtonMark::refresh)
            return look;
    }
    return nullptr;
}

/// A refresh that reads a list shows the check, on the header and beside
/// REFRESH, then the arrow. One that fails shows the arrow at once. Another
/// press while the check shows starts a refresh again. The eighth after
/// 0.8 seconds of turning is the same at 30, 60 and 120 frames a second,
/// and a tick during the held check does not ask for another frame.
void a_finished_refresh_shows_the_check_then_the_arrow() {
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::registries);
    library.inputs.can_check = true;
    const lib::RegistryPulse busy{fixture::core, true, false};
    const lib::RegistryPulse read{fixture::core, false, false};
    const lib::RegistryPulse missed{fixture::core, false, true};
    const auto apply = [](lib::Library& model, bool checking, bool refreshing) {
        model.inputs.checking = checking;
        for (lib::Registry& registry : model.inputs.registries)
            if (registry.id == fixture::core)
                registry.refreshing = refreshing;
    };
    const auto eighth_after = [](uint32_t frame_ms) {
        lib::ScreenState spun;
        const lib::RegistryPulse turning{fixture::core, true, false};
        const std::span<const lib::RegistryPulse> one{&turning, 1};
        uint32_t elapsed = 0;
        while (elapsed < 800u) {
            const uint32_t step_ms = frame_ms < 800u - elapsed ? frame_ms : 800u - elapsed;
            static_cast<void>(lib::step_refresh_marks(spun, true, one, step_ms));
            elapsed += step_ms;
        }
        return spun.refresh_turn;
    };
    OA_CHECK(eighth_after(1000u / 30u) == eighth_after(1000u / 60u));
    OA_CHECK(eighth_after(1000u / 60u) == eighth_after(1000u / 120u));
    OA_CHECK(eighth_after(1000u / 120u) == kit::refresh_eighth(800));

    lib::ScreenState state;
    const std::span<const lib::RegistryPulse> spinning{&busy, 1};
    const std::span<const lib::RegistryPulse> finished{&read, 1};
    OA_CHECK(lib::step_refresh_marks(state, true, spinning, 0));
    apply(library, true, true);
    const kit::DisplayList turning_list = laid_out(library, state, regular);
    const kit::ButtonLook* turning_header = header_refresh_look(turning_list);
    const kit::ButtonLook* turning_row = row_refresh_look(turning_list);
    OA_CHECK(turning_header != nullptr && turning_header->turning && turning_header->check_ms == 0);
    OA_CHECK(turning_row != nullptr && turning_row->turning && turning_row->check_ms == 0);

    OA_CHECK(lib::step_refresh_marks(state, false, finished, 0));
    OA_CHECK(state.refresh_check_ms > 0);
    apply(library, false, false);
    const kit::DisplayList checked = laid_out(library, state, regular);
    const kit::ButtonLook* checked_header = header_refresh_look(checked);
    const kit::ButtonLook* checked_row = row_refresh_look(checked);
    OA_CHECK(
        checked_header != nullptr && !checked_header->turning &&
        checked_header->check_ms == state.refresh_check_ms
    );
    OA_CHECK(checked_row != nullptr && !checked_row->turning && checked_row->check_ms > 0);
    const kit::Control* refresh = fixture::named(checked, "library.refresh");
    const kit::Control* row_button =
        fixture::named(checked, "library.registry.fixture-core.refresh");
    OA_CHECK(refresh != nullptr && refresh->enabled);
    OA_CHECK(row_button != nullptr && row_button->enabled);
    lib::ScreenState header_press = state;
    const lib::ScreenResult again = click(library, header_press, checked, "library.refresh");
    OA_CHECK(again.action == lib::Action::check_now);
    lib::ScreenState row_press = state;
    const lib::ScreenResult row_again =
        click(library, row_press, checked, "library.registry.fixture-core.refresh");
    OA_CHECK(
        row_again.action == lib::Action::refresh_registry && row_again.registry == fixture::core
    );

    // Into the held check the picture stays, so the step asks for no frame.
    OA_CHECK(lib::step_refresh_marks(state, false, finished, 200));
    OA_CHECK(state.refresh_check_ms > 0);
    OA_CHECK(!lib::step_refresh_marks(state, false, finished, 200));
    OA_CHECK(lib::step_refresh_marks(state, false, finished, 800));
    OA_CHECK(state.refresh_check_ms == 0);
    const kit::DisplayList rested = laid_out(library, state, regular);
    const kit::ButtonLook* rested_header = header_refresh_look(rested);
    OA_CHECK(rested_header != nullptr && !rested_header->turning && rested_header->check_ms == 0);
    OA_CHECK(row_refresh_look(rested) == nullptr);

    // A press during the check starts the refresh again and the check goes.
    lib::ScreenState during;
    static_cast<void>(lib::step_refresh_marks(during, true, spinning, 0));
    static_cast<void>(lib::step_refresh_marks(during, false, finished, 200));
    OA_CHECK(during.refresh_check_ms > 0);
    OA_CHECK(lib::step_refresh_marks(during, true, spinning, 0));
    OA_CHECK(during.refresh_check_ms == 0);
    bool row_cleared = true;
    for (const lib::ScreenState::RegistryMark& mark : during.registry_marks)
        if (mark.check_ms != 0)
            row_cleared = false;
    OA_CHECK(row_cleared);

    lib::ScreenState failed;
    const std::span<const lib::RegistryPulse> broken{&missed, 1};
    static_cast<void>(lib::step_refresh_marks(failed, true, spinning, 0));
    static_cast<void>(lib::step_refresh_marks(failed, false, broken, 16));
    OA_CHECK(failed.refresh_check_ms == 0);
    const kit::DisplayList failed_list = laid_out(library, failed, regular);
    const kit::ButtonLook* failed_header = header_refresh_look(failed_list);
    OA_CHECK(failed_header != nullptr && !failed_header->turning && failed_header->check_ms == 0);
    OA_CHECK(row_refresh_look(failed_list) == nullptr);
}

/// MORE ▾ on Compact's details page holds the actions after the first
/// three, and choosing one asks for it.
void more_holds_the_rest() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Library library = with_ridge();
    lib::open_details(library);
    lib::ScreenState state;
    state.details_page = true;
    kit::DisplayList list = laid_out(library, state, compact);
    static_cast<void>(click(library, state, list, "library.action"));
    OA_CHECK(state.menu == lib::MenuKind::more);
    list = laid_out(library, state, compact);
    const lib::ScreenResult result = click(library, state, list, "library.action.homepage");
    OA_CHECK(result.action == lib::Action::homepage && result.entry == fixture::ridge_id());
    OA_CHECK(state.menu == lib::MenuKind::none);
}

/// Returns one pixel of a picture.
///
/// @param picture the picture
/// @param x the column
/// @param y the row
/// @return the pixel's red, green, blue and alpha
const uint8_t* pixel_at(const renderer::RgbaPicture& picture, uint32_t x, uint32_t y) {
    return picture.pixels.data() +
           (static_cast<std::size_t>(y) * picture.width + x) * renderer::picture_pixel_bytes;
}

/// Tells whether a pixel is one colour.
///
/// @param pixel the pixel
/// @param red red
/// @param green green
/// @param blue blue
/// @param alpha alpha
/// @return true when it matches
bool pixel_is(const uint8_t* pixel, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
    return pixel[0] == red && pixel[1] == green && pixel[2] == blue && pixel[3] == alpha;
}

/// Returns the look of a named list row.
///
/// @param list the display list
/// @param name the row's name
/// @return the look; null when the row is not drawn
const kit::ListRowLook* row_look_named(const kit::DisplayList& list, std::string_view name) {
    const kit::Control* control = fixture::named(list, std::string(name));
    if (control == nullptr)
        return nullptr;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::list_row || item.control != control->id)
            continue;
        return std::get_if<kit::ListRowLook>(&item.look);
    }
    return nullptr;
}

/// Returns the base game's badge square in a row, as the kit draws it.
///
/// @param row the row
/// @return the square
kit::Rect test_row_badge(const kit::Rect& row) {
    const int32_t inset = kit::compact_metrics.list_row_inset;
    const int32_t side =
        std::max(std::min(row.height - 2 * inset, kit::compact_metrics.list_row_badge), int32_t{0});
    return {row.x + inset, row.y + (row.height - side) / 2, side, side};
}

/// The base game's badge is the icon, nearest-neighbour and centred, and the
/// letters when there is no icon. Tabs after Active read their counts in brackets.
void base_badge_is_nearest_and_tabs_are_bracketed() {
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::Inputs inputs = fixture::fixture_inputs();
    for (lib::Installed& held : inputs.installed)
        held.playing = false;
    inputs.playing_mod.reset();
    inputs.language = {};
    inputs.map_packs.clear();

    lib::Library letters;
    lib::refresh(letters, inputs);
    lib::set_tab(letters, lib::Tab::active);
    const kit::DisplayList letter_list = laid_out(letters, {}, compact);
    OA_CHECK(text_item(letter_list, "TA") != nullptr);
    OA_CHECK(text_item(letter_list, "—") != nullptr);
    const kit::Control* mods = fixture::named(letter_list, "library.tab.mods");
    OA_CHECK(
        mods != nullptr &&
        mods->text == "Mods (" + std::to_string(lib::tab_count(letters, lib::Tab::mods)) + ")" &&
        mods->name == "library.tab.mods"
    );

    std::vector<uint8_t> quarters{
        255,
        0,
        0,
        255,
        0,
        255,
        0,
        255,
        0,
        0,
        255,
        255,
        255,
        255,
        255,
        255,
    };
    inputs.base_game_badge = lib::Badge{quarters, 2, 2};
    lib::Library library;
    lib::refresh(library, inputs);
    lib::set_tab(library, lib::Tab::mods);
    const kit::DisplayList rows = laid_out(library, {}, compact);
    OA_CHECK(text_item(rows, "3.1") == nullptr);
    const kit::Control* base = fixture::named(rows, "library.row.base-game");
    const kit::ListRowLook* look = row_look_named(rows, "library.row.base-game");
    OA_CHECK(base != nullptr && look != nullptr);
    if (base != nullptr && look != nullptr) {
        // Kit 2's Compact row leaves a badge of the full 28 points.
        const kit::Rect badge = test_row_badge(base->rect);
        OA_CHECK(badge.width == 28 && badge.height == 28);
        OA_CHECK(look->badge.width == 28 && look->badge.height == 28);
        OA_CHECK(pixel_is(pixel_at(look->badge, 0, 0), 255, 0, 0, 255));
        OA_CHECK(pixel_is(pixel_at(look->badge, 13, 0), 255, 0, 0, 255));
        OA_CHECK(pixel_is(pixel_at(look->badge, 14, 0), 0, 255, 0, 255));
        OA_CHECK(pixel_is(pixel_at(look->badge, 0, 14), 0, 0, 255, 255));
        OA_CHECK(pixel_is(pixel_at(look->badge, 14, 14), 255, 255, 255, 255));
    }

    kit::Frame doubled = compact;
    doubled.scale_percent = 200;
    const kit::DisplayList large_pixels = laid_out(library, {}, doubled);
    const kit::ListRowLook* doubled_look = row_look_named(large_pixels, "library.row.base-game");
    OA_CHECK(doubled_look != nullptr && doubled_look->badge.width == 56);
    if (doubled_look != nullptr && doubled_look->badge.width == 56) {
        OA_CHECK(pixel_is(pixel_at(doubled_look->badge, 27, 0), 255, 0, 0, 255));
        OA_CHECK(pixel_is(pixel_at(doubled_look->badge, 28, 0), 0, 255, 0, 255));
    }

    kit::Frame fractional = compact;
    fractional.scale_percent = 150;
    const kit::DisplayList smooth = laid_out(library, {}, fractional);
    const kit::Control* smooth_row = fixture::named(smooth, "library.row.base-game");
    const kit::ListRowLook* smooth_look = row_look_named(smooth, "library.row.base-game");
    OA_CHECK(smooth_row != nullptr && smooth_look != nullptr);
    if (smooth_row != nullptr && smooth_look != nullptr) {
        const kit::Rect pixels = kit::to_canvas(test_row_badge(smooth_row->rect), 150);
        OA_CHECK(smooth_look->badge.width == static_cast<uint32_t>(pixels.width));
        OA_CHECK(smooth_look->badge.height == static_cast<uint32_t>(pixels.height));
    }

    std::vector<uint8_t> icon(32U * 32U * 4U, 0);
    icon[3] = 255;
    icon[0] = 255;
    const std::size_t corner = (30U * 32U + 30U) * 4U;
    icon[corner + 1] = 255;
    icon[corner + 3] = 255;
    inputs.base_game_badge = lib::Badge{std::move(icon), 32, 32};
    lib::Library shrunk;
    lib::refresh(shrunk, inputs);
    lib::set_tab(shrunk, lib::Tab::mods);
    const kit::DisplayList down = laid_out(shrunk, {}, compact);
    const kit::ListRowLook* down_look = row_look_named(down, "library.row.base-game");
    OA_CHECK(down_look != nullptr && down_look->badge.width == 28 && down_look->badge.height == 28);
    if (down_look != nullptr && down_look->badge.width == 28 && down_look->badge.height == 28) {
        OA_CHECK(pixel_is(pixel_at(down_look->badge, 0, 0), 255, 0, 0, 255));
        OA_CHECK(pixel_is(pixel_at(down_look->badge, 27, 27), 0, 255, 0, 255));
    }

    lib::set_tab(library, lib::Tab::active);
    const kit::DisplayList active = laid_out(library, {}, compact);
    OA_CHECK(text_item(active, "3.1") == nullptr);
    const renderer::RgbaPicture* tile = nullptr;
    // Section icons are pictures too.
    const kit::Control* replays_tab = fixture::named(active, "library.tab.replays");
    const kit::Control* games_tab = fixture::named(active, "library.tab.games");
    const kit::Control* graphics_tab = fixture::named(active, "library.tab.graphics");
    for (const kit::Item& item : active.items) {
        if (item.role != kit::Role::picture ||
            (replays_tab != nullptr && item.control == replays_tab->id) ||
            (graphics_tab != nullptr && item.control == graphics_tab->id) ||
            (games_tab != nullptr && item.control == games_tab->id))
            continue;
        const auto* drawn = std::get_if<kit::PictureLook>(&item.look);
        if (drawn == nullptr || drawn->picture.pixels.data() == quarters.data())
            continue;
        tile = &drawn->picture;
        OA_CHECK(item.rect.width == 36 && item.rect.height == 36);
        break;
    }
    OA_CHECK(tile != nullptr && tile->width == 36 && tile->height == 36);
    if (tile != nullptr && tile->width == 36) {
        OA_CHECK(pixel_is(pixel_at(*tile, 0, 0), 255, 0, 0, 255));
        OA_CHECK(pixel_is(pixel_at(*tile, 17, 0), 255, 0, 0, 255));
        OA_CHECK(pixel_is(pixel_at(*tile, 18, 0), 0, 255, 0, 255));
    }
}

/// Returns the height a package row has in a size class. The mark does not add to it.
///
/// @param size_class the class
/// @return the height, in points
int32_t package_row_height(kit::SizeClass size_class) {
    const kit::Metrics& metrics = kit::metrics_of(size_class);
    // The title's line and the line under it hint_gap below, as Settings
    // spaces a row's label and its hint, and the row's padding above and
    // below: a space at Compact, Settings' row padding otherwise. Large's
    // row adds the tags slider_gap under the line, each the small font's
    // line and a space high.
    const int32_t padding =
        size_class == kit::SizeClass::compact ? metrics.space : metrics.row_padding;
    const int32_t two_lines =
        metrics.regular_line + metrics.hint_gap + metrics.small_line + 2 * padding;
    switch (size_class) {
    case kit::SizeClass::compact:
        return std::max({metrics.short_list_row_height, metrics.row_height, two_lines});
    case kit::SizeClass::regular:
        return std::max(two_lines, metrics.row_height);
    case kit::SizeClass::large:
        return std::max(
            two_lines + metrics.slider_gap + metrics.small_line + metrics.space, metrics.row_height
        );
    }
    return metrics.row_height;
}

/// Built-in packages show the OA mark for Open Annihilation and a bone
/// for the developer. The same authors from an added registry, or sideloaded, show
/// none. A named author that is not a maker does not fall through. A listing
/// that names no author shows no mark, whatever its publisher says. The
/// fixture's language pack names its author. A built-in registry's card
/// shows its mark under the key, and an added registry's card does not. Row
/// heights stay the size class's.
void maker_marks_follow_the_registry() {
    OA_CHECK(lib::package_maker(" OpenAnnihilation ") == lib::PackageMaker::open_annihilation);
    OA_CHECK(lib::package_maker("oPeN aNnIhIlAtIoN") == lib::PackageMaker::open_annihilation);
    OA_CHECK(lib::package_maker("\tOA team") == lib::PackageMaker::open_annihilation);
    OA_CHECK(lib::package_maker("the developer") == lib::PackageMaker::developer);
    OA_CHECK(lib::package_maker(" The Developer ") == lib::PackageMaker::developer);
    // Existing manifests must keep their mark and use the current byline.
    constexpr std::string_view previous_author = "  Cavedog Entertainment";
    OA_CHECK(lib::package_maker(previous_author) == lib::PackageMaker::developer);
    OA_CHECK(lib::author_byline(previous_author, {}) == "by the developer");
    OA_CHECK(lib::package_maker("Open  Annihilation") == lib::PackageMaker::none);
    OA_CHECK(lib::package_maker("the Ridge team") == lib::PackageMaker::none);

    lib::Inputs inputs = fixture::fixture_inputs();
    for (lib::Listing& listing : inputs.listings) {
        if (listing.registry == fixture::core && listing.key == "ridge")
            listing.author = " openannihilation ";
        else if (listing.registry == fixture::core && listing.key == "bastion")
            listing.author = previous_author;
        else if (listing.registry == fixture::core && listing.key == "ironclad") {
            listing.publisher = "Open Annihilation";
            listing.author = "Another studio";
        } else if (listing.registry == fixture::core && listing.key == "pt-BR")
            listing.author = "OA team";
        else if (listing.registry == fixture::added && listing.key == "frontier")
            listing.author = "OpenAnnihilation";
        else if (listing.registry == fixture::core && listing.key == "quarry")
            listing.author.clear();
        else if (listing.registry == fixture::core && listing.key == "highland") {
            listing.author.clear();
            listing.publisher = "OA team";
        } else if (listing.registry == fixture::added && listing.key == "dunes") {
            listing.author.clear();
            listing.publisher = "OA team";
        }
    }
    lib::Installed kept;
    kept.kind = lib::Kind::mod;
    kept.key = "quarry";
    kept.name = "Quarry";
    kept.author = "OA team";
    kept.registry = std::string(fixture::core);
    kept.folder = "quarry";
    kept.version = "1.0";
    inputs.installed.push_back(std::move(kept));
    lib::Installed loose;
    loose.kind = lib::Kind::mod;
    loose.key = "loose-bone";
    loose.name = "Loose Bone";
    loose.author = "the developer";
    loose.folder = "loose-bone";
    loose.version = "1.0";
    inputs.installed.push_back(std::move(loose));

    lib::Library library;
    lib::refresh(library, std::move(inputs));
    const kit::Frame regular = fixture::frames()[1].frame;
    const auto shown = [&](lib::Tab tab, std::string_view query) {
        lib::set_tab(library, tab);
        lib::set_query(library, query);
        return laid_out(library, {}, regular);
    };
    const auto expect_mark = [&](const kit::DisplayList& list,
                                 std::string_view name,
                                 std::optional<kit::MakerMark> mark,
                                 std::string_view text) {
        const kit::Control* row = fixture::named(list, std::string(name));
        const kit::ListRowLook* look = row_look_named(list, name);
        OA_CHECK(row != nullptr && look != nullptr);
        if (row == nullptr || look == nullptr)
            return;
        OA_CHECK(row->name == name);
        OA_CHECK(row->text == text);
        OA_CHECK(look->maker == mark);
        OA_CHECK(row->rect.height >= package_row_height(kit::SizeClass::regular));
    };

    const kit::DisplayList ridge = shown(lib::Tab::mods, "ridge");
    expect_mark(
        ridge,
        "library.row.fixture-core.ridge",
        kit::MakerMark::open_annihilation,
        "Ridge · Open Annihilation"
    );
    const kit::Control* ridge_row = fixture::named(ridge, "library.row.fixture-core.ridge");
    const kit::Control* ridge_update =
        fixture::named(ridge, "library.row.fixture-core.ridge.update");
    OA_CHECK(ridge_row != nullptr && ridge_update != nullptr);
    if (ridge_row != nullptr && ridge_update != nullptr) {
        // Its button is centred down the row, the mark left of it.
        const kit::ListRowLook* look = row_look_named(ridge, "library.row.fixture-core.ridge");
        OA_CHECK(look != nullptr);
        if (look != nullptr) {
            const kit::Rect mark = kit::list_row_maker_rect(ridge_row->rect, *look);
            OA_CHECK(mark.width > 0 && mark.x + mark.width <= ridge_update->rect.x);
        }
        const int32_t above = ridge_update->rect.y - ridge_row->rect.y;
        const int32_t under = ridge_row->rect.height - above - ridge_update->rect.height;
        OA_CHECK(above >= 0 && under >= above && under - above <= 1);
    }
    expect_mark(
        shown(lib::Tab::mods, "bastion"),
        "library.row.fixture-core.bastion",
        kit::MakerMark::bone,
        "Bastion · the developer"
    );
    expect_mark(
        shown(lib::Tab::mods, "frontier"),
        "library.row.example-mods.frontier",
        std::nullopt,
        "Frontier"
    );
    expect_mark(
        shown(lib::Tab::mods, "ironclad"),
        "library.row.fixture-core.ironclad",
        std::nullopt,
        "Ironclad"
    );
    expect_mark(
        shown(lib::Tab::mods, "quarry"),
        "library.row.fixture-core.quarry",
        kit::MakerMark::open_annihilation,
        "Quarry · Open Annihilation"
    );
    expect_mark(
        shown(lib::Tab::mods, "highland"),
        "library.row.fixture-core.highland",
        std::nullopt,
        "Highland"
    );
    expect_mark(
        shown(lib::Tab::mods, "dunes"), "library.row.example-mods.dunes", std::nullopt, "Dunes"
    );
    expect_mark(
        shown(lib::Tab::mods, "loose"), "library.row.loose-bone", std::nullopt, "Loose Bone"
    );
    expect_mark(
        shown(lib::Tab::languages, "portugues"),
        "library.row.fixture-core.pt-br",
        kit::MakerMark::open_annihilation,
        "Portugues (Brasil) · Open Annihilation"
    );

    lib::set_query(library, "ridge");
    lib::set_tab(library, lib::Tab::mods);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Control* row = fixture::named(list, "library.row.fixture-core.ridge");
        OA_CHECK(row != nullptr && row->rect.height >= package_row_height(named.frame.size_class));
    }

    for (lib::Registry& registry : library.inputs.registries) {
        if (registry.id == fixture::core)
            registry.author = "Open Annihilation";
        else if (registry.id == fixture::added)
            registry.author = "the developer";
    }
    lib::set_tab(library, lib::Tab::registries);
    lib::set_query(library, "");
    const kit::DisplayList cards = laid_out(library, {}, regular);
    const kit::Control* core_key = fixture::named(cards, "library.registry.fixture-core.key");
    OA_CHECK(core_key != nullptr && core_key->name == "library.registry.fixture-core.key");
    int oa_marks = 0;
    int bone_marks = 0;
    if (core_key != nullptr) {
        for (const kit::Item& item : cards.items) {
            if (item.role != kit::Role::chip || item.control != kit::no_control)
                continue;
            const auto* chip = std::get_if<kit::ChipLook>(&item.look);
            if (chip == nullptr || !chip->icon)
                continue;
            if (*chip->icon == kit::StateIcon::oa) {
                ++oa_marks;
                // In one row under the name, the mark before the key.
                OA_CHECK(item.rect.x + item.rect.width <= core_key->rect.x);
                OA_CHECK(item.rect.y == core_key->rect.y);
                OA_CHECK(item.rect.width == core_key->rect.width);
            } else if (*chip->icon == kit::StateIcon::bone) {
                ++bone_marks;
            }
        }
    }
    OA_CHECK(oa_marks == 1);
    OA_CHECK(bone_marks == 0);
    OA_CHECK(fixture::named(cards, "library.registry.fixture-core.mark") == nullptr);
}

/// Returns a solid minimap. It is wider than it is tall, so a fitted badge
/// letterboxes it instead of stretching it.
///
/// @param red red
/// @param green green
/// @param blue blue
/// @return an 8 by 2 picture
lib::MapPicture solid_minimap(uint8_t red, uint8_t green, uint8_t blue) {
    lib::MapPicture picture;
    picture.width = 8;
    picture.height = 2;
    picture.rgba.assign(8U * 2U * 4U, 0);
    for (std::size_t index = 0; index + 3 < picture.rgba.size(); index += 4) {
        picture.rgba[index] = red;
        picture.rgba[index + 1] = green;
        picture.rgba[index + 2] = blue;
        picture.rgba[index + 3] = 255;
    }
    return picture;
}

/// Checks that a fitted minimap is the box's pixel size, keeps the source
/// colour in the middle, and fills the letterbox with the list's well colour.
///
/// @param picture the fitted picture
/// @param red the source's red
/// @param green the source's green
/// @param blue the source's blue
void expect_letterboxed(
    const renderer::RgbaPicture& picture, uint8_t red, uint8_t green, uint8_t blue
) {
    OA_CHECK(picture.width >= 4 && picture.height >= 4);
    OA_CHECK(picture.width == picture.height);
    const oa::ui::paint::Rgba well = kit::olive_tones.band;
    OA_CHECK(pixel_is(pixel_at(picture, 0, 0), well.r, well.g, well.b, well.a));
    OA_CHECK(
        pixel_is(pixel_at(picture, picture.width / 2, picture.height / 2), red, green, blue, 255)
    );
}

/// Checks that a row's minimap was drawn at the badge square's pixel size.
///
/// @param look the row
/// @param row the row's control
/// @param scale the frame's scale, in percent
void expect_badge_pixels(const kit::ListRowLook& look, const kit::Rect& row, int32_t scale) {
    const kit::Rect pixels = kit::to_canvas(test_row_badge(row), scale);
    OA_CHECK(look.badge.width == static_cast<uint32_t>(pixels.width));
    OA_CHECK(look.badge.height == static_cast<uint32_t>(pixels.height));
}

/// Returns the widest picture whose centre is one colour.
///
/// @param list the display list
/// @param red red
/// @param green green
/// @param blue blue
/// @return the picture's item; null when none is that colour
const kit::Item*
widest_picture(const kit::DisplayList& list, uint8_t red, uint8_t green, uint8_t blue) {
    const kit::Item* found = nullptr;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::picture)
            continue;
        const auto* look = std::get_if<kit::PictureLook>(&item.look);
        if (look == nullptr || look->picture.width < 4 || look->picture.height < 4)
            continue;
        if (!pixel_is(
                pixel_at(look->picture, look->picture.width / 2, look->picture.height / 2),
                red,
                green,
                blue,
                255
            ))
            continue;
        if (found == nullptr || item.rect.width > found->rect.width)
            found = &item;
    }
    return found;
}

/// A campaign's details list its missions in order, each over its side and
/// its difficulty, with no picture. Its line counts missions, and none of
/// them is among the maps the Active page offers.
void a_campaign_lists_its_missions() {
    lib::Inputs inputs = fixture::fixture_inputs();
    lib::Listing ghosts = fixture::listing(
        fixture::core,
        lib::Kind::map_pack,
        "ghosts",
        "Ghosts",
        "1.0",
        fixture::mib,
        "Two missions",
        {}
    );
    lib::MapLine first;
    first.mission = true;
    first.name = "The Cave";
    first.side = "Arm";
    first.difficulty = "Easy";
    lib::MapLine second = first;
    second.name = "The Gate";
    second.difficulty.clear();
    ghosts.maps = {first, second};
    inputs.listings.push_back(std::move(ghosts));
    lib::InstalledMaps pack;
    pack.name = "Ghosts";
    pack.maps = {first, second};
    inputs.map_packs.push_back(std::move(pack));

    lib::Library library;
    lib::refresh(library, std::move(inputs));
    for (const lib::ActiveMap& map : lib::active_setup(library).maps)
        OA_CHECK(map.name != "The Cave" && map.name != "The Gate");
    lib::set_tab(library, lib::Tab::maps);
    lib::select(library, {std::string(fixture::core), lib::Kind::map_pack, "ghosts"});
    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[2].frame);
    const kit::Item* cave = text_item(list, "1. The Cave");
    const kit::Item* about = text_item(list, "Arm · Easy");
    const kit::Item* gate = text_item(list, "2. The Gate");
    OA_CHECK(cave != nullptr && about != nullptr && gate != nullptr);
    if (cave != nullptr && about != nullptr && gate != nullptr)
        OA_CHECK(cave->rect.y < about->rect.y && about->rect.y < gate->rect.y);
    OA_CHECK(text_item(list, "2 missions") != nullptr);
}

/// A one-map pack wears its minimap, fitted, on Maps and on Updates. A pack
/// of several keeps its badge, or the first map's minimap on the Maps tab
/// when it has none. The details show one large picture or a grid: under one
/// map's picture its players and size come first, with no name, and under
/// each map of several its name and then those lines. A minimap that has not
/// arrived yet keeps the row's letters, then the picture.
void map_previews_fit_their_boxes() {
    const lib::MapPicture red = solid_minimap(255, 0, 0);
    const lib::MapPicture blue = solid_minimap(0, 0, 255);
    const lib::MapPicture green = solid_minimap(0, 255, 0);
    const std::string shore_note(800, 'x');
    lib::Inputs inputs = fixture::fixture_inputs();
    for (lib::Listing& listing : inputs.listings) {
        if (listing.key == "core-maps" && !listing.maps.empty())
            listing.maps[0].preview = red;
        else if (listing.key == "desert-pack" && listing.maps.size() == 2) {
            listing.maps[0].preview = blue;
            listing.maps[0].description = "Dry and flat.";
            listing.maps[1].preview = green;
            listing.maps[1].description = "A table of stone.";
        }
    }
    lib::Listing shore = fixture::listing(
        fixture::core,
        lib::Kind::map_pack,
        "shore",
        "Shore Pack",
        "1.0",
        fixture::mib,
        "One cove",
        {}
    );
    lib::MapLine cove;
    cove.name = "Cove";
    cove.players = 3;
    cove.size = "10x10";
    cove.description = "A long cove.";
    cove.stem = "cove";
    cove.preview_url = "https://example.test/cove.png";
    shore.maps.push_back(std::move(cove));
    inputs.listings.push_back(std::move(shore));
    inputs.map_packs[1].maps[0].preview = red;
    inputs.map_packs[1].maps[0].description = shore_note;

    lib::Library library;
    lib::refresh(library, std::move(inputs));
    const kit::Frame compact = fixture::frames()[0].frame;
    lib::set_tab(library, lib::Tab::maps);
    lib::set_query(library, "shore");
    const kit::DisplayList waiting = laid_out(library, {}, compact);
    const kit::ListRowLook* placeholder = row_look_named(waiting, "library.row.fixture-core.shore");
    OA_CHECK(placeholder != nullptr);
    if (placeholder != nullptr) {
        OA_CHECK(!renderer::picture_drawable(placeholder->badge));
        OA_CHECK(placeholder->badge_text == "SP");
    }

    for (lib::Listing& listing : library.inputs.listings) {
        if (listing.key == "shore" && !listing.maps.empty())
            listing.maps[0].preview = red;
    }
    lib::refresh(library, std::move(library.inputs));
    lib::set_tab(library, lib::Tab::maps);
    lib::set_query(library, "shore");
    const kit::DisplayList shore_rows = laid_out(library, {}, compact);
    const kit::Control* shore_row = fixture::named(shore_rows, "library.row.fixture-core.shore");
    const kit::ListRowLook* shore_look =
        row_look_named(shore_rows, "library.row.fixture-core.shore");
    OA_CHECK(shore_row != nullptr && shore_look != nullptr);
    if (shore_row != nullptr && shore_look != nullptr) {
        expect_letterboxed(shore_look->badge, 255, 0, 0);
        expect_badge_pixels(*shore_look, shore_row->rect, compact.scale_percent);
    }

    lib::set_tab(library, lib::Tab::updates);
    lib::set_filter(library, lib::Filter::all);
    lib::set_query(library, "shore");
    const kit::DisplayList shore_updates = laid_out(library, {}, compact);
    const kit::Control* shore_update =
        fixture::named(shore_updates, "library.row.fixture-core.shore");
    const kit::ListRowLook* shore_update_look =
        row_look_named(shore_updates, "library.row.fixture-core.shore");
    OA_CHECK(shore_update != nullptr && shore_update_look != nullptr);
    if (shore_update != nullptr && shore_update_look != nullptr) {
        expect_letterboxed(shore_update_look->badge, 255, 0, 0);
        expect_badge_pixels(*shore_update_look, shore_update->rect, compact.scale_percent);
    }

    lib::set_tab(library, lib::Tab::maps);
    lib::set_query(library, "core map");
    const kit::DisplayList core_rows = laid_out(library, {}, compact);
    const kit::ListRowLook* core_look =
        row_look_named(core_rows, "library.row.fixture-core.core-maps");
    OA_CHECK(core_look != nullptr && core_look->badge.width == 16 && core_look->badge.height == 16);
    if (core_look != nullptr && core_look->badge.width == 16)
        OA_CHECK(pixel_is(pixel_at(core_look->badge, 0, 0), 0x40, 0x80, 0xc0, 255));

    lib::set_query(library, "desert pack");
    const kit::DisplayList desert_rows = laid_out(library, {}, compact);
    const kit::Control* desert_row =
        fixture::named(desert_rows, "library.row.example-mods.desert-pack");
    const kit::ListRowLook* desert_look =
        row_look_named(desert_rows, "library.row.example-mods.desert-pack");
    OA_CHECK(desert_row != nullptr && desert_look != nullptr);
    if (desert_row != nullptr && desert_look != nullptr) {
        expect_letterboxed(desert_look->badge, 0, 0, 255);
        expect_badge_pixels(*desert_look, desert_row->rect, compact.scale_percent);
    }

    lib::set_tab(library, lib::Tab::updates);
    lib::set_filter(library, lib::Filter::all);
    lib::set_query(library, "desert pack");
    const kit::DisplayList desert_update_rows = laid_out(library, {}, compact);
    const kit::ListRowLook* desert_updates =
        row_look_named(desert_update_rows, "library.row.example-mods.desert-pack");
    OA_CHECK(desert_updates != nullptr);
    if (desert_updates != nullptr) {
        OA_CHECK(!renderer::picture_drawable(desert_updates->badge));
        OA_CHECK(desert_updates->badge_text == "DP");
    }
    lib::set_query(library, "core map");
    const kit::DisplayList core_update_rows = laid_out(library, {}, compact);
    const kit::ListRowLook* core_updates =
        row_look_named(core_update_rows, "library.row.fixture-core.core-maps");
    OA_CHECK(core_updates != nullptr && core_updates->badge.width == 16);

    const kit::Frame large = fixture::frames()[2].frame;
    lib::set_tab(library, lib::Tab::maps);
    lib::set_filter(library, lib::Filter::all);
    lib::set_query(library, "");
    lib::select(library, {std::string(fixture::core), lib::Kind::map_pack, "shore"});
    const kit::DisplayList one = laid_out(library, {}, large);
    const kit::Item* one_large = widest_picture(one, 255, 0, 0);
    OA_CHECK(one_large != nullptr && one_large->rect.width == 160 && one_large->rect.height == 160);
    if (one_large != nullptr) {
        const auto* drawn = std::get_if<kit::PictureLook>(&one_large->look);
        OA_CHECK(drawn != nullptr);
        if (drawn != nullptr)
            expect_letterboxed(drawn->picture, 255, 0, 0);
    }
    int header_squares = 0;
    for (const kit::Item& item : one.items) {
        if (item.role == kit::Role::picture && item.rect.width == 40 && item.rect.height == 40)
            ++header_squares;
    }
    OA_CHECK(header_squares == 1);
    OA_CHECK(text_item(one, "Shore Pack") != nullptr);
    OA_CHECK(text_item(one, "Cove") == nullptr);
    const kit::Item* one_meta = text_item(one, "3 players · 10x10");
    OA_CHECK(one_meta != nullptr);
    const kit::Item* one_description = text_item(one, "A long cove.");
    OA_CHECK(one_description != nullptr);
    if (one_meta != nullptr && one_description != nullptr)
        OA_CHECK(one_meta->rect.y < one_description->rect.y);

    lib::select(library, {std::string(fixture::added), lib::Kind::map_pack, "desert-pack"});
    const kit::DisplayList grid = laid_out(library, {}, large);
    int cells = 0;
    const oa::ui::paint::Rgba well = kit::olive_tones.band;
    bool saw_blue = false;
    bool saw_green = false;
    for (const kit::Item& item : grid.items) {
        if (item.role != kit::Role::picture || item.rect.width != 72 || item.rect.height != 72)
            continue;
        ++cells;
        const auto* drawn = std::get_if<kit::PictureLook>(&item.look);
        if (drawn == nullptr || drawn->picture.width < 4)
            continue;
        OA_CHECK(pixel_is(pixel_at(drawn->picture, 0, 0), well.r, well.g, well.b, well.a));
        const uint8_t* mid =
            pixel_at(drawn->picture, drawn->picture.width / 2, drawn->picture.height / 2);
        if (pixel_is(mid, 0, 0, 255, 255))
            saw_blue = true;
        if (pixel_is(mid, 0, 255, 0, 255))
            saw_green = true;
    }
    OA_CHECK(cells == 2);
    OA_CHECK(saw_blue && saw_green);
    const kit::Item* dry_lake = text_item(grid, "Dry Lake");
    const kit::Item* dry_lake_meta = text_item(grid, "2 players · 8x8");
    OA_CHECK(dry_lake != nullptr);
    OA_CHECK(text_item(grid, "Mesa") != nullptr);
    OA_CHECK(dry_lake_meta != nullptr);
    OA_CHECK(text_item(grid, "4 players · 16x16") != nullptr);
    if (dry_lake != nullptr && dry_lake_meta != nullptr)
        OA_CHECK(dry_lake->rect.y < dry_lake_meta->rect.y);
    const kit::Item* dry_lake_cell = nullptr;
    if (dry_lake != nullptr) {
        for (const kit::Item& item : grid.items) {
            if (item.role == kit::Role::picture && item.rect.width == 72 &&
                item.rect.height == 72 && item.rect.x == dry_lake->rect.x) {
                dry_lake_cell = &item;
                break;
            }
        }
    }
    OA_CHECK(dry_lake_cell != nullptr);
    // One map's players and size take the place a map's name has in a grid.
    if (dry_lake != nullptr && dry_lake_cell != nullptr && one_meta != nullptr &&
        one_large != nullptr)
        OA_CHECK(
            one_meta->rect.y - (one_large->rect.y + one_large->rect.height) ==
            dry_lake->rect.y - (dry_lake_cell->rect.y + dry_lake_cell->rect.height)
        );
    OA_CHECK(text_item(grid, "Dry and flat.") != nullptr);
    OA_CHECK(text_item(grid, "A table of stone.") != nullptr);
    OA_CHECK(text_item(grid, "DP") != nullptr);

    lib::set_tab(library, lib::Tab::active);
    const kit::DisplayList active = laid_out(library, {}, large);
    const kit::Control* atoll = fixture::named(active, "library.active.map.1");
    const kit::Control* from = fixture::named(active, "library.active.from.1");
    const kit::Item* atoll_title = text_item(active, "Atoll");
    OA_CHECK(atoll != nullptr && atoll->text == "Atoll · 6 players · 20x20");
    OA_CHECK(from != nullptr && from->kind == kit::ControlKind::link && from->text == "Atoll");
    if (atoll != nullptr && from != nullptr && atoll_title != nullptr) {
        OA_CHECK(from->rect.y == atoll_title->rect.y);
        OA_CHECK(from->rect.y < atoll->rect.y);
    }
    OA_CHECK(text_item(active, "From Island Hopping") == nullptr);
    const kit::Control* from_ridge = fixture::named(active, "library.active.from.2");
    OA_CHECK(
        from_ridge != nullptr && from_ridge->kind == kit::ControlKind::link &&
        from_ridge->text == "From Core Map Pack"
    );
    const kit::Item* tile_picture = nullptr;
    if (atoll_title != nullptr) {
        for (const kit::Item& item : active.items) {
            if (item.role != kit::Role::picture || item.rect.y != atoll_title->rect.y ||
                item.rect.x >= atoll_title->rect.x)
                continue;
            tile_picture = &item;
            break;
        }
    }
    OA_CHECK(tile_picture != nullptr);
    if (tile_picture != nullptr) {
        const auto* drawn = std::get_if<kit::PictureLook>(&tile_picture->look);
        OA_CHECK(drawn != nullptr);
        if (drawn != nullptr)
            expect_letterboxed(drawn->picture, 255, 0, 0);
    }
    OA_CHECK(text_item(active, shore_note) == nullptr);
    bool cut_note = false;
    for (const kit::Item& item : active.items) {
        if (item.role != kit::Role::text || item.text.size() >= shore_note.size())
            continue;
        if (item.text.size() < 3 || item.text.front() != 'x')
            continue;
        if (item.text.compare(item.text.size() - 3, 3, "...") != 0)
            continue;
        cut_note = item.rect.height == kit::compact_metrics.small_line;
    }
    OA_CHECK(cut_note);
    OA_CHECK(text_item(active, "6 players · 20x20") != nullptr);
}

/// Returns the fixture plus Desert Pack installed as a map, and enough other
/// map packs that Desert Pack's row starts below the list.
///
/// @return the inputs
lib::Inputs packs_past_the_fold() {
    lib::Inputs inputs = fixture::fixture_inputs();
    inputs.map_packs.push_back({"Desert Pack", {{"Dry Lake", 2, "8x8"}}});
    for (int32_t index = 1; index <= 30; ++index) {
        const std::string number = (index < 10 ? "0" : "") + std::to_string(index);
        inputs.listings.push_back(
            fixture::listing(
                fixture::added,
                lib::Kind::map_pack,
                "aaa-" + number,
                "Aaa " + number,
                "1.0",
                fixture::mib,
                "A filler map pack",
                {}
            )
        );
    }
    return inputs;
}

/// Checks that following Desert Pack's From link opens Maps with that pack
/// selected and its row in view.
///
/// @param library the model, just switched
/// @param state the screen's state
/// @param frame the frame
void expect_desert_in_view(
    lib::Library& library, lib::ScreenState& state, const kit::Frame& frame
) {
    OA_CHECK(library.tab == lib::Tab::maps);
    OA_CHECK(
        library.selected && library.selected->key == "desert-pack" &&
        library.selected->registry == fixture::added
    );
    OA_CHECK(state.reveal_row >= 0);
    const kit::DisplayList list = laid_out(library, state, frame);
    OA_CHECK(state.reveal_row == -1);
    const kit::Control* row = fixture::named(list, "library.row.example-mods.desert-pack");
    const kit::Control* pane = fixture::named(list, "library.list");
    OA_CHECK(row != nullptr && pane != nullptr);
    if (row != nullptr && pane != nullptr) {
        OA_CHECK(row->rect.y >= pane->rect.y);
        OA_CHECK(row->rect.y + row->rect.height <= pane->rect.y + pane->rect.height);
    }
}

/// A click, Enter or Space on a map's From link opens the Maps tab on that pack.
void from_link_opens_the_pack() {
    const kit::Frame large = fixture::frames()[2].frame;
    lib::Library clicked;
    lib::refresh(clicked, packs_past_the_fold());
    lib::set_tab(clicked, lib::Tab::active);
    lib::ScreenState state;
    kit::DisplayList list = laid_out(clicked, state, large);
    const kit::Control* from = fixture::named(list, "library.active.from.2");
    OA_CHECK(from != nullptr && from->text == "Dry Lake" && from->enabled);
    OA_CHECK(text_item(list, "From Desert Pack") == nullptr);
    if (from == nullptr)
        return;
    const lib::ScreenResult pressed = click(clicked, state, list, "library.active.from.2");
    OA_CHECK(!pressed.action);
    expect_desert_in_view(clicked, state, large);

    for (const kit::Key key : {kit::Key::enter, kit::Key::space}) {
        lib::Library library;
        lib::refresh(library, packs_past_the_fold());
        lib::set_tab(library, lib::Tab::active);
        lib::ScreenState keyed_state;
        const kit::DisplayList active = laid_out(library, keyed_state, large);
        const kit::Control* link = fixture::named(active, "library.active.from.2");
        OA_CHECK(link != nullptr);
        if (link == nullptr)
            continue;
        keyed_state.interaction.focus_shown = true;
        keyed_state.interaction.focused = link->id;
        const lib::ScreenResult keyed = lib::library_key(library, keyed_state, active, key);
        OA_CHECK(!keyed.action);
        expect_desert_in_view(library, keyed_state, large);
        const kit::DisplayList maps = laid_out(library, keyed_state, large);
        const kit::Control* pane = fixture::named(maps, "library.list");
        OA_CHECK(pane != nullptr && keyed_state.interaction.focused == pane->id);
    }
}

/// The title bar's close mark sits to the right of the refresh icon at
/// every size class. The title and the version stop before it, a press
/// asks for the same close as CLOSE, and the footer CLOSE stays.
void the_title_bar_holds_a_close_mark() {
    const kit::Metrics& compact = kit::compact_metrics;
    const std::vector<fixture::NamedFrame> frames = fixture::frames();
    for (std::size_t index = 0; index < 3; ++index) {
        const fixture::NamedFrame& named = frames[index];
        lib::Library library = with_ridge();
        library.inputs.version_text = "v0.8.0-a-very-long-version";
        lib::ScreenState state;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Control* close = fixture::named(list, "library.close-x");
        const kit::Control* refresh = fixture::named(list, "library.refresh");
        const kit::Control* footer = fixture::named(list, "library.close");
        OA_CHECK(close != nullptr && refresh != nullptr && footer != nullptr);
        if (close == nullptr || refresh == nullptr || footer == nullptr)
            continue;
        OA_CHECK(close->text == "Close");
        OA_CHECK(close->rect.width < refresh->rect.width);
        const kit::Item* caption = text_item(list, "Refresh");
        OA_CHECK(caption != nullptr && kit::wholly_in(caption->rect, refresh->rect));
        OA_CHECK(close->rect.height == refresh->rect.height);
        OA_CHECK(close->rect.x == refresh->rect.x + refresh->rect.width + compact.header_gap);
        OA_CHECK(close->rect.y == refresh->rect.y);
        OA_CHECK(
            close->rect.x + close->rect.width ==
            named.frame.area.width - compact.edge - compact.padding
        );
        bool mark = false;
        const kit::HeaderLook* header = nullptr;
        for (const kit::Item& item : list.items) {
            if (item.role == kit::Role::button && item.control == close->id) {
                const auto* look = std::get_if<kit::ButtonLook>(&item.look);
                mark = look != nullptr && look->mark == kit::ButtonMark::close;
            }
            if (item.role == kit::Role::header)
                header = std::get_if<kit::HeaderLook>(&item.look);
        }
        OA_CHECK(mark);
        OA_CHECK(header != nullptr);
        if (header != nullptr) {
            const int32_t title_left = compact.padding + compact.mark_side + compact.header_gap;
            const int32_t title_right = title_left + header->title_width;
            const int32_t version_right =
                named.frame.area.width - compact.edge - compact.padding - header->right_inset;
            OA_CHECK(title_right <= close->rect.x);
            OA_CHECK(version_right <= close->rect.x);
        }
        lib::Library pressed = library;
        const lib::ScreenResult result =
            click(pressed, state, list, "library.close-x", index == 0 ? 12 : 0);
        OA_CHECK(result.action == lib::Action::close);
        const lib::ScreenResult footer_close = click(pressed, state, list, "library.close");
        OA_CHECK(footer_close.action == lib::Action::close);
    }
    lib::Library checking = with_ridge();
    checking.inputs.can_check = true;
    lib::ScreenState state;
    const kit::DisplayList list = laid_out(checking, state, frames[1].frame);
    const auto place = [&](std::string_view name) {
        std::size_t at = 0;
        for (const kit::ControlId id : list.tab_order) {
            const kit::Control* control = kit::control_of(list, id);
            if (control != nullptr && control->name == name)
                return at;
            ++at;
        }
        return list.tab_order.size();
    };
    const std::size_t refresh_at = place("library.refresh");
    const std::size_t close_at = place("library.close-x");
    OA_CHECK(refresh_at < close_at);
    OA_CHECK(close_at + 1 == list.tab_order.size());
}

/// Returns the MAPS heading.
///
/// @param list the display list
/// @return the heading; null when the tab does not show it
const kit::Item* maps_heading(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::heading && item.text == "MAPS")
            return &item;
    return nullptr;
}

/// Scrolls the Active page until a control is laid out. Compact, and Regular's
/// least window once seven expansions are offered, leave the first map row
/// below the page until the page moves.
///
/// @param library the model
/// @param[in,out] state the screen's state; its maps scroll advances
/// @param frame the frame
/// @param name the control to bring in
/// @return the layout that shows it, or the last layout when the page ends first
kit::DisplayList reveal(
    const lib::Library& library,
    lib::ScreenState& state,
    const kit::Frame& frame,
    std::string_view name
) {
    kit::DisplayList list = laid_out(library, state, frame);
    for (int32_t step = 0; step < 80; ++step) {
        if (fixture::named(list, name) != nullptr)
            return list;
        const int32_t before = state.maps_scroll;
        state.maps_scroll = before + kit::compact_metrics.small_line;
        list = laid_out(library, state, frame);
        if (state.maps_scroll == before)
            return list;
    }
    return list;
}

/// The maps pane fills the room under the MAPS heading at every size class,
/// five hundred maps scroll, and the search filters by map and by pack.
void active_maps_fill_scroll_and_filter() {
    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::active);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::ScreenState state;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Control* search = fixture::named(list, "library.active.search");
        const kit::Control* mod = fixture::named(list, "library.active.mod");
        const kit::Control* language = fixture::named(list, "library.active.language");
        const kit::Control* map = fixture::named(list, "library.active.map.1");
        const kit::Control* close = fixture::named(list, "library.close");
        const kit::Item* heading = maps_heading(list);
        OA_CHECK(search != nullptr && heading != nullptr && close != nullptr);
        OA_CHECK(mod != nullptr && language != nullptr);
        if (search == nullptr || heading == nullptr || close == nullptr || mod == nullptr ||
            language == nullptr)
            continue;
        OA_CHECK(search->rect.x > heading->rect.x);
        OA_CHECK(heading->rect.y >= search->rect.y);
        OA_CHECK(heading->rect.y < search->rect.y + search->rect.height);
        // Compact, and Regular's least window, leave the maps below the page
        // until it scrolls. Large keeps a maps pane under the tiles.
        if (map == nullptr) {
            OA_CHECK(named.frame.size_class != kit::SizeClass::large);
            continue;
        }
        const int32_t pane_bottom = map->clip.y + map->clip.height;
        OA_CHECK(pane_bottom <= close->rect.y);
        OA_CHECK(close->rect.y - pane_bottom <= 40);
        const bool page = map->clip.y <= mod->rect.y;
        if (page) {
            OA_CHECK(named.frame.size_class == kit::SizeClass::compact);
            OA_CHECK(
                map->clip.height >= kit::compact_metrics.control_height +
                                        kit::compact_metrics.hint_gap +
                                        4 * kit::compact_metrics.small_line
            );
        } else {
            OA_CHECK(map->clip.y >= search->rect.y + search->rect.height);
            OA_CHECK(mod->rect.y + mod->rect.height <= map->clip.y);
            OA_CHECK(language->rect.y + language->rect.height <= map->clip.y);
        }
        OA_CHECK(text_item(list, "1 of 3") == nullptr);
        OA_CHECK(text_item(list, "No installed map matches.") == nullptr);
    }

    const kit::Frame regular = fixture::frames()[1].frame;
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, regular);
    state = focused_on(list, "library.active.search");
    OA_CHECK(lib::library_command(library, state, list, lib::ScreenCommand::find).redraw);
    OA_CHECK(state.interaction.focused == id_of(list, "library.active.search"));
    OA_CHECK(lib::focused_field(state, list).has_value());
    OA_CHECK(lib::library_text(library, state, list, "atoll").redraw);
    list = laid_out(library, state, regular);
    OA_CHECK(text_item(list, "1 of 3") != nullptr);
    list = reveal(library, state, regular, "library.active.map.1");
    OA_CHECK(fixture::named(list, "library.active.map.1") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.map.2") == nullptr);
    OA_CHECK(fixture::named(list, "library.active.mod") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.language") != nullptr);

    state.maps_search = {};
    state.maps_scroll = 0;
    list = laid_out(library, state, regular);
    state = focused_on(list, "library.active.search");
    OA_CHECK(lib::library_text(library, state, list, "CORE").redraw);
    list = laid_out(library, state, regular);
    OA_CHECK(text_item(list, "2 of 3") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.map.1") == nullptr);
    list = reveal(library, state, regular, "library.active.map.2");
    OA_CHECK(fixture::named(list, "library.active.map.2") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.mod") != nullptr);
    // Regular's maps pane shows one tile under Kit 2's shell: the second
    // match is a scroll away.
    {
        lib::ScreenState scrolled = state;
        scrolled.maps_scroll = 100000;
        const kit::DisplayList end = laid_out(library, scrolled, regular);
        OA_CHECK(fixture::named(end, "library.active.map.3") != nullptr);
    }

    state.maps_search = {};
    state.maps_scroll = 0;
    list = laid_out(library, state, regular);
    state = focused_on(list, "library.active.search");
    OA_CHECK(lib::library_text(library, state, list, "river").redraw);
    list = laid_out(library, state, regular);
    OA_CHECK(text_item(list, "1 of 3") != nullptr);
    list = reveal(library, state, regular, "library.active.map.3");
    OA_CHECK(
        fixture::named(list, "library.active.map.3") != nullptr &&
        fixture::named(list, "library.active.map.3")->text == "Twin Rivers · 2 players · 12x12"
    );
    OA_CHECK(fixture::named(list, "library.active.map.1") == nullptr);

    state.maps_search = {};
    state.maps_scroll = 0;
    list = laid_out(library, state, regular);
    state = focused_on(list, "library.active.search");
    OA_CHECK(lib::library_text(library, state, list, "zzz").redraw);
    list = laid_out(library, state, regular);
    OA_CHECK(text_item(list, "0 of 3") != nullptr);
    OA_CHECK(text_item(list, "No installed map matches.") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.map.1") == nullptr);
    OA_CHECK(fixture::named(list, "library.active.mod") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.language") != nullptr);
    OA_CHECK(lib::library_key(library, state, list, kit::Key::escape).redraw);
    OA_CHECK(state.maps_search.text.empty());
    list = laid_out(library, state, regular);
    OA_CHECK(text_item(list, "0 of 3") == nullptr);
    list = reveal(library, state, regular, "library.active.map.1");
    OA_CHECK(fixture::named(list, "library.active.map.1") != nullptr);
    {
        lib::ScreenState scrolled = state;
        scrolled.maps_scroll = 100000;
        const kit::DisplayList end = laid_out(library, scrolled, regular);
        OA_CHECK(fixture::named(end, "library.active.map.3") != nullptr);
    }

    state.maps_search.text = "river";
    state.maps_search.caret = state.maps_search.text.size();
    list = laid_out(library, state, regular);
    static_cast<void>(click(library, state, list, "library.tab.mods"));
    list = laid_out(library, state, regular);
    static_cast<void>(click(library, state, list, "library.tab.active"));
    OA_CHECK(state.maps_search.text == "river");
    state.maps_scroll = 0;
    list = reveal(library, state, regular, "library.active.map.3");
    OA_CHECK(fixture::named(list, "library.active.map.3") != nullptr);
    OA_CHECK(fixture::named(list, "library.active.map.1") == nullptr);
    OA_CHECK(text_item(list, "1 of 3") != nullptr);

    lib::Inputs inputs = fixture::fixture_inputs();
    lib::InstalledMaps bulk;
    bulk.name = "Bulk Sheets";
    for (int32_t index = 1; index <= 500; ++index)
        bulk.maps.push_back({"Sheet " + std::to_string(index), 2, "8x8"});
    inputs.map_packs.push_back(std::move(bulk));
    lib::Library many;
    lib::refresh(many, std::move(inputs));
    lib::set_tab(many, lib::Tab::active);
    const std::size_t count = lib::active_setup(many).maps.size();
    OA_CHECK(count >= 500);
    lib::ScreenState scrolled;
    kit::DisplayList packed = laid_out(many, scrolled, regular);
    const std::string last_name = "library.active.map." + std::to_string(count);
    const kit::Control* mod_before = fixture::named(packed, "library.active.mod");
    OA_CHECK(mod_before != nullptr);
    // Read now: `packed` is replaced below, and the control with it.
    const bool has_mod = mod_before != nullptr;
    const int32_t mod_top = has_mod ? mod_before->rect.y : 0;
    // Regular's least window scrolls the tiles and the maps as one page, so
    // the first row starts below the fold. Scrolling brings it in. While the
    // page still has a maps pane, the row is already there.
    const bool page = fixture::named(packed, "library.active.map.1") == nullptr;
    packed = reveal(many, scrolled, regular, "library.active.map.1");
    OA_CHECK(fixture::named(packed, "library.active.map.1") != nullptr);
    OA_CHECK(fixture::named(packed, last_name) == nullptr);
    if (!has_mod)
        return;
    const kit::Control* top_map = fixture::named(packed, "library.active.map.1");
    OA_CHECK(top_map != nullptr);
    if (top_map != nullptr) {
        // The drag starts in the middle of the maps' view. On the scrolling
        // page that view is the whole page, so the press is the map's own
        // line. In the pane the line can lie under the strip's edge, and the
        // press is the middle of the strip.
        const kit::Point on_map =
            page ? kit::Point{
                       top_map->rect.x + std::max(top_map->rect.width, int32_t{0}) / 2,
                       top_map->rect.y + std::max(top_map->rect.height, int32_t{0}) / 2
                   }
                 : kit::Point{
                       top_map->clip.x + top_map->clip.width / 2,
                       top_map->clip.y + top_map->clip.height / 2
                   };
        const int32_t scroll_before = scrolled.maps_scroll;
        static_cast<void>(
            lib::library_pointer(many, scrolled, packed, lib::PointerKind::down, 1, on_map, 12)
        );
        static_cast<void>(lib::library_pointer(
            many, scrolled, packed, lib::PointerKind::move, 0, {on_map.x, on_map.y - 40}, 12
        ));
        OA_CHECK(scrolled.maps_scroll > scroll_before);
        static_cast<void>(lib::library_pointer(
            many, scrolled, packed, lib::PointerKind::up, 1, {on_map.x, on_map.y - 40}, 12
        ));
    }
    scrolled.maps_scroll = 0;
    packed = laid_out(many, scrolled, regular);
    static_cast<void>(lib::library_key(many, scrolled, packed, kit::Key::end));
    packed = laid_out(many, scrolled, regular);
    OA_CHECK(fixture::named(packed, last_name) != nullptr);
    OA_CHECK(fixture::named(packed, "library.active.map.1") == nullptr);
    const kit::Control* mod_after = fixture::named(packed, "library.active.mod");
    // The pane keeps the tiles put. The scrolling page moves them with the maps.
    OA_CHECK(
        mod_after != nullptr && (page ? mod_after->rect.y < mod_top : mod_after->rect.y == mod_top)
    );
    const kit::Item* bar = nullptr;
    for (const kit::Item& item : packed.items)
        if (item.role == kit::Role::scroll_bar)
            bar = &item;
    OA_CHECK(bar != nullptr);
    if (bar != nullptr) {
        scrolled.maps_scroll = 0;
        packed = laid_out(many, scrolled, regular);
        const kit::Item* rested = nullptr;
        for (const kit::Item& item : packed.items)
            if (item.role == kit::Role::scroll_bar)
                rested = &item;
        OA_CHECK(rested != nullptr);
        if (rested != nullptr) {
            const kit::Point on_bar{
                rested->rect.x + rested->rect.width / 2,
                rested->rect.y + rested->rect.height - 2,
            };
            static_cast<void>(
                lib::library_pointer(many, scrolled, packed, lib::PointerKind::down, 1, on_bar, 0)
            );
            OA_CHECK(scrolled.maps_scroll > 0);
            static_cast<void>(
                lib::library_pointer(many, scrolled, packed, lib::PointerKind::up, 1, on_bar, 0)
            );
            OA_CHECK(scrolled.bar_held == lib::Pane::none);
        }
    }
}

/// An expansion a registry offers draws the download arrow inside its pill.
/// The whole pill is the press.
void expansion_download_arrow_sits_inside_the_pill() {
    const kit::Frame regular = fixture::frames()[1].frame;
    lib::Inputs inputs = fixture::fixture_inputs();
    const std::string units_control = std::string("library.active.expansion.") + developer_units_id;
    lib::DownloadableExpansion units;
    units.id = developer_units_id;
    units.registry = std::string(fixture::core);
    units.name = "Units from the developer";
    units.extends = {"totala"};
    inputs.downloadable_expansions.push_back(std::move(units));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::active);
    lib::ScreenState state;
    const kit::DisplayList list = laid_out(library, state, regular);
    OA_EXPECT_NONE(meeting_controls(list), "expansion arrow");
    OA_EXPECT_NONE(order_problems(list), "expansion arrow");
    OA_EXPECT_NONE(name_problems(list), "expansion arrow");
    OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), "expansion arrow");
    const kit::Control* pill = fixture::named(list, units_control);
    const kit::Control* separate = fixture::named(list, units_control + ".get");
    const kit::Control* add = fixture::named(list, "library.active.expansion.campaign");
    OA_CHECK(pill != nullptr && separate == nullptr && add != nullptr);
    OA_CHECK(pill != nullptr && pill->text.find("Add from") == std::string::npos);
    OA_CHECK(pill != nullptr && pill->enabled && pill->focusable);
    OA_CHECK(add != nullptr && add->text.find("Add from") != std::string::npos);
    const kit::Item* pill_item = nullptr;
    if (pill != nullptr) {
        for (const kit::Item& item : list.items) {
            if (item.control == pill->id && item.role == kit::Role::pill)
                pill_item = &item;
        }
    }
    OA_CHECK(pill_item != nullptr);
    if (pill_item != nullptr && pill != nullptr) {
        const auto* look = std::get_if<kit::PillLook>(&pill_item->look);
        OA_CHECK(look != nullptr && look->icon == kit::StateIcon::download_arrow);
        OA_CHECK(pill_item->rect.x == pill->rect.x && pill_item->rect.width == pill->rect.width);
    }
    const lib::ScreenResult result = click(library, state, list, units_control);
    OA_CHECK(result.action == lib::Action::get);
    OA_CHECK(result.expansion == developer_units_id);
    OA_CHECK(result.registry == fixture::core);
    OA_CHECK(result.entry.key.empty());
    OA_CHECK(library.content.downloads.size() == 1);
    OA_CHECK(!library.content.edited);
}

/// Returns the item that draws a control as a pill.
///
/// @param list the display list
/// @param control the control
/// @return the item; null when none draws it
const kit::Item* pill_item_of(const kit::DisplayList& list, const kit::Control& control) {
    for (const kit::Item& item : list.items)
        if (item.control == control.id && item.role == kit::Role::pill)
            return &item;
    return nullptr;
}

/// Tells whether the kit's locked fade covers a rectangle exactly.
///
/// @param list the display list
/// @param rect the rectangle
/// @return true when a fade covers it
bool faded(const kit::DisplayList& list, const kit::Rect& rect) {
    return std::any_of(list.items.begin(), list.items.end(), [&rect](const kit::Item& item) {
        return item.role == kit::Role::locked_fade && item.rect.x == rect.x &&
               item.rect.y == rect.y && item.rect.width == rect.width &&
               item.rect.height == rect.height;
    });
}

/// Counts the padlocks drawn.
///
/// @param list the display list
/// @return how many
std::size_t padlock_count(const kit::DisplayList& list) {
    return static_cast<std::size_t>(
        std::count_if(list.items.begin(), list.items.end(), [](const kit::Item& item) {
            const auto* look = std::get_if<kit::MarkLook>(&item.look);
            return item.role == kit::Role::mark && look != nullptr &&
                   look->mark == kit::Mark::padlock && look->colour == kit::colour::lock;
        })
    );
}

/// A pill the command line's mod needs is drawn locked at every size: its
/// face kept under the kit's locked fade, out of Tab's order and taking no
/// press, with the padlock and the reason in the lock colour under the
/// pills, which a label reads whole. Pills the player can turn keep their
/// look, and without the command line nothing is locked.
void locked_pill_shows_why() {
    lib::Inputs inputs = fixture::fixture_inputs();
    inputs.content.base_id = "totala";
    inputs.content.copied = {"totala", "campaign", "core-contingency", "music"};
    inputs.content.enabled = {"campaign", "core-contingency"};
    inputs.content.mod_required = {"campaign"};
    inputs.mod_from_command_line = true;
    const std::string reason = "The command line chose this run's mod, which needs Campaign.";

    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::Library library;
        lib::refresh(library, inputs);
        lib::set_tab(library, lib::Tab::active);
        lib::ScreenState state;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const std::string where = named.name + " locked pill";
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), where);
        OA_EXPECT_NONE(meeting_controls(list), where);
        OA_EXPECT_NONE(order_problems(list), where);
        OA_EXPECT_NONE(name_problems(list), where);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), where);

        const kit::Control* campaign = fixture::named(list, "library.active.expansion.campaign");
        const kit::Control* contingency =
            fixture::named(list, "library.active.expansion.core-contingency");
        const kit::Control* music = fixture::named(list, "library.active.expansion.music");
        OA_CHECK(campaign != nullptr && contingency != nullptr && music != nullptr);
        if (campaign == nullptr || contingency == nullptr || music == nullptr)
            continue;
        OA_CHECK(!campaign->enabled && !campaign->focusable);
        OA_CHECK(
            std::find(list.tab_order.begin(), list.tab_order.end(), campaign->id) ==
            list.tab_order.end()
        );
        const kit::Item* locked = pill_item_of(list, *campaign);
        OA_CHECK(locked != nullptr);
        if (locked != nullptr) {
            const auto* look = std::get_if<kit::PillLook>(&locked->look);
            OA_CHECK(look != nullptr && look->state == kit::PillState::active && !look->disabled);
            OA_CHECK(locked->state.locked);
            OA_CHECK(faded(list, locked->rect));
        }
        for (const kit::Control* turns : {contingency, music}) {
            OA_CHECK(turns->enabled && turns->focusable);
            const kit::Item* turning = pill_item_of(list, *turns);
            OA_CHECK(turning != nullptr && !turning->state.locked && !faded(list, turning->rect));
            if (turning != nullptr) {
                const auto* look = std::get_if<kit::PillLook>(&turning->look);
                OA_CHECK(look != nullptr && !look->disabled);
            }
        }

        const kit::Control* lock = fixture::named(list, "library.active.lock");
        OA_CHECK(lock != nullptr);
        if (lock == nullptr)
            continue;
        OA_CHECK(lock->text == reason);
        OA_CHECK(lock->rect.y >= campaign->rect.y + campaign->rect.height);
        OA_CHECK(padlock_count(list) == 1);
        std::string shown;
        for (const kit::Item& item : list.items) {
            // The label ends where the page does; its lines are the whole reason.
            if (item.role != kit::Role::text || item.colour != kit::colour::lock ||
                item.rect.y < lock->rect.y || item.rect.x < lock->rect.x ||
                item.rect.x >= lock->rect.x + lock->rect.width)
                continue;
            if (!shown.empty())
                shown.push_back(' ');
            shown += item.text;
        }
        OA_CHECK(shown == reason);

        const lib::ScreenResult pressed =
            click(library, state, list, "library.active.expansion.campaign");
        OA_CHECK(!pressed.action.has_value() && pressed.expansion.empty());
        OA_CHECK(!library.content.edited && !library.content.asking);
    }

    // Chosen in the game, the same choice asks before Campaign goes off, so
    // no pill is locked and nothing is faded.
    lib::Inputs in_game = inputs;
    in_game.mod_from_command_line = false;
    lib::Library library;
    lib::refresh(library, std::move(in_game));
    lib::set_tab(library, lib::Tab::active);
    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[0].frame);
    OA_CHECK(fixture::named(list, "library.active.lock") == nullptr);
    OA_CHECK(padlock_count(list) == 0);
    OA_CHECK(std::none_of(list.items.begin(), list.items.end(), [](const kit::Item& item) {
        return item.role == kit::Role::locked_fade || item.state.locked;
    }));
    const kit::Control* campaign = fixture::named(list, "library.active.expansion.campaign");
    OA_CHECK(campaign != nullptr && campaign->enabled && campaign->focusable);
}

/// Returns the section list's look, or null when the layout has none.
///
/// @param list the display list
/// @return the look
const kit::NavLook* section_nav(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::nav)
            continue;
        if (const auto* look = std::get_if<kit::NavLook>(&item.look);
            look != nullptr && !look->entries.empty())
            return look;
    }
    return nullptr;
}

/// Tells whether the open tab lies wholly in the section list's view.
///
/// @param list the display list
/// @return true when it does
bool open_tab_is_shown(const kit::DisplayList& list) {
    const kit::Control* open = nullptr;
    for (const kit::Control& control : list.controls)
        if (control.checked && control.name.starts_with("library.tab."))
            open = &control;
    if (open == nullptr || open->clip.width <= 0 || open->clip.height <= 0)
        return false;
    return kit::wholly_in(open->rect, open->clip);
}

/// The tabs keep their full names and their counts. The open tab lies wholly
/// in the section list, and the list has no sideways arrows. A download draws
/// its bar at every size. The next-tab command reaches Registries, and that
/// tab is in view.
void tabs_scroll_and_the_queue_shows_its_bar() {
    const std::vector<fixture::NamedFrame> all = fixture::frames();
    lib::Library library = with_ridge();
    for (const fixture::NamedFrame& named : all) {
        lib::ScreenState state;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Control* languages = fixture::named(list, "library.tab.languages");
        const kit::Control* updates = fixture::named(list, "library.tab.updates");
        const kit::Control* registries = fixture::named(list, "library.tab.registries");
        OA_CHECK(languages != nullptr && languages->text.starts_with("Languages ("));
        OA_CHECK(updates != nullptr && updates->text.starts_with("Updates ("));
        OA_CHECK(registries != nullptr && registries->text.starts_with("Registries ("));
        OA_CHECK(open_tab_is_shown(list));
        OA_CHECK(section_nav(list) != nullptr);
        OA_CHECK(fixture::named(list, "library.tab.scroll-left") == nullptr);
        OA_CHECK(fixture::named(list, "library.tab.scroll-right") == nullptr);
        const kit::Control* queue = fixture::named(list, "library.queue");
        const kit::Item* bar = nullptr;
        for (const kit::Item& item : list.items)
            if (item.role == kit::Role::progress)
                bar = &item;
        const kit::Metrics& metrics = kit::metrics_of(named.frame.size_class);
        OA_CHECK(queue != nullptr && bar != nullptr);
        if (queue != nullptr && bar != nullptr) {
            OA_CHECK(bar->rect.height == metrics.progress_bar_height);
            OA_CHECK(bar->rect.y >= queue->rect.y + queue->rect.height);
            OA_CHECK(bar->rect.x == queue->rect.x);
            OA_CHECK(bar->rect.width == queue->rect.width);
        }
    }

    // Narrower than the fixture's Compact. The section list is still tall
    // enough for every tab, so none of it scrolls sideways.
    kit::Frame narrow;
    narrow.area = {0, 0, 280, 480};
    narrow.size_class = kit::SizeClass::compact;
    narrow.scale_percent = 100;
    lib::set_tab(library, lib::Tab::registries);
    lib::ScreenState at_end;
    const kit::DisplayList end = laid_out(library, at_end, narrow);
    OA_CHECK(open_tab_is_shown(end));
    OA_CHECK(at_end.tab_scroll == 0);
    OA_CHECK(fixture::named(end, "library.tab.scroll-left") == nullptr);
    OA_CHECK(fixture::named(end, "library.tab.scroll-right") == nullptr);

    library = with_ridge();
    lib::ScreenState commands;
    kit::DisplayList shown = laid_out(library, commands, narrow);
    for (int32_t step = 0; library.tab != lib::Tab::registries && step < 10; ++step)
        lib::library_command(library, commands, shown, lib::ScreenCommand::next_tab);
    shown = laid_out(library, commands, narrow);
    OA_CHECK(library.tab == lib::Tab::registries);
    OA_CHECK(open_tab_is_shown(shown));
}

/// Tells whether a tab lies wholly in the section list's view.
///
/// @param list the display list
/// @param name the tab's automation name
/// @return true when it is wholly shown
bool tab_is_shown(const kit::DisplayList& list, std::string_view name) {
    const kit::Control* tab = fixture::named(list, name);
    if (tab == nullptr || tab->clip.width <= 0 || tab->clip.height <= 0)
        return false;
    return kit::wholly_in(tab->rect, tab->clip);
}

/// A press on a tab opens it, and the open tab stays wholly in the section
/// list, including on a window narrower than Compact. There is no sideways
/// strip to drag.
void tabs_scroll_to_either_end_and_drag() {
    kit::Frame narrow;
    narrow.area = {0, 0, 280, 480};
    narrow.size_class = kit::SizeClass::compact;
    narrow.scale_percent = 100;

    lib::Library library = with_ridge();
    lib::set_tab(library, lib::Tab::mods);
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, narrow);
    OA_CHECK(tab_is_shown(list, "library.tab.mods"));
    OA_CHECK(fixture::named(list, "library.tab.scroll-left") == nullptr);
    OA_CHECK(fixture::named(list, "library.tab.scroll-right") == nullptr);
    click(library, state, list, "library.tab.registries");
    OA_CHECK(library.tab == lib::Tab::registries);
    list = laid_out(library, state, narrow);
    OA_CHECK(tab_is_shown(list, "library.tab.registries"));
    click(library, state, list, "library.tab.mods");
    OA_CHECK(library.tab == lib::Tab::mods);
    list = laid_out(library, state, narrow);
    OA_CHECK(tab_is_shown(list, "library.tab.mods"));
}
} // namespace

/// Answers the tabs' names in a wordier language, as Ukrainian's run longer
/// than English's.
///
/// @param english the English text
/// @return the longer words, or the English
std::string_view wordy_tabs(void*, std::string_view english) {
    if (english == lib::words::tab_active)
        return "Aktivnistyyy";
    if (english == lib::words::tab_mods)
        return "Modyfikatsiyi";
    if (english == lib::words::tab_maps)
        return "Mapyyyyyyy";
    if (english == lib::words::tab_mutators)
        return "Mutatoryyyyyy";
    if (english == lib::words::tab_brains)
        return "Mozkyyy";
    if (english == lib::words::tab_languages)
        return "Movyyyyyyyy";
    if (english == lib::words::tab_updates)
        return "Onovlennyayyy";
    if (english == lib::words::tab_registries)
        return "Reyestryyyyy";
    return english;
}

/// Returns a control's rectangle that a press reaches: within its clip.
///
/// @param control the control
/// @return the rectangle; empty when the clip hides it
kit::Rect pressed_area(const kit::Control& control) {
    if (control.clip.width <= 0 || control.clip.height <= 0)
        return control.rect;
    return kit::intersect(control.rect, control.clip);
}

/// Wordy tab names stay in the section list, clear of the search, which
/// keeps the control's height on the heading's row. A press on Registries
/// opens it. Captions that do not fit are cut, so every text still fits.
void wordy_tabs_take_the_row_over_the_search() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        if (named.frame.size_class == kit::SizeClass::compact)
            continue;
        for (const bool wordy : {false, true}) {
            lib::Library library = with_ridge();
            if (wordy)
                library.text.shown = wordy_tabs;
            lib::set_tab(library, lib::Tab::mods);
            lib::ScreenState state;
            const kit::DisplayList list = laid_out(library, state, named.frame);
            const kit::Control* search = fixture::named(list, "library.search");
            const kit::Metrics& metrics = kit::metrics_of(named.frame.size_class);
            OA_CHECK(section_nav(list) != nullptr && search != nullptr);
            OA_CHECK(search != nullptr && search->rect.height == metrics.control_height);
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(list, fonts()),
                named.name + (wordy ? " wordy tabs" : " tabs")
            );
            for (const std::string_view word :
                 {"games",
                  "active",
                  "replays",
                  "mods",
                  "maps",
                  "mutators",
                  "brains",
                  "keys",
                  "languages",
                  "updates",
                  "registries"}) {
                const kit::Control* tab = fixture::named(list, "library.tab." + std::string(word));
                OA_CHECK(tab != nullptr);
                if (tab == nullptr || search == nullptr)
                    continue;
                const kit::Rect area = pressed_area(*tab);
                const kit::Rect shared = kit::intersect(area, search->rect);
                OA_CHECK(shared.width == 0 || shared.height == 0);
                OA_CHECK(tab_is_shown(list, "library.tab." + std::string(word)));
            }
            click(library, state, list, "library.tab.registries");
            OA_CHECK(library.tab == lib::Tab::registries);
        }
    }
}

/// A Library of the five made-up mutators, on the Mutators tab.
///
/// @return the Library
lib::Library mutators_library() {
    lib::Inputs inputs;
    lib::Registry built_in;
    built_in.id = "fixture-core";
    built_in.name = "Fixture Core";
    built_in.built_in = true;
    inputs.registries.push_back(built_in);
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    const auto add = [&](std::string key, std::string name, std::vector<std::string> tags) {
        lib::Listing made;
        made.registry = "fixture-core";
        made.kind = lib::Kind::mutator;
        made.key = std::move(key);
        made.name = std::move(name);
        made.version = "1.0";
        made.author = "Fixture Author";
        made.summary = "A made-up mutator.";
        made.size = 1024;
        lib::MutatorFacts facts;
        facts.tags = std::move(tags);
        facts.works_with.push_back({"*", {}, {}});
        made.mutator = std::move(facts);
        inputs.listings.push_back(std::move(made));
    };
    add("fast-builders", "Fast Builders", {"economy", "statistics"});
    add("gatehouse", "Gatehouse", {"gameplay", "new-units"});
    add("gatehouse-keep", "Gatehouse Keep", {"economy"});
    add("ridge-walls", "Ridge Walls", {"commanders"});
    add("grounded", "Grounded", {"disable", "ai", "maps"});
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mutators);
    return library;
}

/// The search field's placeholder, or empty when the layout has no search.
///
/// @param list the display list
/// @return the placeholder
std::string search_placeholder(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::field)
            continue;
        if (const auto* look = std::get_if<kit::SearchLook>(&item.look))
            return look->placeholder;
    }
    return {};
}

/// The Mutators tab lays out at every frame: its parts stay inside the
/// window, its controls do not meet, Tab's order and the names hold, and
/// every text fits. The open tab stays wholly in view, including on a
/// strip narrower than Compact.
void mutators_tab_holds_its_invariants() {
    const lib::Library library = mutators_library();
    const std::string full(lib::words::search_mutators);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " mutators");
        OA_EXPECT_NONE(meeting_controls(list), named.name + " mutators");
        OA_EXPECT_NONE(order_problems(list), named.name + " mutators");
        OA_EXPECT_NONE(name_problems(list), named.name + " mutators");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " mutators");
        const kit::Control* tab = fixture::named(list, "library.tab.mutators");
        OA_CHECK(tab != nullptr && tab->text.starts_with("Mutators ("));
        OA_CHECK(open_tab_is_shown(list));
        const std::string placeholder = search_placeholder(list);
        const bool whole = placeholder == full;
        const bool cut = placeholder.size() >= 3 && placeholder.ends_with("...") &&
                         full.starts_with(placeholder.substr(0, placeholder.size() - 3));
        OA_CHECK(whole || cut);
        if (named.frame.size_class != kit::SizeClass::compact)
            OA_CHECK(whole);
    }

    kit::Frame narrow;
    narrow.area = {0, 0, 280, 480};
    narrow.size_class = kit::SizeClass::compact;
    narrow.scale_percent = 100;
    const kit::DisplayList narrow_list = laid_out(library, {}, narrow);
    OA_CHECK(open_tab_is_shown(narrow_list));
    OA_EXPECT_NONE(fixture::texts_not_fitting(narrow_list, fonts()), "narrow mutators");
}

/// Where a named mutator row sits in the visible list, or -1.
///
/// @param library the Library
/// @param key the mutator's key
/// @return the place
int32_t mutator_place(const lib::Library& library, std::string_view key) {
    return place_of(library, key);
}

/// Lays the list out with one mutator row at the top, and returns its look.
///
/// @param library the Library
/// @param frame the frame
/// @param key the mutator's key
/// @param[out] list the display list
/// @return the row's look; null when the row is not there
const kit::ListRowLook* reveal_mutator(
    const lib::Library& library,
    const kit::Frame& frame,
    std::string_view key,
    kit::DisplayList& list
) {
    lib::ScreenState state;
    state.reveal_row = mutator_place(library, key);
    list = laid_out(library, state, frame);
    return row_look_named(list, "library.row.fixture-core." + std::string(key));
}

/// The side of a row's badge, as the kit draws it.
///
/// @param row the row
/// @return the side, in points
int32_t shown_badge_side(const kit::Rect& row) {
    const int32_t inset = kit::compact_metrics.list_row_inset;
    return std::max(
        std::min(row.height - 2 * inset, kit::compact_metrics.list_row_badge), int32_t{0}
    );
}

/// The details' tag badge, when the selected mutator shows one.
///
/// @param list the display list
/// @return the badge; null when the details show a picture or letters instead
const kit::BadgeLook* detail_tag_badge(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::package_badge || item.rect.width != 40 ||
            item.rect.height != 40)
            continue;
        return std::get_if<kit::BadgeLook>(&item.look);
    }
    return nullptr;
}

/// Tells whether a fade covers a row.
///
/// @param list the display list
/// @param row the row
/// @return true when a locked fade meets the row
bool row_is_dimmed(const kit::DisplayList& list, const kit::Rect& row) {
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::locked_fade)
            continue;
        const kit::Rect shared = kit::intersect(item.rect, row);
        if (shared.width > 0 && shared.height > 0)
            return true;
    }
    return false;
}

/// A Library of made-up mutators that exercise badges, chips and tag icons.
///
/// Signal is selected. Played with no mod.
///
/// @return the Library
lib::Library badge_library() {
    lib::Inputs inputs;
    lib::Registry built_in;
    built_in.id = "fixture-core";
    built_in.name = "Fixture Core";
    built_in.built_in = true;
    inputs.registries.push_back(built_in);
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    const auto add = [&](std::string key, std::string name, std::vector<std::string> tags) {
        lib::Listing made;
        made.registry = "fixture-core";
        made.kind = lib::Kind::mutator;
        made.key = std::move(key);
        made.name = std::move(name);
        made.version = "1.0";
        made.author = "Fixture Author";
        made.summary = "A made-up mutator.";
        made.size = 1024;
        lib::MutatorFacts facts;
        facts.tags = std::move(tags);
        made.mutator = std::move(facts);
        inputs.listings.push_back(std::move(made));
    };
    add("beacon", "Beacon", {"gameplay"});
    inputs.listings.back().badge = fixture::gradient_badge();
    add("signal", "Signal", {"economy", "statistics"});
    add("plain-mark", "Plain Mark", {});
    add("odd-mark", "Odd Mark", {"custom"});
    add("gatehouse-keep", "Gatehouse Keep", {"economy"});
    inputs.listings.back().mutator->needs.push_back({"gatehouse", {}, "Gatehouse"});
    add("ridge-walls", "Ridge Walls", {"commanders"});
    inputs.listings.back().mutator->works_with.push_back({"ridge", {}, "Ridge"});
    add("both-marks", "Both Marks", {"economy"});
    inputs.listings.back().mutator->needs.push_back({"north-tower", {}, "North Tower"});
    inputs.listings.back().mutator->works_with.push_back({"ridge", {}, "Ridge"});
    add("wide-claim",
        "Wide Claim",
        {"balance", "balance-extra", "balance-further", "balance-again", "balance-more"});
    inputs.listings.back().mutator->needs.push_back({"far-beacon", {}, "Far Beacon"});
    inputs.listings.back().mutator->works_with.push_back({"ridge", {}, "Ridge"});
    add("kept-icon", "Kept Icon", {});
    add("kept-mark", "Kept Mark", {});
    inputs.listings.back().mutator.reset();
    add("listed-first", "Listed First", {"economy"});
    const auto install = [&](std::string_view key, std::vector<std::string> tags, bool picture) {
        const lib::Listing* from = nullptr;
        for (const lib::Listing& listing : inputs.listings)
            if (listing.key == key)
                from = &listing;
        lib::Installed copy = fixture::installed(*from, "1.0", 1);
        if (picture)
            copy.badge = fixture::gradient_badge();
        lib::MutatorFacts facts;
        facts.tags = std::move(tags);
        copy.mutator = std::move(facts);
        inputs.installed.push_back(std::move(copy));
    };
    install("kept-icon", {}, true);
    install("kept-mark", {"commanders"}, false);
    install("listed-first", {"commanders"}, false);
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mutators);
    lib::select(library, {"fixture-core", lib::Kind::mutator, "signal"});
    lib::open_details(library);
    return library;
}

/// Mutator rows show a picture, else the first tag's icon, else letters.
/// Large carries tag chips and the lock-coloured state chips. Compact names
/// a missing mutator or one that does not fit after the title. Tag pills and
/// the section list carry the eight icons. An incompatible row stays bright
/// and its GET stays on.
void mutator_rows_show_badges_chips_and_icons() {
    const lib::Library library = badge_library();
    const lib::Library mods = with_ridge();
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " mutator badges");
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        const bool large = named.frame.size_class == kit::SizeClass::large;
        // The row's badge: as tall as Kit 2's row leaves inside the inset, at most the badge's side.
        const int32_t badge_side = std::min(
            package_row_height(named.frame.size_class) - 2 * kit::compact_metrics.list_row_inset,
            kit::compact_metrics.list_row_badge
        );

        kit::DisplayList shown;
        const kit::ListRowLook* beacon = reveal_mutator(library, named.frame, "beacon", shown);
        const kit::Control* beacon_row = fixture::named(shown, "library.row.fixture-core.beacon");
        OA_CHECK(beacon != nullptr && beacon_row != nullptr);
        if (beacon != nullptr && beacon_row != nullptr) {
            OA_CHECK(renderer::picture_drawable(beacon->badge));
            OA_CHECK(!beacon->badge_tag.has_value());
            OA_CHECK(shown_badge_side(beacon_row->rect) == badge_side);
            OA_CHECK(beacon->badge.width == 16 && beacon->badge.height == 16);
        }

        const kit::ListRowLook* signal = reveal_mutator(library, named.frame, "signal", shown);
        const kit::Control* signal_row = fixture::named(shown, "library.row.fixture-core.signal");
        OA_CHECK(signal != nullptr && signal_row != nullptr);
        if (signal != nullptr && signal_row != nullptr) {
            OA_CHECK(signal->badge_tag == kit::TagIcon::economy);
            OA_CHECK(!renderer::picture_drawable(signal->badge));
            OA_CHECK(shown_badge_side(signal_row->rect) == badge_side);
        }

        const kit::ListRowLook* plain = reveal_mutator(library, named.frame, "plain-mark", shown);
        OA_CHECK(plain != nullptr);
        if (plain != nullptr) {
            OA_CHECK(!plain->badge_tag.has_value());
            OA_CHECK(plain->badge_text == lib::badge_letters("Plain Mark"));
        }
        const kit::ListRowLook* odd = reveal_mutator(library, named.frame, "odd-mark", shown);
        OA_CHECK(odd != nullptr);
        if (odd != nullptr) {
            OA_CHECK(!odd->badge_tag.has_value());
            OA_CHECK(odd->badge_text == lib::badge_letters("Odd Mark"));
        }

        const kit::ListRowLook* kept_icon =
            reveal_mutator(library, named.frame, "kept-icon", shown);
        OA_CHECK(kept_icon != nullptr && renderer::picture_drawable(kept_icon->badge));
        OA_CHECK(kept_icon == nullptr || !kept_icon->badge_tag.has_value());
        const kit::ListRowLook* kept_mark =
            reveal_mutator(library, named.frame, "kept-mark", shown);
        OA_CHECK(kept_mark != nullptr && kept_mark->badge_tag == kit::TagIcon::commanders);
        const kit::ListRowLook* listed =
            reveal_mutator(library, named.frame, "listed-first", shown);
        OA_CHECK(listed != nullptr && listed->badge_tag == kit::TagIcon::economy);

        lib::ScreenState details;
        details.details_page = compact;
        const kit::DisplayList detail_list = laid_out(library, details, named.frame);
        OA_EXPECT_NONE(
            fixture::texts_not_fitting(detail_list, fonts()), named.name + " mutator details"
        );
        // Every size class shows the 40-point tag badge, Compact's details
        // page included, beside the name.
        const kit::BadgeLook* badge = detail_tag_badge(detail_list);
        OA_CHECK(badge != nullptr && badge->tag == kit::TagIcon::economy);
        OA_CHECK(badge == nullptr || badge->face == kit::colour::hint);
        const kit::PillLook* detail_economy = pill_named(detail_list, "library.detail.tag.economy");
        OA_CHECK(detail_economy != nullptr && detail_economy->tag == kit::TagIcon::economy);
        const kit::PillLook* detail_statistics =
            pill_named(detail_list, "library.detail.tag.statistics");
        OA_CHECK(
            detail_statistics != nullptr && detail_statistics->tag == kit::TagIcon::statistics
        );

        if (large) {
            const kit::ListRowLook* keep =
                reveal_mutator(library, named.frame, "gatehouse-keep", shown);
            OA_CHECK(keep != nullptr && keep->tags.size() >= 2);
            if (keep != nullptr && keep->tags.size() >= 2) {
                OA_CHECK(keep->tags[0].text == "Economy");
                OA_CHECK(keep->tags[0].state == kit::ChipState::tag);
                OA_CHECK(keep->tags[1].text == "Needs Gatehouse");
                OA_CHECK(keep->tags[1].state == kit::ChipState::update);
            }
            const kit::ListRowLook* walls =
                reveal_mutator(library, named.frame, "ridge-walls", shown);
            const kit::Control* walls_row =
                fixture::named(shown, "library.row.fixture-core.ridge-walls");
            const kit::Control* walls_get =
                fixture::named(shown, "library.row.fixture-core.ridge-walls.get");
            OA_CHECK(walls != nullptr && walls->tags.size() >= 2);
            if (walls != nullptr && walls->tags.size() >= 2) {
                OA_CHECK(walls->tags[0].text == "Commanders");
                OA_CHECK(walls->tags[1].text == "Not compatible with this mod");
                OA_CHECK(walls->tags[1].state == kit::ChipState::update);
                OA_CHECK(walls->tags[1].state != kit::ChipState::problem);
            }
            OA_CHECK(walls_get != nullptr && walls_get->enabled);
            OA_CHECK(walls != nullptr && walls->chip.has_value() && !walls->chip->disabled);
            OA_CHECK(walls_row != nullptr && !row_is_dimmed(shown, walls_row->rect));
            const kit::ListRowLook* both =
                reveal_mutator(library, named.frame, "both-marks", shown);
            OA_CHECK(both != nullptr && both->tags.size() >= 3);
            if (both != nullptr && both->tags.size() >= 3) {
                OA_CHECK(both->tags[0].text == "Economy");
                OA_CHECK(both->tags[1].text == "Needs North Tower");
                OA_CHECK(both->tags[1].state == kit::ChipState::update);
                OA_CHECK(both->tags[2].text == "Not compatible with this mod");
                OA_CHECK(both->tags[2].state == kit::ChipState::update);
            }
            const kit::ListRowLook* wide =
                reveal_mutator(library, named.frame, "wide-claim", shown);
            OA_CHECK(wide != nullptr && wide->tags.size() >= 2);
            if (wide != nullptr && wide->tags.size() >= 2) {
                OA_CHECK(wide->tags[0].text == "Needs Far Beacon");
                OA_CHECK(wide->tags[0].state == kit::ChipState::update);
                OA_CHECK(wide->tags[1].text == "Not compatible with this mod");
                OA_CHECK(wide->tags[1].state == kit::ChipState::update);
                for (const kit::ChipLook& chip : wide->tags) {
                    if (chip.state == kit::ChipState::tag)
                        OA_CHECK(chip.text != wide->tags[0].text);
                }
            }
            OA_CHECK(fixture::named(list, "library.tags") != nullptr);
        }
        if (compact) {
            const kit::ListRowLook* keep =
                reveal_mutator(library, named.frame, "gatehouse-keep", shown);
            OA_CHECK(keep != nullptr);
            if (keep != nullptr) {
                OA_CHECK(keep->by == "· needs Gatehouse");
                OA_CHECK(keep->by_colour == kit::colour::lock);
                OA_CHECK(!keep->lines.empty());
            }
            const kit::ListRowLook* walls =
                reveal_mutator(library, named.frame, "ridge-walls", shown);
            const kit::Control* walls_row =
                fixture::named(shown, "library.row.fixture-core.ridge-walls");
            const kit::Control* walls_get =
                fixture::named(shown, "library.row.fixture-core.ridge-walls.get");
            OA_CHECK(walls != nullptr);
            if (walls != nullptr) {
                OA_CHECK(walls->by == "· not compatible with this mod");
                OA_CHECK(walls->by_colour == kit::colour::lock);
                OA_CHECK(!walls->lines.empty());
                OA_CHECK(walls->chip.has_value() && !walls->chip->disabled);
            }
            OA_CHECK(walls_get != nullptr && walls_get->enabled);
            OA_CHECK(walls_row != nullptr && !row_is_dimmed(shown, walls_row->rect));
            const kit::ListRowLook* both =
                reveal_mutator(library, named.frame, "both-marks", shown);
            OA_CHECK(both != nullptr && both->by == "· needs North Tower");
            OA_CHECK(both == nullptr || both->by_colour == kit::colour::lock);
        }
    }

    lib::Library odd = library;
    lib::select(odd, {"fixture-core", lib::Kind::mutator, "odd-mark"});
    const kit::DisplayList odd_list = laid_out(odd, {}, fixture::frames()[1].frame);
    const kit::PillLook* custom = pill_named(odd_list, "library.detail.tag.custom");
    OA_CHECK(custom != nullptr && !custom->tag.has_value());

    const kit::Frame regular = fixture::frames()[1].frame;
    lib::ScreenState mods_state;
    mods_state.reveal_row = mutator_place(mods, "quarry");
    const kit::DisplayList mods_list = laid_out(mods, mods_state, regular);
    const kit::ListRowLook* quarry = row_look_named(mods_list, "library.row.fixture-core.quarry");
    OA_CHECK(quarry != nullptr && !quarry->badge_tag.has_value());
}

/// An installed, updatable mutator whose check came back incompatible.
///
/// @return the Library, on Mutators, with Fast Builders selected
lib::Library fast_builders_library() {
    lib::Inputs inputs;
    lib::Registry registry;
    registry.id = std::string(fixture::core);
    registry.name = "Fixture Core";
    registry.built_in = true;
    inputs.registries.push_back(std::move(registry));
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    lib::Listing made = fixture::listing(
        fixture::core,
        lib::Kind::mutator,
        "fast-builders",
        "Fast Builders",
        "2.0",
        1024,
        "Builds faster.",
        {"economy"}
    );
    made.homepage = "https://example.test/fast";
    lib::MutatorFacts facts;
    facts.works_with.push_back({"*", {}, {}});
    facts.layers = {"units"};
    made.mutator = facts;
    lib::Installed copy = fixture::installed(made, "1.0", 1);
    copy.mutator = facts;
    lib::Verdict verdict;
    verdict.state = lib::Verdict::State::incompatible;
    verdict.reason = "clashes";
    copy.mutator->verdict = std::move(verdict);
    inputs.listings.push_back(std::move(made));
    inputs.installed.push_back(std::move(copy));
    lib::UpdateNote note;
    note.registry = std::string(fixture::core);
    note.kind = lib::Kind::mutator;
    note.key = "fast-builders";
    note.to_release = 2;
    note.to_version = "2.0";
    note.to_revision = 1;
    note.size = 1024;
    inputs.updates.push_back(std::move(note));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mutators);
    lib::select(library, {std::string(fixture::core), lib::Kind::mutator, "fast-builders"});
    lib::open_details(library);
    return library;
}

/// Tells whether a layout draws the incompatible reason in the danger colour.
///
/// @param list the display list
/// @param reason the verdict's reason
/// @return true when a text in the danger colour contains it
bool shows_danger(const kit::DisplayList& list, std::string_view reason) {
    for (const kit::Item& item : list.items)
        if (item.colour == kit::colour::danger && item.text.find(reason) != std::string::npos)
            return true;
    return false;
}

/// Tells whether a layout draws these words in the lock colour.
///
/// @param list the display list
/// @param piece the words
/// @return true when a text in the lock colour contains them
bool shows_lock(const kit::DisplayList& list, std::string_view piece) {
    for (const kit::Item& item : list.items)
        if (item.colour == kit::colour::lock && item.text.find(piece) != std::string::npos)
            return true;
    return false;
}

/// Every action of an updatable mutator is a control at each class. Compact
/// shows them on the details page, the rest inside MORE ▾. The Rules fact is
/// whole, and the incompatible verdict is drawn in the danger colour.
void mutator_actions_rules_and_danger() {
    const lib::Library library = fast_builders_library();
    const lib::Entry* fast = lib::selected_entry(library);
    OA_CHECK(fast != nullptr);
    if (fast == nullptr)
        return;
    const std::vector<lib::ActionButton> actions = lib::entry_actions(library, *fast);
    OA_CHECK(actions.size() == 5);
    if (actions.size() != 5)
        return;
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Frame& frame = named.frame;
        const bool compact = frame.size_class == kit::SizeClass::compact;
        const kit::Point window = lib::window_size(frame);
        if (!compact) {
            lib::ScreenState state;
            const kit::DisplayList list = laid_out(library, state, frame);
            OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " mutator actions");
            OA_EXPECT_NONE(meeting_controls(list), named.name + " mutator actions");
            OA_EXPECT_NONE(name_problems(list), named.name + " mutator actions");
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(list, fonts()), named.name + " mutator actions"
            );
            OA_EXPECT_NONE(
                whole_fact_problems(library, list, true), named.name + " mutator actions"
            );
            for (const lib::ActionButton& action : actions)
                OA_CHECK(
                    fixture::named(list, "library.action." + std::string(word_of(action.action))) !=
                    nullptr
                );
            OA_CHECK(shows_danger(list, "clashes"));
        } else {
            lib::ScreenState page_state;
            page_state.details_page = true;
            const kit::DisplayList page = laid_out(library, page_state, frame);
            OA_EXPECT_NONE(
                fixture::outside_window(page, window), named.name + " mutator details page"
            );
            OA_EXPECT_NONE(meeting_controls(page), named.name + " mutator details page");
            OA_EXPECT_NONE(name_problems(page), named.name + " mutator details page");
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(page, fonts()), named.name + " mutator details page"
            );
            OA_EXPECT_NONE(
                whole_fact_problems(library, page, false), named.name + " mutator details page"
            );
            OA_CHECK(shows_danger(page, "clashes"));
            for (std::size_t index = 0; index < 3; ++index)
                OA_CHECK(
                    fixture::named(
                        page, "library.action." + std::string(word_of(actions[index].action))
                    ) != nullptr
                );
            OA_CHECK(fixture::named(page, "library.action") != nullptr);
            page_state.menu = lib::MenuKind::more;
            const kit::DisplayList more = laid_out(library, page_state, frame);
            for (const lib::ActionButton& action : actions)
                OA_CHECK(
                    fixture::named(more, "library.action." + std::string(word_of(action.action))) !=
                    nullptr
                );
            OA_EXPECT_NONE(
                fixture::outside_window(more, window), named.name + " mutator details, MORE open"
            );
            OA_EXPECT_NONE(name_problems(more), named.name + " mutator details, MORE open");
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(more, fonts()),
                named.name + " mutator details, MORE open"
            );
        }
    }
}

/// GET WITH is a control at every class, and the first action at Compact.
void get_with_is_a_control() {
    lib::Inputs inputs;
    lib::Registry registry;
    registry.id = std::string(fixture::core);
    registry.name = "Fixture Core";
    registry.built_in = true;
    inputs.registries.push_back(std::move(registry));
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    lib::Listing gate = fixture::listing(
        fixture::core,
        lib::Kind::mutator,
        "gatehouse",
        "Gatehouse",
        "4.1",
        1024,
        "A gate.",
        {"gameplay"}
    );
    lib::MutatorFacts gate_facts;
    gate_facts.tags = {"gameplay"};
    gate.mutator = gate_facts;
    lib::Listing keep = fixture::listing(
        fixture::core,
        lib::Kind::mutator,
        "gatehouse-keep",
        "Gatehouse Keep",
        "2.0",
        1024,
        "Above the gate.",
        {"gameplay"}
    );
    lib::MutatorFacts keep_facts;
    keep_facts.tags = {"gameplay"};
    keep_facts.needs.push_back({"gatehouse", ">= 4.0", "Gatehouse"});
    keep.mutator = std::move(keep_facts);
    keep.homepage = "https://example.test/keep";
    inputs.listings.push_back(std::move(gate));
    inputs.listings.push_back(std::move(keep));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::mutators);
    lib::select(library, {std::string(fixture::core), lib::Kind::mutator, "gatehouse-keep"});
    lib::open_details(library);
    const lib::Entry* selected = lib::selected_entry(library);
    OA_CHECK(selected != nullptr);
    if (selected == nullptr)
        return;
    const std::vector<lib::ActionButton> actions = lib::entry_actions(library, *selected);
    OA_CHECK(
        !actions.empty() && actions.front().action == lib::Action::get_with &&
        actions.front().enabled
    );
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        lib::ScreenState state;
        if (compact)
            state.details_page = true;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        OA_CHECK(fixture::named(list, "library.action.get-with") != nullptr);
        const kit::Control* first_action = nullptr;
        for (const kit::Control& control : list.controls) {
            if (control.name.starts_with("library.action.")) {
                first_action = &control;
                break;
            }
        }
        if (compact)
            OA_CHECK(first_action != nullptr && first_action->name == "library.action.get-with");
    }
}

/// An installed, updatable brain that is not the default, sees every unit,
/// and has a verdict and a homepage.
///
/// @return the Library, on Brains, with Steady Commander selected
lib::Library steady_commander_library() {
    lib::Inputs inputs;
    lib::Registry registry;
    registry.id = std::string(fixture::core);
    registry.name = "Fixture Core";
    registry.built_in = true;
    inputs.registries.push_back(std::move(registry));
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    lib::Listing made = fixture::listing(
        fixture::core,
        lib::Kind::brain,
        "steady-commander",
        "Steady Commander",
        "2.0",
        1024,
        "Holds the line.",
        {"classic"}
    );
    made.homepage = "https://example.test/steady-commander";
    lib::BrainFacts facts;
    facts.tags = {"classic"};
    facts.full_awareness = true;
    facts.works_with.push_back({"*", {}, {}});
    facts.levels.push_back({"steady", "Steady", lib::BrainDifficulty::easy});
    made.brain = facts;
    lib::Installed copy = fixture::installed(made, "1.0", 1);
    lib::Verdict verdict;
    verdict.state = lib::Verdict::State::compatible;
    verdict.summary = "it fits this game";
    facts.verdict = std::move(verdict);
    copy.brain = std::move(facts);
    inputs.listings.push_back(std::move(made));
    inputs.installed.push_back(std::move(copy));
    lib::UpdateNote note;
    note.registry = std::string(fixture::core);
    note.kind = lib::Kind::brain;
    note.key = "steady-commander";
    note.to_release = 2;
    note.to_version = "2.0";
    note.to_revision = 1;
    note.size = 1024;
    inputs.updates.push_back(std::move(note));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::brains);
    lib::select(library, {std::string(fixture::core), lib::Kind::brain, "steady-commander"});
    lib::open_details(library);
    return library;
}

/// Every action of an updatable brain is a control at each class. Compact
/// shows them on the details page, the rest inside MORE ▾. Full awareness
/// is drawn in the lock colour.
void brain_actions_and_full_awareness() {
    const lib::Library library = steady_commander_library();
    const lib::Entry* steady = lib::selected_entry(library);
    OA_CHECK(steady != nullptr);
    if (steady == nullptr)
        return;
    const std::vector<lib::ActionButton> actions = lib::entry_actions(library, *steady);
    OA_CHECK(actions.size() == 7);
    if (actions.size() != 7)
        return;
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Frame& frame = named.frame;
        const bool compact = frame.size_class == kit::SizeClass::compact;
        const kit::Point window = lib::window_size(frame);
        if (!compact) {
            lib::ScreenState state;
            const kit::DisplayList list = laid_out(library, state, frame);
            OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " brain actions");
            OA_EXPECT_NONE(meeting_controls(list), named.name + " brain actions");
            OA_EXPECT_NONE(name_problems(list), named.name + " brain actions");
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(list, fonts()), named.name + " brain actions"
            );
            OA_EXPECT_NONE(whole_fact_problems(library, list, true), named.name + " brain actions");
            for (const lib::ActionButton& action : actions)
                OA_CHECK(
                    fixture::named(list, "library.action." + std::string(word_of(action.action))) !=
                    nullptr
                );
            OA_CHECK(shows_lock(list, "unit on the map"));
        } else {
            lib::ScreenState page_state;
            page_state.details_page = true;
            const kit::DisplayList page = laid_out(library, page_state, frame);
            OA_EXPECT_NONE(
                fixture::outside_window(page, window), named.name + " brain details page"
            );
            OA_EXPECT_NONE(meeting_controls(page), named.name + " brain details page");
            OA_EXPECT_NONE(name_problems(page), named.name + " brain details page");
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(page, fonts()), named.name + " brain details page"
            );
            OA_EXPECT_NONE(
                whole_fact_problems(library, page, false), named.name + " brain details page"
            );
            OA_CHECK(shows_lock(page, "unit on the map"));
            for (std::size_t index = 0; index < 3; ++index)
                OA_CHECK(
                    fixture::named(
                        page, "library.action." + std::string(word_of(actions[index].action))
                    ) != nullptr
                );
            OA_CHECK(fixture::named(page, "library.action") != nullptr);
            page_state.menu = lib::MenuKind::more;
            const kit::DisplayList more = laid_out(library, page_state, frame);
            for (const lib::ActionButton& action : actions)
                OA_CHECK(
                    fixture::named(more, "library.action." + std::string(word_of(action.action))) !=
                    nullptr
                );
            OA_EXPECT_NONE(
                fixture::outside_window(more, window), named.name + " brain details, MORE open"
            );
            OA_EXPECT_NONE(name_problems(more), named.name + " brain details, MORE open");
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(more, fonts()), named.name + " brain details, MORE open"
            );
        }
    }
}

/// A Library of made-up brains, on the Brains tab. The built-in player is
/// the default. Wide Watch sees everything. Ridge Raider is made for Ridge.
///
/// @return the Library
lib::Library brains_library() {
    lib::Inputs inputs;
    lib::Registry built_in;
    built_in.id = "fixture-core";
    built_in.name = "Fixture Core";
    built_in.built_in = true;
    inputs.registries.push_back(built_in);
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    const auto add = [&](std::string key, std::string name, lib::BrainFacts facts) {
        lib::Listing made;
        made.registry = "fixture-core";
        made.kind = lib::Kind::brain;
        made.key = std::move(key);
        made.name = std::move(name);
        made.version = "1.0";
        made.author = "Fixture Author";
        made.summary = "A made-up brain.";
        made.size = 1024;
        made.brain = facts;
        inputs.listings.push_back(std::move(made));
    };
    lib::BrainFacts wide_facts;
    wide_facts.tags = {"economy"};
    wide_facts.full_awareness = true;
    wide_facts.works_with.push_back({"*", {}, {}});
    add("wide-watch", "Wide Watch", wide_facts);
    lib::Installed wide = fixture::installed(inputs.listings.back(), "1.0", 1);
    wide.brain = wide_facts;
    inputs.installed.push_back(std::move(wide));
    lib::BrainFacts ridge_facts;
    ridge_facts.tags = {"rush"};
    ridge_facts.works_with.push_back({"ridge", {}, "Ridge"});
    add("ridge-raider", "Ridge Raider", ridge_facts);
    lib::BrainFacts steady_facts;
    steady_facts.tags = {"classic"};
    steady_facts.works_with.push_back({"*", {}, {}});
    add("steady-commander", "Steady Commander", steady_facts);
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::brains);
    return library;
}

/// Where a named brain row sits in the visible list, or -1.
///
/// @param library the Library
/// @param key the brain's key
/// @return the place
int32_t brain_place(const lib::Library& library, std::string_view key) {
    for (int32_t place = 0; place < static_cast<int32_t>(library.visible.size()); ++place) {
        const lib::Entry& entry = library.entries[library.visible[static_cast<std::size_t>(place)]];
        if (entry.id.key == key)
            return place;
    }
    return -1;
}

/// Lays the list out with one brain row at the top, and returns its look.
///
/// @param library the Library
/// @param frame the frame
/// @param key the brain's key
/// @param[out] list the display list
/// @return the row's look; null when the row is not there
const kit::ListRowLook* reveal_brain(
    const lib::Library& library,
    const kit::Frame& frame,
    std::string_view key,
    kit::DisplayList& list
) {
    lib::ScreenState state;
    state.reveal_row = brain_place(library, key);
    list = laid_out(library, state, frame);
    std::string name = "library.row.";
    if (key != lib::built_in_brain_key)
        name += "fixture-core.";
    name += std::string(key == lib::built_in_brain_key ? "built-in" : key);
    return row_look_named(list, name);
}

/// Tells whether a row's chips include a text.
///
/// @param row the row
/// @param text the chip's words
/// @return the chip; null when the row has none
const kit::ChipLook* chip_named(const kit::ListRowLook& row, std::string_view text) {
    for (const kit::ChipLook& chip : row.tags)
        if (chip.text == text)
            return &chip;
    return nullptr;
}

/// The Brains tab lays out at every frame. Its rows carry Default, Full
/// awareness and the tags at Regular and Large, and the unfit words in the
/// lock colour. Compact writes those words after the title. The section list
/// labels the tags and draws no mutator icon. An unfit row
/// stays bright and its GET stays on.
void brains_tab_holds_its_invariants() {
    const lib::Library library = brains_library();
    const std::string full(lib::words::search_brains);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " brains");
        OA_EXPECT_NONE(meeting_controls(list), named.name + " brains");
        OA_EXPECT_NONE(order_problems(list), named.name + " brains");
        OA_EXPECT_NONE(name_problems(list), named.name + " brains");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " brains");
        const kit::Control* tab = fixture::named(list, "library.tab.brains");
        OA_CHECK(tab != nullptr && tab->text.starts_with("Brains ("));
        OA_CHECK(open_tab_is_shown(list));
        const std::string placeholder = search_placeholder(list);
        const bool whole = placeholder == full;
        const bool cut = placeholder.size() >= 3 && placeholder.ends_with("...") &&
                         full.starts_with(placeholder.substr(0, placeholder.size() - 3));
        OA_CHECK(whole || cut);
        if (named.frame.size_class != kit::SizeClass::compact)
            OA_CHECK(whole);

        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        kit::DisplayList shown;
        const kit::ListRowLook* built_in =
            reveal_brain(library, named.frame, lib::built_in_brain_key, shown);
        OA_CHECK(built_in != nullptr && built_in->title == "Built-in computer player");
        if (built_in != nullptr) {
            if (compact) {
                OA_CHECK(!built_in->lines.empty() && built_in->lines.front() == "Built in");
            } else {
                OA_CHECK(
                    std::find(built_in->aside.begin(), built_in->aside.end(), "Built in") !=
                    built_in->aside.end()
                );
                const kit::ChipLook* chip = chip_named(*built_in, "Default");
                OA_CHECK(chip != nullptr && chip->state == kit::ChipState::installed);
            }
        }

        const kit::ListRowLook* wide = reveal_brain(library, named.frame, "wide-watch", shown);
        OA_CHECK(wide != nullptr);
        if (wide != nullptr && !compact) {
            const kit::ChipLook* awareness = chip_named(*wide, "Full awareness");
            const kit::ChipLook* economy = chip_named(*wide, "Economy");
            OA_CHECK(awareness != nullptr && awareness->state == kit::ChipState::update);
            OA_CHECK(economy != nullptr && economy->state == kit::ChipState::tag);
            OA_CHECK(chip_named(*wide, "Default") == nullptr);
        }

        const kit::ListRowLook* raider = reveal_brain(library, named.frame, "ridge-raider", shown);
        const kit::Control* raider_row =
            fixture::named(shown, "library.row.fixture-core.ridge-raider");
        const kit::Control* raider_get =
            fixture::named(shown, "library.row.fixture-core.ridge-raider.get");
        OA_CHECK(raider != nullptr && raider_get != nullptr && raider_get->enabled);
        OA_CHECK(raider != nullptr && raider->chip.has_value() && !raider->chip->disabled);
        OA_CHECK(raider_row != nullptr && !row_is_dimmed(shown, raider_row->rect));
        if (raider != nullptr && compact) {
            OA_CHECK(raider->by == "· Made for Ridge");
            OA_CHECK(raider->by_colour == kit::colour::lock);
        }
        if (raider != nullptr && !compact) {
            const kit::ChipLook* unfit = chip_named(*raider, "Made for Ridge");
            const kit::ChipLook* rush = chip_named(*raider, "Rush");
            OA_CHECK(unfit != nullptr && unfit->state == kit::ChipState::update);
            OA_CHECK(rush != nullptr && rush->state == kit::ChipState::tag);
        }

        lib::Library tagged = library;
        lib::ScreenState tagged_state;
        OA_CHECK(choose(tagged, tagged_state, named.frame, "library.tags", "economy"));
        OA_CHECK(tagged.tag == "economy");
    }

    kit::Frame narrow;
    narrow.area = {0, 0, 280, 480};
    narrow.size_class = kit::SizeClass::compact;
    narrow.scale_percent = 100;
    const kit::DisplayList narrow_list = laid_out(library, {}, narrow);
    OA_CHECK(open_tab_is_shown(narrow_list));
    OA_EXPECT_NONE(fixture::texts_not_fitting(narrow_list, fonts()), "narrow brains");
}

/// A Library of two made-up layouts. Grid is in use and changes Q and W.
/// Lefty is installed and asks for sticky modifiers. Ridge is being played.
///
/// @return the Library, on Keys, with Grid selected and its details open
lib::Library keys_library() {
    lib::Inputs inputs;
    lib::Registry registry;
    registry.id = std::string(fixture::core);
    registry.name = "Fixture Core";
    registry.built_in = true;
    inputs.registries.push_back(std::move(registry));
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    inputs.played = {"ridge", "28", "Ridge"};
    inputs.keys_layout = "grid";

    lib::KeyLayoutFacts grid_facts;
    grid_facts.tags = {"grid"};
    grid_facts.keyboard = "ansi";
    grid_facts.pointer = "right-click";
    grid_facts.changes = 2;
    grid_facts.own_changes = 2;
    grid_facts.triggers = {"Q", "@KeyW", "MouseLeft", "Nope", "Ctrl"};
    grid_facts.works_with.push_back({"ridge", {}, "Ridge"});
    lib::Listing grid = fixture::listing(
        fixture::core, lib::Kind::key_layout, "grid", "Grid", "1.0", 1024, "A grid.", {"grid"}
    );
    grid.keys = grid_facts;
    lib::Installed grid_held = fixture::installed(grid, "1.0", 1);
    grid_held.keys = grid_facts;
    inputs.listings.push_back(std::move(grid));
    inputs.installed.push_back(std::move(grid_held));

    lib::KeyLayoutFacts lefty_facts;
    lefty_facts.tags = {"left-hand"};
    lefty_facts.helpers = {"sticky-modifiers"};
    lib::Listing lefty = fixture::listing(
        fixture::core,
        lib::Kind::key_layout,
        "lefty",
        "Lefty",
        "1.0",
        1024,
        "A left hand.",
        {"left-hand"}
    );
    lefty.keys = lefty_facts;
    lib::Installed lefty_held = fixture::installed(lefty, "1.0", 1);
    lefty_held.keys = lefty_facts;
    inputs.listings.push_back(std::move(lefty));
    inputs.installed.push_back(std::move(lefty_held));

    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::keys);
    lib::select(library, {std::string(fixture::core), lib::Kind::key_layout, "grid"});
    lib::open_details(library);
    return library;
}

/// Returns words for a layout in use as wide as a row of the list.
///
/// @param english the English text
/// @return the longer words, or the English
std::string_view row_wide_in_use(void*, std::string_view english) {
    return english == lib::words::chip_in_use ? "Used for every order given in every game this "
                                                "computer plays, by whoever plays it "
                                                "here, until another one is chosen"
                                              : english;
}

/// Words for a layout in use that leave its name no room go under it, in its
/// row and in its details, so a long translation cuts neither.
void a_long_state_leaves_the_name_whole() {
    lib::Inputs inputs;
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    lib::Library library;
    library.text.shown = row_wide_in_use;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::keys);
    lib::select(library, lib::built_in_layout_id());
    lib::open_details(library);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        if (named.frame.size_class == kit::SizeClass::compact)
            continue;
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::ListRowLook* row = row_look_named(list, "library.row.oa-default");
        OA_CHECK(row != nullptr && !row->chip && !row->tags.empty());
        if (row != nullptr && !row->tags.empty())
            OA_CHECK(row->tags.front().text == row_wide_in_use(nullptr, lib::words::chip_in_use));
        OA_EXPECT_NONE(
            fixture::outside_window(list, lib::window_size(named.frame)), named.name + " in use"
        );
        const kit::Item* name = text_item(list, "OA default");
        const kit::Item* state = nullptr;
        for (const kit::Item& item : list.items)
            if (const auto* chip = std::get_if<kit::ChipLook>(&item.look);
                chip != nullptr && chip->text == row_wide_in_use(nullptr, lib::words::chip_in_use))
                state = &item;
        OA_CHECK(name != nullptr && state != nullptr);
        if (name != nullptr && state != nullptr)
            OA_CHECK(state->rect.y >= name->rect.y + name->rect.height);
    }
}

/// The Keys tab names its rows, its actions, the keyboard picture and the
/// use question. Compact shows the rows and the tab on the list page, and
/// the picture on the details page. Regular and Large show the picture in
/// the details beside the list. The Active tile names the layout in use.
void keys_tab_names_its_controls() {
    lib::Library library = keys_library();
    const lib::Entry* grid = lib::selected_entry(library);
    OA_CHECK(grid != nullptr);
    if (grid == nullptr)
        return;
    const std::vector<lib::ActionButton> actions = lib::entry_actions(library, *grid);
    OA_CHECK(!actions.empty() && actions.front().action == lib::Action::edit_keys);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        lib::ScreenState state;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " keys");
        OA_EXPECT_NONE(meeting_controls(list), named.name + " keys");
        OA_EXPECT_NONE(name_problems(list), named.name + " keys");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " keys");
        OA_CHECK(fixture::named(list, "library.row.oa-default") != nullptr);
        OA_CHECK(fixture::named(list, "library.row.fixture-core.grid") != nullptr);
        const kit::Control* tab = fixture::named(list, "library.tab.keys");
        OA_CHECK(tab != nullptr && tab->text.starts_with("Keys ("));
        if (compact) {
            state.details_page = true;
            const kit::DisplayList page = laid_out(library, state, named.frame);
            OA_EXPECT_NONE(fixture::outside_window(page, window), named.name + " keys details");
            OA_EXPECT_NONE(meeting_controls(page), named.name + " keys details");
            OA_EXPECT_NONE(name_problems(page), named.name + " keys details");
            OA_EXPECT_NONE(fixture::texts_not_fitting(page, fonts()), named.name + " keys details");
            OA_CHECK(fixture::named(page, "library.action.edit-keys") != nullptr);
            const kit::Control* picture = fixture::named(page, "library.keys.picture");
            OA_CHECK(picture != nullptr && picture->text == "KeyQ KeyW");
        } else {
            OA_CHECK(fixture::named(list, "library.action.edit-keys") != nullptr);
            const kit::Control* picture = fixture::named(list, "library.keys.picture");
            OA_CHECK(picture != nullptr && picture->text == "KeyQ KeyW");
        }
    }

    const lib::Entry* lefty = nullptr;
    for (const lib::Entry& entry : library.entries) {
        if (entry.id.key == "lefty")
            lefty = &entry;
    }
    OA_CHECK(lefty != nullptr);
    // What moves: twelve commands, the last of them one of the player's own.
    library.key_hooks.moves = [](std::string_view, std::string_view) {
        lib::KeyMoves moves;
        moves.known = true;
        for (int index = 0; index < 12; ++index) {
            lib::KeyMove move;
            move.command = "Command " + std::to_string(index + 1);
            move.before.keys = {"Ctrl", std::string(1, static_cast<char>('A' + index))};
            move.after.keys = {std::string(1, static_cast<char>('Q' - index))};
            move.own = index == 11;
            moves.kept.push_back(move);
        }
        moves.kept_total = 12;
        moves.clean = moves.kept;
        moves.clean.pop_back();
        moves.clean_total = 11;
        return moves;
    };
    if (lefty != nullptr)
        lib::open_key_use(library, *lefty);
    OA_CHECK(library.key_use.show_own && library.key_use.show_scope);
    OA_CHECK(!library.key_use.helpers.empty());
    // The question asks Where first, then about the own changes, then lists
    // what moves, then the helpers, and the button names the answer.
    const auto check_question = [&](const kit::DisplayList& list, kit::SizeClass size_class) {
        std::vector<std::string> problems;
        const kit::Control* game = fixture::named(list, "library.use.for.game");
        const kit::Control* mod = fixture::named(list, "library.use.for.mod");
        const kit::Control* keep = fixture::named(list, "library.use.keep");
        const kit::Control* aside = fixture::named(list, "library.use.aside");
        const kit::Control* moves = fixture::named(list, "library.use.moves");
        const kit::Control* helper = fixture::named(list, "library.use.helper.sticky-modifiers");
        const kit::Control* use = fixture::named(list, "prompt.use");
        const kit::Control* cancel = fixture::named(list, "prompt.cancel");
        if (game == nullptr || mod == nullptr || keep == nullptr || aside == nullptr ||
            moves == nullptr || helper == nullptr || use == nullptr || cancel == nullptr) {
            problems.push_back("a part of the question is not named");
            return problems;
        }
        if (game->rect.y >= keep->rect.y || keep->rect.y >= moves->rect.y ||
            moves->rect.y >= helper->rect.y || helper->rect.y >= use->rect.y)
            problems.push_back("the question's parts are not in their order");
        if (moves->rect.y + moves->rect.height > use->rect.y)
            problems.push_back("What moves meets the buttons");
        if (helper->rect.y + helper->rect.height > use->rect.y)
            problems.push_back("a helper meets the buttons");
        if (!game->checked || mod->checked || !keep->checked || aside->checked)
            problems.push_back("the marked choices are not Every game and Keep");
        // Each choice is a radio row: its caption, and its dot on the marked one.
        for (const kit::Control* choice : {game, mod, keep, aside}) {
            bool radio_row = false;
            for (const kit::Item& item : list.items) {
                const auto* radio = std::get_if<kit::RadioLook>(&item.look);
                if (item.role == kit::Role::radio && item.control == choice->id && radio != nullptr)
                    radio_row = radio->on == choice->checked && !radio->caption.empty();
            }
            if (!radio_row)
                problems.push_back(choice->name + " is not a radio row");
        }
        const int32_t control = kit::metrics_of(size_class).control_height;
        if (game->rect.height != control || use->rect.height != control)
            problems.push_back("a choice or a button is not Kit 2's control height");
        if (use->text != "Use for every game" || cancel->text != "Cancel")
            problems.push_back("USE or Cancel reads " + use->text + " / " + cancel->text);
        if (!moves->text.starts_with("Command 1: Ctrl+A \u2192 Q"))
            problems.push_back("What moves reads " + moves->text);
        if (moves->text.find("Command 12 (yours): Ctrl+L \u2192 F") == std::string::npos &&
            moves->text.find("more") == std::string::npos)
            problems.push_back("What moves neither names the own change nor counts the rest");
        return problems;
    };
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::ScreenState state;
        state.details_page = named.frame.size_class == kit::SizeClass::compact;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " keys use");
        OA_EXPECT_NONE(name_problems(list), named.name + " keys use");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " keys use");
        OA_EXPECT_NONE(check_question(list, named.frame.size_class), named.name + " keys use");
    }
    // A press on a helper's knob flips its switch, each way: at the track's
    // right while it is On and its left while it is Off.
    {
        lib::ScreenState state;
        const kit::Frame regular = fixture::frames()[1].frame;
        const bool before = library.key_use.helpers.front().on;
        for (const bool after : {!before, before}) {
            const kit::DisplayList list = laid_out(library, state, regular);
            const kit::Control* helper =
                fixture::named(list, "library.use.helper.sticky-modifiers");
            OA_CHECK(helper != nullptr);
            if (helper == nullptr)
                break;
            const kit::Rect track = kit::switch_track(helper->rect);
            const int32_t radius = track.height / 2;
            const kit::Point knob{
                library.key_use.helpers.front().on ? track.x + track.width - radius
                                                   : track.x + radius,
                track.y + radius
            };
            static_cast<void>(
                lib::library_pointer(library, state, list, lib::PointerKind::down, 1, knob, 0)
            );
            static_cast<void>(
                lib::library_pointer(library, state, list, lib::PointerKind::up, 1, knob, 0)
            );
            OA_CHECK(library.key_use.helpers.front().on == after);
        }
    }
    // Only with Ridge renames USE's button.
    lib::set_key_use_scope(library, true);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Control* use = fixture::named(list, "prompt.use");
        OA_CHECK(use != nullptr && use->text == "Use for Ridge");
    }
    // A layout asking for more helpers, made for the other interface, still
    // fits every class: What moves keeps fewer lines, and the notes and the
    // buttons stay clear of each other.
    library.key_use.helpers.push_back(library.key_use.helpers.front());
    library.key_use.helpers.back().token = "pointer-keys";
    library.key_use.helpers.back().name = "pointer-keys";
    library.key_use.helpers.back().label = "Pointer keys";
    library.key_use.pointer_note = "Made for the left-click interface; yours is right-click.";
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::ScreenState state;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(
            fixture::outside_window(list, window), named.name + " keys use, two helpers"
        );
        OA_EXPECT_NONE(
            fixture::texts_not_fitting(list, fonts()), named.name + " keys use, two helpers"
        );
        const kit::Control* second = fixture::named(list, "library.use.helper.pointer-keys");
        const kit::Control* use = fixture::named(list, "prompt.use");
        OA_CHECK(second != nullptr && use != nullptr);
        if (second != nullptr && use != nullptr)
            OA_CHECK(second->rect.y + second->rect.height <= use->rect.y);
    }
    lib::close_key_use(library);
    library.key_hooks = {};

    lib::set_tab(library, lib::Tab::active);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Control* tile = fixture::named(list, "library.active.keys");
        const kit::Control* change = fixture::named(list, "library.active.keys.change");
        OA_CHECK(tile != nullptr && tile->text.find("Grid") != std::string::npos);
        OA_CHECK(
            tile != nullptr && tile->text.find("· 2 changes of your own") != std::string::npos
        );
        OA_CHECK(change != nullptr && change->text == "Change…");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " active keys");
    }
}

/// Counts a text on a row: a line or the byline or the aside that contains
/// it, or a chip whose words are exactly it.
///
/// @param row the row
/// @param text the words
/// @return how many places show it
int count_on_row(const kit::ListRowLook& row, std::string_view text) {
    int count = 0;
    if (row.title.find(text) != std::string::npos)
        ++count;
    if (row.by.find(text) != std::string::npos)
        ++count;
    for (const std::string& line : row.lines) {
        if (line.find(text) != std::string::npos)
            ++count;
    }
    for (const std::string& aside : row.aside) {
        if (aside.find(text) != std::string::npos)
            ++count;
    }
    if (row.chip.has_value() && row.chip->text == text)
        ++count;
    for (const kit::ChipLook& chip : row.tags) {
        if (chip.text == text)
            ++count;
    }
    return count;
}

/// One thing a list row draws, and the words on it when it has any.
struct DrawnPiece {
    kit::Rect rect{};   ///< where it is drawn
    std::string text{}; ///< its words; empty for a badge or a mark
};

/// The pieces a list row draws, as the kit places them, with the row's
/// spacing when it has one.
///
/// A chip that does not fit the line wraps under it, and one wider than the
/// line is left out, as the kit's chip line does. Every line is counted in
/// the block the kit centres in the row.
///
/// @param row the row's rectangle
/// @param look what the row shows
/// @param measured the fonts the row was laid out in
/// @return each item
std::vector<DrawnPiece>
drawn_row_pieces(const kit::Rect& row, const kit::ListRowLook& look, const kit::Fonts& measured) {
    const kit::Metrics& metrics = kit::compact_metrics;
    std::vector<DrawnPiece> pieces;
    const auto add = [&](kit::Rect rect, std::string text) {
        if (rect.width > 0 && rect.height > 0)
            pieces.push_back(DrawnPiece{rect, std::move(text)});
    };
    const auto chip_width_of = [&](const kit::ChipLook& chip) {
        return kit::chip_width(measured, chip);
    };
    const auto chip_height_of = [&](const kit::ChipLook& chip) {
        return chip.icon.has_value() ? metrics.state_icon_side : metrics.chip_height;
    };
    const int32_t inset = metrics.list_row_inset;
    int32_t text_left = row.x + inset;
    if (look.show_badge) {
        const int32_t side =
            std::max(std::min(row.height - 2 * inset, metrics.list_row_badge), int32_t{0});
        const kit::Rect badge{row.x + inset, row.y + (row.height - side) / 2, side, side};
        add(badge, {});
        text_left = badge.x + side + inset;
    } else if (look.lead > 0) {
        text_left = row.x + inset + look.lead;
    }

    int32_t right = row.x + row.width - inset;
    if (look.chip.has_value()) {
        const kit::Rect chip = kit::list_row_icon_rect(measured, row, look);
        add(chip, look.chip->text);
        if (chip.width > 0)
            right = chip.x - metrics.list_row_gap;
    }
    if (look.maker.has_value()) {
        const kit::Rect mark = kit::list_row_maker_rect(row, look);
        add(mark, {});
        if (mark.width > 0 && !look.chip.has_value())
            right = mark.x - metrics.list_row_gap;
    }

    int32_t aside_width = 0;
    if (!look.aside.empty()) {
        for (const std::string& aside_line : look.aside)
            aside_width =
                std::max(aside_width, kit::text_width(measured, kit::FontRole::small, aside_line));
        aside_width = std::min(aside_width, std::max(right - text_left, int32_t{0}));
    }
    const int32_t text_right =
        look.aside.empty() ? right : right - aside_width - metrics.list_row_gap;
    const int32_t room = std::max(text_right - text_left, int32_t{0});

    if (look.spacing.has_value()) {
        // A row with a spacing: the title's line, the lines title_gap under it
        // and line_step apart, and the tags tags_gap under the last line,
        // centred down the row as one block. Each tag is its words in the
        // layout's fonts and the spacing's padding, tag_height high.
        const kit::RowSpacing& spacing = *look.spacing;
        const auto tag_width = [&](const kit::ChipLook& chip) {
            return chip.icon.has_value()
                       ? metrics.state_icon_side
                       : kit::text_width(measured, kit::FontRole::small, chip.text) +
                             2 * spacing.tag_padding;
        };
        const auto tag_height = [&](const kit::ChipLook& chip) {
            return chip.icon.has_value() ? metrics.state_icon_side : spacing.tag_height;
        };
        // Walks the tags from a top left, as the kit wraps them.
        const auto walk = [&](int32_t top, bool place) {
            int32_t left = text_left;
            int32_t y = top;
            int32_t bottom = top;
            for (const kit::ChipLook& chip : look.tags) {
                const int32_t width = tag_width(chip);
                if (left > text_left && left + width > text_right) {
                    left = text_left;
                    y = bottom + spacing.tag_gap;
                }
                if (left + width > text_right)
                    break;
                const int32_t height = tag_height(chip);
                if (place && y + height <= row.y + row.height)
                    add({left, y, width, height}, chip.text);
                bottom = std::max(bottom, y + height);
                left += width + spacing.tag_gap;
            }
            return bottom - top;
        };
        const auto lines = static_cast<int32_t>(look.lines.size());
        const int32_t lines_height =
            lines > 0 ? (lines - 1) * spacing.line_step + metrics.small_line : 0;
        const int32_t tags_height = walk(0, false);
        int32_t block = metrics.regular_line;
        if (lines > 0)
            block += spacing.title_gap + lines_height;
        if (tags_height > 0)
            block += (lines > 0 ? spacing.tags_gap : spacing.title_gap) + tags_height;
        const int32_t title_row = row.y + std::max((row.height - block) / 2, int32_t{0});
        if (!look.aside.empty()) {
            const int32_t aside_left = right - aside_width;
            const int32_t aside_row = title_row + (metrics.regular_line - metrics.small_line) / 2;
            for (std::size_t index = 0; index < look.aside.size(); ++index)
                add({aside_left,
                     aside_row + static_cast<int32_t>(index) * spacing.line_step,
                     aside_width,
                     metrics.small_line},
                    look.aside[index]);
        }
        if (!look.title.empty() || !look.by.empty())
            add({text_left, title_row, room, metrics.regular_line}, look.title);
        int32_t line_row = title_row + metrics.regular_line + spacing.title_gap;
        for (const std::string& line : look.lines) {
            add({text_left, line_row, room, metrics.small_line}, line);
            line_row += spacing.line_step;
        }
        static_cast<void>(walk(
            lines > 0 ? line_row - spacing.line_step + metrics.small_line + spacing.tags_gap
                      : line_row,
            true
        ));
        return pieces;
    }

    int32_t chip_span = 0;
    {
        int32_t left = 0;
        int32_t row_top = 0;
        int32_t row_height = 0;
        for (const kit::ChipLook& chip : look.tags) {
            const int32_t width = chip_width_of(chip);
            const int32_t height = chip_height_of(chip);
            if (left > 0 && left + width > room) {
                row_top += row_height + metrics.chip_gap;
                row_height = 0;
                left = 0;
            }
            if (left + width > room)
                break;
            row_height = std::max(row_height, height);
            left += width + metrics.chip_gap;
            chip_span = row_top + row_height;
        }
    }
    const auto line_count = static_cast<int32_t>(look.lines.size()) + (chip_span > 0 ? 1 : 0);
    const int32_t packed_height = std::max(
                                      metrics.list_row_title_top + metrics.regular_line,
                                      metrics.list_row_line_top + line_count * metrics.small_line
                                  ) +
                                  metrics.list_row_title_top;
    const auto lines_height = static_cast<int32_t>(look.lines.size()) * metrics.small_line;
    const int32_t spaced_height =
        metrics.list_row_title_top + metrics.regular_line + metrics.list_row_line_gap +
        lines_height +
        (chip_span <= 0 ? 0 : (look.lines.empty() ? 0 : metrics.list_row_line_gap) + chip_span) +
        metrics.list_row_title_top;
    // The kit leads a packed row's chips by 2 when the row has that room.
    constexpr int32_t chip_lead_packed = 2;
    const bool spaced = line_count > 0 && row.height >= spaced_height;
    const int32_t chip_lead = spaced ? (look.lines.empty() ? 0 : metrics.list_row_line_gap)
                              : !look.tags.empty() && row.height >= packed_height + chip_lead_packed
                                  ? chip_lead_packed
                                  : 0;
    const int32_t text_height = spaced ? spaced_height : packed_height + chip_lead;
    const int32_t top = row.y + std::max((row.height - text_height) / 2, int32_t{0});
    const int32_t title_row = top + metrics.list_row_title_top;
    const int32_t aside_row = title_row + (metrics.regular_line - metrics.small_line) / 2;

    if (!look.aside.empty()) {
        const int32_t aside_left = right - aside_width;
        for (std::size_t index = 0; index < look.aside.size(); ++index) {
            add({aside_left,
                 aside_row + static_cast<int32_t>(index) * metrics.small_line,
                 aside_width,
                 metrics.small_line},
                look.aside[index]);
        }
    }

    if (!look.title.empty() || !look.by.empty())
        add({text_left, title_row, room, metrics.regular_line}, look.title);

    int32_t line_row = top + (spaced ? metrics.list_row_title_top + metrics.regular_line +
                                           metrics.list_row_line_gap
                                     : metrics.list_row_line_top);
    for (const std::string& line : look.lines) {
        add({text_left, line_row, room, metrics.small_line}, line);
        line_row += metrics.small_line;
    }
    int32_t chip_left = text_left;
    int32_t chip_y = line_row + chip_lead;
    const int32_t bottom = row.y + row.height;
    for (const kit::ChipLook& chip : look.tags) {
        const int32_t width = chip_width_of(chip);
        const int32_t height = chip_height_of(chip);
        if (chip_left > text_left && chip_left + width > text_right) {
            const int32_t next = chip_y + height + metrics.chip_gap;
            if (next + height > bottom)
                break;
            chip_y = next;
            chip_left = text_left;
        }
        if (chip_left + width > text_right || chip_y + height > bottom)
            break;
        add({chip_left, chip_y, width, height}, chip.text);
        chip_left += width + metrics.chip_gap;
    }
    return pieces;
}

/// The list row drawn just below another, or null when this row is the last.
///
/// @param list the display list
/// @param row the row
/// @return the next row's control
const kit::Control* next_list_row(const kit::DisplayList& list, const kit::Control& row) {
    const kit::Control* next = nullptr;
    for (const kit::Control& control : list.controls) {
        if (control.kind != kit::ControlKind::list_item || control.rect.y <= row.rect.y)
            continue;
        if (next == nullptr || control.rect.y < next->rect.y)
            next = &control;
    }
    return next;
}

/// A Library of two made-up layouts. Marked is in use, made for Ridge, with
/// four of the player's own changes and two tags. Plain follows it, so a
/// line that leaves Marked's row lands on Plain.
///
/// @return the Library, on Keys
lib::Library marked_keys_library() {
    lib::Inputs inputs;
    lib::Registry registry;
    registry.id = std::string(fixture::core);
    registry.name = "Fixture Core";
    registry.built_in = true;
    inputs.registries.push_back(std::move(registry));
    inputs.engine = {0, 8, 0};
    inputs.version_text = "v0.8.0";
    inputs.played = {"ridge", "28", "Ridge"};
    inputs.keys_layout = "marked";

    lib::KeyLayoutFacts marked_facts;
    marked_facts.tags = {"grid", "left-hand"};
    marked_facts.own_changes = 4;
    marked_facts.works_with.push_back({"ridge", {}, "Ridge"});
    lib::Listing marked = fixture::listing(
        fixture::core,
        lib::Kind::key_layout,
        "marked",
        "Marked Keys",
        "1.0",
        1024,
        "A short summary.",
        {"grid", "left-hand"}
    );
    marked.keys = marked_facts;
    lib::Installed marked_held = fixture::installed(marked, "1.0", 1);
    marked_held.keys = marked_facts;
    inputs.listings.push_back(std::move(marked));
    inputs.installed.push_back(std::move(marked_held));

    lib::Listing plain = fixture::listing(
        fixture::core,
        lib::Kind::key_layout,
        "plain",
        "Plain Keys",
        "1.0",
        1024,
        "A plain summary.",
        {}
    );
    plain.keys = lib::KeyLayoutFacts{};
    inputs.listings.push_back(std::move(plain));

    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::keys);
    return library;
}

/// At every class, a key layout's summary, Made for, own changes and tags
/// stay inside the row, and none of them lands on the next row. Made for is
/// shown once. OA default says Built in once, on its chip.
void key_rows_stay_inside_their_height() {
    const lib::Library library = marked_keys_library();
    const std::string made = "Made for Ridge";
    const std::string own = "4 changes of your own";
    const std::string summary = "A short summary.";
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        const kit::Control* marked = fixture::named(list, "library.row.fixture-core.marked");
        const kit::ListRowLook* look = row_look_named(list, "library.row.fixture-core.marked");
        OA_CHECK(marked != nullptr && look != nullptr);
        if (marked == nullptr || look == nullptr)
            continue;
        OA_CHECK(count_on_row(*look, summary) == 1);
        OA_CHECK(count_on_row(*look, made) == 1);
        OA_CHECK(count_on_row(*look, own) == 1);
        OA_CHECK(count_on_row(*look, "Grid") == 1);
        OA_CHECK(count_on_row(*look, "Left hand") == 1);
        for (const std::string& line : look->lines) {
            OA_CHECK(line != made);
            OA_CHECK(line != own);
        }
        if (compact) {
            OA_CHECK(look->tags.empty());
            OA_CHECK(
                !look->lines.empty() && look->lines.front().find(summary) != std::string::npos
            );
            OA_CHECK(look->lines.front().find(made) != std::string::npos);
            OA_CHECK(look->lines.front().find(own) != std::string::npos);
        } else {
            OA_CHECK(look->lines.size() == 1 && look->lines.front() == summary);
            OA_CHECK(look->tags.size() >= 4);
            OA_CHECK(look->tags[0].text == made);
            OA_CHECK(look->tags[1].text == own);
            OA_CHECK(look->tags[2].text == "Grid");
            OA_CHECK(look->tags[3].text == "Left hand");
        }

        const kit::Control* following = next_list_row(list, *marked);
        // Regular's narrow list holds two rows as tall as Marked's three
        // lines of chips: scrolled to Marked, Plain follows it in view.
        kit::DisplayList scrolled_list;
        if (following == nullptr) {
            const kit::Control* pane = fixture::named(list, "library.list");
            OA_CHECK(pane != nullptr);
            if (pane != nullptr) {
                lib::ScreenState scrolled;
                scrolled.list_scroll = marked->rect.y - pane->rect.y;
                scrolled_list = laid_out(library, scrolled, named.frame);
                marked = fixture::named(scrolled_list, "library.row.fixture-core.marked");
                look = row_look_named(scrolled_list, "library.row.fixture-core.marked");
                OA_CHECK(marked != nullptr && look != nullptr);
                if (marked == nullptr || look == nullptr)
                    continue;
                following = next_list_row(scrolled_list, *marked);
            }
        }
        OA_CHECK(following != nullptr);
        const std::vector<DrawnPiece> pieces = drawn_row_pieces(marked->rect, *look, fonts());
        OA_CHECK(!pieces.empty());
        bool saw_own = false;
        bool saw_made = false;
        bool saw_grid = false;
        bool saw_left = false;
        for (const DrawnPiece& piece : pieces) {
            OA_CHECK(piece.rect.width > 0 && piece.rect.height > 0);
            OA_CHECK(kit::wholly_in(piece.rect, marked->rect));
            if (following != nullptr) {
                const kit::Rect shared = kit::intersect(piece.rect, following->rect);
                OA_CHECK(shared.width == 0 || shared.height == 0);
            }
            saw_own = saw_own || piece.text.find(own) != std::string::npos;
            saw_made = saw_made || piece.text.find(made) != std::string::npos;
            saw_grid = saw_grid || piece.text.find("Grid") != std::string::npos;
            saw_left = saw_left || piece.text.find("Left hand") != std::string::npos;
        }
        OA_CHECK(saw_own && saw_made && saw_grid && saw_left);

        const kit::Control* built_in = fixture::named(list, "library.row.oa-default");
        const kit::ListRowLook* built_in_look = row_look_named(list, "library.row.oa-default");
        OA_CHECK(built_in != nullptr && built_in_look != nullptr);
        if (built_in == nullptr || built_in_look == nullptr)
            continue;
        OA_CHECK(count_on_row(*built_in_look, "Built in") == 1);
        OA_CHECK(built_in_look->chip.has_value() && built_in_look->chip->text == "Built in");
        OA_CHECK(
            std::find(built_in_look->aside.begin(), built_in_look->aside.end(), "Built in") ==
            built_in_look->aside.end()
        );
        const kit::Control* built_in_next = next_list_row(list, *built_in);
        for (const DrawnPiece& piece : drawn_row_pieces(built_in->rect, *built_in_look, fonts())) {
            OA_CHECK(kit::wholly_in(piece.rect, built_in->rect));
            if (built_in_next != nullptr) {
                const kit::Rect shared = kit::intersect(piece.rect, built_in_next->rect);
                OA_CHECK(shared.width == 0 || shared.height == 0);
            }
        }
    }

    lib::Library mods = fixture::fixture_library();
    lib::set_tab(mods, lib::Tab::mods);
    const kit::DisplayList mods_list = laid_out(mods, {}, fixture::frames()[1].frame);
    const kit::Control* ridge = fixture::named(mods_list, "library.row.fixture-core.ridge");
    OA_CHECK(ridge != nullptr && ridge->rect.height == package_row_height(kit::SizeClass::regular));
}

/// Counts the text items that read a text.
///
/// @param list the display list
/// @param text the words
/// @return how many
int text_count(const kit::DisplayList& list, std::string_view text) {
    int count = 0;
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::text && item.text == text)
            ++count;
    return count;
}

/// The shell takes Kit 2's sizes at every class: the section list's rows,
/// the search field, the footer's band and buttons, and the details' actions
/// in a bar at the card's foot, over the footer, that does not scroll.
void shell_takes_kit_2_sizes() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::SizeClass size_class = named.frame.size_class;
        const kit::Metrics& metrics = kit::metrics_of(size_class);
        const bool compact = size_class == kit::SizeClass::compact;
        const kit::Point window = lib::window_size(named.frame);
        const int32_t footer =
            compact ? metrics.control_height + 2 * metrics.space : metrics.window_footer_height;
        const int32_t footer_rule = window.y - metrics.edge - footer - 1;
        const lib::Library library = with_ridge();
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Control* tab = fixture::named(list, "library.tab.mods");
        const kit::Control* search = fixture::named(list, "library.search");
        const kit::Control* close = fixture::named(list, "library.close");
        // Settings' section row: 19, 25 and 32. The Library copies those sizes.
        const int32_t entry_height = size_class == kit::SizeClass::compact   ? 19
                                     : size_class == kit::SizeClass::regular ? 25
                                                                             : 32;
        OA_CHECK(tab != nullptr && tab->rect.height == entry_height);
        OA_CHECK(search != nullptr && search->rect.height == metrics.control_height);
        OA_CHECK(close != nullptr && close->rect.height == metrics.control_height);
        if (close != nullptr) {
            OA_CHECK(close->rect.y > footer_rule);
            OA_CHECK(close->rect.y + close->rect.height < window.y - metrics.edge);
        }
        bool band = false;
        for (const kit::Item& item : list.items)
            band = band || (item.role == kit::Role::fill && item.rect.y == footer_rule + 1 &&
                            item.rect.height == footer && item.colour == kit::colour::band);
        OA_CHECK(band);
        // Kit 2's window header at Regular and Large, Compact's band at Compact.
        const int32_t header = compact ? metrics.header_height : metrics.window_header_height;
        bool header_drawn = false;
        for (const kit::Item& item : list.items)
            if (const auto* look = std::get_if<kit::HeaderLook>(&item.look))
                header_drawn = look->height == header && item.rect.height == header + 2;
        OA_CHECK(header_drawn);
        const kit::Control* close_x = fixture::named(list, "library.close-x");
        OA_CHECK(
            close_x != nullptr &&
            close_x->rect.y == metrics.edge + (header - close_x->rect.height) / 2
        );
        const kit::Control* all = fixture::named(list, "library.filter.all");
        OA_CHECK(all != nullptr && all->rect.height == metrics.filter_chip_height);
        const kit::Control* mods_entry = fixture::named(list, "library.tab.mods");
        OA_CHECK(mods_entry != nullptr && mods_entry->rect.height == entry_height);
        if (compact)
            continue;
        const kit::Control* update = fixture::named(list, "library.action.update");
        const kit::Control* homepage = fixture::named(list, "library.action.homepage");
        OA_CHECK(update != nullptr && homepage != nullptr);
        if (update != nullptr && homepage != nullptr) {
            OA_CHECK(update->rect.height == metrics.control_height && update->group == -1);
            OA_CHECK(homepage->rect.y + homepage->rect.height + metrics.space <= footer_rule);
            OA_CHECK(update->clip.width == 0 && update->clip.height == 0);
        }
    }
}

/// The header reads OPEN ANNIHILATION then LIBRARY in capitals, as
/// Settings' header does, and LIBRARY alone at Compact, while the main menu's
/// Library button keeps "Library". Every tab's search and the Active tab's
/// maps search are Kit 2's control height, as Settings' buttons are, the
/// search at the window's right as before. At 640x480, 1280x720 and
/// 1920x1080.
void header_and_search_match_settings() {
    OA_CHECK(lib::words::title_library == "Library");
    const auto frame_at = [](int32_t width, int32_t height, int32_t percent) {
        kit::Viewport viewport;
        viewport.width = width;
        viewport.height = height;
        viewport.scale_percent = percent;
        return kit::frame_of(viewport);
    };
    const std::array<kit::Frame, 3> frames{
        frame_at(640, 480, 100), frame_at(1280, 720, 100), frame_at(1920, 1080, 200)
    };
    for (const kit::Frame& frame : frames) {
        const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
        const bool compact = frame.size_class == kit::SizeClass::compact;
        const int32_t right = lib::window_size(frame).x - metrics.edge - 2 * metrics.space;
        lib::Library library = with_ridge();
        lib::set_tab(library, lib::Tab::active);
        const kit::DisplayList active = laid_out(library, {}, frame);
        const kit::Control* maps_search = fixture::named(active, "library.active.search");
        OA_CHECK(maps_search != nullptr && maps_search->rect.height == metrics.control_height);
        for (const lib::Tab tab :
             {lib::Tab::mods,
              lib::Tab::maps,
              lib::Tab::mutators,
              lib::Tab::brains,
              lib::Tab::keys}) {
            lib::set_tab(library, tab);
            const kit::DisplayList list = laid_out(library, {}, frame);
            const kit::Control* search = fixture::named(list, "library.search");
            if (tab == lib::Tab::mutators)
                OA_CHECK(search == nullptr);
            else
                OA_CHECK(search != nullptr && search->rect.height == metrics.control_height);
            if (search != nullptr && !compact)
                OA_CHECK(search->rect.x + search->rect.width == right);
            const kit::HeaderLook* header = nullptr;
            for (const kit::Item& item : list.items)
                if (item.role == kit::Role::header)
                    header = std::get_if<kit::HeaderLook>(&item.look);
            OA_CHECK(header != nullptr);
            if (header == nullptr)
                continue;
            OA_CHECK(header->title == "OPEN ANNIHILATION" && header->second == "LIBRARY");
        }
    }
}

/// Every section's heading, and the search on its row, stand as far under the
/// header's line as Settings' headings do under theirs, at every size.
void headings_stand_clear_of_the_header() {
    constexpr int32_t settings_margin = 10;
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::Library library = with_ridge();
        for (const lib::Tab tab :
             {lib::Tab::games,
              lib::Tab::active,
              lib::Tab::replays,
              lib::Tab::mods,
              lib::Tab::keys,
              lib::Tab::updates,
              lib::Tab::registries}) {
            lib::set_tab(library, tab);
            const kit::DisplayList list = laid_out(library, {}, named.frame);
            int32_t header_bottom = 0;
            const kit::Item* heading = nullptr;
            for (const kit::Item& item : list.items) {
                if (item.role == kit::Role::header)
                    header_bottom = item.rect.y + item.rect.height;
                if (item.role == kit::Role::heading && heading == nullptr)
                    heading = &item;
            }
            OA_CHECK(header_bottom > 0 && heading != nullptr);
            if (heading != nullptr)
                OA_CHECK(heading->rect.y >= header_bottom + settings_margin);
            if (const kit::Control* search = fixture::named(list, "library.search"))
                OA_CHECK(search->rect.y >= header_bottom + settings_margin);
        }
    }
}

/// Active's tiles keep their words off their outline, stand clear of each
/// other and of their headings, and show the game's name whole. With no map
/// installed there is no maps search, and the tab opens with no focus.
void active_tiles_have_room() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Metrics& metrics = kit::metrics_of(named.frame.size_class);
        lib::Inputs inputs = fixture::fixture_inputs();
        inputs.map_packs.clear();
        std::erase_if(inputs.installed, [](const lib::Installed& item) {
            return item.kind == lib::Kind::map_pack;
        });
        inputs.games.rows[2].playing = true;
        inputs.language = {};
        lib::Library library;
        lib::refresh(library, std::move(inputs));
        lib::set_tab(library, lib::Tab::active);
        OA_CHECK(lib::active_setup(library).maps.empty());
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " tiles");
        OA_EXPECT_NONE(meeting_controls(list), named.name + " tiles");
        OA_EXPECT_NONE(order_problems(list), named.name + " tiles");

        const std::vector<const kit::Item*> name =
            title_lines_of(list, "Total Annihilation: Kingdoms");
        OA_CHECK(!name.empty());
        const kit::Item* tile = name.empty() ? nullptr : tile_around(list, *name.front());
        const kit::Control* language = fixture::named(list, "library.active.language");
        OA_CHECK(tile != nullptr);
        OA_CHECK(language != nullptr);
        // The language's name is whole, "Built in" beside it or under it.
        OA_CHECK(text_item(list, "English") != nullptr);
        if (tile != nullptr && language != nullptr) {
            OA_CHECK(name.front()->rect.y - tile->rect.y > metrics.space);
            OA_CHECK(language->rect.x - (tile->rect.x + tile->rect.width) >= metrics.row_gap);
            const kit::Item* above = nullptr;
            for (const kit::Item& item : list.items)
                if (item.role == kit::Role::heading && item.rect.x == tile->rect.x &&
                    item.rect.y < tile->rect.y)
                    above = &item;
            OA_CHECK(
                above != nullptr &&
                tile->rect.y - (above->rect.y + above->rect.height) >= metrics.space
            );
        }
        OA_CHECK(fixture::named(list, "library.active.search") == nullptr);
        lib::ScreenState state;
        lib::focus_tab_search(library, state);
        OA_CHECK(!state.interaction.focus_shown);
        static_cast<void>(lib::library_command(library, state, list, lib::ScreenCommand::find));
        OA_CHECK(!state.interaction.focus_shown);
    }
}

/// A layout's keyboard lies on a face of another colour than its keys, with
/// the card's colour nowhere against them.
void keyboard_picture_stands_out() {
    lib::Library library = keys_library();
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::ScreenState state;
        state.details_page = named.frame.size_class == kit::SizeClass::compact;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Control* picture = fixture::named(list, "library.keys.picture");
        const kit::Item* keyboard = nullptr;
        const kit::Item* board = nullptr;
        for (const kit::Item& item : list.items) {
            if (item.role == kit::Role::keyboard)
                keyboard = &item;
            if (item.role == kit::Role::fill && item.colour == kit::colour::control_border &&
                picture != nullptr && item.rect.x == picture->rect.x &&
                item.rect.y == picture->rect.y)
                board = &item;
        }
        OA_CHECK(keyboard != nullptr && board != nullptr);
        if (keyboard == nullptr || board == nullptr)
            continue;
        OA_CHECK(keyboard->rect.x > board->rect.x && keyboard->rect.y > board->rect.y);
        OA_CHECK(
            keyboard->rect.x + keyboard->rect.width < board->rect.x + board->rect.width &&
            keyboard->rect.y + keyboard->rect.height < board->rect.y + board->rect.height
        );
    }
}

/// A layout installed from its own file, with no listing, keeps its
/// description on its row at every class, as Compact's line does, and at
/// Regular and Large its author as the byline.
void an_own_layouts_row_keeps_its_summary() {
    lib::Library library = keys_library();
    lib::Inputs inputs = library.inputs;
    lib::Installed own;
    own.kind = lib::Kind::key_layout;
    own.key = "grid-test";
    own.folder = "grid-test";
    own.name = "Grid Test";
    own.version = "1.0";
    own.author = "Ada";
    own.description = "Orders on a grid under the left hand.";
    inputs.installed.push_back(std::move(own));
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::keys);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::ListRowLook* look = nullptr;
        for (const kit::Item& item : list.items)
            if (const auto* row = std::get_if<kit::ListRowLook>(&item.look);
                row != nullptr && row->title == "Grid Test")
                look = row;
        OA_CHECK(look != nullptr);
        if (look == nullptr)
            continue;
        OA_CHECK(!look->lines.empty() && look->lines.front().starts_with("Orders on a grid under"));
        if (!compact)
            OA_CHECK(look->by == "by Ada");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " own layout");
    }
}

/// An installed shader's row names its version at every class, and at Regular
/// and Large its author and the games it is for.
void a_shader_row_names_its_author_and_games() {
    lib::Inputs inputs;
    lib::Installed shader;
    shader.kind = lib::Kind::shader;
    shader.key = "warm-light";
    shader.folder = "warm-light";
    shader.name = "Warm Light";
    shader.version = "1.0";
    shader.author = "Ada";
    shader.supported_games = {"totala"};
    inputs.installed.push_back(std::move(shader));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::updates);
    lib::set_filter(library, lib::Filter::installed);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::ListRowLook* look = row_look_named(list, "library.row.warm-light");
        OA_CHECK(look != nullptr);
        if (look == nullptr)
            continue;
        OA_CHECK(look->title == "Warm Light");
        if (named.frame.size_class == kit::SizeClass::compact) {
            OA_CHECK(look->lines == std::vector<std::string>{"1.0"});
        } else if (named.frame.size_class == kit::SizeClass::regular) {
            OA_CHECK(look->by == "by Ada");
            OA_CHECK(look->lines == std::vector<std::string>{"1.0"} && look->aside.empty());
        } else {
            OA_CHECK(look->by == "by Ada");
            OA_CHECK(look->lines == std::vector<std::string>{"Total Annihilation \u2713"});
            OA_CHECK(!look->aside.empty() && look->aside.front() == "1.0");
        }
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " shader");
    }
}

/// The details say the state once, and a layout's picture is the main block
/// with the changed keys filled, beside the list and on Compact's page alike;
/// a layout that changes a key outside the main block shows the whole
/// keyboard at every class.
void details_say_the_state_once() {
    const lib::Library library = keys_library();
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        lib::ScreenState state;
        state.details_page = compact;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        const kit::Control* status = fixture::named(list, "library.status");
        OA_CHECK(status != nullptr);
        bool main_block = false;
        bool keyboard = false;
        for (const kit::Item& item : list.items)
            if (const auto* look = std::get_if<kit::KeyboardLook>(&item.look)) {
                keyboard = true;
                main_block = look->main_block;
                for (const kit::KeyboardKey& key : look->keys)
                    OA_CHECK(!look->main_block || key.cap.held);
            }
        OA_CHECK(keyboard && main_block);
        if (compact)
            continue;
        // Grid is in use for every game: its chip says so, and no status
        // line says it again.
        OA_CHECK(status != nullptr && status->text == "In use for every game");
        OA_CHECK(text_item(list, "In use for every game") == nullptr);
        // The chip shows whole: the scrolling pane cuts no edge off it.
        const kit::Item* chip = nullptr;
        for (const kit::Item& item : list.items)
            if (const auto* look = std::get_if<kit::ChipLook>(&item.look);
                look != nullptr && look->text == "In use for every game")
                chip = &item;
        OA_CHECK(chip != nullptr && chip->clip.height > 0);
        if (chip != nullptr && chip->clip.height > 0) {
            OA_CHECK(chip->rect.y >= chip->clip.y);
            OA_CHECK(chip->rect.y + chip->rect.height <= chip->clip.y + chip->clip.height);
            OA_CHECK(chip->rect.x + chip->rect.width <= chip->clip.x + chip->clip.width);
        }
        // "Installed" is the Installed fact's label alone.
        OA_CHECK(text_count(list, "Installed") == 1);
    }
    // Grid changing F5 as well lies outside the main block: the whole
    // keyboard, at every class, F5 marked rather than filled.
    lib::Library wide = keys_library();
    lib::Inputs inputs = wide.inputs;
    for (lib::Installed& held : inputs.installed)
        if (held.key == "grid" && held.keys.has_value())
            held.keys->triggers.push_back("@F5");
    lib::refresh(wide, std::move(inputs));
    lib::set_tab(wide, lib::Tab::keys);
    lib::select(wide, {std::string(fixture::core), lib::Kind::key_layout, "grid"});
    lib::open_details(wide);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::ScreenState state;
        state.details_page = named.frame.size_class == kit::SizeClass::compact;
        const kit::DisplayList list = laid_out(wide, state, named.frame);
        bool whole = false;
        for (const kit::Item& item : list.items)
            if (const auto* look = std::get_if<kit::KeyboardLook>(&item.look)) {
                whole = !look->main_block;
                for (const kit::KeyboardKey& key : look->keys)
                    OA_CHECK(!key.cap.held && key.cap.mark == kit::KeyMark::changed);
            }
        OA_CHECK(whole);
    }
    // Lefty is installed and not in use: its chip says Installed, once.
    lib::Library lefty = keys_library();
    lib::select(lefty, {std::string(fixture::core), lib::Kind::key_layout, "lefty"});
    const kit::DisplayList list = laid_out(lefty, {}, fixture::frames()[2].frame);
    const kit::Control* status = fixture::named(list, "library.status");
    OA_CHECK(status != nullptr && status->text == "Installed");
    OA_CHECK(text_count(list, "Installed") == 1);
}

/// Returns the fixture's Library on its Maps tab with map packs enough that
/// Large's filter pane cannot show every tag at once: each pack has a tag of
/// its own and a world tag.
///
/// @return the Library
lib::Library with_many_maps() {
    lib::Inputs inputs = fixture::fixture_inputs();
    constexpr std::array<std::string_view, 12> kinds{
        "sea-start",
        "developer",
        "official",
        "islands",
        "rivers",
        "metal",
        "plateau",
        "lava",
        "craters",
        "bridges",
        "ruins",
        "crossing",
    };
    constexpr std::array<std::string_view, 12> worlds{
        "world-ice",
        "world-green",
        "world-acid",
        "world-lunar",
        "world-desert",
        "world-urban",
        "world-slate",
        "world-crystal",
        "world-archipelago",
        "world-lush",
        "world-metal",
        "world-water",
    };
    for (std::size_t index = 0; index < kinds.size(); ++index) {
        const std::string key = "pack-" + std::to_string(index);
        lib::Listing pack = fixture::listing(
            fixture::core,
            lib::Kind::map_pack,
            key,
            "Pack " + std::to_string(index),
            "1.0",
            1024,
            "Maps",
            {std::string(kinds[index]), std::string(worlds[index])}
        );
        pack.maps = {{"Map " + std::to_string(index), 2, "8x8"}};
        inputs.listings.push_back(std::move(pack));
    }
    lib::Library library;
    lib::refresh(library, inputs);
    lib::set_tab(library, lib::Tab::maps);
    return library;
}

/// Every tag of a tab stands in one drop-down over the list, the worlds
/// after the rest under WORLD and without their prefix. The filters are one
/// stop, which Left and Right walk, and the drop-down the next, before the
/// list; Compact's drop-down comes before them, at the heading's right.
void filters_are_one_stop_and_tags_one_menu() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Frame& frame = named.frame;
        lib::Library library = with_many_maps();
        lib::ScreenState state;
        kit::DisplayList list = laid_out(library, state, frame);
        const kit::Control* all = fixture::named(list, "library.filter.all");
        const kit::Control* updates = fixture::named(list, "library.filter.updates");
        const kit::Control* tags = fixture::named(list, "library.tags");
        const kit::Control* pane = fixture::named(list, "library.list");
        OA_CHECK(all != nullptr && updates != nullptr && tags != nullptr && pane != nullptr);
        if (all == nullptr || updates == nullptr || tags == nullptr || pane == nullptr)
            continue;
        const kit::ControlId all_id = all->id;
        const kit::ControlId updates_id = updates->id;
        const kit::ControlId tags_id = tags->id;
        const kit::ControlId pane_id = pane->id;
        OA_EXPECT_NONE(order_problems(list), named.name + " maps, many tags");
        const auto press = [&](kit::Key key) {
            const bool moved = lib::library_key(library, state, list, key).redraw;
            list = laid_out(library, state, frame);
            return moved;
        };
        state.interaction.focus_shown = true;
        state.interaction.focused = all_id;
        for (int32_t step = 0; step < 3; ++step)
            OA_CHECK(press(kit::Key::right));
        OA_CHECK(state.interaction.focused == updates_id);
        // Compact's drop-down stands over the filters, beside the search.
        const bool compact = frame.size_class == kit::SizeClass::compact;
        if (compact) {
            OA_CHECK(press(kit::Key::tab) && state.interaction.focused == pane_id);
            // Shift+Tab lands on the filter that is chosen.
            OA_CHECK(press(kit::Key::back_tab) && state.interaction.focused == all_id);
            OA_CHECK(press(kit::Key::back_tab) && state.interaction.focused == tags_id);
        } else {
            OA_CHECK(press(kit::Key::tab) && state.interaction.focused == tags_id);
            OA_CHECK(press(kit::Key::tab) && state.interaction.focused == pane_id);
            OA_CHECK(press(kit::Key::back_tab) && state.interaction.focused == tags_id);
            OA_CHECK(press(kit::Key::back_tab) && state.interaction.focused == all_id);
        }

        static_cast<void>(click(library, state, list, "library.tags"));
        list = laid_out(library, state, frame);
        const kit::ChoiceMenuLook* menu = nullptr;
        for (const kit::Item& item : list.items)
            if (const auto* look = std::get_if<kit::ChoiceMenuLook>(&item.look))
                menu = look;
        OA_CHECK(menu != nullptr);
        if (menu == nullptr)
            continue;
        // All, the fixture's two map tags, the 12 tags, WORLD, the 12 worlds.
        OA_CHECK(menu->total == 28 && menu->items.size() == 28);
        int32_t heading = -1;
        int32_t ice = -1;
        int32_t sea = -1;
        for (std::size_t place = 0; place < menu->items.size(); ++place) {
            const kit::ChoiceMenuRow& row = menu->items[place];
            if (row.divider)
                heading = static_cast<int32_t>(place);
            if (row.id == "world-ice")
                ice = static_cast<int32_t>(place);
            if (row.id == "sea-start")
                sea = static_cast<int32_t>(place);
        }
        OA_CHECK(sea > 0 && heading > sea && ice > heading);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " tags open");
        // The widest item keeps its distance from the menu's scroll bar. Compact's
        // drop-down stands at the window's edge, which leaves its menu no more room.
        state.menu_first = heading;
        list = laid_out(library, state, frame);
        const kit::Metrics& metrics = kit::metrics_in(frame);
        const kit::Control* widest = fixture::named(list, "library.tags.world-archipelago");
        OA_CHECK(widest != nullptr);
        if (widest != nullptr && !compact)
            OA_CHECK(
                metrics.choice_item_text_inset +
                    kit::text_width(fonts(), kit::FontRole::regular, widest->text) +
                    metrics.list_row_inset + metrics.scroll_thumb_width <=
                widest->rect.width
            );
        // End marks the last world, which reads its name and its count.
        OA_CHECK(press(kit::Key::end));
        const kit::Control* water = fixture::named(list, "library.tags.world-water");
        OA_CHECK(water != nullptr && water->text == "water (1)");
        static_cast<void>(press(kit::Key::enter));
        OA_CHECK(library.tag == "world-water");
    }
}

/// Tells whether a control in a view that scrolls shows whole in that view.
///
/// @param control the control
/// @return true when it does
bool shown_whole(const kit::Control& control) {
    return control.rect.y >= control.clip.y &&
           control.rect.y + control.rect.height <= control.clip.y + control.clip.height;
}

/// A window too short for every tab scrolls the section list. The open tab
/// comes into view when it opens. The wheel then scrolls past it and the
/// list stays there however often it is laid out again, and a key that moves
/// the focus brings the tab it reaches into view.
void a_short_section_list_scrolls() {
    kit::Frame frame;
    frame.area = {0, 0, 480, 220};
    frame.size_class = kit::SizeClass::compact;
    frame.scale_percent = 100;
    lib::Library library = with_many_maps();
    lib::set_tab(library, lib::Tab::registries);
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, frame);
    const auto settle = [&]() {
        for (int32_t turn = 0; turn < 3; ++turn)
            list = laid_out(library, state, frame);
    };
    const kit::Control* registries = fixture::named(list, "library.tab.registries");
    OA_CHECK(registries != nullptr && shown_whole(*registries));
    OA_CHECK(state.sections_scroll > 0);
    if (registries == nullptr)
        return;
    const kit::Rect view = registries->clip;
    const kit::Point in_view{view.x + view.width / 4, view.y + view.height / 2};
    OA_CHECK(lib::library_wheel(library, state, list, in_view, 40.0F).redraw);
    settle();
    OA_CHECK(state.sections_scroll == 0);
    const kit::Control* games = fixture::named(list, "library.tab.games");
    registries = fixture::named(list, "library.tab.registries");
    OA_CHECK(games != nullptr && shown_whole(*games));
    OA_CHECK(registries != nullptr && !shown_whole(*registries));
    if (games == nullptr)
        return;
    state.interaction.focus_shown = true;
    state.interaction.focused = games->id;
    settle();
    for (int32_t step = 0; step < 11; ++step) {
        OA_CHECK(lib::library_key(library, state, list, kit::Key::down).redraw);
        settle();
    }
    registries = fixture::named(list, "library.tab.registries");
    OA_CHECK(
        registries != nullptr && state.interaction.focused == registries->id &&
        shown_whole(*registries)
    );
}

/// A world tag shows its world's name wherever a tag shows, and a search for
/// the name or the whole tag finds the pack.
void world_tags_show_their_name() {
    const std::vector<fixture::NamedFrame> all = fixture::frames();
    lib::Library library = with_many_maps();
    // The row's chips and the details' tags.
    lib::select(library, {std::string(fixture::core), lib::Kind::map_pack, "pack-0"});
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, all[2].frame);
    bool row_chip = false;
    for (const kit::Item& item : list.items)
        if (const auto* row = std::get_if<kit::ListRowLook>(&item.look))
            for (const kit::ChipLook& chip : row->tags) {
                OA_CHECK(!chip.text.starts_with("world-"));
                row_chip = row_chip || chip.text == "ice";
            }
    OA_CHECK(row_chip);
    const kit::Control* detail = fixture::named(list, "library.detail.tag.world-ice");
    OA_CHECK(detail != nullptr && detail->text == "ice");

    // The search finds a world by its name and by its whole tag.
    for (const std::string_view query : {"ice", "world-ice"}) {
        lib::set_query(library, query);
        bool found = false;
        for (const std::size_t index : library.visible)
            found = found || library.entries[index].id.key == "pack-0";
        OA_CHECK(found);
    }
    lib::set_query(library, {});
}

/// Opening a tab gives its search the text focus, or the Active tab's maps
/// search; the Registries tab has none and leaves the focus. A key on a tab
/// stays on that tab.
void opening_a_tab_focuses_its_search() {
    const kit::Frame large = fixture::frames()[2].frame;
    lib::Library library = with_ridge();
    lib::ScreenState state;
    kit::DisplayList list = laid_out(library, state, large);
    static_cast<void>(click(library, state, list, "library.tab.maps"));
    OA_CHECK(library.tab == lib::Tab::maps);
    list = laid_out(library, state, large);
    const kit::Control* search = fixture::named(list, "library.search");
    OA_CHECK(search != nullptr);
    OA_CHECK(
        search != nullptr && state.interaction.focus_shown &&
        state.interaction.focused == search->id
    );
    OA_CHECK(lib::library_text(library, state, laid_out(library, state, large), "core").redraw);
    OA_CHECK(library.query == "core");
    list = laid_out(library, state, large);
    static_cast<void>(click(library, state, list, "library.tab.active"));
    list = laid_out(library, state, large);
    const kit::Control* maps_search = fixture::named(list, "library.active.search");
    OA_CHECK(maps_search != nullptr && state.interaction.focused == maps_search->id);
    // A key on a tab stays on that tab.
    const kit::Control* mods_tab = fixture::named(list, "library.tab.mods");
    OA_CHECK(mods_tab != nullptr);
    if (mods_tab != nullptr) {
        state.interaction.focused = mods_tab->id;
        state.interaction.focus_shown = true;
        static_cast<void>(lib::library_key(library, state, list, kit::Key::space));
        OA_CHECK(library.tab == lib::Tab::mods && state.interaction.focused == mods_tab->id);
    }
    // Registries has no search: opened by a click, it shows no focus.
    list = laid_out(library, state, large);
    static_cast<void>(click(library, state, list, "library.tab.registries"));
    OA_CHECK(library.tab == lib::Tab::registries && !state.interaction.focus_shown);
    // A host opening the Library does the same.
    lib::ScreenState opened;
    lib::set_tab(library, lib::Tab::registries);
    lib::focus_tab_search(library, opened);
    OA_CHECK(!opened.interaction.focus_shown);
    lib::set_tab(library, lib::Tab::brains);
    lib::focus_tab_search(library, opened);
    OA_CHECK(opened.interaction.focus_shown && opened.interaction.focused != kit::no_control);
}

/// The Replays section at every size: third in the section list with its
/// count, its four filters, the kind and sort menus, a row a list item read
/// as its whole line, and the card's WATCH, EXPORT, KEEP, DELETE and OPEN
/// FOLDER, or at Compact the replay's own page. WATCH and KEEP ask for the
/// selected and the marked replays, Ctrl marks one more, the kind menu chooses
/// a kind, the arrows move the selection, and the empty section offers TURN ON
/// RECORDING while the setting is off.
void replays_section_lays_out() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Frame& frame = named.frame;
        const bool compact = frame.size_class == kit::SizeClass::compact;
        const kit::Point window = lib::window_size(frame);
        lib::Library library = fixture::replay_library();
        lib::ScreenState state;
        kit::DisplayList list = laid_out(library, state, frame);
        const std::string on = named.name + " replays";
        OA_EXPECT_NONE(fixture::outside_window(list, window), on);
        OA_EXPECT_NONE(meeting_controls(list), on);
        OA_EXPECT_NONE(order_problems(list), on);
        OA_EXPECT_NONE(name_problems(list), on);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), on);
        const kit::Control* tab = fixture::named(list, "library.tab.replays");
        OA_CHECK(tab != nullptr && tab->checked && tab->text == "Replays (6)");
        const kit::Composite* tabs = nullptr;
        for (const kit::Composite& composite : list.composites)
            if (composite.name == "library.tabs")
                tabs = &composite;
        OA_CHECK(
            tabs != nullptr && list.tab_order.size() > 1 && list.tab_order[0] == tabs->id &&
            tabs->parts.size() == 12 && tabs->parts[0] == id_of(list, "library.tab.games") &&
            tabs->parts[1] == id_of(list, "library.tab.active") &&
            tabs->parts[2] == id_of(list, "library.tab.replays")
        );
        const kit::Control* month = fixture::named(list, "library.filter.this-month");
        OA_CHECK(month != nullptr && month->checked && month->text == "This month (6)");
        for (const std::string_view filter : {"older", "kept", "imported"})
            OA_CHECK(fixture::named(list, "library.filter." + std::string(filter)) != nullptr);
        OA_CHECK(fixture::named(list, "library.filter.all") == nullptr);
        OA_CHECK(fixture::named(list, "library.replays.kind") != nullptr);
        OA_CHECK(fixture::named(list, "library.replays.sort") != nullptr);
        const kit::Control* first = fixture::named(list, "library.row.replay.1");
        OA_CHECK(first != nullptr && first->kind == kit::ControlKind::list_item && first->checked);
        OA_CHECK(
            first != nullptr &&
            first->text == lib::replay_reading(library, library.inputs.replays.rows.front())
        );
        const kit::Control* status = fixture::named(list, "library.replays.status");
        OA_CHECK(status != nullptr && status->text == "6 replays · 4.8 MB");

        // WATCH, EXPORT, KEEP, DELETE and OPEN FOLDER: on the card, or on Compact's page.
        if (compact) {
            OA_CHECK(fixture::named(list, "library.action.watch") == nullptr);
            OA_CHECK(fixture::named(list, "library.details") != nullptr);
            static_cast<void>(click(library, state, list, "library.row.replay.2"));
            OA_CHECK(state.replay_page);
            OA_CHECK(
                library.replays.selected == std::optional<std::string>("default/coast.oademo")
            );
            list = laid_out(library, state, frame);
            OA_EXPECT_NONE(fixture::outside_window(list, window), on + " page");
            OA_EXPECT_NONE(meeting_controls(list), on + " page");
            OA_EXPECT_NONE(order_problems(list), on + " page");
            OA_EXPECT_NONE(name_problems(list), on + " page");
            OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), on + " page");
            OA_CHECK(fixture::named(list, "library.back") != nullptr);
        } else {
            static_cast<void>(click(library, state, list, "library.row.replay.2"));
            list = laid_out(library, state, frame);
        }
        const kit::Control* watch = fixture::named(list, "library.action.watch");
        OA_CHECK(watch != nullptr && watch->enabled && watch->text == "Watch");
        OA_CHECK(fixture::named(list, "library.action.keep") != nullptr);
        OA_CHECK(fixture::named(list, "library.action.delete") != nullptr);
        OA_CHECK(fixture::named(list, "library.action.open-folder") != nullptr);
        const kit::Control* export_replay = fixture::named(list, "library.action.export");
        OA_CHECK(
            export_replay != nullptr && export_replay->enabled && export_replay->text == "Export…"
        );
        // Delete hands the marked replays to the host, which asks; the card
        // gains no button, and every button stays inside the dialog.
        {
            const lib::ScreenResult asked = click(library, state, list, "library.action.delete");
            OA_CHECK(
                asked.action == lib::Action::delete_replays &&
                asked.replays == std::vector<std::string>{"default/coast.oademo"}
            );
            list = laid_out(library, state, frame);
            OA_EXPECT_NONE(fixture::outside_window(list, window), on + " delete");
            OA_EXPECT_NONE(meeting_controls(list), on + " delete");
            OA_CHECK(fixture::named(list, "library.action.delete") != nullptr);
            OA_CHECK(fixture::named(list, "library.action.open-folder") != nullptr);
            OA_CHECK(lib::replay_buttons(library).size() == 5);
        }
        lib::ScreenResult result = click(library, state, list, "library.action.watch");
        OA_CHECK(
            result.action == lib::Action::watch_replay && result.replay == "default/coast.oademo"
        );
        result = click(library, state, list, "library.action.open-folder");
        OA_CHECK(
            result.action == lib::Action::open_replay_folder &&
            result.replay == "default/coast.oademo"
        );
        if (compact) {
            static_cast<void>(click(library, state, list, "library.back"));
            OA_CHECK(!state.replay_page);
            list = laid_out(library, state, frame);
        }

        // Ctrl marks a second row; KEEP asks for both.
        state.row_pick = lib::ReplayPick::toggle;
        static_cast<void>(click(library, state, list, "library.row.replay.1"));
        OA_CHECK(library.replays.marked.size() == 2);
        OA_CHECK(state.row_pick == lib::ReplayPick::only);
        if (compact) {
            lib::ScreenResult page = click(library, state, list, "library.details");
            OA_CHECK(page.redraw && state.replay_page);
        }
        list = laid_out(library, state, frame);
        result = click(library, state, list, "library.action.keep");
        OA_CHECK(result.action == lib::Action::keep_replays && result.keep);
        OA_CHECK(result.replays == library.replays.marked);
        if (compact) {
            static_cast<void>(click(library, state, list, "library.back"));
            list = laid_out(library, state, frame);
        }

        // The kind menu chooses Skirmish; All kinds shows every kind again.
        static_cast<void>(click(library, state, list, "library.replays.kind"));
        list = laid_out(library, state, frame);
        OA_CHECK(state.menu == lib::MenuKind::replay_kind);
        OA_EXPECT_NONE(name_problems(list), on + " kind menu");
        static_cast<void>(click(library, state, list, "library.replays.kind.skirmish"));
        OA_CHECK(library.replays.kind == "skirmish" && library.replays.visible.size() == 1);
        list = laid_out(library, state, frame);
        static_cast<void>(click(library, state, list, "library.replays.kind"));
        list = laid_out(library, state, frame);
        static_cast<void>(click(library, state, list, "library.replays.kind.all"));
        OA_CHECK(library.replays.kind.empty() && library.replays.visible.size() == 6);
        list = laid_out(library, state, frame);
        // The sort menu, and the filters over the list.
        static_cast<void>(click(library, state, list, "library.replays.sort"));
        list = laid_out(library, state, frame);
        static_cast<void>(click(library, state, list, "library.replays.sort.longest"));
        OA_CHECK(library.replays.sort == lib::ReplaySort::longest);
        list = laid_out(library, state, frame);
        static_cast<void>(click(library, state, list, "library.filter.older"));
        OA_CHECK(library.replays.filter == lib::ReplayFilter::older);
        list = laid_out(library, state, frame);
        OA_EXPECT_NONE(name_problems(list), on + " older");
        static_cast<void>(click(library, state, list, "library.filter.this-month"));
        lib::set_replay_sort(library, lib::ReplaySort::newest);
        list = laid_out(library, state, frame);

        // The arrows on the list move the selection.
        lib::select_replay(library, "default/show-down.oademo");
        lib::ScreenState keys = focused_on(laid_out(library, state, frame), "library.list");
        list = laid_out(library, keys, frame);
        static_cast<void>(lib::library_key(library, keys, list, kit::Key::down));
        OA_CHECK(library.replays.selected == std::optional<std::string>("default/coast.oademo"));

        // A damaged replay's card says why it cannot be watched.
        if (!compact) {
            lib::select_replay(library, "default/broken.oademo");
            list = laid_out(library, {}, frame);
            const kit::Control* note = fixture::named(list, "library.note");
            OA_CHECK(note != nullptr && note->text.starts_with("This replay cannot be watched."));
            const kit::Control* off = fixture::named(list, "library.action.watch");
            OA_CHECK(off != nullptr && !off->enabled);
        }

        // The empty section, and TURN ON RECORDING while recording is off.
        lib::Library none = fixture::replay_library(false, false);
        lib::ScreenState empty_state;
        kit::DisplayList empty = laid_out(none, empty_state, frame);
        OA_EXPECT_NONE(fixture::outside_window(empty, window), on + " empty");
        OA_EXPECT_NONE(meeting_controls(empty), on + " empty");
        OA_EXPECT_NONE(order_problems(empty), on + " empty");
        OA_EXPECT_NONE(name_problems(empty), on + " empty");
        OA_EXPECT_NONE(fixture::texts_not_fitting(empty, fonts()), on + " empty");
        const kit::Control* words = fixture::named(empty, "library.status");
        OA_CHECK(words != nullptr && words->text == "No replays yet. · Recording is off.");
        result = click(none, empty_state, empty, "library.action.turn-on-recording");
        OA_CHECK(result.action == lib::Action::turn_on_recording);
        OA_CHECK(fixture::named(empty, "library.row.replay.1") == nullptr);
        const lib::Library kept_here = fixture::replay_library(true, false);
        const kit::DisplayList on_list = laid_out(kept_here, {}, frame);
        OA_CHECK(fixture::named(on_list, "library.action.turn-on-recording") == nullptr);
    }
}

/// Returns the fixture's replays with a ten-player replay added and selected:
/// a mod with a long name, two expansions and three mutators, so that its card
/// holds more than its pane does.
///
/// @param mod the mod's name
/// @return the Library
lib::Library ten_player_library(const std::string& mod = "Ridge") {
    lib::Library library = fixture::replay_library();
    lib::Inputs inputs = library.inputs;
    lib::ReplayRow ten = fixture::replay_row(
        "default/comet.oademo",
        "Comet Catcher",
        "multiplayer",
        0,
        23 * 60 + 40,
        {"Varn",
         "Tamsin",
         "Ilse",
         "Juniper",
         "Okafor",
         "Sato",
         "Lindqvist",
         "Halvard",
         "Mirelle",
         "Brannock"}
    );
    ten.replay.mod_id = "ridge";
    ten.replay.mod_name = mod;
    ten.replay.mod_version = "2.8";
    ten.replay.mod_revision = 1;
    ten.replay.expansions = {"core-contingency", "battle-tactics"};
    ten.replay.mutators = {"Sturdy Commanders", "Double Metal", "Fast Build"};
    inputs.replays.rows.push_back(std::move(ten));
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::replays);
    lib::select_replay(library, "default/comet.oademo");
    return library;
}

/// Tells whether a control lies wholly inside its clip.
///
/// @param control the control
/// @return true when it does
bool in_view(const kit::Control& control) {
    const kit::Rect& rect = control.rect;
    const kit::Rect& clip = control.clip;
    return clip.width > 0 && rect.x >= clip.x && rect.y >= clip.y &&
           rect.x + rect.width <= clip.x + clip.width &&
           rect.y + rect.height <= clip.y + clip.height;
}

/// Each Core Prime filter shows its own total once that list has been read,
/// and no number before. By planet shows the chosen planet's total.
void core_prime_filters_count_their_own_lists() {
    lib::Library library = fixture::replay_library();
    lib::Inputs inputs = library.inputs;
    inputs.replays.core_latest_total = 60;
    inputs.replays.core_downloads_total = 12;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::replays);
    lib::set_replay_source(library, lib::ReplaySource::core_prime);
    const auto latest_count = lib::core_filter_count(library, lib::CorePrimeFilter::latest);
    const auto popular_count = lib::core_filter_count(library, lib::CorePrimeFilter::downloads);
    OA_CHECK(latest_count.has_value() && *latest_count == 60);
    OA_CHECK(!lib::core_filter_count(library, lib::CorePrimeFilter::longest).has_value());
    OA_CHECK(popular_count.has_value() && *popular_count == 12);
    OA_CHECK(!lib::core_filter_count(library, lib::CorePrimeFilter::planet).has_value());

    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[2].frame);
    const auto reads = [](const kit::DisplayList& laid, std::string_view word) {
        const kit::PillLook* pill = pill_named(laid, "library.replays.filter." + std::string(word));
        return pill != nullptr ? pill->text : std::string("no such filter");
    };
    OA_CHECK(reads(list, "latest") == "Latest (60)");
    OA_CHECK(reads(list, "longest") == "Longest");
    OA_CHECK(reads(list, "downloads") == "Popular (12)");
    OA_CHECK(reads(list, "planet") == "By planet");

    lib::set_core_planet(library, "Cinder");
    OA_CHECK(!lib::core_filter_count(library, lib::CorePrimeFilter::planet).has_value());
    inputs = library.inputs;
    inputs.replays.core_planet_total = 20;
    inputs.replays.core_latest_total = 60;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::replays);
    lib::set_replay_source(library, lib::ReplaySource::core_prime);
    lib::set_core_planet(library, "Cinder");
    const auto planet_count = lib::core_filter_count(library, lib::CorePrimeFilter::planet);
    const auto still_latest = lib::core_filter_count(library, lib::CorePrimeFilter::latest);
    OA_CHECK(planet_count.has_value() && *planet_count == 20);
    OA_CHECK(still_latest.has_value() && *still_latest == 60);
    const kit::DisplayList narrowed = laid_out(library, {}, fixture::frames()[2].frame);
    OA_CHECK(reads(narrowed, "planet") == "By planet (20)");
}

/// The sign-in question's handle and password, and the share question's
/// title, are fields the host starts the system's text input over while one
/// has the focus, as it does for the search: without it no typed character
/// reaches them.
void account_questions_take_typed_text() {
    lib::Library library = fixture::replay_library();
    lib::set_tab(library, lib::Tab::replays);
    lib::open_sign_in(library);
    OA_CHECK(library.sign_in.open);
    lib::ScreenState state;
    const kit::Frame frame = fixture::frames()[2].frame;
    kit::DisplayList list = laid_out(library, state, frame);
    for (const std::string_view name : {"library.sign-in.handle", "library.sign-in.password"}) {
        const kit::Control* field = fixture::named(list, name);
        OA_CHECK(field != nullptr);
        if (field == nullptr)
            continue;
        state.interaction.focused = field->id;
        state.interaction.focus_shown = true;
        const std::optional<kit::Rect> taken = lib::focused_field(state, list);
        OA_CHECK(taken.has_value() && taken->x == field->rect.x && taken->y == field->rect.y);
    }
    const kit::Control* submit = fixture::named(list, "library.sign-in.submit");
    OA_CHECK(submit != nullptr);
    if (submit != nullptr) {
        state.interaction.focused = submit->id;
        OA_CHECK(!lib::focused_field(state, list).has_value());
    }

    lib::open_share_question(library, "default/show-down.oademo", "Show Down");
    OA_CHECK(library.share_question.open && !library.sign_in.open);
    state = {};
    list = laid_out(library, state, frame);
    const kit::Control* title = fixture::named(list, "library.share.title");
    OA_CHECK(title != nullptr);
    if (title != nullptr) {
        state.interaction.focused = title->id;
        state.interaction.focus_shown = true;
        OA_CHECK(lib::focused_field(state, list).has_value());
    }
}

/// While one Core Prime replay's key waits, another replay whose Download
/// waits its turn says so and takes no second press.
void core_prime_queued_download_says_so() {
    lib::Library library = fixture::replay_library();
    lib::Inputs inputs = library.inputs;
    for (const char* id : {"r_0000000000000000000000", "r_0000000000000000000001"})
        inputs.replays.core_rows.push_back(
            fixture::replay_row(id, "North Reach", "outpost", 0, 12 * 60, {"Pilot", "Kestrel"})
        );
    inputs.replays.core_downloading = true;
    inputs.replays.core_download_id = "r_0000000000000000000000";
    inputs.replays.core_download_waiting = true;
    inputs.replays.core_queued = {"r_0000000000000000000001"};
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::replays);
    lib::set_replay_source(library, lib::ReplaySource::core_prime);
    lib::select_replay(library, "r_0000000000000000000000");
    std::vector<lib::ReplayButton> buttons = lib::replay_buttons(library);
    OA_CHECK(
        !buttons.empty() && buttons.front().action == lib::Action::download_replay &&
        buttons.front().enabled && buttons.front().text == "Cancel"
    );
    lib::select_replay(library, "r_0000000000000000000001");
    buttons = lib::replay_buttons(library);
    OA_CHECK(
        !buttons.empty() && buttons.front().action == lib::Action::download_replay &&
        !buttons.front().enabled && buttons.front().text == "Getting the replay…"
    );
}

/// A Core Prime card draws the feed's kills and no losses.
void core_prime_card_names_kills_only() {
    lib::Library library = fixture::replay_library();
    lib::Inputs inputs = library.inputs;
    lib::ReplayRow row = fixture::replay_row(
        "r_0000000000000000000000", "North Reach", "outpost", 0, 12 * 60, {"Pilot", "Kestrel"}
    );
    row.standings.resize(2);
    row.standings[0].result = lib::RecordedResult::won;
    row.standings[0].known = true;
    row.standings[0].kills_only = true;
    row.standings[0].kills = 41;
    row.standings[0].losses = 3;
    row.standings[1].known = true;
    row.standings[1].kills_only = true;
    row.standings[1].kills = 12;
    row.standings[1].losses = 9;
    inputs.replays.core_rows.push_back(row);
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::replays);
    lib::set_replay_source(library, lib::ReplaySource::core_prime);
    lib::select_replay(library, "r_0000000000000000000000");
    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[2].frame);
    bool kills = false;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::text)
            continue;
        if (item.text.find("41 kills") != std::string::npos)
            kills = true;
        OA_CHECK(item.text.find("loss") == std::string::npos);
    }
    OA_CHECK(kills);
}

/// A replay's card shows every fact: its parts scroll as the catalogue's
/// details do, with the buttons fixed at its foot, so that a ten-player replay
/// brings its last fact, Kept until, into view; a long value wraps to another
/// line and is never cut; at Compact the page does the same. A player's dot has
/// a light edge, and a damaged replay is titled by its file's name.
void replays_card_shows_every_fact() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Frame& frame = named.frame;
        const bool compact = frame.size_class == kit::SizeClass::compact;
        const kit::Point window = lib::window_size(frame);
        const std::string on = named.name + " ten-player card";
        const std::string long_mod =
            "Ridge Of Many Names And A Very Long Title Indeed For Wrapping Over Lines";
        const bool narrow = named.name == "regular";
        lib::Library library = ten_player_library(long_mod);
        lib::ScreenState state;
        state.replay_page = compact;
        kit::DisplayList list = laid_out(library, state, frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), on);
        OA_EXPECT_NONE(meeting_controls(list), on);
        OA_EXPECT_NONE(name_problems(list), on);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), on);
        // The buttons stay at the foot, outside the card's scrolling parts.
        const kit::Control* watch = fixture::named(list, "library.action.watch");
        OA_CHECK(watch != nullptr && watch->group != 1);
        // A long value takes more than one line, and nothing ends in an ellipsis.
        const kit::Control* mod = fixture::named(list, "library.fact.mod");
        OA_CHECK(mod != nullptr);
        if (narrow && mod != nullptr)
            OA_CHECK(mod->rect.height >= 2 * kit::compact_metrics.small_line);
        for (const kit::Item& item : list.items)
            if (item.role == kit::Role::text && item.clip.width > 0 &&
                fixture::named(list, "library.status") != nullptr &&
                item.clip.x == fixture::named(list, "library.status")->clip.x)
                OA_CHECK(!item.text.ends_with("\xE2\x80\xA6") && !item.text.ends_with("..."));
        // Scrolled to its end, the card brings Kept until into view.
        state.details_scroll = 1 << 20;
        list = laid_out(library, state, frame);
        const kit::Control* last = fixture::named(list, "library.fact.kept-until");
        OA_CHECK(last != nullptr && in_view(*last));
        OA_CHECK(state.details_scroll > 0);
        bool scroll_bar = false;
        for (const kit::Item& item : list.items)
            scroll_bar = scroll_bar || item.role == kit::Role::scroll_bar;
        OA_CHECK(scroll_bar);
        OA_EXPECT_NONE(fixture::outside_window(list, window), on + " foot");
        OA_EXPECT_NONE(meeting_controls(list), on + " foot");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), on + " foot");
        OA_CHECK(fixture::named(list, "library.action.watch") != nullptr);
        // Every fact is a label that reads as one line.
        for (const std::string_view key :
             {"length", "recorded", "mod", "expansions", "mutators", "file", "kept-until"})
            OA_CHECK(fixture::named(list, "library.fact." + std::string(key)) != nullptr);
        const kit::Control* recorded = fixture::named(list, "library.fact.recorded");
        OA_CHECK(
            recorded != nullptr &&
            recorded->text.find("Open Annihilation 0.9.1") != std::string::npos
        );
    }
}

/// A replay that names its mod only by a missing mod's name, as a `.tad`'s
/// note does, shows that name as its Mod. A name with no space in it that is
/// wider than three of the fact's lines, as a 64-byte one is in the modern
/// look, wraps over every line it takes and is never cut.
void replays_card_long_mod_name_whole() {
    const std::string name(512, 'R');
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const std::string on = named.name + " long mod name";
        lib::Library library = fixture::replay_library();
        lib::Inputs inputs = library.inputs;
        lib::ReplayRow row = fixture::replay_row(
            "default/needs-long.oademo", "Long Reach", "skirmish", 0, 12 * 60, {"Varn", "Kestrel"}
        );
        oa::data::replays::ContentGap gap;
        gap.kind = oa::data::replays::GapKind::mod_missing;
        gap.id = name;
        gap.name = name;
        gap.version = "2.8";
        gap.fetchable = true;
        row.gaps.push_back(std::move(gap));
        inputs.replays.rows.push_back(std::move(row));
        lib::refresh(library, std::move(inputs));
        lib::set_tab(library, lib::Tab::replays);
        lib::select_replay(library, "default/needs-long.oademo");
        lib::ScreenState state;
        state.replay_page = named.frame.size_class == kit::SizeClass::compact;
        const kit::DisplayList list = laid_out(library, state, named.frame);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), on);
        const kit::Control* mod = fixture::named(list, "library.fact.mod");
        OA_CHECK(mod != nullptr);
        if (mod == nullptr)
            continue;
        const kit::Rect& fact = mod->rect;
        std::string drawn;
        int32_t lines = 0;
        for (const kit::Item& item : list.items) {
            const kit::Rect& line = item.rect;
            if (item.role != kit::Role::text || item.colour != kit::colour::text ||
                line.x < fact.x || line.y < fact.y || line.x + line.width > fact.x + fact.width ||
                line.y + line.height > fact.y + fact.height)
                continue;
            drawn += item.text;
            ++lines;
        }
        OA_CHECK(lines > 3);
        if (drawn != name)
            std::fprintf(stderr, "%s: the Mod reads \"%s\"\n", on.c_str(), drawn.c_str());
        OA_CHECK(drawn == name);
    }
}

/// A row names two players each with a dot in front of the name, in a ring of
/// light that shows a dark colour on the dark row; a damaged replay's card is
/// titled by its file's name and says its two sentences apart; an imported
/// replay's card offers no Keep; and the section says it reads while it does.
void replays_rows_and_cards_say_what_they_hold() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Frame& frame = named.frame;
        const bool compact = frame.size_class == kit::SizeClass::compact;
        const std::string on = named.name + " replay words";
        lib::Library library = fixture::replay_library();
        lib::ScreenState state;
        kit::DisplayList list = laid_out(library, state, frame);
        const kit::Control* row = fixture::named(list, "library.row.replay.1");
        OA_CHECK(row != nullptr);
        if (row != nullptr) {
            // Inside the row: two dots' squares (each a disc and a ring), each
            // before its own name.
            std::vector<kit::Rect> dots;
            kit::Rect varn{};
            kit::Rect kestrel{};
            for (const kit::Item& item : list.items) {
                const bool inside =
                    item.rect.x >= row->rect.x && item.rect.y >= row->rect.y &&
                    item.rect.x + item.rect.width <= row->rect.x + row->rect.width &&
                    item.rect.y + item.rect.height <= row->rect.y + row->rect.height;
                if (!inside)
                    continue;
                if (item.role == kit::Role::text && item.text == "Varn")
                    varn = item.rect;
                else if (item.role == kit::Role::text && item.text == "Kestrel")
                    kestrel = item.rect;
                else if (
                    item.role == kit::Role::picture && item.rect.width == item.rect.height &&
                    item.rect.width < row->rect.height / 2
                )
                    dots.push_back(item.rect);
            }
            OA_CHECK(dots.size() == 4 && varn.width > 0 && kestrel.width > 0);
            if (dots.size() == 4 && varn.width > 0 && kestrel.width > 0) {
                // The disc, then its ring over it, the same square.
                OA_CHECK(dots[0].x == dots[1].x && dots[2].x == dots[3].x);
                OA_CHECK(dots[0].x + dots[0].width <= varn.x);
                OA_CHECK(
                    dots[2].x >= varn.x + varn.width && dots[2].x + dots[2].width <= kestrel.x
                );
            }
        }
        // A damaged replay: its file's name titles the card, in two sentences.
        lib::select_replay(library, "default/broken.oademo");
        state.replay_page = compact;
        list = laid_out(library, state, frame);
        const kit::Control* note = fixture::named(list, "library.note");
        OA_CHECK(
            note != nullptr &&
            note->text == "This replay cannot be watched. This file is not a replay."
        );
        bool titled = false;
        bool pathed = false;
        for (const kit::Item& item : list.items) {
            titled = titled || (item.role == kit::Role::text && item.text == "broken.oademo");
            pathed = pathed || item.text == "default/broken.oademo";
        }
        OA_CHECK(titled && !pathed);
        const kit::Control* watch = fixture::named(list, "library.action.watch");
        OA_CHECK(watch != nullptr && !watch->enabled);
        // An imported replay is kept already: no Keep.
        lib::select_replay(library, "Imported/anteer.tad");
        list = laid_out(library, state, frame);
        OA_CHECK(fixture::named(list, "library.action.keep") == nullptr);
        OA_CHECK(fixture::named(list, "library.action.watch") != nullptr);
        OA_CHECK(fixture::named(list, "library.action.open-folder") != nullptr);
        // The section that reads says so, in the section and in the footer.
        lib::Library reading = fixture::replay_library(true, false);
        reading.inputs.replays.reading = true;
        lib::refresh(reading, reading.inputs);
        const kit::DisplayList waiting = laid_out(reading, {}, frame);
        const kit::Control* body = fixture::named(waiting, "library.status");
        const kit::Control* foot = fixture::named(waiting, "library.replays.status");
        OA_CHECK(body != nullptr && body->text == "Reading the replays…");
        OA_CHECK(foot != nullptr && foot->text == "Reading the replays…");
    }
}

/// The face Export is drawn with.
///
/// @param list the display list
/// @param name the button's name
/// @return the face; plain when the button is not drawn
kit::ButtonStyle export_button_style(const kit::DisplayList& list, std::string_view name) {
    const kit::Control* button = fixture::named(list, name);
    if (button == nullptr)
        return kit::ButtonStyle::plain;
    for (const kit::Item& item : list.items) {
        if (item.role != kit::Role::button || item.control != button->id)
            continue;
        if (const auto* look = std::get_if<kit::ButtonLook>(&item.look))
            return look->style;
    }
    return kit::ButtonStyle::plain;
}

/// Lays Export out at every size class and the picture sizes, in each state
/// the dialog has: a `.oademo`, a `.tad` with all four warnings, the chooser,
/// a file still being measured, exporting, done, a problem and nothing
/// selected. Nothing of it leaves the window, two of its controls do not
/// share a press, and no warning, description or format caption is cut.
void export_dialog_lays_out() {
    const auto picture = [](const std::string& name, int32_t width, int32_t height) {
        kit::Viewport viewport;
        viewport.width = width;
        viewport.height = height;
        viewport.scale_percent = 100;
        return fixture::NamedFrame{name, kit::frame_of(viewport)};
    };
    std::vector<fixture::NamedFrame> frames = fixture::frames();
    frames.push_back(picture("960x540", 960, 540));
    frames.push_back(picture("1280x720", 1280, 720));
    const auto ready_file = [] {
        lib::ExportFile file;
        file.path = "default/show-down.oademo";
        file.title = "Show Down";
        file.oademo_bytes = 492U * 1024U;
        file.tad_bytes = 600U * 1024U;
        file.tad_without_bytes = 500U * 1024U;
        file.ready = true;
        return file;
    };
    for (const fixture::NamedFrame& named : frames) {
        const kit::Point window = lib::window_size(named.frame);
        const auto check = [&](const lib::Library& library, std::string_view state) {
            const kit::DisplayList list = laid_out(library, {}, named.frame);
            const std::string where = named.name + " export " + std::string(state);
            OA_EXPECT_NONE(fixture::outside_window(list, window), where);
            OA_EXPECT_NONE(meeting_controls(list), where);
            OA_EXPECT_NONE(order_problems(list), where);
            OA_EXPECT_NONE(name_problems(list), where);
            OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), where);
            return list;
        };
        lib::Library library = fixture::replay_library();
        lib::ExportOffer offer;
        offer.folder = "/home/player/Downloads";
        offer.folder_label = "Downloads";
        offer.folder_is_downloads = true;
        offer.files.push_back(ready_file());
        lib::open_export(library, offer);
        kit::DisplayList list = check(library, "oademo");
        const kit::Control* oademo = fixture::named(list, "library.export.format.oademo");
        const kit::Control* tad = fixture::named(list, "library.export.format.tad");
        OA_CHECK(oademo != nullptr && oademo->text.find("(.oademo)") != std::string::npos);
        OA_CHECK(tad != nullptr && tad->text.find("(.tad)") != std::string::npos);
        const kit::Control* confirm = fixture::named(list, "library.export.export");
        OA_CHECK(confirm != nullptr && confirm->enabled);
        OA_CHECK(export_button_style(list, "library.export.export") == kit::ButtonStyle::accent);

        // A game with one kind of file names it, and nothing about a `.tad` shows.
        lib::ExportOffer own = offer;
        constexpr lib::ExportKind own_kind[]{{lib::ExportFormat::oademo, ".tkd"}};
        own.kinds = own_kind;
        lib::open_export(library, own);
        lib::set_export_format(library, lib::ExportFormat::tad);
        list = check(library, "one-kind");
        const kit::Control* kind = fixture::named(list, "library.export.format");
        OA_CHECK(kind != nullptr && kind->text == "Open Annihilation replay (.tkd) · 492 KB");
        OA_CHECK(fixture::named(list, "library.export.format.oademo") == nullptr);
        OA_CHECK(fixture::named(list, "library.export.format.tad") == nullptr);
        OA_CHECK(fixture::named(list, "library.export.oa-sectors") == nullptr);
        confirm = fixture::named(list, "library.export.export");
        OA_CHECK(confirm != nullptr && confirm->enabled);
        lib::set_export_progress(library, 0, 1);
        lib::set_export_byte_progress(library, 310U * 1024U, 492U * 1024U, false);
        list = check(library, "one-kind-writing");
        const kit::Control* writing = fixture::named(list, "library.export.note");
        OA_CHECK(writing != nullptr && writing->text.find("Show Down.tkd") != std::string::npos);

        lib::ExportFile warned = ready_file();
        warned.names_cut = true;
        warned.status_cut = true;
        warned.wide_records = true;
        warned.mutators = true;
        warned.mutator_ids.push_back("ridge");
        offer.files.clear();
        offer.files.push_back(std::move(warned));
        lib::open_export(library, offer);
        lib::set_export_format(library, lib::ExportFormat::tad);
        list = check(library, "tad");
        int warnings = 0;
        for (const kit::Control& control : list.controls)
            if (starts(control.name, "library.export.warning."))
                ++warnings;
        if (named.name == "640x480") {
            OA_CHECK(warnings >= 1);
            if (warnings < 4) {
                OA_CHECK(fixture::named(list, "library.export.warnings.more") != nullptr);
                OA_CHECK(fixture::named(list, "library.export.more") == nullptr);
            }
        } else {
            OA_CHECK(warnings == 4);
        }
        OA_CHECK(fixture::named(list, "library.export.warning.0") != nullptr);

        if (named.name == "640x480") {
            lib::ExportFile crowded = ready_file();
            crowded.title = "Show Down, a very long map name that goes on past sixty-three letters";
            crowded.names_cut = true;
            crowded.status_cut = true;
            crowded.wide_records = true;
            crowded.mutators = true;
            crowded.mutator_ids.push_back("ridge");
            offer.files.clear();
            offer.files.push_back(std::move(crowded));
            lib::open_export(library, offer);
            lib::set_export_format(library, lib::ExportFormat::tad);
            list = check(library, "tad-crowded");
            const kit::Control* foot_cancel = fixture::named(list, "library.export.cancel");
            const kit::Control* foot_export = fixture::named(list, "library.export.export");
            OA_CHECK(foot_cancel != nullptr && foot_export != nullptr);
            const int32_t foot = std::min(foot_cancel->rect.y, foot_export->rect.y);
            int crowded_warnings = 0;
            for (const kit::Control& control : list.controls) {
                if (!starts(control.name, "library.export."))
                    continue;
                if (control.name == "library.export.block" ||
                    control.name == "library.export.cancel" ||
                    control.name == "library.export.export")
                    continue;
                const kit::Rect area = fixture::press_area(control);
                if (!fixture::has_room(area))
                    continue;
                OA_CHECK(area.y + area.height < foot);
                if (starts(control.name, "library.export.warning."))
                    ++crowded_warnings;
            }
            OA_CHECK(crowded_warnings >= 1);
            if (crowded_warnings < 4) {
                OA_CHECK(fixture::named(list, "library.export.warnings.more") != nullptr);
                OA_CHECK(fixture::named(list, "library.export.more") == nullptr);
            }
            OA_CHECK(fixture::named(list, "library.export.choose") != nullptr);
            OA_CHECK(fixture::named(list, "library.export.where") != nullptr);
        }

        lib::ExportFolder desktop;
        desktop.name = "Desktop";
        lib::ExportFolder documents;
        documents.name = "Documents";
        lib::ExportFolder downloads;
        downloads.name = "Downloads";
        downloads.path = "/home/player/Downloads";
        lib::open_export_browse(
            library,
            "/home/player",
            {std::move(desktop), std::move(documents), std::move(downloads)}
        );
        static_cast<void>(check(library, "chooser"));
        OA_CHECK(
            fixture::named(laid_out(library, {}, named.frame), "library.export.folder.downloads") !=
            nullptr
        );
        lib::close_export_browse(library);

        offer.files.clear();
        lib::ExportFile measuring = ready_file();
        measuring.ready = false;
        offer.files.push_back(std::move(measuring));
        lib::open_export(library, offer);
        list = check(library, "measuring");
        const kit::Control* measuring_choice = fixture::named(list, "library.export.format.oademo");
        OA_CHECK(
            measuring_choice != nullptr &&
            measuring_choice->text.find("Measuring") != std::string::npos
        );
        const kit::Control* measuring_export = fixture::named(list, "library.export.export");
        OA_CHECK(measuring_export != nullptr && !measuring_export->enabled);
        OA_CHECK(export_button_style(list, "library.export.export") == kit::ButtonStyle::plain);

        offer.files.clear();
        offer.files.push_back(ready_file());
        lib::open_export(library, offer);
        lib::set_export_progress(library, 0, 1);
        lib::set_export_byte_progress(library, 310U * 1024U, 500U * 1024U, true);
        static_cast<void>(check(library, "exporting"));

        lib::finish_export(library);
        static_cast<void>(check(library, "done"));
        OA_CHECK(
            fixture::named(laid_out(library, {}, named.frame), "library.export.show-folder") !=
            nullptr
        );

        lib::open_export(library, offer);
        lib::fail_export(library, "There is no room in Downloads.");
        list = check(library, "problem");
        const kit::Control* note = fixture::named(list, "library.export.note");
        OA_CHECK(note != nullptr && note->text.find("no room") != std::string::npos);
        const kit::Control* choose = fixture::named(list, "library.export.choose");
        const kit::Control* problem_export = fixture::named(list, "library.export.export");
        OA_CHECK(choose != nullptr && choose->enabled);
        OA_CHECK(problem_export != nullptr && !problem_export->enabled);
        OA_CHECK(export_button_style(list, "library.export.export") == kit::ButtonStyle::plain);

        offer.files.clear();
        lib::open_export(library, offer);
        list = check(library, "empty");
        const kit::Control* empty_export = fixture::named(list, "library.export.export");
        OA_CHECK(empty_export != nullptr && !empty_export->enabled);
        OA_CHECK(export_button_style(list, "library.export.export") == kit::ButtonStyle::plain);
        lib::close_export(library);
    }
}

/// A mutator id of 64 bytes, one word, legal for a package key.
constexpr std::string_view kLongMutatorId =
    "aaaa-bbbb-cccc-dddd-eeee-ffff-gggg-hhhh-iiii-jjjj-kkkk-llll-mmmm";
static_assert(kLongMutatorId.size() == 64);

/// The export form's words in one language. The view a lookup returns points
/// at this map, or at the English pattern, both of which outlive the layout.
struct ExportTongue {
    std::map<std::string, std::string> words{};

    /// Returns the translation of an English pattern, or the pattern itself.
    ///
    /// @param context the tongue
    /// @param english the pattern
    /// @return the text to show
    static std::string_view lookup(void* context, std::string_view english) {
        const auto* tongue = static_cast<const ExportTongue*>(context);
        const auto found = tongue->words.find(std::string(english));
        if (found == tongue->words.end())
            return english;
        return found->second;
    }
};

/// Fills the tongue with the export sentences that change the form's height.
///
/// @param language en, de, fr, es or it
/// @return the tongue; English leaves every sentence as written
ExportTongue export_tongue(std::string_view language) {
    ExportTongue tongue;
    const auto put = [&](std::string_view english,
                         const char* de,
                         const char* fr,
                         const char* es,
                         const char* it) {
        const char* translation = nullptr;
        if (language == "de")
            translation = de;
        else if (language == "fr")
            translation = fr;
        else if (language == "es")
            translation = es;
        else if (language == "it")
            translation = it;
        if (translation != nullptr)
            tongue.words.emplace(std::string(english), translation);
    };
    put(lib::words::export_title,
        "{name} exportieren",
        "Exporter {name}",
        "Exportar {name}",
        "Esporta {name}");
    put(lib::words::export_oademo,
        "Open Annihilation-Replay (.oademo)",
        "Replay Open Annihilation (.oademo)",
        "Repetición de Open Annihilation (.oademo)",
        "Replay di Open Annihilation (.oademo)");
    put(lib::words::export_recommended, "Empfohlen", "Recommandé", "Recomendado", "Consigliato");
    put(lib::words::export_oademo_about,
        "Alles, was du brauchst, um es anzusehen: die Aufnahme und das Spiel, die Mod und die "
        "Karte, die es braucht",
        "Tout ce qu'il faut pour le regarder : l'enregistrement, et le jeu, le mod et la carte "
        "dont il a besoin",
        "Todo lo que necesitas para verla: la grabación, y el juego, el mod y el mapa que "
        "necesita",
        "Tutto quello che ti serve per guardarlo: la registrazione, e il gioco, la mod e la "
        "mappa che gli servono");
    put(lib::words::export_tad_about,
        "Für TA Demo Recorder und andere Abspieler",
        "Pour TA Demo Recorder et les autres lecteurs",
        "Para TA Demo Recorder y otros reproductores",
        "Per TA Demo Recorder e gli altri lettori");
    put(lib::words::export_include,
        "Was enthalten sein soll",
        "Ce qu'il faut inclure",
        "Qué incluir",
        "Cosa includere");
    put(lib::words::export_oa_sectors,
        "Was nur Open Annihilation liest",
        "Ce que seul Open Annihilation lit",
        "Lo que solo Open Annihilation lee",
        "Quello che legge solo Open Annihilation");
    put(lib::words::export_compatibility,
        "Kompatibilität",
        "Compatibilité",
        "Compatibilidad",
        "Compatibilità");
    put(lib::words::export_mutator,
        "Es wurde mit dem Mutator {name} gespielt. Andere Abspieler können ihn nicht anwenden, "
        "also halten die Kommandanten vielleicht nicht so lange durch wie damals.",
        "Elle a été jouée avec le mutateur {name}. Les autres lecteurs ne peuvent pas "
        "l'appliquer, alors les commandants peuvent ne pas tenir comme ils l'ont fait.",
        "Se jugó con el mutador {name}. Otros reproductores no pueden aplicarlo, así que los "
        "comandantes pueden no durar como lo hicieron.",
        "È stata giocata con il mutatore {name}. Gli altri lettori non possono applicarlo, "
        "quindi i comandanti possono non durare come allora.");
    put(lib::words::export_mutators,
        "Es wurde mit Mutatoren gespielt. Andere Abspieler können sie nicht anwenden, also "
        "halten die Kommandanten vielleicht nicht so lange durch wie damals.",
        "Elle a été jouée avec des mutateurs. Les autres lecteurs ne peuvent pas les appliquer, "
        "alors les commandants peuvent ne pas tenir comme ils l'ont fait.",
        "Se jugó con mutadores. Otros reproductores no pueden aplicarlos, así que los "
        "comandantes pueden no durar como lo hicieron.",
        "È stata giocata con dei mutatori. Gli altri lettori non possono applicarli, quindi i "
        "comandanti possono non durare come allora.");
    put(lib::words::export_wide,
        "Andere Abspieler bleiben beim ersten der breiten Waffen-Einträge dieser Mod stehen.",
        "Les autres lecteurs s'arrêtent au premier des longs enregistrements d'arme de ce mod.",
        "Otros reproductores se detienen en el primero de los registros de arma anchos de este "
        "mod.",
        "Gli altri lettori si fermano al primo dei record di arma larghi di questa mod.");
    put(lib::words::export_names,
        "Namen, die länger als 63 Buchstaben sind, werden abgeschnitten.",
        "Les noms de plus de 63 lettres sont coupés.",
        "Los nombres de más de 63 letras se cortan.",
        "I nomi più lunghi di 63 lettere vengono tagliati.");
    put(lib::words::export_status,
        "Der Status eines Spielers wird auf 512 Bytes gekürzt.",
        "L'état d'un joueur est coupé à 512 octets.",
        "El estado de un jugador se corta a 512 bytes.",
        "Lo stato di un giocatore viene tagliato a 512 byte.");
    put(lib::words::export_more_warnings,
        "Weitere Warnungen",
        "Plus d'avertissements",
        "Más avisos",
        "Altri avvisi");
    put(lib::words::export_previous_warnings,
        "Vorherige Warnungen",
        "Avertissements précédents",
        "Avisos anteriores",
        "Avvisi precedenti");
    put(lib::words::use_where, "Wo", "Où", "Dónde", "Dove");
    put(lib::words::export_choose, "Wählen…", "Choisir…", "Elegir…", "Scegli…");
    put(lib::words::export_confirm, "Exportieren", "Exporter", "Exportar", "Esporta");
    put(lib::words::action_cancel, "Abbrechen", "Annuler", "Cancelar", "Annulla");
    return tongue;
}

/// The warning controls on one page, in the order they are drawn.
///
/// @param list the display list
/// @return each warning's name
std::vector<std::string> export_warning_names(const kit::DisplayList& list) {
    std::vector<std::string> names;
    for (const kit::Control& control : list.controls)
        if (starts(control.name, "library.export.warning."))
            names.push_back(control.name);
    return names;
}

/// The warning number at the end of a control's name.
///
/// @param name the control's name
/// @return the number, or -1 when the name has none
int export_warning_place(std::string_view name) {
    constexpr std::string_view prefix = "library.export.warning.";
    int place = 0;
    bool digits = false;
    for (std::size_t at = prefix.size(); at < name.size(); ++at) {
        const char digit = name[at];
        if (digit < '0' || digit > '9')
            break;
        digits = true;
        place = place * 10 + (digit - '0');
    }
    return digits ? place : -1;
}

/// Lays one `.tad` page out and checks it stays inside the window.
///
/// @param library the model
/// @param frame the frame
/// @param where the case
/// @return the display list
kit::DisplayList
laid_export_page(const lib::Library& library, const kit::Frame& frame, const std::string& where) {
    const kit::DisplayList list = laid_out(library, {}, frame);
    const kit::Point window = lib::window_size(frame);
    OA_EXPECT_NONE(fixture::outside_window(list, window), where);
    OA_EXPECT_NONE(meeting_controls(list), where);
    OA_EXPECT_NONE(order_problems(list), where);
    OA_EXPECT_NONE(name_problems(list), where);
    OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), where);
    const kit::Control* foot_cancel = fixture::named(list, "library.export.cancel");
    const kit::Control* foot_export = fixture::named(list, "library.export.export");
    OA_CHECK(foot_cancel != nullptr && foot_export != nullptr);
    if (foot_cancel != nullptr && foot_export != nullptr) {
        const int32_t foot = std::min(foot_cancel->rect.y, foot_export->rect.y);
        for (const kit::Control& control : list.controls) {
            if (!starts(control.name, "library.export.") ||
                control.name == "library.export.block" || control.name == "library.export.cancel" ||
                control.name == "library.export.export")
                continue;
            const kit::Rect area = fixture::press_area(control);
            if (!fixture::has_room(area))
                continue;
            OA_CHECK(area.y + area.height < foot);
        }
    }
    OA_CHECK(fixture::named(list, "library.export.more") == nullptr);
    return list;
}

/// Walks the warning pages. Each warning is on one page, the pages are whole
/// sets, and More and Previous visit them in order.
///
/// @param[in,out] library the model, with the dialog open on a `.tad`
/// @param frame the frame
/// @param where the case
void expect_export_warning_pages(
    lib::Library& library, const kit::Frame& frame, std::string_view where
) {
    std::vector<std::vector<std::string>> pages;
    bool ended = false;
    for (int guard = 0; guard < 8; ++guard) {
        const std::string page_where = std::string(where) + " page " + std::to_string(guard);
        const kit::DisplayList list = laid_export_page(library, frame, page_where);
        const std::vector<std::string> names = export_warning_names(list);
        OA_CHECK(!names.empty());
        if (guard == 0) {
            const kit::Control* first = fixture::named(list, "library.export.warning.0");
            OA_CHECK(first != nullptr && first->text.find(kLongMutatorId) != std::string::npos);
        }
        for (std::size_t at = 1; at < names.size(); ++at)
            OA_CHECK(export_warning_place(names[at]) == export_warning_place(names[at - 1]) + 1);
        pages.push_back(names);
        if (fixture::named(list, "library.export.warnings.more") == nullptr) {
            ended = true;
            break;
        }
        const std::size_t before = library.export_dialog.warning_first;
        lib::scroll_export_warnings(library.export_dialog, 1);
        OA_CHECK(library.export_dialog.warning_first != before);
    }
    OA_CHECK(ended);
    std::vector<int> seen;
    for (const std::vector<std::string>& page : pages) {
        OA_CHECK(!page.empty());
        const int front = export_warning_place(page.front());
        if (!seen.empty())
            OA_CHECK(front == seen.back() + 1);
        for (const std::string& name : page)
            seen.push_back(export_warning_place(name));
    }
    OA_CHECK(seen.size() == 4);
    for (int place = 0; place < 4; ++place)
        OA_CHECK(seen[static_cast<std::size_t>(place)] == place);

    for (std::size_t back = pages.size(); back-- > 1;) {
        lib::scroll_export_warnings(library.export_dialog, -1);
        const std::string page_where = std::string(where) + " back " + std::to_string(back);
        const kit::DisplayList list = laid_export_page(library, frame, page_where);
        OA_CHECK(export_warning_names(list) == pages[back - 1]);
    }
}

/// Opens a `.tad` of one replay with all four warnings and the long mutator id.
///
/// @param[in,out] library the model
void open_long_mutator_export(lib::Library& library) {
    lib::ExportFile file;
    file.path = "default/show-down.oademo";
    file.title = "Show Down, a very long map name that goes on past sixty-three letters";
    file.oademo_bytes = 492U * 1024U;
    file.tad_bytes = 600U * 1024U;
    file.tad_without_bytes = 500U * 1024U;
    file.ready = true;
    file.names_cut = true;
    file.status_cut = true;
    file.wide_records = true;
    file.mutators = true;
    file.mutator_ids.emplace_back(kLongMutatorId);
    lib::ExportOffer offer;
    offer.folder = "/home/player/Downloads";
    offer.folder_label = "Downloads";
    offer.folder_is_downloads = true;
    offer.files.push_back(std::move(file));
    lib::open_export(library, std::move(offer));
    lib::set_export_format(library, lib::ExportFormat::tad);
}

/// At 640×480, in each built-in language, a 64-byte mutator id still shows a
/// warning, and the pager moves by whole sets. The synthetic face is narrower
/// than the game's, so a second case pads the mutator sentence until the page
/// has to cut it.
void export_long_mutator_pages() {
    const std::vector<fixture::NamedFrame> frames = fixture::frames();
    const fixture::NamedFrame* compact = nullptr;
    for (const fixture::NamedFrame& named : frames)
        if (named.name == "640x480")
            compact = &named;
    OA_CHECK(compact != nullptr);
    if (compact == nullptr)
        return;
    for (const char* language : {"en", "de", "fr", "es", "it"}) {
        ExportTongue tongue = export_tongue(language);
        lib::Library library = fixture::replay_library();
        library.text.context = &tongue;
        library.text.shown = &ExportTongue::lookup;
        open_long_mutator_export(library);
        expect_export_warning_pages(library, compact->frame, std::string(language) + " long id");
        lib::close_export(library);
    }

    // The mutator sentence, then enough words that it is taller than the page.
    struct TallTongue {
        std::string mutator{};

        static std::string_view lookup(void* context, std::string_view english) {
            const auto* tongue = static_cast<const TallTongue*>(context);
            if (english == lib::words::export_mutator)
                return tongue->mutator;
            return english;
        }
    };

    TallTongue tall;
    tall.mutator = std::string(lib::words::export_mutator);
    for (int repeat = 0; repeat < 400; ++repeat)
        tall.mutator += " word";
    lib::Library library = fixture::replay_library();
    library.text.context = &tall;
    library.text.shown = &TallTongue::lookup;
    open_long_mutator_export(library);

    // The cut warning ends with the kit's ellipsis, as its other cuts do, and
    // its label still reads the whole sentence.
    const kit::DisplayList cut_page = laid_export_page(library, compact->frame, "tall warning cut");
    const kit::Control* cut_warning = fixture::named(cut_page, "library.export.warning.0");
    OA_CHECK(cut_warning != nullptr);
    if (cut_warning != nullptr) {
        OA_CHECK(cut_warning->text.ends_with(" word"));
        const kit::Rect box = cut_warning->rect;
        const kit::Item* last_line = nullptr;
        std::size_t lines = 0;
        for (const kit::Item& item : cut_page.items) {
            if (item.role != kit::Role::text || item.rect.x != box.x || item.rect.y < box.y ||
                item.rect.y + item.rect.height > box.y + box.height)
                continue;
            ++lines;
            last_line = &item;
        }
        OA_CHECK(lines >= 1 && last_line != nullptr);
        if (last_line != nullptr)
            OA_CHECK(last_line->text.ends_with("...") || last_line->text.ends_with("\xE2\x80\xA6"));
    }

    expect_export_warning_pages(library, compact->frame, "tall warning");
    lib::close_export(library);
}

/// The card's button captions in one language. The note stays English.
void fill_card_tongue(ExportTongue& tongue, std::string_view language) {
    const auto put = [&](std::string_view english, const char* de) {
        if (language == "de")
            tongue.words.emplace(std::string(english), de);
    };
    put(lib::words::action_watch, "Ansehen");
    put(lib::words::action_export, "Exportieren");
    put(lib::words::action_keep, "Behalten");
    put(lib::words::action_delete_replay, "Replay löschen");
    put(lib::words::action_open_folder, "Ordner öffnen");
    put(lib::words::action_open_shared, "Auf Core Prime öffnen");
    put(lib::words::action_share_own, "Meine eigene Aufnahme teilen");
    put(lib::words::replay_won, "Gewonnen");
    put(lib::words::replay_lost, "Verloren");
    put(lib::words::replay_kills_many, "{kills} Abschüsse");
    put(lib::words::replay_losses_many, "{losses} Verluste");
    put(lib::words::replay_fact_length, "Länge");
    put(lib::words::replay_fact_recorded, "Aufgenommen");
}

/// The sign-in and share questions' words in one language. Unlisted words stay English.
void fill_account_tongue(ExportTongue& tongue, std::string_view language) {
    const auto put = [&](std::string_view english,
                         const char* de,
                         const char* fr,
                         const char* es,
                         const char* it) {
        const char* translation = nullptr;
        if (language == "de")
            translation = de;
        else if (language == "fr")
            translation = fr;
        else if (language == "es")
            translation = es;
        else if (language == "it")
            translation = it;
        if (translation != nullptr)
            tongue.words.emplace(std::string(english), translation);
    };
    put(lib::words::action_cancel, "Abbrechen", "Annuler", "Cancelar", "Annulla");
    put(lib::words::action_sign_in, "Anmelden", "Connexion", "Entrar", "Entra");
    put(lib::words::sign_in_title,
        "Bei Core Prime anmelden",
        "Connexion à Core Prime",
        "Entrar en Core Prime",
        "Entra in Core Prime");
    put(lib::words::sign_in_handle, "Name", "Pseudo", "Usuario", "Nome");
    put(lib::words::sign_in_password, "Passwort", "Mot de passe", "Contraseña", "Password");
    put(lib::words::sign_in_forgot,
        "Vergessen? Setz es auf coreprime.net/forgot zurück",
        "Oublié ? Réinitialise-le sur coreprime.net/forgot",
        "¿Lo olvidaste? Restablécelo en coreprime.net/forgot",
        "Dimenticata? Reimpostala su coreprime.net/forgot");
    put(lib::words::sign_in_busy, "Anmeldung…", "Connexion…", "Entrando…", "Accesso…");
    put(lib::words::share_title,
        "Auf Core Prime teilen",
        "Partager sur Core Prime",
        "Compartir en Core Prime",
        "Condividi su Core Prime");
    put(lib::words::share_title_label, "Titel", "Titre", "Título", "Titolo");
    put(lib::words::share_public, "Öffentlich", "Public", "Público", "Pubblico");
    put(lib::words::share_unlisted,
        "Nicht gelistet",
        "Non répertorié",
        "No listado",
        "Non in elenco");
    put(lib::words::share_confirm, "Teilen", "Partager", "Compartir", "Condividi");
    put(lib::words::share_busy, "Wird geteilt…", "Partage…", "Compartiendo…", "Condivisione…");
}

/// A card that shows nothing of Core Prime keeps the layout it had before
/// sharing: full buttons, and Length and Recorded after the players, even
/// when eight players with their result lines fill the pane and the card
/// scrolls to its facts. Compact shows the card on a page of its own.
void a_crowded_card_without_core_prime_keeps_its_layout() {
    const auto picture = [](const std::string& name, int32_t width, int32_t height) {
        kit::Viewport viewport;
        viewport.width = width;
        viewport.height = height;
        viewport.scale_percent = 100;
        return fixture::NamedFrame{name, kit::frame_of(viewport)};
    };
    std::vector<fixture::NamedFrame> frames = fixture::frames();
    frames.push_back(picture("960x540", 960, 540));
    frames.push_back(picture("1280x720", 1280, 720));
    const std::array<const char*, 8> names{
        "Varn", "Bex", "Morrow", "Sato", "Kestrel", "Halvard", "Tamsin", "Quill"
    };
    for (const fixture::NamedFrame& named : frames) {
        if (named.frame.size_class == kit::SizeClass::compact)
            continue;
        lib::Library library = fixture::replay_library();
        lib::Inputs inputs = library.inputs;
        for (lib::ReplayRow& row : inputs.replays.rows) {
            if (row.replay.path != "default/coast.oademo")
                continue;
            row.replay.players.clear();
            row.standings.clear();
            for (std::size_t place = 0; place < names.size(); ++place) {
                oa::data::replays::Player player;
                player.number = static_cast<int32_t>(place + 1);
                player.name = names[place];
                player.colour = static_cast<int32_t>(place);
                player.side = place % 2 == 0 ? "arm" : "core";
                player.kind = "human";
                row.replay.players.push_back(std::move(player));
                lib::PlayerStanding standing;
                standing.known = true;
                standing.result = place == 0 ? lib::RecordedResult::won : lib::RecordedResult::lost;
                standing.kills = 12;
                standing.losses = 3;
                row.standings.push_back(standing);
            }
            row.length_ticks = 42965;
            row.recorded = lib::RecordedResult::won;
        }
        lib::refresh(library, std::move(inputs));
        lib::set_tab(library, lib::Tab::replays);
        lib::select_replay(library, "default/coast.oademo");
        const kit::DisplayList list = laid_out(library, {}, named.frame);

        // The same frame's one-player card, which fits: its buttons are full.
        lib::Library roomy = fixture::replay_library();
        lib::select_replay(roomy, "default/campaign.oademo");
        const kit::DisplayList roomy_list = laid_out(roomy, {}, named.frame);

        const kit::Control* watch = fixture::named(list, "library.action.watch");
        const kit::Control* roomy_watch = fixture::named(roomy_list, "library.action.watch");
        const kit::Control* length = fixture::named(list, "library.fact.length");
        const kit::Item* last_player = nullptr;
        for (const kit::Item& item : list.items) {
            if (item.text == names.back())
                last_player = &item;
        }
        OA_CHECK(watch != nullptr && roomy_watch != nullptr);
        OA_CHECK(length != nullptr && last_player != nullptr);
        std::vector<std::string> problems;
        if (watch != nullptr && roomy_watch != nullptr &&
            watch->rect.height != roomy_watch->rect.height)
            problems.push_back(
                "Watch is " + std::to_string(watch->rect.height) + " high, not " +
                std::to_string(roomy_watch->rect.height)
            );
        if (length != nullptr && last_player != nullptr && length->rect.y <= last_player->rect.y)
            problems.push_back(
                "Length at " + std::to_string(length->rect.y) + " is above the last player at " +
                std::to_string(last_player->rect.y)
            );
        OA_EXPECT_NONE(problems, named.name + " eight players, nothing of Core Prime");
    }
}

/// A card that shows nothing of Core Prime draws its facts as it did before
/// sharing: a fact's line that meets the pane's edge is drawn, and the pane
/// cuts it, so every fact's label is in the display list at every height. A
/// signed-in card, which offers Share, leaves such a line out instead. The
/// card of a Regular frame and Compact's page are swept.
void a_card_without_core_prime_draws_the_lines_it_cuts() {
    const std::array<const char*, 8> names{
        "Varn", "Bex", "Morrow", "Sato", "Kestrel", "Halvard", "Tamsin", "Quill"
    };
    const auto crowded = [&](bool signed_in) {
        lib::Library library = fixture::replay_library();
        lib::Inputs inputs = library.inputs;
        inputs.replays.core_sign_in_secure = signed_in;
        inputs.replays.core_sign_in_offered = signed_in;
        inputs.replays.core_signed_in = signed_in;
        inputs.replays.core_handle = signed_in ? "nj" : "";
        for (lib::ReplayRow& row : inputs.replays.rows) {
            if (row.replay.path != "default/coast.oademo")
                continue;
            row.replay.players.clear();
            row.standings.clear();
            for (std::size_t place = 0; place < names.size(); ++place) {
                oa::data::replays::Player player;
                player.number = static_cast<int32_t>(place + 1);
                player.name = names[place];
                player.colour = static_cast<int32_t>(place);
                player.side = place % 2 == 0 ? "arm" : "core";
                player.kind = "human";
                row.replay.players.push_back(std::move(player));
            }
        }
        lib::refresh(library, std::move(inputs));
        lib::set_tab(library, lib::Tab::replays);
        lib::select_replay(library, "default/coast.oademo");
        return library;
    };
    const auto meets_edge = [](const kit::Item& item) {
        const kit::Rect& line = item.rect;
        const kit::Rect& clip = item.clip;
        const bool outside = line.x + line.width <= clip.x || clip.x + clip.width <= line.x ||
                             line.y + line.height <= clip.y || clip.y + clip.height <= line.y;
        const bool inside = line.x >= clip.x && line.y >= clip.y &&
                            line.x + line.width <= clip.x + clip.width &&
                            line.y + line.height <= clip.y + clip.height;
        return !outside && !inside;
    };
    for (const bool signed_in : {false, true}) {
        const lib::Library library = crowded(signed_in);
        const lib::ReplayRow* row = lib::selected_replay(library);
        OA_CHECK(row != nullptr);
        if (row == nullptr)
            continue;
        const std::vector<lib::ReplayFact> facts = lib::replay_facts(library, *row);
        OA_CHECK(facts.size() >= 3);
        bool offers_share = false;
        for (const lib::ReplayButton& button : lib::replay_buttons(library))
            offers_share = offers_share || button.action == lib::Action::share_replay;
        OA_CHECK(offers_share == signed_in);
        int32_t cut_drawn = 0;
        std::vector<std::string> problems;
        for (const bool compact : {false, true}) {
            lib::ScreenState state;
            state.replay_page = compact;
            for (int32_t height = 480; height >= 330; height -= 2) {
                const kit::Frame frame{
                    {0, 0, compact ? 640 : 720, height},
                    compact ? kit::SizeClass::compact : kit::SizeClass::regular,
                    100
                };
                const kit::DisplayList list = laid_out(library, state, frame);
                const std::string where = std::string(compact ? "compact" : "regular") + " " +
                                          std::to_string(height) +
                                          (signed_in ? " signed in" : " signed out");
                for (const lib::ReplayFact& fact : facts) {
                    const kit::Item* label = nullptr;
                    for (const kit::Item& item : list.items) {
                        if (item.role == kit::Role::text && item.text == fact.label)
                            label = &item;
                    }
                    if (signed_in) {
                        if (label != nullptr && meets_edge(*label))
                            problems.push_back(where + ": " + fact.label + " is drawn cut");
                        continue;
                    }
                    if (label == nullptr) {
                        problems.push_back(where + ": " + fact.label + " is not drawn");
                        continue;
                    }
                    if (meets_edge(*label))
                        ++cut_drawn;
                }
            }
        }
        OA_EXPECT_NONE(problems, signed_in ? "signed in" : "signed out");
        // The sweep reaches heights where the pane's edge cuts a fact's line.
        if (!signed_in)
            OA_CHECK(cut_drawn > 0);
    }
}

/// Both questions at every frame and language: nothing leaves the window, a
/// press lands on one control, and the words fit. While one is in flight the
/// question says so and Cancel still stops it. Sign in sits with the source
/// switch. A listed two-player battle keeps Length and Recorded whole, above
/// the first button, at 960×540, 1280×720 and 1920×1080, in English and
/// German. The header's day and length line is not those facts. 640×480
/// scrolls to them.
void account_questions_lay_out() {
    const auto picture = [](const std::string& name, int32_t width, int32_t height) {
        kit::Viewport viewport;
        viewport.width = width;
        viewport.height = height;
        viewport.scale_percent = 100;
        return fixture::NamedFrame{name, kit::frame_of(viewport)};
    };
    std::vector<fixture::NamedFrame> frames = fixture::frames();
    frames.push_back(picture("1280x720", 1280, 720));
    const auto check =
        [](const lib::Library& library, const kit::Frame& frame, const std::string& where) {
            const kit::DisplayList list = laid_out(library, {}, frame);
            const kit::Point window = lib::window_size(frame);
            OA_EXPECT_NONE(fixture::outside_window(list, window), where);
            OA_EXPECT_NONE(meeting_controls(list), where);
            OA_EXPECT_NONE(order_problems(list), where);
            OA_EXPECT_NONE(name_problems(list), where);
            OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), where);
            return list;
        };
    for (const char* language : {"en", "de", "fr", "es", "it"}) {
        ExportTongue tongue;
        fill_account_tongue(tongue, language);
        const bool english = std::string_view(language) == "en";
        const std::string signing = english
                                        ? std::string(lib::words::sign_in_busy)
                                        : tongue.words.at(std::string(lib::words::sign_in_busy));
        const std::string sharing = english ? std::string(lib::words::share_busy)
                                            : tongue.words.at(std::string(lib::words::share_busy));
        for (const fixture::NamedFrame& named : frames) {
            const std::string where = std::string(language) + " " + named.name;
            lib::Library library = fixture::replay_library();
            library.text.context = &tongue;
            library.text.shown = &ExportTongue::lookup;
            lib::set_tab(library, lib::Tab::replays);
            lib::open_sign_in(library);
            library.sign_in.handle = "nj";
            library.sign_in.password = "secret";
            kit::DisplayList list = check(library, named.frame, where + " sign-in");
            const kit::Control* handle = fixture::named(list, "library.sign-in.handle");
            const kit::Control* password = fixture::named(list, "library.sign-in.password");
            const kit::Control* submit = fixture::named(list, "library.sign-in.submit");
            const kit::Control* cancel = fixture::named(list, "library.sign-in.cancel");
            const kit::Control* note = fixture::named(list, "library.sign-in.note");
            OA_CHECK(handle != nullptr && password != nullptr);
            OA_CHECK(submit != nullptr && submit->enabled);
            OA_CHECK(cancel != nullptr && cancel->enabled);
            OA_CHECK(
                note != nullptr && note->text.find("coreprime.net/forgot") != std::string::npos
            );
            library.sign_in.busy = true;
            list = check(library, named.frame, where + " signing in");
            note = fixture::named(list, "library.sign-in.note");
            submit = fixture::named(list, "library.sign-in.submit");
            cancel = fixture::named(list, "library.sign-in.cancel");
            OA_CHECK(note != nullptr && note->text == signing);
            OA_CHECK(submit != nullptr && !submit->enabled);
            OA_CHECK(cancel != nullptr && cancel->enabled);
            lib::ScreenState state;
            const lib::ScreenResult stopped = click(library, state, list, "library.sign-in.cancel");
            OA_CHECK(stopped.action == lib::Action::cancel_sign_in);
            OA_CHECK(library.sign_in.open);

            lib::open_share_question(library, "default/show-down.oademo", "Show Down");
            OA_CHECK(library.share_question.open && !library.sign_in.open);
            list = check(library, named.frame, where + " share");
            const kit::Control* title = fixture::named(list, "library.share.title");
            const kit::Control* listed = fixture::named(list, "library.share.public");
            const kit::Control* unlisted = fixture::named(list, "library.share.unlisted");
            submit = fixture::named(list, "library.share.submit");
            cancel = fixture::named(list, "library.share.cancel");
            OA_CHECK(title != nullptr && listed != nullptr && unlisted != nullptr);
            OA_CHECK(submit != nullptr && submit->enabled);
            OA_CHECK(cancel != nullptr && cancel->enabled);
            library.share_question.busy = true;
            list = check(library, named.frame, where + " sharing");
            note = fixture::named(list, "library.share.note");
            submit = fixture::named(list, "library.share.submit");
            cancel = fixture::named(list, "library.share.cancel");
            OA_CHECK(note != nullptr && note->text == sharing);
            OA_CHECK(submit != nullptr && !submit->enabled);
            OA_CHECK(cancel != nullptr && cancel->enabled);
            const lib::ScreenResult share_stopped =
                click(library, state, list, "library.share.cancel");
            OA_CHECK(share_stopped.action == lib::Action::cancel_share);
            OA_CHECK(library.share_question.open);
            lib::close_share_question(library);
        }
    }

    const auto with_account = [](bool secure, bool signed_in) {
        lib::Library library = fixture::replay_library();
        lib::Inputs inputs = library.inputs;
        inputs.replays.core_sign_in_secure = secure;
        inputs.replays.core_sign_in_offered = secure;
        inputs.replays.core_signed_in = signed_in;
        inputs.replays.core_handle = signed_in ? "nj" : "";
        inputs.replays.core_battle = true;
        inputs.replays.core_listing = lib::CoreListing::listed;
        inputs.replays.core_listing_path = "default/show-down.oademo";
        inputs.replays.core_listing_id = "r1";
        inputs.replays.core_share_path = "default/show-down.oademo";
        inputs.replays.core_share_note = "Already on Core Prime";
        for (lib::ReplayRow& row : inputs.replays.rows) {
            if (row.replay.path != "default/show-down.oademo")
                continue;
            row.length_ticks = 42965;
            row.standings.resize(row.replay.players.size());
            if (row.standings.size() >= 2) {
                row.standings[0].result = lib::RecordedResult::won;
                row.standings[0].known = true;
                row.standings[0].kills = 41;
                row.standings[0].losses = 12;
                row.standings[1].result = lib::RecordedResult::lost;
                row.standings[1].known = true;
                row.standings[1].kills = 12;
                row.standings[1].losses = 41;
            }
            row.recorded = lib::RecordedResult::won;
        }
        lib::refresh(library, std::move(inputs));
        lib::set_tab(library, lib::Tab::replays);
        lib::select_replay(library, "default/show-down.oademo");
        return library;
    };
    for (const fixture::NamedFrame& named : frames) {
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        for (const lib::ReplaySource source :
             {lib::ReplaySource::computer, lib::ReplaySource::core_prime}) {
            lib::Library library = with_account(false, false);
            lib::set_replay_source(library, source);
            const kit::DisplayList list = check(library, named.frame, named.name + " needs tls");
            const kit::Control* secure = fixture::named(list, "library.replays.sign-in.secure");
            OA_CHECK(secure != nullptr && secure->text == lib::words::sign_in_needs_secure);
            OA_CHECK(fixture::named(list, "library.action.sign-in") == nullptr);
            OA_CHECK(fixture::named(list, "library.action.sign-out") == nullptr);
            const kit::Control* card_note = fixture::named(list, "library.note");
            if (card_note != nullptr)
                OA_CHECK(card_note->text.find("secure connection") == std::string::npos);
        }
        lib::Library offered = with_account(true, false);
        kit::DisplayList list = check(offered, named.frame, named.name + " sign in offered");
        const kit::Control* sign_in = fixture::named(list, "library.action.sign-in");
        const kit::Control* computer = fixture::named(list, "library.replays.source.computer");
        OA_CHECK(sign_in != nullptr && sign_in->focusable && computer != nullptr);
        if (sign_in != nullptr && computer != nullptr) {
            OA_CHECK(sign_in->rect.y >= computer->rect.y);
            OA_CHECK(sign_in->rect.y <= computer->rect.y + 2 * computer->rect.height);
            OA_CHECK(
                std::find(list.tab_order.begin(), list.tab_order.end(), sign_in->id) !=
                list.tab_order.end()
            );
        }
        OA_CHECK(fixture::named(list, "library.replays.sign-in.secure") == nullptr);

        lib::Library signed_in = with_account(true, true);
        lib::ScreenState state;
        state.replay_page = compact;
        list = laid_out(signed_in, state, named.frame);
        const kit::Point window = lib::window_size(named.frame);
        OA_EXPECT_NONE(fixture::outside_window(list, window), named.name + " listed card");
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " listed card");
        const kit::Control* sign_out = fixture::named(list, "library.action.sign-out");
        const kit::Control* watch = fixture::named(list, "library.action.watch");
        OA_CHECK(fixture::named(list, "library.action.sign-in") == nullptr);
        if (!compact) {
            computer = fixture::named(list, "library.replays.source.computer");
            OA_CHECK(sign_out != nullptr && computer != nullptr);
            if (sign_out != nullptr && computer != nullptr)
                OA_CHECK(sign_out->rect.y <= computer->rect.y + 2 * computer->rect.height);
            if (sign_out != nullptr && watch != nullptr)
                OA_CHECK(sign_out->rect.y + sign_out->rect.height <= watch->rect.y);
        }
        const kit::Control* note = fixture::named(list, "library.note");
        OA_CHECK(
            note != nullptr &&
            note->text.find("On Core Prime\nAlready on Core Prime") != std::string::npos
        );
        for (const kit::Item& item : list.items) {
            if (item.role != kit::Role::text)
                continue;
            OA_CHECK(item.text.find("On Core Prime Already") == std::string::npos);
        }
        // 1280×720 is the crowded card: Length and Recorded stay whole, above
        // the buttons. 640×480 is Compact's replay page, which scrolls; Length
        // is on screen, and Recorded comes into view at the foot.
        if (named.name == "1280x720" || named.name == "640x480") {
            const kit::Control* length = fixture::named(list, "library.fact.length");
            OA_CHECK(length != nullptr && in_view(*length));
        }
        if (named.name == "1280x720") {
            const kit::Control* recorded = fixture::named(list, "library.fact.recorded");
            OA_CHECK(recorded != nullptr && in_view(*recorded));
        }
        if (named.name == "640x480") {
            lib::ScreenState scrolled = state;
            scrolled.details_scroll = 1 << 20;
            const kit::DisplayList foot = laid_out(signed_in, scrolled, named.frame);
            OA_EXPECT_NONE(fixture::outside_window(foot, window), named.name + " scrolled facts");
            OA_EXPECT_NONE(
                fixture::texts_not_fitting(foot, fonts()), named.name + " scrolled facts"
            );
            const kit::Control* recorded = fixture::named(foot, "library.fact.recorded");
            OA_CHECK(recorded != nullptr && in_view(*recorded));
        }
    }

    // The header line is not a substitute: both facts stay whole and above
    // Watch, with two players and their result lines, in English and German.
    // The game lays the Library out in the 4:3 frame its window holds, in
    // the window's class: a 960×540 window is a Regular 720×540 frame, and
    // 1280×720 a Large 960×720 one.
    const fixture::NamedFrame card_frames[] = {
        picture("960x540", 960, 540),
        picture("1280x720", 1280, 720),
        picture("1920x1080", 1920, 1080),
        {"regular 720x540", {{0, 0, 720, 540}, kit::SizeClass::regular, 100}},
        {"large 960x720", {{0, 0, 960, 720}, kit::SizeClass::large, 100}},
    };
    for (const char* language : {"en", "de"}) {
        ExportTongue tongue;
        fill_card_tongue(tongue, language);
        for (const fixture::NamedFrame& named : card_frames) {
            for (const bool caution : {true, false}) {
                lib::Library signed_in = with_account(true, true);
                // A listed battle's caution sits on the card. Length and Recorded
                // stay whole above Watch with that caution, and without it, as
                // the launch check's own battle shows only On Core Prime.
                for (lib::ReplayRow& row : signed_in.inputs.replays.rows) {
                    if (row.replay.path != "default/show-down.oademo" || !caution)
                        continue;
                    oa::data::replays::ContentGap gap;
                    gap.kind = oa::data::replays::GapKind::mod_missing;
                    gap.name = "Ridge";
                    gap.version = "0.4.0";
                    gap.revision = 1;
                    row.gaps.push_back(std::move(gap));
                }
                if (!caution) {
                    lib::Inputs inputs = signed_in.inputs;
                    inputs.replays.core_share_path.clear();
                    inputs.replays.core_share_note.clear();
                    lib::refresh(signed_in, std::move(inputs));
                    lib::select_replay(signed_in, "default/show-down.oademo");
                }
                signed_in.text.context = &tongue;
                signed_in.text.shown = &ExportTongue::lookup;
                const std::string where = std::string(language) + " " + named.name +
                                          " two players" + (caution ? " with a caution" : "");
                const kit::DisplayList list = check(signed_in, named.frame, where);
                const kit::Control* length = fixture::named(list, "library.fact.length");
                const kit::Control* recorded = fixture::named(list, "library.fact.recorded");
                const kit::Control* watch = fixture::named(list, "library.action.watch");
                OA_CHECK(length != nullptr && in_view(*length) && length->rect.height >= 12);
                OA_CHECK(recorded != nullptr && in_view(*recorded) && recorded->rect.height >= 12);
                OA_CHECK(watch != nullptr);
                if (length != nullptr && watch != nullptr)
                    OA_CHECK(length->rect.y + length->rect.height <= watch->rect.y);
                if (recorded != nullptr && watch != nullptr)
                    OA_CHECK(recorded->rect.y + recorded->rect.height <= watch->rect.y);
                std::vector<std::string> problems;
                if (length == nullptr || !in_view(*length))
                    problems.push_back("Length is not whole in view");
                if (recorded == nullptr || !in_view(*recorded))
                    problems.push_back("Recorded is not whole in view");
                OA_EXPECT_NONE(problems, where);
            }
        }
        lib::Library signed_out = with_account(true, false);
        signed_out.text.context = &tongue;
        signed_out.text.shown = &ExportTongue::lookup;
        const kit::DisplayList out =
            check(signed_out, card_frames[1].frame, std::string(language) + " signed out listed");
        OA_CHECK(fixture::named(out, "library.action.open-shared") != nullptr);
        OA_CHECK(fixture::named(out, "library.action.share") == nullptr);
    }

    // A card so short that Length and Recorded sit under the title: they take
    // the place of its day-and-length line, and at some of those heights both
    // stay whole above Watch.
    ExportTongue german;
    fill_card_tongue(german, "de");
    int32_t under_title = 0;
    int32_t whole = 0;
    for (int32_t height = 486; height >= 330; height -= 4) {
        lib::Library signed_in = with_account(true, true);
        signed_in.text.context = &german;
        signed_in.text.shown = &ExportTongue::lookup;
        const kit::Frame frame{{0, 0, 720, height}, kit::SizeClass::regular, 100};
        const kit::DisplayList list = laid_out(signed_in, {}, frame);
        const kit::Control* length = fixture::named(list, "library.fact.length");
        const kit::Control* recorded = fixture::named(list, "library.fact.recorded");
        const kit::Control* watch = fixture::named(list, "library.action.watch");
        const kit::Control* note = fixture::named(list, "library.note");
        if (length == nullptr || recorded == nullptr || watch == nullptr || note == nullptr ||
            length->rect.y > note->rect.y)
            continue;
        ++under_title;
        const lib::ReplayRow* row = lib::find_replay(signed_in, "default/show-down.oademo");
        OA_CHECK(row != nullptr);
        if (row == nullptr)
            continue;
        const std::string when = lib::replay_when_line(signed_in, *row);
        std::vector<std::string> problems;
        for (const kit::Item& item : list.items) {
            if (item.text == when)
                problems.push_back("the day-and-length line \"" + when + "\" is still drawn");
        }
        OA_EXPECT_NONE(problems, "de 720x" + std::to_string(height) + " facts under the title");
        if (in_view(*length) && in_view(*recorded) &&
            recorded->rect.y + recorded->rect.height <= watch->rect.y)
            ++whole;
    }
    OA_CHECK(under_title > 0);
    OA_CHECK(whole > 0);
}

/// The Replays switch is one stop, a row whose Left and Right move between
/// its two sides and stay at either end, and Tab lands on the chosen side.
/// Core Prime's four filters are one stop, as this computer's are.
void replay_switch_and_core_filters_are_stops() {
    for (const lib::ReplaySource source :
         {lib::ReplaySource::computer, lib::ReplaySource::core_prime}) {
        lib::Library library = fixture::replay_library();
        lib::set_tab(library, lib::Tab::replays);
        lib::set_replay_source(library, source);
        const kit::DisplayList list = laid_out(library, {}, fixture::frames()[2].frame);
        const kit::Composite* switch_stop = nullptr;
        const kit::Composite* filters = nullptr;
        for (const kit::Composite& composite : list.composites) {
            if (composite.name == "library.replays.source")
                switch_stop = &composite;
            if (composite.name == "library.filters")
                filters = &composite;
        }
        OA_CHECK(
            switch_stop != nullptr && switch_stop->parts.size() == 2 &&
            switch_stop->axis == kit::CompositeAxis::row &&
            switch_stop->role == kit::CompositeRole::tab_list
        );
        OA_CHECK(filters != nullptr && filters->parts.size() == 4);
        const kit::Control* computer = fixture::named(list, "library.replays.source.computer");
        const kit::Control* core = fixture::named(list, "library.replays.source.core-prime");
        OA_CHECK(computer != nullptr && core != nullptr);
        if (switch_stop == nullptr || filters == nullptr || computer == nullptr || core == nullptr)
            continue;
        const auto stops = [&list](kit::ControlId id) {
            return std::count(list.tab_order.begin(), list.tab_order.end(), id);
        };
        OA_CHECK(stops(switch_stop->id) == 1);
        OA_CHECK(stops(computer->id) == 0 && stops(core->id) == 0);
        OA_CHECK(stops(filters->id) == 1);
        for (const kit::ControlId part : filters->parts) {
            OA_CHECK(stops(part) == 0);
            const kit::Control* filter = kit::control_of(list, part);
            OA_CHECK(
                filter != nullptr && (source == lib::ReplaySource::core_prime
                                          ? starts(filter->name, "library.replays.filter.")
                                          : starts(filter->name, "library.filter."))
            );
        }
        const kit::ControlId chosen =
            source == lib::ReplaySource::computer ? computer->id : core->id;
        OA_CHECK(kit::composite_landing(list, switch_stop->id) == chosen);
        lib::ScreenState state;
        state.interaction.focused = computer->id;
        state.interaction.focus_shown = true;
        OA_CHECK(!lib::library_key(library, state, list, kit::Key::left).redraw);
        OA_CHECK(state.interaction.focused == computer->id);
        OA_CHECK(lib::library_key(library, state, list, kit::Key::right).redraw);
        OA_CHECK(state.interaction.focused == core->id);
        OA_CHECK(!lib::library_key(library, state, list, kit::Key::right).redraw);
        OA_CHECK(state.interaction.focused == core->id);
        OA_CHECK(library.replays.source == source);
        OA_EXPECT_NONE(
            order_problems(list),
            source == lib::ReplaySource::core_prime ? "Core Prime's replays"
                                                    : "this computer's replays"
        );
    }
}

/// Where a game has no replays on Core Prime, the switch over the list holds
/// this computer's side alone, and every stop still leads to a control.
void replays_without_core_prime_have_one_side() {
    lib::Library library = fixture::replay_library();
    lib::set_tab(library, lib::Tab::replays);
    library.inputs.replays.core_prime_offered = false;
    for (const fixture::NamedFrame& frame : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, frame.frame);
        // One list, so nothing to switch: the filters take the first row.
        OA_CHECK(fixture::named(list, "library.replays.source.computer") == nullptr);
        OA_CHECK(fixture::named(list, "library.replays.source.core-prime") == nullptr);
        const kit::Control* search = fixture::named(list, "library.search");
        const kit::Control* month = fixture::named(list, "library.filter.this-month");
        OA_CHECK(search != nullptr && month != nullptr);
        if (search != nullptr && month != nullptr)
            OA_CHECK(
                month->rect.y - (search->rect.y + search->rect.height) <
                kit::metrics_of(frame.frame.size_class).control_height
            );
        for (const kit::Composite& composite : list.composites)
            for (const kit::ControlId part : composite.parts)
                OA_CHECK(kit::control_of(list, part) != nullptr);
        OA_EXPECT_NONE(order_problems(list), "replays without Core Prime");
    }
}

/// The film over an empty Replays section's words.
///
/// @param list the display list
/// @return the picture; null when none is drawn
const kit::Item* film_of(const kit::DisplayList& list) {
    const kit::Control* status = fixture::named(list, "library.status");
    if (status == nullptr)
        return nullptr;
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::picture &&
            item.rect.y + item.rect.height <= status->rect.y + status->rect.height &&
            item.rect.x > status->rect.x &&
            item.rect.x + item.rect.width < status->rect.x + status->rect.width)
            return &item;
    return nullptr;
}

/// With no replay, a game with Core Prime's replays and one without show the
/// same film over the same words and offer Open a replay file; Browse Core
/// Prime is one button more.
void empty_replays_look_alike_with_and_without_core_prime() {
    for (const fixture::NamedFrame& frame : fixture::frames()) {
        lib::Library library = fixture::replay_library();
        library.inputs.replays.rows.clear();
        library.inputs.replays.open_file = true;
        lib::update_replays(library);
        lib::set_tab(library, lib::Tab::replays);
        library.inputs.replays.core_prime_offered = true;
        const kit::DisplayList both = laid_out(library, {}, frame.frame);
        library.inputs.replays.core_prime_offered = false;
        const kit::DisplayList alone = laid_out(library, {}, frame.frame);
        for (const kit::DisplayList* list : {&both, &alone}) {
            OA_EXPECT_NONE(fixture::texts_not_fitting(*list, fonts()), frame.name + " empty");
            OA_EXPECT_NONE(meeting_controls(*list), frame.name + " empty");
            OA_CHECK(fixture::named(*list, "library.action.open-replay-file") != nullptr);
        }
        OA_CHECK(fixture::named(both, "library.action.browse-core-prime") != nullptr);
        OA_CHECK(fixture::named(alone, "library.action.browse-core-prime") == nullptr);
        const kit::Item* film = film_of(both);
        const kit::Item* other = film_of(alone);
        OA_CHECK(film != nullptr && other != nullptr);
        if (film != nullptr && other != nullptr &&
            frame.frame.size_class != kit::SizeClass::compact)
            OA_CHECK(film->rect.width == other->rect.width);
    }
}

/// The tabs, the filters, the tags, the expansion pills and a package's tags
/// are each one stop. The arrows move inside them and stay at the ends.
/// A row's GET and UPDATE icons take no key.
void composites_group_the_stops() {
    const std::vector<fixture::NamedFrame> frames = fixture::frames();
    lib::Library active_library = with_ridge();
    lib::set_tab(active_library, lib::Tab::active);
    // A page tall enough to show the maps with their search and links.
    const kit::Frame tall{{0, 0, 960, 900}, kit::SizeClass::large, 100};
    const kit::DisplayList active = laid_out(active_library, {}, tall);
    std::vector<std::string> names;
    for (const kit::ControlId id : active.tab_order) {
        if (const kit::Control* control = kit::control_of(active, id))
            names.push_back(control->name);
        else
            for (const kit::Composite& composite : active.composites)
                if (composite.id == id)
                    names.push_back(composite.name);
    }
    OA_CHECK(names.size() >= 8);
    if (names.size() >= 8) {
        OA_CHECK(names[0] == "library.tabs");
        OA_CHECK(names[1] == "library.active.change");
        OA_CHECK(names[2] == "library.active.language.change");
        OA_CHECK(names[3] == "library.expansions");
        OA_CHECK(names[4] == "library.active.unload");
        OA_CHECK(names[5] == "library.active.keys.change");
        OA_CHECK(names[6] == "library.active.search");
    }
    std::size_t search_at = names.size();
    std::size_t close_at = names.size();
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (names[index] == "library.active.search")
            search_at = index;
        if (names[index] == "library.close")
            close_at = index;
    }
    OA_CHECK(search_at < close_at);
    for (std::size_t index = search_at + 1; index < close_at; ++index)
        OA_CHECK(starts(names[index], "library.active.from."));
    OA_CHECK(!names.empty() && names.back() == "library.close-x");
    if (names.size() >= 2)
        OA_CHECK(names[names.size() - 2] == "library.close");

    const kit::Control* active_tab = fixture::named(active, "library.tab.active");
    const kit::Control* replays_tab = fixture::named(active, "library.tab.replays");
    OA_CHECK(active_tab != nullptr && replays_tab != nullptr);
    if (active_tab != nullptr && replays_tab != nullptr) {
        lib::ScreenState state;
        state.interaction.focused = active_tab->id;
        state.interaction.focus_shown = true;
        OA_CHECK(lib::library_key(active_library, state, active, kit::Key::up).redraw);
        OA_CHECK(state.interaction.focused == id_of(active, "library.tab.games"));
        OA_CHECK(!lib::library_key(active_library, state, active, kit::Key::up).redraw);
        OA_CHECK(lib::library_key(active_library, state, active, kit::Key::down).redraw);
        OA_CHECK(state.interaction.focused == active_tab->id);
        OA_CHECK(lib::library_key(active_library, state, active, kit::Key::down).redraw);
        OA_CHECK(state.interaction.focused == replays_tab->id);
        OA_CHECK(lib::library_key(active_library, state, active, kit::Key::up).redraw);
        OA_CHECK(state.interaction.focused == active_tab->id);
    }

    const kit::Composite* expansions = nullptr;
    for (const kit::Composite& composite : active.composites)
        if (composite.name == "library.expansions")
            expansions = &composite;
    OA_CHECK(
        expansions != nullptr && expansions->parts.size() >= 2 &&
        expansions->axis == kit::CompositeAxis::row
    );
    if (expansions != nullptr && expansions->parts.size() >= 2) {
        lib::ScreenState state;
        state.interaction.focused = expansions->parts[0];
        state.interaction.focus_shown = true;
        OA_CHECK(!lib::library_key(active_library, state, active, kit::Key::left).redraw);
        OA_CHECK(state.interaction.focused == expansions->parts[0]);
        OA_CHECK(lib::library_key(active_library, state, active, kit::Key::right).redraw);
        OA_CHECK(state.interaction.focused == expansions->parts[1]);
        OA_CHECK(lib::library_key(active_library, state, active, kit::Key::left).redraw);
        OA_CHECK(state.interaction.focused == expansions->parts[0]);
    }

    lib::Library mods = with_ridge();
    const kit::DisplayList list = laid_out(mods, {}, frames[1].frame);
    for (const kit::Control& control : list.controls) {
        if (!starts(control.name, "library.row."))
            continue;
        if (!control.name.ends_with(".get") && !control.name.ends_with(".update"))
            continue;
        OA_CHECK(!control.focusable);
        OA_CHECK(
            std::find(list.tab_order.begin(), list.tab_order.end(), control.id) ==
            list.tab_order.end()
        );
    }
    const kit::Composite* detail_tags = nullptr;
    for (const kit::Composite& composite : list.composites)
        if (composite.name == "library.detail-tags")
            detail_tags = &composite;
    OA_CHECK(detail_tags != nullptr && detail_tags->axis == kit::CompositeAxis::row);
    if (detail_tags != nullptr && !detail_tags->parts.empty()) {
        lib::ScreenState state;
        state.interaction.focused = detail_tags->parts[0];
        state.interaction.focus_shown = true;
        if (detail_tags->parts.size() >= 2) {
            OA_CHECK(lib::library_key(mods, state, list, kit::Key::right).redraw);
            OA_CHECK(state.interaction.focused == detail_tags->parts[1]);
            OA_CHECK(lib::library_key(mods, state, list, kit::Key::left).redraw);
            OA_CHECK(state.interaction.focused == detail_tags->parts[0]);
        }
        OA_CHECK(!lib::library_key(mods, state, list, kit::Key::left).redraw);
        OA_CHECK(state.interaction.focused == detail_tags->parts[0]);
    }

    const kit::Control* all = fixture::named(list, "library.filter.all");
    const kit::Control* next_filter = fixture::named(list, "library.filter.new");
    OA_CHECK(all != nullptr && next_filter != nullptr);
    if (all != nullptr && next_filter != nullptr) {
        lib::ScreenState state;
        state.interaction.focused = all->id;
        state.interaction.focus_shown = true;
        OA_CHECK(!lib::library_key(mods, state, list, kit::Key::left).redraw);
        OA_CHECK(state.interaction.focused == all->id);
        OA_CHECK(lib::library_key(mods, state, list, kit::Key::right).redraw);
        OA_CHECK(state.interaction.focused == next_filter->id);
        OA_CHECK(lib::library_key(mods, state, list, kit::Key::left).redraw);
        OA_CHECK(state.interaction.focused == all->id);
    }
}

/// Returns the ink of a tab's icon as the screen draws it at twice the size:
/// which pixels of the icon's square differ from the list's face.
///
/// @param list the display list
/// @param tab the tab's control's name
/// @param window the window, in points
/// @param[out] square the square's side, in pixels
/// @return one flag a pixel, row by row; empty when the tab draws no icon
std::vector<bool> tab_icon_ink(
    const kit::DisplayList& list, std::string_view tab, kit::Point window, int32_t& square
) {
    constexpr int32_t scale = 2;
    const kit::NavEntry* entry = nav_named(list, tab);
    if (entry == nullptr || entry->icon_side <= 0)
        return {};
    oa::ui::frontend_renderer::Surface surface;
    surface.width = static_cast<uint32_t>(window.x * scale);
    surface.height = static_cast<uint32_t>(window.y * scale);
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3, 0);
    kit::Canvas canvas{.tones = &kit::olive_tones};
    canvas.surface = &surface;
    canvas.placement = {0, 0, scale, {}};
    canvas.fonts = &fonts();
    lib::draw_library(canvas, list);
    square = entry->icon_side * scale;
    const int32_t left = (entry->rect.x + entry->icon_column) * scale;
    const int32_t top = (entry->rect.y + (entry->rect.height - entry->icon_side) / 2) * scale;
    const auto at = [&](int32_t x, int32_t y) {
        const std::size_t place =
            (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(x)) * 3;
        return std::array<uint8_t, 3>{
            surface.rgb[place], surface.rgb[place + 1], surface.rgb[place + 2]
        };
    };
    const std::array<uint8_t, 3> face = at(left - 2, top - 2);
    std::vector<bool> ink;
    for (int32_t y = 0; y < square; ++y)
        for (int32_t x = 0; x < square; ++x)
            ink.push_back(at(left + x, top + y) != face);
    return ink;
}

/// Each of the twelve tabs has an icon no other tab has, and all are one
/// size: each spans at least four fifths of its square one way and two
/// fifths the other.
void every_tab_has_an_icon_of_its_own() {
    lib::Library library = with_ridge();
    const kit::Frame frame = fixture::frames()[2].frame;
    const kit::Point window = lib::window_size(frame);
    std::vector<std::vector<bool>> seen;
    for (const std::string_view word :
         {"games",
          "active",
          "replays",
          "mods",
          "maps",
          "mutators",
          "brains",
          "keys",
          "languages",
          "graphics",
          "updates",
          "registries"}) {
        // The tab looked at is not the open one, so its row has no face.
        lib::set_tab(library, word == "games" ? lib::Tab::active : lib::Tab::games);
        const kit::DisplayList list = laid_out(library, {}, frame);
        int32_t side = 0;
        std::vector<bool> ink =
            tab_icon_ink(list, "library.tab." + std::string(word), window, side);
        OA_CHECK(!ink.empty());
        if (ink.empty())
            continue;
        int32_t left = side;
        int32_t right = -1;
        int32_t top = side;
        int32_t bottom = -1;
        for (int32_t y = 0; y < side; ++y)
            for (int32_t x = 0; x < side; ++x)
                if (ink[static_cast<std::size_t>(y * side + x)]) {
                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
        const int32_t across = right - left + 1;
        const int32_t down = bottom - top + 1;
        if (std::max(across, down) * 5 < side * 4 || std::min(across, down) * 5 < side * 2)
            std::cerr << word << ": icon " << across << " by " << down << " of " << side << '\n';
        OA_CHECK(std::max(across, down) * 5 >= side * 4);
        OA_CHECK(std::min(across, down) * 5 >= side * 2);
        for (const std::vector<bool>& other : seen)
            OA_CHECK(other != ink);
        seen.push_back(std::move(ink));
    }
    OA_CHECK(seen.size() == 12);
}

/// A list of more rows than fit shows whole rows down to its pane's foot,
/// which is the details card's, and so does a list of one row: its row is as
/// high as theirs.
void a_list_fills_its_pane() {
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const bool compact = named.frame.size_class == kit::SizeClass::compact;
        const kit::Metrics& metrics = kit::metrics_of(named.frame.size_class);
        lib::Library library = with_many_maps();
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Control* pane = fixture::named(list, "library.list");
        const kit::Control* details = fixture::named(list, "library.close");
        OA_CHECK(pane != nullptr && details != nullptr);
        if (pane == nullptr)
            continue;
        const int32_t footer =
            lib::window_size(named.frame).y - metrics.edge -
            (compact ? metrics.control_height + 2 * metrics.space : metrics.window_footer_height) -
            1;
        const int32_t foot = pane->rect.y + pane->rect.height;
        int32_t last = 0;
        int32_t height = 0;
        int32_t rows = 0;
        for (const kit::Control& control : list.controls)
            if (control.kind == kit::ControlKind::list_item &&
                control.name.starts_with("library.row.")) {
                last = std::max(last, control.rect.y + control.rect.height);
                height = control.rect.height;
                ++rows;
            }
        OA_CHECK(rows >= 2);
        OA_CHECK(last == foot);
        // Growing every row by one more point would pass the foot.
        OA_CHECK(foot <= footer - metrics.space && footer - metrics.space - foot < 2 * rows);
        // One row alone keeps that height.
        lib::Inputs one = library.inputs;
        one.listings.resize(1);
        one.listings.front().kind = lib::Kind::map_pack;
        one.installed.clear();
        one.updates.clear();
        lib::Library few;
        lib::refresh(few, std::move(one));
        lib::set_tab(few, lib::Tab::maps);
        const kit::DisplayList short_list = laid_out(few, {}, named.frame);
        for (const kit::Control& control : short_list.controls)
            if (control.kind == kit::ControlKind::list_item &&
                control.name.starts_with("library.row."))
                OA_CHECK(control.rect.height == height);
    }
}

/// A row's Get is a square button nearly as large as the window's others,
/// inside its row and clear of the row's words.
void a_rows_get_is_a_button() {
    lib::Library library = with_many_maps();
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::Metrics& metrics = kit::metrics_of(named.frame.size_class);
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        int32_t seen = 0;
        for (const kit::Control& get : list.controls) {
            if (!get.name.starts_with("library.row.") || !get.name.ends_with(".get"))
                continue;
            ++seen;
            OA_CHECK(get.rect.width == get.rect.height);
            OA_CHECK(get.rect.height >= std::min(metrics.control_height, int32_t{30}) - 2);
            const kit::Control* row = fixture::named(list, get.name.substr(0, get.name.size() - 4));
            OA_CHECK(
                row != nullptr && get.rect.y >= row->rect.y &&
                get.rect.y + get.rect.height <= row->rect.y + row->rect.height
            );
        }
        OA_CHECK(seen >= 2);
    }
}

/// A row's name that one line cannot hold takes a second one, whole, at the
/// interface sizes that leave the list little room.
void a_long_name_takes_two_lines() {
    lib::Inputs inputs = fixture::fixture_inputs();
    const std::string name = "Total Annihilation Enhanced Battlefields Collection";
    inputs.listings.push_back(
        fixture::listing(
            fixture::core, lib::Kind::map_pack, "enhanced", name, "1.0", 1024, "Maps", {}
        )
    );
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::maps);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        if (named.frame.size_class == kit::SizeClass::large)
            continue;
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const std::string row_name = "library.row.fixture-core.enhanced";
        const kit::ListRowLook* row = row_look_named(list, row_name);
        const kit::Control* control = fixture::named(list, row_name);
        const kit::Control* get = fixture::named(list, row_name + ".get");
        OA_CHECK(row != nullptr && control != nullptr && get != nullptr);
        if (row == nullptr || control == nullptr || get == nullptr)
            continue;
        const kit::Metrics& kept = kit::compact_metrics;
        const int32_t room = get->rect.x - kept.list_row_gap - control->rect.x -
                             2 * kept.list_row_inset - kept.list_row_badge;
        const std::vector<std::string> lines = kit::list_row_title_lines(fonts(), *row, room);
        std::string whole;
        for (const std::string& line : lines)
            whole += (whole.empty() ? "" : " ") + line;
        OA_CHECK(lines.size() <= 2 && whole == name);
    }
}

/// No list breaks a name inside a word, whatever stands beside it: a language
/// in use, whose state is in words, gives way to its name.
void names_break_between_words() {
    lib::Inputs inputs = fixture::fixture_inputs();
    inputs.listings.push_back(
        fixture::listing(
            fixture::core, lib::Kind::mod, "typhoon", "Armored Typhoon", "beta 0.5", 3900000, "", {}
        )
    );
    lib::Installed spoken;
    spoken.kind = lib::Kind::language;
    spoken.key = "long-name";
    spoken.folder = "long-name";
    spoken.name = "Donaudampfschifffahrtsdeutsch";
    spoken.version = "1.0";
    spoken.in_use = true;
    inputs.installed.push_back(std::move(spoken));
    lib::Library library;
    library.text.shown = [](void*, std::string_view word) -> std::string_view {
        return word == "In use" ? "En cours d'utilisation" : word;
    };
    lib::refresh(library, std::move(inputs));
    for (const lib::Tab tab :
         {lib::Tab::mods,
          lib::Tab::maps,
          lib::Tab::mutators,
          lib::Tab::brains,
          lib::Tab::keys,
          lib::Tab::languages}) {
        lib::set_tab(library, tab);
        for (const fixture::NamedFrame& named : fixture::frames()) {
            const kit::DisplayList list = laid_out(library, {}, named.frame);
            for (const kit::Item& item : list.items) {
                const auto* row = std::get_if<kit::ListRowLook>(&item.look);
                if (row == nullptr)
                    continue;
                const kit::Metrics& kept = kit::compact_metrics;
                const kit::Rect beside = kit::list_row_icon_rect(fonts(), item.rect, *row);
                int32_t right = beside.width > 0
                                    ? beside.x - kept.list_row_gap
                                    : item.rect.x + item.rect.width - kept.list_row_inset;
                int32_t aside = 0;
                for (const std::string& part : row->aside)
                    aside = std::max(aside, kit::text_width(fonts(), kit::FontRole::small, part));
                if (aside > 0)
                    right -= aside + kept.list_row_gap;
                const int32_t left = item.rect.x + 2 * kept.list_row_inset + kept.list_row_badge;
                std::string whole;
                for (const std::string& line :
                     kit::list_row_title_lines(fonts(), *row, right - left))
                    whole += (whole.empty() ? "" : " ") + line;
                if (whole != row->title)
                    std::cerr << named.name << ": " << row->title << " reads " << whole << '\n';
                OA_CHECK(whole == row->title);
            }
        }
    }
}

/// A heading's accented letters are capitals with the rest.
void a_heading_is_all_capitals() {
    lib::Library library = with_ridge();
    library.text.shown = [](void*, std::string_view word) -> std::string_view {
        return word == "Updates" ? "Mises \u00e0 jour" : word;
    };
    lib::set_tab(library, lib::Tab::updates);
    const kit::DisplayList list = laid_out(library, {}, fixture::frames()[2].frame);
    bool found = false;
    for (const kit::Item& item : list.items)
        if (const auto* look = std::get_if<kit::HeadingLook>(&item.look))
            found = found || look->text == "MISES \u00c0 JOUR";
    OA_CHECK(found);
}

/// Checks the installed brain's actions, tags and base game cards in the bundled fonts.
void package_controls_fit() {
    namespace languages = oa::data::languages;
    const auto modern =
        oa::platform::text_font::FontStack::open(oa::platform::text_font::bundled_font_directory());
    OA_CHECK(modern != nullptr);
    if (!modern)
        return;
    std::ifstream file(OA_INTERFACE_TDF, std::ios::binary);
    languages::InterfaceText catalogue;
    const std::string source{
        std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()
    };
    OA_CHECK(catalogue.add(source, nullptr));
    for (const char* tag : {"en", "fr", "de", "it", "es"}) {
        const auto* language = languages::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (!language)
            continue;
        languages::set_interface_language(&catalogue, *language);
        const lib::TextHooks words{nullptr, [](void*, std::string_view word) {
                                       return languages::interface_text(word);
                                   }};
        for (const auto& named : fixture::frames()) {
            if (named.name != "640x480" && named.name != "1920x1080")
                continue;
            kit::Fonts face = fonts();
            face.modern = modern.get();
            face.size_class = named.frame.size_class;
            const bool compact = face.size_class == kit::SizeClass::compact;
            for (const bool kingdoms : {false, true}) {
                const std::string where = named.name + " " + tag + (kingdoms ? " Kingdoms" : " TA");
                auto library = steady_commander_library();
                auto inputs = library.inputs;
                inputs.listings.clear();
                inputs.updates.clear();
                inputs.games
                    .rows[static_cast<std::size_t>(
                        kingdoms ? lib::slot_of(oa::platform::GameId::kingdoms, false)
                                 : lib::slot_of(oa::platform::GameId::totala, false)
                    )]
                    .playing = true;
                if (kingdoms)
                    inputs.installed.front().brain->verdict.reset();
                library.text = words;
                lib::refresh(library, std::move(inputs));
                lib::select(
                    library, {std::string(fixture::core), lib::Kind::brain, "steady-commander"}
                );
                lib::open_details(library);
                lib::ScreenState state;
                state.details_page = compact;
                const auto layout = [&]() {
                    return lib::library_layout(library, state, named.frame, face, kit::olive_tones);
                };
                const auto page = layout();
                OA_EXPECT_NONE(meeting_controls(page), where);
                OA_EXPECT_NONE(fixture::outside_window(page, lib::window_size(named.frame)), where);
                OA_EXPECT_NONE(fixture::texts_not_fitting(page, face), where);
                if (compact) {
                    OA_CHECK(click(library, state, page, "library.action").redraw);
                    const auto menu = layout();
                    OA_CHECK(fixture::named(menu, "library.action.open-folder") != nullptr);
                    static_cast<void>(lib::library_key(library, state, menu, kit::Key::escape));
                }
                const auto* chip = fixture::named(page, "library.detail.tag.classic");
                OA_CHECK(chip != nullptr);
                if (chip) {
                    if (kingdoms) {
                        state.interaction.focused = chip->id;
                        state.interaction.focus_shown = true;
                        static_cast<void>(lib::library_key(library, state, page, kit::Key::space));
                    } else {
                        static_cast<void>(click(library, state, page, chip->name));
                    }
                    OA_CHECK(library.tag == "classic" && !state.details_page);
                    OA_CHECK(place_of(library, "steady-commander") >= 0);
                }
            }
            auto library = fixture::fixture_library();
            library.text = words;
            lib::set_tab(library, lib::Tab::active);
            OA_CHECK(lib::open_base_chooser(library).opened);
            lib::mark_base_game(library, "totala-demo");
            const auto dialog =
                lib::library_layout(library, {}, named.frame, face, kit::olive_tones);
            const auto* row = fixture::named(dialog, "library.base.totala-demo");
            OA_CHECK(row != nullptr);
            if (!row)
                continue;
            OA_CHECK(row->checked);
            const auto* cancel = fixture::named(dialog, "library.base.cancel");
            OA_CHECK(cancel && row->rect.y + row->rect.height <= cancel->rect.y);
            std::string detail;
            for (const auto& item : dialog.items) {
                if (item.role != kit::Role::text || !kit::wholly_in(item.rect, row->rect) ||
                    item.font != kit::FontRole::small || item.rect.y <= row->rect.y + 10)
                    continue;
                OA_CHECK(kit::text_width(face, item.font, item.text) <= item.rect.width);
                if (!detail.empty())
                    detail += ' ';
                detail += item.text;
            }
            OA_CHECK(
                detail == languages::interface_text(
                              "Choosing it asks for the demo installer, then copies it. It takes "
                              "no expansions."
                          )
            );
        }
    }
    languages::set_interface_language(nullptr, languages::english());
}

/// Keeps section commands inside the Library and tabs through the scrolled Active page.
void section_focus_and_scroll() {
    for (const auto& named : fixture::frames()) {
        lib::Library empty;
        lib::refresh(empty, {});
        lib::set_tab(empty, lib::Tab::games);
        lib::ScreenState state;
        lib::focus_tab_search(empty, state);
        auto list = laid_out(empty, state, named.frame);
        OA_CHECK(lib::library_command(empty, state, list, lib::ScreenCommand::next_tab).redraw);
        list = laid_out(empty, state, named.frame);
        OA_CHECK(
            state.interaction.focus_shown &&
            state.interaction.focused == id_of(list, "library.tab.active")
        );
        auto library = with_ridge();
        lib::set_tab(library, lib::Tab::active);
        list = laid_out(library, state, named.frame);
        bool reached = false;
        for (std::size_t step = 0; step < list.tab_order.size(); ++step) {
            static_cast<void>(lib::library_key(library, state, list, kit::Key::tab));
            list = laid_out(library, state, named.frame);
            const auto* stop = kit::control_of(list, state.interaction.focused);
            OA_CHECK(stop != nullptr);
            if (!stop || stop->name == "library.close")
                break;
            if (stop->clip.height > 0)
                OA_CHECK(kit::wholly_in(stop->rect, stop->clip));
            if (stop->name == "library.active.from.3")
                reached = true;
        }
        OA_CHECK(reached);
    }
}

/// In the modern fonts, whose capitals are narrower than the small font's
/// letters, a heading is whole beside the search and the tags' drop-down.
void a_heading_is_whole_beside_the_search() {
    const auto modern =
        oa::platform::text_font::FontStack::open(oa::platform::text_font::bundled_font_directory());
    OA_CHECK(modern != nullptr);
    if (!modern)
        return;
    lib::Library library = with_ridge();
    library.text.shown = [](void*, std::string_view word) -> std::string_view {
        return word == "Mods" ? "Cerveaux" : word == "Tags" ? "Mots-cl\u00e9s" : word;
    };
    for (const fixture::NamedFrame& named : fixture::frames()) {
        kit::Fonts shown = fonts();
        shown.modern = modern.get();
        shown.size_class = named.frame.size_class;
        const kit::DisplayList list =
            lib::library_layout(library, {}, named.frame, shown, kit::olive_tones);
        std::string heading;
        for (const kit::Item& item : list.items)
            if (const auto* look = std::get_if<kit::HeadingLook>(&item.look))
                heading = heading.empty() ? look->text : heading;
        OA_CHECK(heading == "CERVEAUX");
    }
}

/// The Updates tab with no update says so in one sentence: no count of
/// nothing, no Update all and no filters.
void no_updates_is_one_sentence() {
    lib::Inputs inputs = fixture::fixture_inputs();
    inputs.updates.clear();
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::updates);
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        OA_CHECK(fixture::named(list, "library.search") == nullptr);
        OA_CHECK(text_item(list, "Everything is up to date.") != nullptr);
        OA_CHECK(!text_starts(list, "0 updates") && !text_starts(list, "No updates"));
        OA_CHECK(fixture::named(list, "library.action.update-all") == nullptr);
        for (const kit::Control& control : list.controls)
            OA_CHECK(!control.name.starts_with("library.filter."));
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " no updates");
        OA_EXPECT_NONE(order_problems(list), named.name + " no updates");
    }
}

/// Without a network, a tab the registries fill nothing of says which one
/// could not be reached, with a button that asks again, over the rows the
/// player has. A tab with a list from before keeps the sentence that says
/// how old it is.
void an_unreachable_registry_offers_to_try_again() {
    lib::Inputs inputs;
    lib::Registry registry;
    registry.id = std::string(fixture::core);
    registry.name = "Fixture Core";
    registry.built_in = true;
    registry.unreachable = true;
    inputs.registries.push_back(registry);
    inputs.offline = true;
    inputs.can_check = true;
    lib::Library library;
    lib::refresh(library, inputs);
    for (const lib::Tab tab :
         {lib::Tab::mods,
          lib::Tab::maps,
          lib::Tab::mutators,
          lib::Tab::brains,
          lib::Tab::keys,
          lib::Tab::languages,
          lib::Tab::graphics,
          lib::Tab::updates}) {
        lib::set_tab(library, tab);
        for (const fixture::NamedFrame& named : fixture::frames()) {
            lib::ScreenState state;
            const kit::DisplayList list = laid_out(library, state, named.frame);
            const kit::Control* again = fixture::named(list, "library.action.try-again");
            const kit::Control* pane = fixture::named(list, "library.list");
            OA_CHECK(again != nullptr && again->enabled && again->text == "Try again");
            OA_CHECK(text_starts(list, "OA couldn't reach"));
            OA_CHECK(!text_starts(list, "Showing the list") && !text_starts(list, "Everything is"));
            OA_CHECK(!text_starts(list, "Nothing to show"));
            if (again == nullptr || pane == nullptr)
                continue;
            OA_CHECK(again->rect.y + again->rect.height <= pane->rect.y);
            OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " unreachable");
            OA_EXPECT_NONE(order_problems(list), named.name + " unreachable");
            const lib::ScreenResult asked = click(library, state, list, "library.action.try-again");
            OA_CHECK(asked.action == lib::Action::check_now);
        }
    }
    // A list read before stays, and says how old it is.
    lib::Library held = with_ridge();
    lib::Inputs before = held.inputs;
    before.offline = true;
    before.list_age_seconds = 7200;
    lib::refresh(held, std::move(before));
    lib::set_tab(held, lib::Tab::mods);
    const kit::DisplayList list = laid_out(held, {}, fixture::frames()[2].frame);
    OA_CHECK(fixture::named(list, "library.action.try-again") == nullptr);
    OA_CHECK(text_starts(list, "Showing the list from"));
}

/// An empty catalogue has no field to focus. A query with no matches
/// stays editable, with its result count beside the heading.
void catalogue_search_follows_the_rows() {
    lib::Inputs inputs = fixture::fixture_inputs();
    for (lib::Listing& entry : inputs.listings) {
        if (entry.key == "core-maps") {
            entry.author = "the developer";
            entry.required_expansions = {"core-contingency"};
        } else if (entry.key == "desert-pack") {
            entry.author = "A group of map makers with a name much too long for the row alongside "
                           "the map title";
        }
    }
    for (const fixture::NamedFrame& named : fixture::frames()) {
        lib::Library library;
        lib::refresh(library, inputs);
        lib::ScreenState state;
        lib::set_tab(library, lib::Tab::graphics);
        auto list = laid_out(library, state, named.frame);
        OA_CHECK(fixture::named(list, "library.search") == nullptr);
        OA_CHECK(fixture::named(list, "library.filter.all") == nullptr);
        OA_CHECK(text_starts(list, "No graphics packs"));
        lib::focus_tab_search(library, state);
        std::ignore = lib::library_command(library, state, list, lib::ScreenCommand::find);
        OA_CHECK(!state.interaction.focus_shown);
        lib::set_tab(library, lib::Tab::maps);
        list = laid_out(library, state, named.frame);
        const auto* desert = row_look_named(list, "library.row.example-mods.desert-pack");
        OA_CHECK(desert != nullptr && desert->by.empty());
        for (const std::string query : {"core", "zzz"}) {
            lib::set_query(library, query);
            state.search = {query, query.size()};
            list = laid_out(library, state, named.frame);
            OA_CHECK(fixture::named(list, "library.search") != nullptr);
            const auto heading = query == "core" ? "MAPS (1)" : "MAPS (0)";
            OA_CHECK(std::any_of(list.items.begin(), list.items.end(), [&](const kit::Item& item) {
                return item.role == kit::Role::heading && item.text == heading;
            }));
            if (query == "core") {
                const auto* row = row_look_named(list, "library.row.fixture-core.core-maps");
                OA_CHECK(
                    row != nullptr && !row->maker && !row->lines.empty() &&
                    row->lines.front() == "Sixteen maps for two to eight players"
                );
            }
        }
        lib::set_tab(library, lib::Tab::graphics);
        list = laid_out(library, state, named.frame);
        OA_CHECK(fixture::named(list, "library.search") == nullptr);
        OA_CHECK(text_starts(list, "No graphics packs"));
    }
}

/// A blocked update can be found even though Update all has nothing to do.
void blocked_update_search() {
    auto inputs = fixture::fixture_inputs();
    std::erase_if(inputs.updates, [](const auto& note) { return note.key != "ironclad"; });
    for (const auto& named : fixture::frames()) {
        lib::Library library;
        lib::refresh(library, inputs);
        lib::set_tab(library, lib::Tab::updates);
        lib::ScreenState state;
        auto list = laid_out(library, state, named.frame);
        OA_CHECK(library.visible.size() == 1 && lib::update_count(library) == 0);
        const auto* all = fixture::named(list, "library.action.update-all");
        OA_CHECK(all != nullptr && !all->enabled);
        OA_CHECK(lib::library_command(library, state, list, lib::ScreenCommand::find).redraw);
        OA_CHECK(lib::library_text(library, state, list, "z").redraw);
        list = laid_out(library, state, named.frame);
        OA_CHECK(library.visible.empty());
        OA_CHECK(fixture::named(list, "library.search") != nullptr);
        OA_CHECK(text_item(list, "Nothing matches \"z\".") != nullptr);
        OA_CHECK(!text_starts(list, "Everything is"));
        state.interaction = {};
        OA_CHECK(lib::library_command(library, state, list, lib::ScreenCommand::find).redraw);
        OA_CHECK(lib::focused_field(state, list).has_value());
        OA_CHECK(lib::library_key(library, state, list, kit::Key::backspace).redraw);
        list = laid_out(library, state, named.frame);
        OA_CHECK(library.query.empty() && library.visible.size() == 1);
        OA_CHECK(fixture::named(list, "library.row.fixture-core.ironclad") != nullptr);

        auto empty = inputs;
        empty.updates.clear();
        lib::refresh(library, std::move(empty));
        list = laid_out(library, state, named.frame);
        OA_CHECK(fixture::named(list, "library.search") == nullptr);
        OA_CHECK(text_starts(list, "Everything is up to date."));
    }
}

/// Change opens each catalogue on the current row with the last search cleared.
void active_change_opens_the_current_row() {
    for (const auto tab : {lib::Tab::mods, lib::Tab::languages}) {
        lib::Inputs inputs = fixture::fixture_inputs();
        inputs.installed.clear();
        inputs.language = {};
        lib::Library library;
        lib::refresh(library, std::move(inputs));
        lib::set_tab(library, lib::Tab::active);
        lib::set_query(library, "zzz");
        lib::ScreenState state;
        state.search = {"zzz", 3};
        const auto list = laid_out(library, state, fixture::frames()[2].frame);
        std::ignore = click(
            library,
            state,
            list,
            tab == lib::Tab::mods ? "library.active.mod.change" : "library.active.language.change"
        );
        OA_CHECK(library.tab == tab && state.search.text.empty() && library.query.empty());
        const lib::Entry* selected = lib::selected_entry(library);
        OA_CHECK(selected != nullptr && selected->state == lib::State::playing);
    }
}

/// The title is whole at every size, Compact included, and the search's hint
/// is never cut: where the tab's own words do not fit it is one word.
void the_title_and_the_hint_are_whole() {
    lib::Library library = mutators_library();
    for (const fixture::NamedFrame& named : fixture::frames()) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        bool title = false;
        bool hint = false;
        for (const kit::Item& item : list.items) {
            if (const auto* look = std::get_if<kit::HeaderLook>(&item.look))
                title = look->title == "OPEN ANNIHILATION" && look->second == "LIBRARY";
            if (const auto* look = std::get_if<kit::SearchLook>(&item.look))
                hint = look->placeholder == "Search mutators" || look->placeholder == "Search";
        }
        OA_CHECK(title);
        OA_CHECK(hint);
    }
}

/// A registry's card names it whole words at a time beside its controls, or
/// over them where the card is narrow, and keeps Built in, the maker's mark
/// and the key in one row under the name.
void a_registry_card_has_room() {
    lib::Inputs inputs;
    lib::Registry registry;
    registry.id = "coreprime";
    registry.name = "Core Prime";
    registry.title = "Core Prime - Official Open Annihilation Packages";
    registry.author = "Open Annihilation";
    registry.description = "Packages and content curated by the Open Annihilation team.";
    registry.address = "http://downloads.coreprime.net/v1/catalogue.json";
    registry.built_in = true;
    inputs.registries.push_back(registry);
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::registries);
    std::vector<fixture::NamedFrame> frames = fixture::frames();
    kit::Frame narrow = frames.front().frame;
    narrow.area.width = 380;
    frames.push_back({"narrow", narrow});
    for (const fixture::NamedFrame& named : frames) {
        const kit::DisplayList list = laid_out(library, {}, named.frame);
        const kit::Control* refresh = fixture::named(list, "library.registry.coreprime.refresh");
        const kit::Control* key = fixture::named(list, "library.registry.coreprime.key");
        OA_CHECK(refresh != nullptr && key != nullptr);
        if (refresh == nullptr || key == nullptr)
            continue;
        std::string name;
        int32_t name_foot = 0;
        int32_t maker = -1;
        for (const kit::Item& item : list.items) {
            if (item.role == kit::Role::text && item.font == kit::FontRole::regular &&
                registry.title.find(item.text) != std::string::npos) {
                name += (name.empty() ? "" : " ") + item.text;
                name_foot = std::max(name_foot, item.rect.y + item.rect.height);
            }
            if (const auto* look = std::get_if<kit::ChipLook>(&item.look);
                look != nullptr && look->icon == kit::StateIcon::oa)
                maker = item.rect.y;
        }
        OA_CHECK(name == registry.title);
        OA_CHECK(key->rect.y >= name_foot && maker == key->rect.y);
        OA_EXPECT_NONE(fixture::texts_not_fitting(list, fonts()), named.name + " registry");
        OA_EXPECT_NONE(meeting_controls(list), named.name + " registry");
    }
}

/// A phone's window is the whole room, and everything in it that is pressed
/// is as tall and as wide as a finger needs, on every tab, with a drop-down
/// open and in an entry's details.
void a_phones_window_fills_its_room_with_controls_a_finger_can_touch() {
    kit::Frame frame;
    frame.area = {0, 0, 852, 393};
    frame.size_class = kit::SizeClass::compact;
    frame.phone = true;
    const kit::Point size = lib::window_size(frame);
    OA_CHECK(size.x == frame.area.width && size.y == frame.area.height);
    for (const lib::Tab tab :
         {lib::Tab::games,
          lib::Tab::active,
          lib::Tab::replays,
          lib::Tab::mods,
          lib::Tab::maps,
          lib::Tab::mutators,
          lib::Tab::brains,
          lib::Tab::keys,
          lib::Tab::languages,
          lib::Tab::graphics,
          lib::Tab::updates,
          lib::Tab::registries}) {
        lib::Library library = with_ridge();
        lib::set_tab(library, tab);
        const auto check = [&](const lib::ScreenState& state) {
            for (const kit::Control& control : laid_out(library, state, frame).controls) {
                if (control.kind == kit::ControlKind::scroll_bar ||
                    control.kind == kit::ControlKind::area)
                    continue;
                const bool holds = control.rect.height >= kit::touch_target &&
                                   control.rect.width >= kit::touch_target;
                OA_CHECK(holds);
                if (!holds)
                    std::fprintf(
                        stderr,
                        "tab %d: %s is %d by %d points\n",
                        static_cast<int>(tab),
                        control.name.c_str(),
                        static_cast<int>(control.rect.width),
                        static_cast<int>(control.rect.height)
                    );
            }
        };
        for (const lib::MenuKind menu :
             {lib::MenuKind::none, lib::MenuKind::replay_sort, lib::MenuKind::replay_kind}) {
            lib::ScreenState state;
            state.menu = menu;
            check(state);
        }
        // The chosen entry's details, with its tags.
        library.details_open = true;
        lib::ScreenState details;
        details.details_page = true;
        check(details);
    }
}

/// A change of mod gives the next run the Replays section as the player left it.
void the_replays_section_returns_after_a_switch() {
    lib::Library left = screen_fixture::replay_library();
    lib::set_replay_filter(left, lib::ReplayFilter::older);
    lib::set_replay_kind(left, "campaign");
    lib::set_replay_sort(left, lib::ReplaySort::longest);
    lib::set_tab(left, lib::Tab::mods);
    lib::LibraryPlace place;
    place.keep(left, {});

    lib::Library next = screen_fixture::replay_library();
    lib::ScreenState state;
    place.restore(next, state);
    OA_CHECK(next.tab == lib::Tab::mods);
    OA_CHECK(next.replays.filter == lib::ReplayFilter::older);
    OA_CHECK(next.replays.kind == "campaign");
    OA_CHECK(next.replays.sort == lib::ReplaySort::longest);
    OA_CHECK(next.replays.visible.size() == 1);
}

int main() {
    the_replays_section_returns_after_a_switch();
    a_campaign_lists_its_missions();
    package_controls_fit();
    section_focus_and_scroll();
    a_phones_window_fills_its_room_with_controls_a_finger_can_touch();
    every_tab_has_an_icon_of_its_own();
    a_list_fills_its_pane();
    a_rows_get_is_a_button();
    a_long_name_takes_two_lines();
    names_break_between_words();
    a_heading_is_all_capitals();
    a_heading_is_whole_beside_the_search();
    no_updates_is_one_sentence();
    an_unreachable_registry_offers_to_try_again();
    catalogue_search_follows_the_rows();
    blocked_update_search();
    active_change_opens_the_current_row();
    the_title_and_the_hint_are_whole();
    a_registry_card_has_room();
    games_are_the_first_section();
    a_game_without_a_row_is_the_one_playing();
    every_frame_holds_its_invariants();
    mutators_tab_holds_its_invariants();
    brains_tab_holds_its_invariants();
    keys_tab_names_its_controls();
    a_long_state_leaves_the_name_whole();
    shell_takes_kit_2_sizes();
    header_and_search_match_settings();
    headings_stand_clear_of_the_header();
    active_tiles_have_room();
    keyboard_picture_stands_out();
    details_say_the_state_once();
    an_own_layouts_row_keeps_its_summary();
    a_shader_row_names_its_author_and_games();
    key_rows_stay_inside_their_height();
    mutator_rows_show_badges_chips_and_icons();
    mutator_actions_rules_and_danger();
    brain_actions_and_full_awareness();
    get_with_is_a_control();
    wordy_tabs_take_the_row_over_the_search();
    larger_classes_show_more();
    built_in_languages_show_on_the_list();
    rows_name_their_entries();
    empty_and_offline_lists_say_why();
    an_own_mods_details_show_its_description();
    enter_opens_details_or_reaches_the_actions();
    escape_clears_leaves_or_closes();
    tab_commands_change_tabs();
    controller_buttons();
    list_keys_move_the_selection();
    the_screen_opens_on_its_search();
    a_pointer_move_keeps_the_search();
    a_move_after_a_click_presses_back();
    tab_follows_the_declared_order();
    composites_group_the_stops();
    replay_switch_and_core_filters_are_stops();
    replays_without_core_prime_have_one_side();
    empty_replays_look_alike_with_and_without_core_prime();
    pressing_rows_selects_and_never_gets();
    the_title_bar_holds_a_close_mark();
    row_icons_are_get_and_update();
    wheel_and_drag_scroll();
    pane_scroll_bars_drag();
    typing_searches();
    filters_and_tags();
    active_tab_takes_nothing_and_scrolls();
    compact_expansions_hint_wraps();
    active_maps_fill_scroll_and_filter();
    active_base_game_is_a_tile();
    expansion_download_arrow_sits_inside_the_pill();
    locked_pill_shows_why();
    tabs_scroll_and_the_queue_shows_its_bar();
    tabs_scroll_to_either_end_and_drag();
    the_base_chooser_names_its_rows();
    base_badge_is_nearest_and_tabs_are_bracketed();
    unload_mod_asks_switch_off();
    registries_tab_lists_every_registry();
    a_registrys_name_keeps_its_words_whole();
    maker_marks_follow_the_registry();
    map_previews_fit_their_boxes();
    from_link_opens_the_pack();
    a_finished_refresh_shows_the_check_then_the_arrow();
    more_holds_the_rest();
    compact_back_returns_to_the_same_list();
    details_page_keeps_its_entry();
    filters_are_one_stop_and_tags_one_menu();
    a_short_section_list_scrolls();
    world_tags_show_their_name();
    opening_a_tab_focuses_its_search();
    replays_section_lays_out();
    export_dialog_lays_out();
    export_long_mutator_pages();
    replays_card_shows_every_fact();
    replays_card_long_mod_name_whole();
    replays_rows_and_cards_say_what_they_hold();
    core_prime_filters_count_their_own_lists();
    core_prime_card_names_kills_only();
    core_prime_queued_download_says_so();
    account_questions_lay_out();
    account_questions_take_typed_text();
    a_crowded_card_without_core_prime_keeps_its_layout();
    a_card_without_core_prime_draws_the_lines_it_cuts();
    return oa::test::check_exit_status();
}
