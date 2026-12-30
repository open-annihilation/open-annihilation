// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the screen tests of both pickers share: the synthetic font the
// layouts are measured in, a choice option, finding a control by its name,
// and the checks a layout's parts are held to.
#pragma once

#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/picker_screen/option.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace picker_checks {

namespace kit = oa::ui::kit;
namespace picker_screen = oa::ui::picker_screen;

/// The synthetic font of the kit's tests, for both roles. A glyph for byte
/// b is 2 + b % 4 columns by 8 rows.
///
/// @return the fonts
inline kit::Fonts block_fonts() {
    oa::ui::frontend_renderer::TextFont font;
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
    font.ink[ink_index] = static_cast<uint16_t>(oa::ui::frontend_renderer::blend_opaque);
    return {font, font, {}, {}};
}

/// The fonts every layout here is measured in.
///
/// @return the fonts
inline const kit::Fonts& fonts() {
    static const kit::Fonts loaded = block_fonts();
    return loaded;
}

/// Returns the part of an item that is drawn: its rectangle, within its clip
/// when it has one, and a focus ring's outline round its control.
///
/// @param item the item
/// @return the rectangle
inline kit::Rect drawn_area(const kit::Item& item) {
    kit::Rect area = item.rect;
    if (item.role == kit::Role::focus_ring) {
        const auto* look = std::get_if<kit::FocusRingLook>(&item.look);
        if (look != nullptr && look->around)
            area = kit::grown(area, kit::compact_metrics.focus_inset);
    }
    if (item.clip.width > 0 && item.clip.height > 0)
        area = kit::intersect(area, item.clip);
    return area;
}

/// Returns the part of a control a press reaches.
///
/// @param control the control
/// @return its rectangle, within its clip when it has one
inline kit::Rect press_area(const kit::Control& control) {
    if (control.clip.width > 0 && control.clip.height > 0)
        return kit::intersect(control.rect, control.clip);
    return control.rect;
}

/// Tells whether a rectangle holds any point.
///
/// @param rect the rectangle
/// @return true when it is wide and high
inline bool has_room(const kit::Rect& rect) {
    return rect.width > 0 && rect.height > 0;
}

/// Tells whether two rectangles are the same place.
///
/// @param left one rectangle
/// @param right the other
/// @return true when each edge matches
inline bool same_rect(const kit::Rect& left, const kit::Rect& right) {
    return left.x == right.x && left.y == right.y && left.width == right.width &&
           left.height == right.height;
}

/// Lists the parts of a layout that lie outside its window.
///
/// @param list the display list
/// @param window the window's size
/// @return a line for each part outside; none when all lie inside
inline std::vector<std::string> outside_window(const kit::DisplayList& list, kit::Point window) {
    const kit::Rect whole{0, 0, window.x, window.y};
    std::vector<std::string> problems;
    for (const kit::Item& item : list.items) {
        const kit::Rect area = drawn_area(item);
        if (has_room(area) && !kit::wholly_in(area, whole))
            problems.push_back(
                "item " + std::to_string(static_cast<int>(item.role)) + " \"" + item.text + "\""
            );
    }
    for (const kit::Control& control : list.controls) {
        const kit::Rect area = press_area(control);
        if (has_room(area) && !kit::wholly_in(area, whole))
            problems.push_back("control " + control.name);
    }
    return problems;
}

/// Lists the texts of a layout that do not fit their rectangles by the kit's
/// measure. Buttons, chips, pills, drop-downs, menu items, the header, a
/// heading and an empty field's placeholder are measured. A link, a tab
/// strip and a nav list are on neither screen.
///
/// @param list the display list
/// @param measured the fonts the layout measured in
/// @return a line for each text that does not fit; none when all fit
inline std::vector<std::string>
texts_not_fitting(const kit::DisplayList& list, const kit::Fonts& measured) {
    const kit::Metrics& metrics = kit::compact_metrics;
    std::vector<std::string> problems;
    const auto check = [&](bool fits, const std::string& what) {
        if (!fits)
            problems.push_back(what);
    };
    const auto width = [&measured](kit::FontRole role, std::string_view text) {
        return kit::text_width(measured, role, text);
    };
    for (const kit::Item& item : list.items) {
        switch (item.role) {
        case kit::Role::text:
            check(width(item.font, item.text) <= item.rect.width, "text \"" + item.text + "\"");
            break;
        case kit::Role::button:
            if (const auto* look = std::get_if<kit::ButtonLook>(&item.look))
                check(
                    width(kit::FontRole::small, look->caption) <= item.rect.width,
                    "button \"" + look->caption + "\""
                );
            break;
        case kit::Role::chip:
            if (const auto* look = std::get_if<kit::ChipLook>(&item.look))
                check(
                    kit::chip_width(measured, *look) <= item.rect.width,
                    "chip \"" + look->text + "\""
                );
            break;
        case kit::Role::pill:
            if (const auto* look = std::get_if<kit::PillLook>(&item.look))
                check(
                    kit::pill_width(measured, *look) <= item.rect.width,
                    "pill \"" + look->text + "\""
                );
            break;
        case kit::Role::choice:
            if (const auto* look = std::get_if<kit::ChoiceLook>(&item.look))
                check(
                    width(kit::FontRole::regular, look->text) <=
                        item.rect.width - metrics.choice_text_inset - metrics.choice_arrow_room,
                    "drop-down \"" + look->text + "\""
                );
            break;
        case kit::Role::choice_menu:
            if (const auto* look = std::get_if<kit::ChoiceMenuLook>(&item.look))
                for (std::size_t place = 0; place < look->shown.size(); ++place) {
                    const kit::Rect box = kit::choice_item(item.rect, static_cast<int32_t>(place));
                    check(
                        width(kit::FontRole::regular, look->shown[place]) <=
                            box.width - metrics.choice_item_text_inset,
                        "menu item \"" + look->shown[place] + "\""
                    );
                }
            break;
        case kit::Role::header:
            if (const auto* look = std::get_if<kit::HeaderLook>(&item.look)) {
                check(
                    kit::tracked_width(
                        measured, kit::FontRole::regular, look->title, look->tracking
                    ) <= look->title_width,
                    "header title \"" + look->title + "\""
                );
                check(
                    kit::tracked_width(
                        measured, kit::FontRole::regular, look->second, look->tracking
                    ) <= look->second_width,
                    "header word \"" + look->second + "\""
                );
                check(
                    width(kit::FontRole::small, look->version) <= look->version_width,
                    "header version \"" + look->version + "\""
                );
                const int32_t title_left = metrics.padding + metrics.mark_side + metrics.header_gap;
                const int32_t words_right =
                    title_left + look->title_width +
                    (look->second.empty() ? 0 : metrics.header_gap + look->second_width);
                const int32_t version_left =
                    look->width - metrics.edge - metrics.padding - look->version_width;
                check(words_right <= version_left, "header words reach the version");
            }
            break;
        case kit::Role::heading:
            if (const auto* look = std::get_if<kit::HeadingLook>(&item.look))
                check(
                    kit::tracked_width(
                        measured, kit::FontRole::small, look->text, metrics.heading_tracking
                    ) <= item.rect.width,
                    "heading \"" + look->text + "\""
                );
            break;
        case kit::Role::field:
            if (const auto* look = std::get_if<kit::SearchLook>(&item.look);
                look != nullptr && look->field.text.empty())
                check(
                    width(kit::FontRole::regular, look->placeholder) <=
                        kit::field_text_rect(item.rect, *look).width,
                    "placeholder \"" + look->placeholder + "\""
                );
            break;
        case kit::Role::toggle:
            if (const auto* look = std::get_if<kit::SwitchLook>(&item.look)) {
                const int32_t half = std::max((item.rect.width - 2) / 2, int32_t{0});
                check(
                    width(kit::FontRole::small, look->off_caption) <= half,
                    "switch off \"" + look->off_caption + "\""
                );
                check(
                    width(kit::FontRole::small, look->on_caption) <= half,
                    "switch on \"" + look->on_caption + "\""
                );
            }
            break;
        case kit::Role::levels:
            if (const auto* look = std::get_if<kit::LevelsLook>(&item.look)) {
                for (const std::string& caption : look->captions) {
                    check(
                        width(kit::FontRole::small, caption) <= look->level_width,
                        "level \"" + caption + "\""
                    );
                }
            }
            break;
        default:
            break;
        }
    }
    return problems;
}

/// A choice option.
///
/// @param id the option id
/// @param label the label
/// @param values the values, which are also the captions
/// @param fallback the default
/// @return the option
inline picker_screen::OptionSpec choice_option(
    std::string id, std::string label, std::vector<std::string> values, std::string fallback
) {
    picker_screen::OptionSpec spec;
    spec.id = std::move(id);
    spec.type = picker_screen::OptionSpec::Type::choice;
    spec.label = std::move(label);
    spec.values = std::move(values);
    spec.captions = spec.values;
    spec.fallback = std::move(fallback);
    return spec;
}

/// Prints each problem a check found, and fails the check when there are any.
///
/// @param problems the problems
/// @param where the frame or case they belong to
/// @param file the check's file
/// @param line the check's line
inline void expect_none(
    const std::vector<std::string>& problems, const std::string& where, const char* file, int line
) {
    for (const std::string& problem : problems)
        std::fprintf(stderr, "%s:%d: %s: %s\n", file, line, where.c_str(), problem.c_str());
    if (!problems.empty())
        ++oa::test::failed_checks();
}

#define OA_EXPECT_NONE(problems, where)                                                            \
    picker_checks::expect_none((problems), (where), __FILE__, __LINE__)

/// Tells whether a name starts with a prefix.
///
/// @param name the name
/// @param prefix the prefix
/// @return true when it does
inline bool starts(std::string_view name, std::string_view prefix) {
    return name.size() >= prefix.size() && name.compare(0, prefix.size(), prefix) == 0;
}

/// Returns a list's control of a name, or null.
///
/// @param list the display list
/// @param name the name
/// @return the control
inline const kit::Control* find_named(const kit::DisplayList& list, std::string_view name) {
    return kit::control_of(list, kit::control_named(list, name));
}

/// Returns the centre of a rectangle.
///
/// @param rect the rectangle
/// @return a point inside it when it has room
inline kit::Point centre_of(const kit::Rect& rect) {
    return {rect.x + rect.width / 2, rect.y + rect.height / 2};
}

/// Lists the pairs of controls whose press areas meet.
///
/// @param list the display list
/// @param may_meet tells whether two controls may lie over each other
/// @return a line for each pair
template <class MayMeet>
std::vector<std::string> meeting_controls(const kit::DisplayList& list, MayMeet may_meet) {
    std::vector<std::string> problems;
    for (std::size_t first_at = 0; first_at < list.controls.size(); ++first_at) {
        for (std::size_t second_at = first_at + 1; second_at < list.controls.size(); ++second_at) {
            const kit::Control& first = list.controls[first_at];
            const kit::Control& second = list.controls[second_at];
            if (may_meet(first, second))
                continue;
            if (has_room(kit::intersect(press_area(first), press_area(second))))
                problems.push_back(first.name + " meets " + second.name);
        }
    }
    return problems;
}

/// Returns one window frame.
///
/// @param width the canvas's width, in pixels
/// @param height the canvas's height, in pixels
/// @param percent the scale, as a percentage
/// @return the frame
inline kit::Frame window_frame(int32_t width, int32_t height, int32_t percent) {
    kit::Viewport viewport;
    viewport.width = width;
    viewport.height = height;
    viewport.scale_percent = percent;
    return kit::frame_of(viewport);
}

/// Tells whether a control can take Tab.
///
/// @param control the control
/// @return true when it is enabled and focusable
inline bool tabbable(const kit::Control& control) {
    return control.enabled && control.focusable;
}

/// Appends a control's name when it is present and can take Tab.
///
/// @param[in,out] names the names so far
/// @param list the display list
/// @param name the name
inline void
append_tab(std::vector<std::string>& names, const kit::DisplayList& list, std::string_view name) {
    const kit::Control* control = find_named(list, name);
    if (control != nullptr && tabbable(*control))
        names.push_back(control->name);
}

/// Tab's names, in order.
///
/// @param list the display list
/// @return the names
inline std::vector<std::string> tab_names(const kit::DisplayList& list) {
    std::vector<std::string> names;
    for (const kit::ControlId id : list.tab_order) {
        const kit::Control* control = kit::control_of(list, id);
        if (control != nullptr) {
            names.push_back(control->name);
            continue;
        }
        std::string group_name = "?";
        for (const kit::Composite& group : list.composites) {
            if (group.id == id && !group.name.empty())
                group_name = group.name;
        }
        names.push_back(std::move(group_name));
    }
    return names;
}

/// Checks Tab's order, and prints both orders when they differ.
///
/// @param got Tab's names, in order
/// @param expected the names it should have
/// @param where the case
inline void expect_tabs(
    const std::vector<std::string>& got,
    const std::vector<std::string>& expected,
    const std::string& where
) {
    if (got != expected) {
        std::fprintf(stderr, "%s: tab order\n", where.c_str());
        for (const std::string& name : got)
            std::fprintf(stderr, "  got %s\n", name.c_str());
        for (const std::string& name : expected)
            std::fprintf(stderr, "  want %s\n", name.c_str());
    }
    OA_CHECK(got == expected);
}

/// The button captions that contain the ellipsis.
///
/// @param list the display list
/// @return a line for each one
inline std::vector<std::string> cut_buttons(const kit::DisplayList& list) {
    std::vector<std::string> problems;
    for (const kit::Item& item : list.items) {
        const auto* look = std::get_if<kit::ButtonLook>(&item.look);
        if (item.role == kit::Role::button && look != nullptr &&
            look->caption.find(kit::ellipsis) != std::string::npos)
            problems.push_back(look->caption);
    }
    return problems;
}

} // namespace picker_checks
