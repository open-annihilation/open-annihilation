// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain picker's layout: the hint, the list of brains, the selected
// brain's details and the footer, in the window both pickers have
// (picker_screen/layout.hpp). Which rows show, their order, their lines and
// what is locked come from the model. Nothing here takes a pointer, a key or
// a wheel.
#include "oa/ui/brain_picker/screen.hpp"

#include "internal.hpp"
#include "screen_controls.hpp"

#include "oa/ui/brain_picker/text.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/picker_screen/layout.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::brain_picker {

using namespace picker_screen;

namespace {

/// A layout of the brain picker while it is built.
struct Building : picker_screen::Building {
    const Picker* picker{}; ///< the model
};

/// The details, measured.
struct DetailsPlan {
    int32_t height{};                  ///< the content's height
    HeadPlan head{};                   ///< the name, the version and the description
    std::optional<OptionPlan> note{};  ///< the Difficulty note, in the level strip's place
    std::vector<OptionPlan> options{}; ///< the level strip and the options
    std::vector<FactPlan> facts{};     ///< the facts
    std::optional<OptionPlan> every{}; ///< the every-seat switch
};

/// Returns how this picker sizes its option controls. A slider is as wide as
/// the drop-down beside it, so the details keep one column.
///
/// @param building the layout
/// @return the rules
OptionRules rules_of(const Building& building) {
    return {false, building.metrics->choice_width};
}

/// Returns a line's or a fact's colour.
///
/// @param tone the tone the model gives
/// @param plain the colour of a tone that is neither a lock's nor a hint's
/// @return the colour
kit::Colour tone_colour(Tone tone, kit::Colour plain) {
    if (tone == Tone::lock)
        return kit::colour::lock;
    return tone == Tone::hint ? kit::colour::hint : plain;
}

/// Adds the hint under the header.
///
/// @param[in,out] building the layout
/// @return the rows it takes from the panes
int32_t add_hint(Building& building) {
    const kit::Metrics& metrics = *building.metrics;
    const PickerWindow& window = building.window;
    const std::string text = hint(*building.picker);
    if (text.empty())
        return 0;
    const bool compact = building.size_class == kit::SizeClass::compact;
    kit::Rect rect = body_from(building, window.body_top + window.gap);
    const std::vector<std::string> lines = wrap_lines(building, text, rect.width, compact ? 1 : 2);
    if (lines.empty())
        return 0;
    rect.height = static_cast<int32_t>(lines.size()) * metrics.small_line;
    add_lines(building, lines, rect, kit::colour::lock, {});
    add_label(building, building.top, controls::hint_label, rect, name_hint, joined(lines));
    return rect.height + metrics.paragraph_gap;
}

/// Adds one brain's row.
///
/// @param[in,out] building the layout
/// @param row the row
/// @param place its place
/// @param rect its rectangle
/// @param clip what the list is seen through
void add_row(
    Building& building,
    const Row& row,
    std::size_t place,
    const kit::Rect& rect,
    const kit::Rect& clip
) {
    const kit::Metrics& metrics = *building.metrics;
    const Picker& picker = *building.picker;
    const bool selected = picker.selected == row.id;
    add_row_ground(building, rect, clip, selected);

    int32_t left = rect.x + metrics.list_row_inset;
    const Brain* brain = row.id.empty() ? nullptr : detail::find_brain(picker, row.id);
    const int32_t badge_y = rect.y + (rect.height - row_badge_side) / 2;
    add_badge(
        building,
        brain == nullptr ? nullptr : brain->badge,
        std::nullopt,
        row.name,
        {left, badge_y, row_badge_side, row_badge_side},
        clip
    );
    left += row_badge_side + metrics.list_row_gap;

    int32_t right = rect.x + rect.width - metrics.list_row_inset;
    const int32_t icon = metrics.state_icon_side;
    if (row.chosen && right - icon >= left) {
        right -= icon;
        kit::ChipLook mark;
        mark.icon = kit::StateIcon::circled_check;
        mark.state = kit::ChipState::installed;
        add_mark(building, {right, rect.y + (rect.height - icon) / 2, icon, icon}, mark, clip);
        right -= metrics.list_row_gap;
    }
    if (building.size_class != kit::SizeClass::compact && row.full_awareness) {
        kit::ChipLook chip;
        chip.text = word(building, library::words::chip_full_awareness);
        chip.state = kit::ChipState::update;
        const int32_t width = kit::chip_width(*building.fonts, chip);
        if (width > 0 && right - width >= left) {
            right -= width;
            const int32_t top = rect.y + (rect.height - metrics.chip_height) / 2;
            const std::string drawn =
                cut(building, kit::FontRole::small, chip.text, width - 2 * metrics.chip_padding);
            if (!drawn.empty())
                chip.text = drawn;
            add_mark(building, {right, top, width, metrics.chip_height}, chip, clip);
            right -= metrics.list_row_gap;
        }
    }
    const kit::Colour ink = tone_colour(row.tone, kit::colour::hint);
    add_row_words(building, rect, clip, left, right, row.name, row.line, ink);
    add_row_edge(building, rect, clip, selected, row.locked);
    const std::string name =
        std::string(name_row_prefix) + (row.id.empty() ? "built-in" : name_word(row.id));
    add_row_control(building, place, rect, clip, unique_name(building, name), row.name, selected);
}

/// The list, measured.
struct ListPlan {
    int32_t height{};                 ///< the content's height
    std::vector<std::string> empty{}; ///< the sentence under the built-in player when it is alone
};

/// Adds the list.
///
/// @param[in,out] building the layout
/// @param pane the list's pane
void add_list(Building& building, const kit::Rect& pane) {
    const kit::Metrics& metrics = *building.metrics;
    const std::vector<Row> shown = rows(*building.picker);
    const int32_t row_height = row_height_of(building);
    const int32_t rows_height = static_cast<int32_t>(shown.size()) * row_height;
    add_item(building.list, kit::Role::fill, pane, {}).colour = kit::colour::list;
    PaneView view;
    const ListPlan plan =
        fit_pane(building, pane, building.state->list_scroll, view, [&](int32_t width) {
            ListPlan measured{rows_height, {}};
            if (shown.size() == 1)
                measured.empty =
                    wrap_lines(building, word(building, words::empty_brains), width, 4);
            if (!measured.empty.empty()) {
                const auto lines = static_cast<int32_t>(measured.empty.size());
                measured.height += metrics.paragraph_gap + lines * metrics.small_line;
            }
            return measured;
        });
    const int32_t width = view.port.width;
    for (std::size_t place = 0; place < shown.size(); ++place) {
        const int32_t top = static_cast<int32_t>(place) * row_height;
        add_row(building, shown[place], place, view.at(0, top, width, row_height), view.port);
    }
    const kit::Rect sentence = view.at(0, rows_height + metrics.paragraph_gap, width, 0);
    add_lines(building, plan.empty, sentence, kit::colour::hint, view.port);
    add_list_control(building, view.port, name_list, {});
    add_scroll_bar(building, building.panes, view, ScreenState::Bar::list, name_list_bar);
}

/// Measures the details.
///
/// @param building the layout
/// @param shown the details the model gives
/// @param width the content's width
/// @return the plan
DetailsPlan plan_details(const Building& building, const Details& shown, int32_t width) {
    const Picker& picker = *building.picker;
    const OptionRules rules = rules_of(building);
    DetailsPlan plan;
    int32_t pen = 0;
    plan.head =
        measure_head(building, shown.name, shown.version_author, shown.description, width, pen);
    if (!shown.level_note.empty() || !shown.levels.empty()) {
        const std::string label = word(building, words::level);
        OptionPlan level = measure_label(building, controls::level, name_level, label, width, pen);
        if (!shown.level_note.empty()) {
            level.text = cut(building, kit::FontRole::small, shown.level_note, width);
            pen += building.metrics->small_line;
            plan.note = std::move(level);
        } else {
            level.locked = shown.levels_locked;
            level.chosen = shown.level < shown.levels.size() ? shown.level : 0;
            std::vector<std::string> used;
            for (const Level& one : shown.levels) {
                level.captions.push_back(one.name);
                level.parts.push_back(unique_word(used, one.id.empty() ? "x" : one.id));
            }
            measure_levels(building, level, width, pen);
            plan.options.push_back(std::move(level));
        }
    }
    for (std::size_t place = 0; place < shown.options.size(); ++place) {
        plan.options.push_back(measure_option(
            building,
            shown.options[place],
            place,
            name_option_prefix,
            place < shown.values.size() ? std::string_view(shown.values[place]) : "",
            !shown.chosen,
            rules,
            width,
            pen
        ));
    }
    std::vector<FactText> facts;
    for (const Fact& fact : shown.facts)
        facts.push_back({fact.label, fact.value, tone_colour(fact.tone, kit::colour::text)});
    plan.facts = measure_facts(building, facts, width, 6, pen);
    if (picker.inputs.offer_every_seat) {
        const std::string label = word(building, words::use_every_seat);
        OptionPlan every =
            measure_label(building, controls::every_seat, name_every_seat, label, width, pen);
        every.on = picker.every_seat;
        every.captions = {word(building, words::switch_off), word(building, words::switch_on)};
        every.parts = {"off", "on"};
        measure_switch(building, every, rules, width, pen);
        plan.every = std::move(every);
    }
    plan.height = pen;
    return plan;
}

/// Adds the selected brain's details.
///
/// @param[in,out] building the layout
/// @param pane the details' pane
void add_details(Building& building, const kit::Rect& pane) {
    const kit::Metrics& metrics = *building.metrics;
    const Picker& picker = *building.picker;
    const Details shown = details(picker);
    add_item(building.list, kit::Role::fill, pane, {}).colour = kit::colour::list;
    PaneView view;
    const DetailsPlan plan =
        fit_pane(building, pane, building.state->details_scroll, view, [&](int32_t width) {
            return plan_details(building, shown, width);
        });
    const Brain* brain =
        picker.selected.empty() ? nullptr : detail::find_brain(picker, picker.selected);
    add_badge(
        building,
        brain == nullptr ? nullptr : brain->badge,
        std::nullopt,
        shown.name,
        view.at(0, 0, details_badge_side, details_badge_side),
        view.port
    );
    const HeadPlan& head = plan.head;
    add_head(building, view, head);
    add_label(
        building,
        building.detail,
        controls::name_label,
        view.at(head.name_x, head.name_y, std::max(head.name_w, 1), metrics.regular_line),
        name_brain,
        head.name.empty() ? shown.name : head.name,
        view.port,
        controls::details_group
    );
    if (plan.note) {
        add_text(
            building,
            kit::FontRole::regular,
            plan.note->label,
            view.at(0, plan.note->label_y, view.port.width, metrics.regular_line),
            kit::colour::text,
            view.port
        );
        add_text(
            building,
            kit::FontRole::small,
            plan.note->text,
            view.at(0, plan.note->control_y, view.port.width, metrics.small_line),
            kit::colour::hint,
            view.port
        );
    }
    for (const OptionPlan& option : plan.options)
        add_option(building, view, option);
    add_facts(building, view, plan.facts);
    if (plan.every)
        add_option(building, view, *plan.every);
    add_scroll_bar(building, building.panes, view, ScreenState::Bar::details, name_details_bar);
}

/// Adds the footer: its buttons from the right, then the summary.
///
/// @param[in,out] building the layout
/// @param page true on Compact's details page
void add_footer(Building& building, bool page) {
    const PickerWindow& window = building.window;
    add_picker_footer(building.list, *building.metrics, window);
    int32_t cursor = window.right;
    add_footer_button(building, cursor, controls::use, name_use, words::use_this, true);
    if (page) {
        add_footer_button(building, cursor, controls::back, name_back, words::back, false);
    } else {
        add_footer_button(building, cursor, controls::cancel, name_cancel, words::cancel, false);
        if (building.size_class == kit::SizeClass::compact)
            add_footer_button(
                building, cursor, controls::details, name_details, words::details, false
            );
    }
    add_summary(building, window.left, cursor, name_summary, summary(*building.picker));
}

/// Lays the picker out.
///
/// @param picker the picker
/// @param state the screen's state
/// @param frame the frame the layer gives
/// @param fonts the fonts the texts are measured in
/// @param page true for Compact's details page
/// @return the display list
kit::DisplayList
lay(const Picker& picker,
    const ScreenState& state,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    bool page) {
    const library::TextHooks& hooks = picker.inputs.text;
    const std::string mod = picker.inputs.mod_name.empty()
                                ? std::string(library::shown(hooks, words::no_mod))
                                : picker.inputs.mod_name;
    Building building;
    building.picker = &picker;
    start(building, state, frame, fonts, hooks);
    add_header(
        building,
        words::title_player,
        {},
        library::filled(
            hooks, words::context_seat, {{"seat", picker.inputs.seat_name}, {"mod", mod}}
        )
    );
    add_close_mark(building, name_close, words::close_button);
    const int32_t hint_height = add_hint(building);
    const kit::Rect body =
        body_from(building, building.window.body_top + building.window.gap + hint_height);
    if (page) {
        add_details(building, body);
    } else if (frame.size_class == kit::SizeClass::compact) {
        add_list(building, body);
    } else {
        const bool large = frame.size_class == kit::SizeClass::large;
        const Panes panes =
            split_panes(building, body, large ? large_list_width : regular_list_width);
        add_list(building, panes.list);
        add_details(building, panes.details);
    }
    add_footer(building, page);
    add_stops(building, {controls::list});
    add_stops(building, building.option_ids);
    add_stops(
        building,
        {controls::details, controls::back, controls::cancel, controls::use, controls::close_mark}
    );
    return finish(building);
}

} // namespace

kit::DisplayList picker_layout(
    const Picker& picker, const ScreenState& state, const kit::Frame& frame, const kit::Fonts& fonts
) {
    const bool page = frame.size_class == kit::SizeClass::compact && state.details_page;
    return lay(picker, state, frame, fonts, page);
}

kit::DisplayList details_page_layout(
    const Picker& picker, const ScreenState& state, const kit::Frame& frame, const kit::Fonts& fonts
) {
    return lay(picker, state, frame, fonts, true);
}

} // namespace oa::ui::brain_picker
