// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/picker_screen/layout.hpp"

#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/rows.hpp"
#include "oa/ui/library/screen.hpp"

#include <span>
#include <utility>

namespace oa::ui::picker_screen {
namespace {

/// Returns the caption of an option's value, or the value when it has none.
///
/// @param spec the option
/// @param place the value's place
/// @return the caption
std::string caption_at(const OptionSpec& spec, std::size_t place) {
    if (place < spec.captions.size() && !spec.captions[place].empty())
        return spec.captions[place];
    return place < spec.values.size() ? spec.values[place] : std::string{};
}

/// Returns the place of a value; the last one when several match.
///
/// @param values the values
/// @param value the value
/// @return the place; 0 when none matches
std::size_t place_of(const std::vector<std::string>& values, std::string_view value) {
    std::size_t place = 0;
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (values[index] == value)
            place = index;
    }
    return place;
}

/// Measures a number's slider and its value beside it.
///
/// @param building the layout
/// @param[in,out] plan the control
/// @param spec the option
/// @param value its value now
/// @param rules how the picker sizes it
/// @param width the content's width
void measure_slider(
    const Building& building,
    OptionPlan& plan,
    const OptionSpec& spec,
    std::string_view value,
    const OptionRules& rules,
    int32_t width
) {
    const kit::Metrics& metrics = *building.metrics;
    const std::vector<std::string> stops = number_values(spec);
    plan.form = OptionForm::slider;
    plan.control_h = std::max(metrics.knob_height, metrics.small_line);
    plan.stop = static_cast<int32_t>(place_of(stops, value));
    plan.stops = static_cast<int32_t>(stops.size());
    if (plan.stops < 2) {
        plan.stops = 2;
        plan.stop = 0;
        plan.locked = true;
    }
    const int32_t room = std::max(width - metrics.slider_value_gap, int32_t{0});
    plan.value_w = std::min(metrics.slider_value_width, room);
    plan.control_w = std::clamp(room - plan.value_w, int32_t{0}, rules.most_slider_width);
    plan.text = cut(building, kit::FontRole::small, value, plan.value_w);
}

/// Measures a drop-down: as tall as a control and as wide as Settings' own,
/// or as its widest choice up to the details' width.
///
/// @param building the layout
/// @param[in,out] plan the control, its captions set
/// @param value its value now, shown when it has no choice
/// @param width the content's width
void measure_choice(
    const Building& building, OptionPlan& plan, std::string_view value, int32_t width
) {
    const kit::Metrics& metrics = *building.metrics;
    plan.form = OptionForm::choice;
    plan.control_h = metrics.control_height;
    plan.control_w = width;
    if (plan.captions.empty()) {
        plan.locked = true;
    } else {
        const int32_t widest = widest_of(building, kit::FontRole::regular, plan.captions);
        plan.control_w = picker_choice_width(metrics, widest, width);
        value = plan.captions[plan.chosen];
    }
    plan.text =
        cut(building,
            kit::FontRole::regular,
            value,
            plan.control_w - metrics.choice_text_inset - metrics.choice_arrow_room);
}

/// Adds the outline of the control that has the keys, unless it draws its own.
///
/// @param[in,out] building the layout
void add_focus_ring(Building& building) {
    const kit::Interaction& interaction = building.state->interaction;
    const kit::ControlId focused = interaction.focused;
    if (!kit::focus_ring_visible(interaction) || focused == kit::no_control)
        return;
    for (const kit::Item& item : building.list.items) {
        if (item.control == focused &&
            (item.role == kit::Role::pill || item.role == kit::Role::field))
            return;
    }
    const kit::Control* control = find_control(building, focused);
    if (control == nullptr || !control->focusable || out_of_sight(*control))
        return;
    const kit::Rect whole{0, 0, building.window.width, building.window.height};
    const bool on_edge = control->kind == kit::ControlKind::list;
    if (!on_edge &&
        !kit::wholly_in(kit::grown(control->rect, building.metrics->focus_inset), whole))
        return;
    add_item(building.list, kit::Role::focus_ring, control->rect, control->clip).look =
        kit::FocusRingLook{!on_edge};
}

/// Adds the open drop-down over everything else.
///
/// Every item is a named control, including those the menu has scrolled out
/// of the eight it shows. One past that window has no rectangle, so it is
/// not drawn and a press does not reach it.
///
/// @param[in,out] building the layout
void add_open_menu(Building& building) {
    if (!building.menu_open)
        return;
    const OpenMenu& open = *building.menu_open;
    const kit::Metrics& metrics = *building.metrics;
    const auto count = static_cast<int32_t>(open.items.size());
    const kit::Rect menu =
        kit::choice_menu(open.field, open.items.size(), building.window.footer_rule);
    const int32_t shown = kit::shown_choices(open.items.size());
    const int32_t marked = building.state->menu_marked;
    kit::ChoiceMenuLook look;
    look.first =
        std::clamp(building.state->menu_first, int32_t{0}, std::max(count - shown, int32_t{0}));
    look.total = count;
    look.chosen = open.chosen;
    look.marked = marked < count ? std::max(marked, int32_t{-1}) : -1;
    look.focus_shown = kit::focus_ring_visible(building.state->interaction);
    for (int32_t index = 0; index < count; ++index) {
        const MenuEntry& entry = open.items[static_cast<std::size_t>(index)];
        kit::Control control;
        control.id = controls::first_menu_item + index;
        control.name = keep_name(building, open.name + "." + entry.word);
        control.kind = kit::ControlKind::list_item;
        control.focusable = false;
        control.checked = index == open.chosen;
        control.text = entry.caption;
        control.enabled = index >= look.first && index < look.first + shown;
        if (control.enabled) {
            control.rect = kit::choice_item(menu, index - look.first);
            const int32_t room =
                control.rect.width - metrics.choice_item_text_inset - metrics.list_row_inset;
            control.text = cut(building, kit::FontRole::regular, entry.caption, room);
            look.shown.push_back(control.text);
        }
        building.menu.push_back(std::move(control));
    }
    add_item(building.list, kit::Role::choice_menu, menu, {}).look = std::move(look);
}

} // namespace

void start(
    Building& building,
    const ScreenState& state,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    const library::TextHooks& hooks
) {
    building.state = &state;
    building.fonts = &fonts;
    building.metrics = &kit::metrics_of(frame.size_class);
    building.hooks = &hooks;
    building.size_class = frame.size_class;
    building.window = picker_window(frame.size_class, window_size(frame));
    const kit::Rect whole{0, 0, building.window.width, building.window.height};
    add_item(building.list, kit::Role::fill, whole, {}).colour = kit::colour::panel;
}

kit::DisplayList finish(Building& building) {
    add_focus_ring(building);
    add_open_menu(building);
    kit::DisplayList laid = std::move(building.list);
    laid.controls.clear();
    for (std::vector<kit::Control>* group :
         {&building.menu,
          &building.top,
          &building.rows,
          &building.panes,
          &building.detail,
          &building.footer}) {
        for (kit::Control& control : *group)
            laid.controls.push_back(std::move(control));
    }
    laid.tab_order = std::move(building.order);
    laid.composites = std::move(building.composites);
    return laid;
}

std::string word(const Building& building, std::string_view english) {
    return std::string(library::shown(*building.hooks, english));
}

std::string unique_name(Building& building, std::string name) {
    return unique_word(building.names, std::move(name));
}

std::string keep_name(Building& building, std::string_view name) {
    std::string kept(name);
    if (std::find(building.names.begin(), building.names.end(), kept) == building.names.end())
        building.names.push_back(kept);
    return kept;
}

std::string unique_word(std::vector<std::string>& used, std::string word) {
    std::string given = word;
    for (int32_t count = 2; std::find(used.begin(), used.end(), given) != used.end(); ++count)
        given = word + "-" + std::to_string(count);
    used.push_back(given);
    return given;
}

std::string name_word(std::string_view text) {
    constexpr std::size_t most = 40;
    std::string word;
    bool hyphen = false;
    for (const unsigned char character : text) {
        const bool small = character >= 'a' && character <= 'z';
        const bool capital = character >= 'A' && character <= 'Z';
        const bool digit = character >= '0' && character <= '9';
        if (small || digit || capital) {
            if (hyphen && !word.empty())
                word += '-';
            hyphen = false;
            word +=
                capital ? static_cast<char>(character - 'A' + 'a') : static_cast<char>(character);
        } else {
            hyphen = true;
        }
        if (word.size() >= most)
            break;
    }
    if (word.empty())
        word = "x";
    return word;
}

std::string
cut(const Building& building, kit::FontRole role, std::string_view piece, int32_t width) {
    if (width <= 0)
        return {};
    std::string shortened = kit::cut_to_width(*building.fonts, role, piece, width);
    if (kit::text_width(*building.fonts, role, shortened) > width)
        return {};
    return shortened;
}

std::string cut_tracked(
    const Building& building,
    kit::FontRole role,
    std::string_view piece,
    int32_t width,
    int32_t tracking
) {
    if (width <= 0)
        return {};
    if (kit::tracked_width(*building.fonts, role, piece, tracking) <= width)
        return std::string(piece);
    std::string left(piece);
    while (!left.empty()) {
        std::size_t end = left.size();
        do {
            --end;
        } while (end > 0 && kit::continuation_byte(left[end]));
        left.resize(end);
        std::string candidate = kit::cut_to_width(*building.fonts, role, left, width);
        if (candidate.empty())
            return {};
        if (kit::tracked_width(*building.fonts, role, candidate, tracking) <= width)
            return candidate;
    }
    return {};
}

std::vector<std::string> wrap_lines(
    const Building& building, std::string_view piece, int32_t width, std::size_t most_lines
) {
    constexpr kit::FontRole role = kit::FontRole::small;
    const kit::Fonts& fonts = *building.fonts;
    const int32_t room = std::max(width, int32_t{0});
    const kit::Measure measure = [&fonts](std::string_view measured) {
        return kit::text_width(fonts, role, measured);
    };
    kit::WrapRules rules;
    rules.newlines = true;
    rules.most_lines = most_lines;
    rules.shorten_last = [&fonts, room](std::string_view last) {
        return kit::cut_to_width(fonts, role, last, room);
    };
    std::vector<std::string> lines = kit::wrap(piece, std::max(width, int32_t{1}), measure, rules);
    for (std::string& line : lines) {
        if (kit::text_width(fonts, role, line) > room)
            line = cut(building, role, line, width);
    }
    return lines;
}

std::string one_line(std::string_view text) {
    std::string flat;
    flat.reserve(text.size());
    for (const char byte : text) {
        if (byte != '\n' && byte != '\r')
            flat.push_back(byte);
        else if (!flat.empty() && flat.back() != ' ')
            flat.push_back(' ');
    }
    return flat;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& line : lines) {
        if (!text.empty())
            text.push_back(' ');
        text += line;
    }
    return text;
}

int32_t
widest_of(const Building& building, kit::FontRole role, const std::vector<std::string>& captions) {
    int32_t widest = 0;
    for (const std::string& caption : captions)
        widest = std::max(widest, kit::text_width(*building.fonts, role, caption));
    return widest;
}

kit::Item&
add_item(kit::DisplayList& list, kit::Role role, const kit::Rect& rect, const kit::Rect& clip) {
    kit::Item& added = list.items.emplace_back();
    added.role = role;
    added.rect = rect;
    added.clip = clip;
    return added;
}

void add_text(
    Building& building,
    kit::FontRole role,
    std::string drawn,
    const kit::Rect& box,
    kit::Colour ink,
    const kit::Rect& clip,
    kit::Align align
) {
    if (drawn.empty() || box.width <= 0 || box.height <= 0)
        return;
    kit::Item& added = add_item(building.list, kit::Role::text, box, clip);
    added.text = std::move(drawn);
    added.font = role;
    added.align = align;
    added.colour = ink;
}

void add_lines(
    Building& building,
    const std::vector<std::string>& lines,
    kit::Rect first,
    kit::Colour ink,
    const kit::Rect& clip,
    kit::Align align
) {
    first.height = building.metrics->small_line;
    for (const std::string& line : lines) {
        add_text(building, kit::FontRole::small, line, first, ink, clip, align);
        first.y += first.height;
    }
}

void add_label(
    Building& building,
    std::vector<kit::Control>& group,
    kit::ControlId id,
    const kit::Rect& rect,
    std::string_view name,
    std::string read,
    const kit::Rect& clip,
    int32_t scroll_group
) {
    kit::Control& label = group.emplace_back();
    label.id = id;
    label.rect = rect;
    label.clip = clip;
    label.enabled = false;
    label.focusable = false;
    label.name = keep_name(building, name);
    label.kind = kit::ControlKind::area;
    label.group = scroll_group;
    label.text = std::move(read);
}

kit::Control& take_control(Building& building, std::vector<kit::Control>& group) {
    group.push_back(std::move(building.list.controls.back()));
    building.list.controls.pop_back();
    return group.back();
}

kit::Control& take_control(
    Building& building,
    std::vector<kit::Control>& group,
    const kit::Rect& port,
    int32_t scroll_group
) {
    kit::Control& control = take_control(building, group);
    control.clip = port;
    control.group = scroll_group;
    building.list.items.back().clip = port;
    return control;
}

bool hovered(const Building& building, kit::ControlId id, bool enabled) {
    return enabled && building.state->interaction.hovered == id;
}

bool held(const Building& building, kit::ControlId id, bool enabled) {
    return hovered(building, id, enabled) && building.state->interaction.pressed == id;
}

kit::Control* find_control(Building& building, kit::ControlId id) {
    for (std::vector<kit::Control>* group :
         {&building.top, &building.rows, &building.panes, &building.detail, &building.footer}) {
        for (kit::Control& control : *group) {
            if (control.id == id)
                return &control;
        }
    }
    return nullptr;
}

bool out_of_sight(const kit::Control& control) {
    if (control.clip.width <= 0 || control.clip.height <= 0)
        return false;
    const kit::Rect shown = kit::intersect(control.rect, control.clip);
    return shown.width <= 0 || shown.height <= 0;
}

void add_stops(Building& building, const std::vector<kit::ControlId>& ids) {
    for (const kit::ControlId id : ids) {
        kit::Control* control = find_control(building, id);
        if (control == nullptr)
            continue;
        if (out_of_sight(*control) && control->group != controls::details_group)
            control->focusable = false;
        if (control->enabled && control->focusable)
            building.order.push_back(id);
    }
}

void add_header(
    Building& building, std::string_view title, std::string_view second, std::string_view context
) {
    constexpr kit::FontRole role = kit::FontRole::regular;
    const kit::Metrics& compact = kit::compact_metrics;
    const PickerWindow& window = building.window;
    const int32_t tracking = compact.heading_tracking;
    const int32_t gap = compact.header_gap;
    const int32_t left = compact.padding + compact.mark_side + gap;
    kit::HeaderLook look;
    look.width = window.width;
    look.height = window.header_height;
    look.tracking = tracking;
    look.right_inset = compact.button_height + gap;
    look.mark = true;
    int32_t room = window.width - compact.edge - compact.padding - look.right_inset - left;
    if (!second.empty()) {
        look.second = cut_tracked(building, role, word(building, second), room, tracking);
        look.second_width = kit::tracked_width(*building.fonts, role, look.second, tracking);
        room -= look.second_width + gap;
    }
    look.title = cut_tracked(building, role, word(building, title), room - gap, tracking);
    look.title_width = kit::tracked_width(*building.fonts, role, look.title, tracking);
    room -= look.title_width + gap;
    look.version = cut(building, kit::FontRole::small, context, room);
    look.version_width = kit::text_width(*building.fonts, kit::FontRole::small, look.version);
    const int32_t height = compact.edge + window.header_height + 1;
    add_item(building.list, kit::Role::header, {0, 0, window.width, height}, {}).look =
        std::move(look);
}

void add_close_mark(Building& building, std::string_view name, std::string_view english) {
    const kit::Metrics& compact = kit::compact_metrics;
    const int32_t side = compact.button_height;
    const kit::Rect rect{
        building.window.width - compact.edge - compact.padding - side,
        compact.edge + (building.window.header_height - side) / 2,
        side,
        side,
    };
    kit::ButtonLook look;
    look.style = kit::ButtonStyle::quiet;
    look.mark = kit::ButtonMark::close;
    look.hovered = hovered(building, controls::close_mark);
    look.held = held(building, controls::close_mark);
    look.enabled = true;
    kit::add_button(building.list, rect, look, controls::close_mark, keep_name(building, name));
    take_control(building, building.top).text = word(building, english);
}

kit::Rect body_from(const Building& building, int32_t top) {
    const PickerWindow& window = building.window;
    return {
        window.left,
        top,
        std::max(window.right - window.left, int32_t{0}),
        std::max(window.footer_rule - window.bottom_gap - top, int32_t{0}),
    };
}

Panes split_panes(const Building& building, const kit::Rect& body, int32_t list_width) {
    const int32_t right = building.window.right;
    Panes panes{body, body};
    panes.list.width = std::min(list_width, body.width);
    panes.details.x = std::min(body.x + panes.list.width + building.window.padding, right);
    panes.details.width = right - panes.details.x;
    return panes;
}

void add_footer_button(
    Building& building,
    int32_t& cursor,
    kit::ControlId id,
    std::string_view name,
    std::string_view english,
    bool accent,
    bool enabled
) {
    const kit::Metrics& metrics = *building.metrics;
    kit::ButtonLook look;
    look.caption = word(building, english);
    look.style = accent ? kit::ButtonStyle::accent : kit::ButtonStyle::plain;
    look.enabled = enabled;
    look.hovered = hovered(building, id, enabled);
    look.held = held(building, id, enabled);
    look.font = kit::FontRole::regular;
    const int32_t width = picker_button_width(*building.fonts, metrics, look.caption);
    cursor -= width;
    const kit::Rect rect{cursor, building.window.button_top, width, metrics.control_height};
    cursor -= 2 * metrics.space;
    kit::add_button(building.list, rect, look, id, keep_name(building, name));
    take_control(building, building.footer);
}

void add_summary(
    Building& building, int32_t left, int32_t right, std::string_view name, std::string_view source
) {
    if (right <= left)
        return;
    const PickerWindow& window = building.window;
    const int32_t line = building.metrics->small_line;
    const kit::Rect rect{
        left, window.footer_top + (window.footer_height - line) / 2, right - left, line
    };
    const std::string drawn = cut(building, kit::FontRole::small, source, rect.width);
    add_text(building, kit::FontRole::small, drawn, rect, kit::colour::hint, {});
    add_label(building, building.footer, controls::summary_label, rect, name, drawn);
}

kit::Rect PaneView::at(int32_t x, int32_t y, int32_t width, int32_t rows) const {
    return {
        port.x + x,
        port.y + y - offset,
        std::max(width, int32_t{0}),
        std::max(rows, int32_t{0}),
    };
}

PaneView view_of(
    const Building& building,
    const kit::Rect& pane,
    int32_t height,
    bool scrolling,
    int32_t scrolled
) {
    const kit::Metrics& metrics = *building.metrics;
    PaneView view;
    view.pane = pane;
    view.port = pane;
    if (scrolling) {
        const int32_t bar = metrics.scroll_thumb_width + 2 + metrics.button_gap;
        view.port.width = std::max(pane.width - bar, int32_t{0});
    }
    view.height = height;
    view.limit = kit::ScrollArea::limit_for(height, pane.height);
    view.offset = std::clamp(scrolled, int32_t{0}, view.limit);
    view.scrolling = scrolling;
    return view;
}

void add_scroll_bar(
    Building& building,
    std::vector<kit::Control>& group,
    const PaneView& view,
    ScreenState::Bar which,
    std::string_view name
) {
    if (!view.scrolling)
        return;
    const kit::Metrics& metrics = *building.metrics;
    const bool details = which == ScreenState::Bar::details;
    kit::Control bar;
    bar.id = details ? controls::details_bar : controls::list_bar;
    bar.rect = {
        view.port.x + view.port.width + metrics.button_gap,
        view.pane.y,
        metrics.scroll_thumb_width + 2,
        view.pane.height,
    };
    bar.focusable = false;
    bar.name = keep_name(building, name);
    bar.kind = kit::ControlKind::scroll_bar;
    bar.group = details ? controls::details_group : controls::list_group;
    kit::ScrollArea area;
    area.view = view.port;
    area.well = bar.rect;
    area.content_height = view.height;
    area.limit = view.limit;
    area.offset = view.offset;
    kit::ScrollBarLook look;
    look.thumb = area.thumb(metrics.least_thumb_height);
    look.hot = building.state->bar == which || building.state->interaction.hovered == bar.id ||
               building.state->interaction.pressed == bar.id;
    add_item(building.list, kit::Role::scroll_bar, bar.rect, {}).look = look;
    group.push_back(std::move(bar));
}

void add_list_control(
    Building& building, const kit::Rect& port, std::string_view name, std::string label
) {
    kit::Control& control = building.panes.emplace_back();
    control.id = controls::list;
    control.rect = port;
    control.name = keep_name(building, name);
    control.label = std::move(label);
    control.kind = kit::ControlKind::list;
}

int32_t row_height_of(const Building& building) {
    if (building.size_class == kit::SizeClass::compact)
        return compact_row_height;
    return building.size_class == kit::SizeClass::large ? large_row_height : regular_row_height;
}

void add_badge(
    Building& building,
    const library::Badge* badge,
    std::optional<kit::TagIcon> tag,
    std::string_view letters_of,
    const kit::Rect& rect,
    const kit::Rect& clip
) {
    frontend_renderer::RgbaPicture picture;
    if (badge != nullptr) {
        picture.width = badge->width;
        picture.height = badge->height;
        picture.pixels = std::span<const uint8_t>(badge->rgba);
    }
    kit::BadgeLook look;
    if (frontend_renderer::picture_drawable(picture))
        look.picture = picture;
    else if (tag)
        look.tag = tag;
    else
        look.letters = library::badge_letters(letters_of);
    kit::add_badge(building.list, rect, look);
    building.list.items.back().clip = clip;
}

void add_mark(
    Building& building, const kit::Rect& rect, const kit::ChipLook& look, const kit::Rect& clip
) {
    kit::add_chip(building.list, rect, look, kit::no_control, {});
    building.list.items.back().clip = clip;
}

void add_row_ground(
    Building& building, const kit::Rect& rect, const kit::Rect& clip, bool selected
) {
    const int32_t hairline = building.metrics->hairline;
    add_item(building.list, kit::Role::fill, rect, clip).colour =
        selected ? kit::colour::list_selected : kit::colour::list;
    const kit::Rect under{rect.x, rect.y + rect.height - hairline, rect.width, hairline};
    add_item(building.list, kit::Role::rule, under, clip).colour = kit::colour::rule;
}

void add_row_words(
    Building& building,
    const kit::Rect& rect,
    const kit::Rect& clip,
    int32_t left,
    int32_t right,
    std::string_view name,
    std::string_view line,
    kit::Colour ink
) {
    const kit::Metrics& metrics = *building.metrics;
    const int32_t room = std::max(right - left, int32_t{0});
    const int32_t block = metrics.regular_line + metrics.small_line;
    const int32_t top = rect.y + std::max((rect.height - block) / 2, int32_t{0});
    add_text(
        building,
        kit::FontRole::regular,
        cut(building, kit::FontRole::regular, name, room),
        {left, top, room, metrics.regular_line},
        kit::colour::text,
        clip
    );
    add_text(
        building,
        kit::FontRole::small,
        cut(building, kit::FontRole::small, one_line(line), room),
        {left, top + metrics.regular_line, room, metrics.small_line},
        ink,
        clip
    );
}

void add_row_edge(
    Building& building, const kit::Rect& rect, const kit::Rect& clip, bool selected, bool locked
) {
    if (selected)
        add_item(building.list, kit::Role::outline, rect, clip).colour = kit::colour::accent;
    if (locked)
        add_item(building.list, kit::Role::locked_fade, rect, clip);
}

void add_row_control(
    Building& building,
    std::size_t place,
    const kit::Rect& rect,
    const kit::Rect& clip,
    std::string name,
    std::string text,
    bool selected
) {
    kit::Control& control = building.rows.emplace_back();
    control.id = controls::first_row + static_cast<kit::ControlId>(place);
    control.rect = rect;
    control.clip = clip;
    control.focusable = false;
    control.name = std::move(name);
    control.kind = kit::ControlKind::list_item;
    control.group = controls::list_group;
    control.checked = selected;
    control.text = std::move(text);
}

HeadPlan measure_head(
    const Building& building,
    std::string_view name,
    std::string_view version,
    std::string_view description,
    int32_t width,
    int32_t& pen
) {
    const kit::Metrics& metrics = *building.metrics;
    const bool compact = building.size_class == kit::SizeClass::compact;
    const int32_t block = metrics.regular_line + (version.empty() ? 0 : metrics.small_line);
    HeadPlan head;
    head.name_x = details_badge_side + metrics.list_row_gap;
    head.name_y = std::max((details_badge_side - block) / 2, int32_t{0});
    head.name_w = std::max(width - head.name_x, int32_t{0});
    head.name = cut(building, kit::FontRole::regular, name, head.name_w);
    head.version = cut(building, kit::FontRole::small, version, head.name_w);
    head.description = wrap_lines(building, description, width, compact ? 3 : 6);
    head.description_y = details_badge_side + metrics.paragraph_gap;
    pen = head.description_y + static_cast<int32_t>(head.description.size()) * metrics.small_line;
    return head;
}

void add_head(Building& building, const PaneView& view, const HeadPlan& head) {
    const kit::Metrics& metrics = *building.metrics;
    add_text(
        building,
        kit::FontRole::regular,
        head.name,
        view.at(head.name_x, head.name_y, head.name_w, metrics.regular_line),
        kit::colour::text,
        view.port
    );
    add_text(
        building,
        kit::FontRole::small,
        head.version,
        view.at(head.name_x, head.name_y + metrics.regular_line, head.name_w, metrics.small_line),
        kit::colour::hint,
        view.port
    );
    add_lines(
        building,
        head.description,
        view.at(0, head.description_y, view.port.width, 0),
        kit::colour::text,
        view.port
    );
}

OptionPlan measure_label(
    const Building& building,
    kit::ControlId id,
    std::string_view name,
    std::string_view label,
    int32_t width,
    int32_t& pen
) {
    const kit::Metrics& metrics = *building.metrics;
    OptionPlan plan;
    plan.id = id;
    plan.name = std::string(name);
    pen += metrics.paragraph_gap;
    plan.label_y = pen;
    plan.label = cut(building, kit::FontRole::regular, label, width);
    pen += metrics.regular_line + metrics.hint_gap;
    plan.control_y = pen;
    return plan;
}

void measure_levels(const Building& building, OptionPlan& plan, int32_t width, int32_t& pen) {
    const kit::Metrics& metrics = *building.metrics;
    const auto count = static_cast<int32_t>(plan.captions.size());
    plan.form = OptionForm::levels;
    plan.control_h = metrics.control_height;
    pen += plan.control_h;
    if (count == 0)
        return;
    plan.level_width = widest_of(building, kit::FontRole::small, plan.captions) + 4 * metrics.space;
    if (2 + count * plan.level_width > width) {
        plan.level_width = std::max((width - 2) / count, int32_t{1});
        const int32_t room = std::max(plan.level_width - 2 * metrics.chip_padding, int32_t{0});
        for (std::string& caption : plan.captions)
            caption = cut(building, kit::FontRole::small, caption, room);
    }
    plan.control_w = std::min(2 + count * plan.level_width, std::max(width, int32_t{0}));
}

void measure_switch(
    const Building& building,
    OptionPlan& plan,
    const OptionRules& rules,
    int32_t width,
    int32_t& pen
) {
    const kit::Metrics& metrics = *building.metrics;
    plan.form = OptionForm::toggle;
    plan.control_h = metrics.control_height;
    pen += plan.control_h;
    if (!rules.switch_fits_captions) {
        plan.control_w = std::min(metrics.switch_track_width, std::max(width, int32_t{0}));
        return;
    }
    plan.control_w =
        kit::switch_width_for(widest_of(building, kit::FontRole::small, plan.captions));
    if (width <= 0 || plan.control_w <= width)
        return;
    plan.control_w = width;
    for (std::string& caption : plan.captions)
        caption =
            cut(building, kit::FontRole::small, caption, std::max((width - 2) / 2, int32_t{0}));
}

OptionPlan measure_option(
    const Building& building,
    const OptionSpec& spec,
    std::size_t place,
    std::string_view name_prefix,
    std::string_view value,
    bool locked,
    const OptionRules& rules,
    int32_t width,
    int32_t& pen
) {
    const kit::ControlId id = controls::first_option + static_cast<kit::ControlId>(place);
    const std::string name = std::string(name_prefix) + name_word(spec.id);
    OptionPlan plan = measure_label(building, id, name, spec.label, width, pen);
    plan.option = spec.id;
    plan.locked = locked;
    plan.chosen = place_of(spec.values, value);
    if (spec.type == OptionSpec::Type::toggle) {
        plan.on = spec.values.size() > 1 && value == spec.values[1];
        plan.captions = {caption_at(spec, 0), caption_at(spec, 1)};
        measure_switch(building, plan, rules, width, pen);
        return plan;
    }
    if (spec.type == OptionSpec::Type::number) {
        measure_slider(building, plan, spec, value, rules, width);
        pen += plan.control_h;
        return plan;
    }
    std::vector<std::string> used;
    for (std::size_t slot = 0; slot < spec.values.size(); ++slot) {
        plan.captions.push_back(caption_at(spec, slot));
        plan.parts.push_back(unique_word(used, name_word(plan.captions.back())));
    }
    if (!spec.values.empty() && spec.values.size() <= 4) {
        measure_levels(building, plan, width, pen);
        return plan;
    }
    measure_choice(building, plan, value, width);
    pen += plan.control_h;
    return plan;
}

void add_option(Building& building, const PaneView& view, const OptionPlan& plan) {
    const kit::Metrics& metrics = *building.metrics;
    const bool hover = hovered(building, plan.id, !plan.locked);
    const std::string name = unique_name(building, plan.name);
    const kit::Rect rect = view.at(0, plan.control_y, plan.control_w, plan.control_h);
    add_text(
        building,
        kit::FontRole::regular,
        plan.label,
        view.at(0, plan.label_y, view.port.width, metrics.regular_line),
        kit::colour::text,
        view.port
    );
    if (plan.form == OptionForm::toggle) {
        kit::SwitchLook look;
        look.on = plan.on;
        look.locked = plan.locked;
        look.off_caption = plan.captions[0];
        look.on_caption = plan.captions[1];
        look.hovered = hover;
        kit::add_switch(building.list, rect, look, plan.id, name);
    } else if (plan.form == OptionForm::slider) {
        kit::SliderLook look;
        look.stop = plan.stop;
        look.stops = plan.stops;
        look.locked = plan.locked;
        look.hovered = hover;
        kit::add_slider(building.list, rect, look, plan.id, name);
        building.list.items.back().clip = view.port;
        const int32_t value_x = plan.control_w + metrics.slider_value_gap;
        add_text(
            building,
            kit::FontRole::small,
            plan.text,
            view.at(value_x, plan.control_y, plan.value_w, plan.control_h),
            kit::colour::text,
            view.port
        );
    } else if (plan.form == OptionForm::levels) {
        kit::LevelsLook look;
        look.captions = plan.captions;
        look.level_width = plan.level_width;
        look.chosen = plan.chosen;
        look.offered = plan.captions.size();
        look.locked = plan.locked;
        look.hovered = hover;
        kit::add_levels(building.list, rect, look, plan.id, name);
    } else {
        kit::ChoiceLook look;
        look.text = plan.text;
        look.hovered = hover;
        look.open = !plan.locked && building.state->menu == Menu::choice &&
                    building.state->menu_option == plan.option;
        kit::add_choice(building.list, rect, look, plan.id, name);
        if (look.open) {
            OpenMenu open{rect, {}, static_cast<int32_t>(plan.chosen), name};
            for (std::size_t slot = 0; slot < plan.captions.size(); ++slot)
                open.items.push_back({plan.parts[slot], plan.captions[slot]});
            building.menu_open = std::move(open);
        }
    }
    kit::Control& control =
        take_control(building, building.detail, view.port, controls::details_group);
    control.parts = plan.parts;
    if (plan.locked) {
        control.enabled = false;
        control.focusable = false;
    }
    building.option_ids.push_back(plan.id);
}

std::vector<FactPlan> measure_facts(
    const Building& building,
    const std::vector<FactText>& facts,
    int32_t width,
    std::size_t most_lines,
    int32_t& pen
) {
    const kit::Metrics& metrics = *building.metrics;
    std::vector<FactPlan> plans;
    if (facts.empty())
        return plans;
    pen += metrics.paragraph_gap;
    std::vector<std::string> labels;
    for (const FactText& fact : facts)
        labels.push_back(fact.label);
    const int32_t label_width = std::min(
        widest_of(building, kit::FontRole::small, labels), std::max(width / 2, int32_t{0})
    );
    for (const FactText& fact : facts) {
        FactPlan plan;
        plan.y = pen;
        plan.ink = fact.ink;
        if (!fact.label.empty()) {
            plan.label_width = label_width;
            plan.value_x = label_width + metrics.label_gap;
            plan.label = cut(building, kit::FontRole::small, fact.label, label_width);
        }
        plan.value_w = std::max(width - plan.value_x, int32_t{0});
        plan.lines = wrap_lines(building, fact.value, plan.value_w, most_lines);
        pen += std::max(static_cast<int32_t>(plan.lines.size()), int32_t{1}) * metrics.small_line;
        plans.push_back(std::move(plan));
    }
    return plans;
}

void add_facts(Building& building, const PaneView& view, const std::vector<FactPlan>& facts) {
    const int32_t line = building.metrics->small_line;
    for (const FactPlan& fact : facts) {
        add_text(
            building,
            kit::FontRole::small,
            fact.label,
            view.at(0, fact.y, fact.label_width, line),
            kit::colour::hint,
            view.port
        );
        add_lines(
            building,
            fact.lines,
            view.at(fact.value_x, fact.y, fact.value_w, line),
            fact.ink,
            view.port
        );
    }
}

} // namespace oa::ui::picker_screen
