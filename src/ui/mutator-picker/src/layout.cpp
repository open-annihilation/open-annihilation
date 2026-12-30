// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutator picker's layout: the filters and the search, the On rows
// numbered above the Off rows, the selected mutator's details, and the
// footer, in the window both pickers have (picker_screen/layout.hpp). Which
// rows show, their order, their lines and what is locked come from the
// model. Nothing here takes a pointer, a key or a wheel.
#include "oa/ui/mutator_picker/screen.hpp"

#include "internal.hpp"
#include "screen_controls.hpp"

#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/rows.hpp"
#include "oa/ui/kit/tag_icon.hpp"
#include "oa/ui/kit/text.hpp"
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

namespace oa::ui::mutator_picker {

using namespace picker_screen;

namespace {

/// The accent line drawn across the list at a drag's target, in points.
constexpr int32_t drag_line = 2;

/// How much of a row is added. A drag keeps the controls on the well and
/// draws the moving row as items only.
enum class RowPaint : uint8_t {
    both,     ///< the items and the controls
    controls, ///< the controls, on the well
    items,    ///< the items, with no control
};

/// How this picker sizes its option controls: a switch as wide as its
/// captions, and a slider as wide as the details leave it.
constexpr OptionRules option_rules{.switch_fits_captions = true};

/// A layout of the mutator picker while it is built.
struct Building : picker_screen::Building {
    const Picker* picker{};                  ///< the model
    const ScreenState* screen{};             ///< the state, with the search and the drag
    std::vector<kit::ControlId> tag_pills{}; ///< the tag pills, in the order shown
    int32_t number_width{};                  ///< the On number column for this layout
    int32_t row_switch_width{};              ///< every row switch, one column
};

/// Returns the colour a row's line is drawn in.
///
/// @param tone the line's tone
/// @return the colour
kit::Colour tone_colour(Tone tone) noexcept {
    if (tone == Tone::warn)
        return kit::colour::lock;
    if (tone == Tone::bad)
        return kit::colour::danger;
    return kit::colour::hint;
}

/// Appends a package badge: the picture, else the first tag's icon, else the letters.
///
/// @param[in,out] building the layout
/// @param mutator the mutator
/// @param rect the badge's square
/// @param clip what drawing may touch
void add_mutator_badge(
    Building& building, const Mutator& mutator, const kit::Rect& rect, const kit::Rect& clip
) {
    std::optional<kit::TagIcon> icon;
    for (const std::string& tag : mutator.tags) {
        icon = kit::tag_icon_of(tag);
        if (icon)
            break;
    }
    add_badge(building, mutator.badge, icon, detail::display_name(mutator), rect, clip);
}

/// Returns the setup's word, already looked up.
///
/// @param hooks how texts are looked up
/// @param setup which setup opened the picker
/// @return the word
std::string setup_word(const library::TextHooks& hooks, Setup setup) {
    std::string_view english = words::setup_skirmish;
    if (setup == Setup::multiplayer)
        english = words::setup_battle;
    else if (setup == Setup::campaign)
        english = words::setup_campaign;
    return std::string(library::shown(hooks, english));
}

/// Returns a filter's word, already looked up.
///
/// @param hooks how texts are looked up
/// @param which the filter
/// @return the word
std::string filter_word(const library::TextHooks& hooks, Filter which) {
    std::string_view english = words::filter_all;
    if (which == Filter::installed)
        english = words::filter_installed;
    else if (which == Filter::downloads)
        english = words::filter_downloads;
    return std::string(library::shown(hooks, english));
}

/// Returns a filter's pill, the word and how many it keeps.
///
/// @param building the layout
/// @param which the filter
/// @return the text
std::string filter_caption(const Building& building, Filter which) {
    const library::TextHooks& hooks = building.picker->inputs.text;
    return library::filled(
        hooks,
        words::filter_with_count,
        {{"filter", filter_word(hooks, which)},
         {"count", std::to_string(filter_count(*building.picker, which))}}
    );
}

/// Returns a tag's compact line, its label and how many the filter keeps.
///
/// @param building the layout
/// @param tag the catalogue id
/// @return the text
std::string tag_caption(const Building& building, std::string_view tag) {
    const library::TextHooks& hooks = building.picker->inputs.text;
    const std::string label(library::tag_label(tag, hooks));
    return library::filled(
        hooks,
        words::tag_with_count,
        {{"tag", label}, {"count", std::to_string(tag_count(*building.picker, tag))}}
    );
}

/// The On number column: the class's least width, or the widest On number shown.
///
/// @param building the layout
/// @param shown the rows
/// @return the width, in points
int32_t measured_number_column(const Building& building, const std::vector<Row>& shown) {
    const bool compact = building.size_class == kit::SizeClass::compact;
    int32_t width = compact ? compact_number_column : number_column;
    for (const Row& row : shown) {
        if (!row.on)
            continue;
        width = std::max(
            width,
            kit::text_width(*building.fonts, kit::FontRole::small, std::to_string(row.number))
        );
    }
    return width;
}

/// Every row switch's width, from the shared OFF and ON, so they share one column.
///
/// @param building the layout
/// @return the width, in points
int32_t measured_switch_width(const Building& building) {
    return kit::switch_width_for(widest_of(
        building,
        kit::FontRole::small,
        {word(building, words::switch_off), word(building, words::switch_on)}
    ));
}

/// Tells whether a control can be a part of a composite stop.
///
/// A control that is missing, disabled or wholly clipped is left out. This
/// does not change the control: a part stays focusable so the arrows can
/// land on it.
///
/// @param building the layout
/// @param id the control
/// @return true when it can take the focus
bool can_stop(Building& building, kit::ControlId id) {
    const kit::Control* control = find_control(building, id);
    return control != nullptr && control->enabled && control->focusable && !out_of_sight(*control);
}

/// Adds the controls that can take the focus as one stop.
///
/// The part the focus is on is the one the keys return to. Otherwise it is
/// the checked part, the filter or tag in use, and otherwise the first.
///
/// @param[in,out] building the layout
/// @param id the one stop
/// @param axis which arrows move among the parts
/// @param role what a screen reader calls the group
/// @param name its automation name
/// @param ids the parts, in order
void add_group(
    Building& building,
    kit::ControlId id,
    kit::CompositeAxis axis,
    kit::CompositeRole role,
    std::string name,
    const std::vector<kit::ControlId>& ids
) {
    kit::Composite group;
    group.id = id;
    group.axis = axis;
    group.role = role;
    group.name = std::move(name);
    const kit::ControlId focused = building.state->interaction.focused;
    bool focus_is_part = false;
    kit::ControlId checked = kit::no_control;
    for (const kit::ControlId part : ids) {
        if (!can_stop(building, part))
            continue;
        group.parts.push_back(part);
        if (part == focused)
            focus_is_part = true;
        if (checked == kit::no_control) {
            const kit::Control* control = find_control(building, part);
            if (control != nullptr && control->checked)
                checked = part;
        }
    }
    if (group.parts.empty())
        return;
    keep_name(building, group.name);
    if (focus_is_part)
        group.current = focused;
    else if (checked != kit::no_control)
        group.current = checked;
    else
        group.current = group.parts.front();
    building.order.push_back(id);
    building.composites.push_back(std::move(group));
}

/// Tells whether the keyboard focus is shown on a control.
///
/// @param building the layout
/// @param id the control
/// @return true while the focus is shown there
bool focused_on(const Building& building, kit::ControlId id) noexcept {
    return kit::focus_ring_visible(building.state->interaction) &&
           building.state->interaction.focused == id;
}

/// Returns a filter pill's width at Kit 2's filter chip height: the kit's
/// pill widened by the height it gains, as the key editor's are, so its
/// words stay clear of the rounder ends. A pill with a tag icon is widened
/// only by how much further in the taller pill sets its icon, so the icon
/// stands as far in from the round end as from the top and the words keep
/// the kit's room beside it.
///
/// @param building the layout
/// @param look the pill
/// @return the width, in points
int32_t filter_pill_width(const Building& building, const kit::PillLook& look) {
    const int32_t height = building.metrics->filter_chip_height;
    const int32_t taller = std::max(height - kit::pill_height(), int32_t{0});
    if (!look.tag.has_value())
        return kit::pill_width(*building.fonts, look) + taller;
    const auto icon_inset = [](int32_t pill) {
        return std::max((pill - (kit::pill_height() - 2)) / 2, int32_t{1});
    };
    return kit::pill_width(*building.fonts, look) + icon_inset(height) -
           icon_inset(kit::pill_height());
}

/// Adds a filter pill or a tag pill.
///
/// @param[in,out] building the layout
/// @param id the control
/// @param name its name
/// @param rect its place
/// @param look its caption and its icon
/// @param active whether it is the filter or the tag in use
void add_filter_pill(
    Building& building,
    kit::ControlId id,
    std::string_view name,
    const kit::Rect& rect,
    kit::PillLook look,
    bool active
) {
    look.state = active ? kit::PillState::active : kit::PillState::inactive;
    look.hovered = hovered(building, id);
    look.focused = focused_on(building, id);
    kit::add_pill(building.list, rect, look, id, keep_name(building, name));
    take_control(building, building.top).checked = active;
}

/// Adds a drop-down over the list, and keeps its menu when that is open.
///
/// @param[in,out] building the layout
/// @param id the control
/// @param name its name
/// @param rect its place
/// @param text its words
/// @param which its menu
/// @param items the menu's items; it cannot be pressed when there are none
/// @param chosen the item shown as chosen
/// @return the control
kit::Control& add_field(
    Building& building,
    kit::ControlId id,
    std::string_view name,
    const kit::Rect& rect,
    std::string_view text,
    Menu which,
    std::vector<MenuEntry> items,
    int32_t chosen
) {
    const kit::Metrics& metrics = *building.metrics;
    const bool enabled = !items.empty();
    const int32_t room = rect.width - metrics.choice_text_inset - metrics.choice_arrow_room;
    kit::ChoiceLook look;
    look.text = cut(building, kit::FontRole::regular, text, room);
    look.hovered = hovered(building, id, enabled);
    look.open = enabled && building.state->menu == which;
    kit::add_choice(building.list, rect, look, id, keep_name(building, name));
    kit::Control& control = take_control(building, building.top);
    for (const MenuEntry& item : items)
        control.parts.push_back(item.word);
    if (look.open)
        building.menu_open = OpenMenu{rect, std::move(items), chosen, std::string(name)};
    return control;
}

/// Adds the search field.
///
/// @param[in,out] building the layout
/// @param rect its place
void add_search_field(Building& building, const kit::Rect& rect) {
    const std::string placeholder = word(building, words::search_mutators);
    kit::SearchLook look;
    look.magnifier = true;
    look.field = building.screen->search;
    look.focused = focused_on(building, controls::search);
    look.hovered = hovered(building, controls::search);
    look.placeholder =
        cut(building, kit::FontRole::regular, placeholder, kit::field_text_rect(rect, look).width);
    kit::add_search(building.list, rect, look, controls::search, keep_name(building, name_search));
    take_control(building, building.top).label = placeholder;
}

/// The three filters, in the order shown.
struct FilterPart {
    Filter filter{};         ///< the filter
    kit::ControlId id{};     ///< its pill
    std::string_view name{}; ///< its pill's name
    std::string_view word{}; ///< its word in Compact's drop-down
};

constexpr FilterPart filter_parts[] = {
    {Filter::all, controls::filter_all, name_filter_all, "all"},
    {Filter::installed, controls::filter_installed, name_filter_installed, "installed"},
    {Filter::downloads, controls::filter_downloads, name_filter_downloads, "downloads"},
};

/// Adds Compact's filter drop-down and the search beside it.
///
/// @param[in,out] building the layout
/// @param tags the tags the filter keeps
void add_compact_filters(Building& building, const std::vector<std::string>& tags) {
    const PickerWindow& window = building.window;
    const Picker& picker = *building.picker;
    const int32_t row = window.body_top + window.gap;
    std::vector<MenuEntry> entries;
    std::vector<std::string> used;
    int32_t chosen = 0;
    for (const FilterPart& part : filter_parts) {
        if (picker.filter == part.filter)
            chosen = static_cast<int32_t>(entries.size());
        entries.push_back(
            {unique_word(used, std::string(part.word)), filter_caption(building, part.filter)}
        );
    }
    for (const std::string& tag : tags) {
        if (picker.tag == tag)
            chosen = static_cast<int32_t>(entries.size());
        entries.push_back({unique_word(used, "tag-" + name_word(tag)), tag_caption(building, tag)});
    }
    const kit::Rect field{window.left, row, compact_filter_width, window.control_height};
    const std::string text = entries[static_cast<std::size_t>(chosen)].caption;
    add_field(
        building,
        controls::filter,
        name_filter,
        field,
        text,
        Menu::filter,
        std::move(entries),
        chosen
    );
    const int32_t search_x = field.x + field.width + 2 * building.metrics->space;
    const int32_t search_w = std::max(window.right - search_x, int32_t{0});
    add_search_field(building, {search_x, row, search_w, window.control_height});
}

/// Adds the filter pills, the tag pills that fit, TAGS and the search.
///
/// @param[in,out] building the layout
/// @param tags the tags the filter keeps
void add_filters(Building& building, const std::vector<std::string>& tags) {
    const kit::Metrics& metrics = *building.metrics;
    const PickerWindow& window = building.window;
    const Picker& picker = *building.picker;
    const int32_t row = window.body_top + window.gap;
    const int32_t row_height = window.control_height;
    const int32_t gap = 2 * metrics.space;
    const bool large = building.size_class == kit::SizeClass::large;
    const int32_t search_w = std::min(
        large ? large_search_width : regular_search_width,
        std::max(window.right - window.left, int32_t{0})
    );
    const int32_t search_x = window.right - search_w;
    const std::string tags_word = word(building, words::tags_menu);
    // Tags is at least as wide as Settings' narrowest button, twice its height.
    const int32_t tags_w = std::max(
        kit::text_width(*building.fonts, kit::FontRole::regular, tags_word) +
            metrics.choice_text_inset + metrics.choice_arrow_room,
        2 * row_height
    );
    const int32_t tags_x = search_x - gap - tags_w;
    kit::Rect pill{window.left, 0, 0, metrics.filter_chip_height};
    pill.y = row + (row_height - pill.height) / 2;

    for (const FilterPart& part : filter_parts) {
        kit::PillLook look;
        look.text = filter_caption(building, part.filter);
        pill.width = filter_pill_width(building, look);
        add_filter_pill(building, part.id, part.name, pill, look, picker.filter == part.filter);
        pill.x += pill.width + metrics.chip_gap;
    }

    std::vector<std::string> used;
    std::vector<MenuEntry> overflow;
    int32_t overflow_chosen = -1;
    for (std::size_t place = 0; place < tags.size(); ++place) {
        const std::string tag_word = unique_word(used, name_word(tags[place]));
        const bool active = picker.tag == tags[place];
        kit::PillLook look;
        look.text = std::string(library::tag_label(tags[place], *building.hooks));
        look.tag = kit::tag_icon_of(tags[place]);
        pill.width = filter_pill_width(building, look);
        if (overflow.empty() && pill.x + pill.width <= tags_x - gap) {
            const kit::ControlId id = controls::first_tag_pill + static_cast<kit::ControlId>(place);
            const std::string name = std::string(name_tags) + "." + tag_word;
            add_filter_pill(building, id, name, pill, look, active);
            building.tag_pills.push_back(id);
            pill.x += pill.width + metrics.chip_gap;
            continue;
        }
        if (active)
            overflow_chosen = static_cast<int32_t>(overflow.size());
        overflow.push_back({tag_word, look.text});
    }
    const bool tags_on = !overflow.empty();
    kit::Control& tags_field = add_field(
        building,
        controls::tags,
        name_tags,
        {tags_x, row, tags_w, row_height},
        tags_word,
        Menu::tags,
        std::move(overflow),
        overflow_chosen
    );
    tags_field.checked = overflow_chosen >= 0;
    if (!tags_on) {
        tags_field.enabled = false;
        tags_field.focusable = false;
    }
    add_search_field(building, {search_x, row, search_w, row_height});
}

/// One piece of the list's scrolling content.
struct ListPiece {
    /// What the piece is.
    enum class Kind : uint8_t {
        hint,    ///< the hint under the filters
        heading, ///< an On or Off heading
        row,     ///< one mutator
        empty,   ///< the sentence when a filter hides every Off row
    };
    Kind kind{Kind::row};             ///< what it is
    int32_t y{};                      ///< the top, in content points
    int32_t height{};                 ///< the height, in points
    bool on_heading{false};           ///< a heading: the On heading when true
    std::size_t row{0};               ///< a row's place in the shown rows
    std::vector<std::string> lines{}; ///< a hint's or an empty sentence's lines
    std::string text{};               ///< a heading's words
};

/// The list's content, measured and not yet drawn.
struct ListPlan {
    std::vector<ListPiece> pieces{}; ///< the hint, the headings and the rows
    int32_t height{0};               ///< the content's height, in points
};

/// Measures the list's hint, headings and rows at a width. Adds nothing.
///
/// @param building the layout
/// @param shown_rows the rows the model gives, in order
/// @param hint_text the hint; empty draws none
/// @param width the content's width, in points
/// @return the plan
ListPlan plan_list(
    const Building& building,
    const std::vector<Row>& shown_rows,
    std::string_view hint_text,
    int32_t width
) {
    const kit::Metrics& metrics = *building.metrics;
    const Picker& picker = *building.picker;
    const bool compact = building.size_class == kit::SizeClass::compact;
    ListPlan plan;
    const auto add_piece = [&](ListPiece::Kind kind, int32_t height) -> ListPiece& {
        ListPiece& piece = plan.pieces.emplace_back();
        piece.kind = kind;
        piece.y = plan.height;
        piece.height = height;
        plan.height += height;
        return piece;
    };
    const auto add_words = [&](ListPiece::Kind kind, std::string_view text, std::size_t most) {
        std::vector<std::string> lines = wrap_lines(building, text, width, most);
        const int32_t count = std::max(static_cast<int32_t>(lines.size()), int32_t{1});
        add_piece(kind, count * metrics.small_line).lines = std::move(lines);
    };
    const auto add_heading = [&](bool on) {
        if (plan.height > 0)
            plan.height += metrics.paragraph_gap;
        ListPiece& piece = add_piece(ListPiece::Kind::heading, metrics.small_line);
        piece.on_heading = on;
        piece.text = cut_tracked(
            building,
            kit::FontRole::small,
            word(building, on ? words::heading_on : words::heading_off),
            width,
            metrics.heading_tracking
        );
        // The rows start clear of the heading over them.
        plan.height += metrics.paragraph_gap;
    };
    const auto add_rows = [&](bool on) {
        for (std::size_t place = 0; place < shown_rows.size(); ++place) {
            if (shown_rows[place].on == on)
                add_piece(ListPiece::Kind::row, row_height_of(building)).row = place;
        }
    };
    const auto is_on = [](const Row& row) { return row.on; };
    const bool any_on = std::any_of(shown_rows.begin(), shown_rows.end(), is_on);
    const bool any_off = !std::all_of(shown_rows.begin(), shown_rows.end(), is_on);
    const bool narrowed =
        picker.filter != Filter::all || !picker.tag.empty() || !picker.query.empty();
    if (!hint_text.empty())
        add_words(ListPiece::Kind::hint, hint_text, compact ? 1 : 2);
    if (any_on)
        add_heading(true);
    add_rows(true);
    if (any_off || (any_on && narrowed))
        add_heading(false);
    if (!any_off && any_on && narrowed)
        add_words(ListPiece::Kind::empty, word(building, words::empty_filtered), 3);
    add_rows(false);
    return plan;
}

/// Returns where a drag's accent line sits in the list's content, in points.
///
/// @param plan the list's content
/// @param shown_rows the rows
/// @param target where the row would land
/// @return the line's top, in content points
int32_t line_at(const ListPlan& plan, const std::vector<Row>& shown_rows, const Drop& target) {
    std::size_t on_count = 0;
    for (const Row& row : shown_rows) {
        if (row.on)
            ++on_count;
    }
    int32_t off_top = -1;
    int32_t last_on_bottom = -1;
    std::vector<int32_t> on_tops;
    for (const ListPiece& piece : plan.pieces) {
        if (piece.kind == ListPiece::Kind::heading && !piece.on_heading)
            off_top = piece.y;
        if (piece.kind != ListPiece::Kind::row)
            continue;
        if (piece.row < shown_rows.size() && shown_rows[piece.row].on) {
            on_tops.push_back(piece.y);
            last_on_bottom = piece.y + piece.height;
        }
    }
    if (target.into_on) {
        const std::size_t place = std::min(target.place, on_count);
        if (place < on_tops.size())
            return on_tops[place];
        if (last_on_bottom >= 0)
            return last_on_bottom;
        if (off_top >= 0)
            return off_top;
        return 0;
    }
    if (off_top >= 0)
        return off_top;
    if (last_on_bottom >= 0)
        return last_on_bottom;
    return 0;
}

/// Keeps what a row paints of the grip or the switch the kit just added.
///
/// @param[in,out] building the layout
/// @param clip what the list is seen through
/// @param paint what the row paints
void take_row_part(Building& building, const kit::Rect& clip, RowPaint paint) {
    if (paint == RowPaint::items) {
        building.list.controls.pop_back();
        building.list.items.back().control = kit::no_control;
        building.list.items.back().clip = clip;
        return;
    }
    take_control(building, building.rows, clip, controls::list_group).focusable = false;
    if (paint == RowPaint::controls)
        building.list.items.pop_back();
}

/// Appends one row at a window row, clipped to the list.
///
/// @param[in,out] building the layout
/// @param shown_rows the rows
/// @param place the row's place
/// @param rect the row, in window points
/// @param clip the list's view
/// @param selected_look the selected face, whatever the model says
/// @param paint the items, the controls, or both
void add_row(
    Building& building,
    const std::vector<Row>& shown_rows,
    std::size_t place,
    const kit::Rect& rect,
    const kit::Rect& clip,
    bool selected_look,
    RowPaint paint
) {
    const kit::Metrics& metrics = *building.metrics;
    const Picker& picker = *building.picker;
    const Row& row = shown_rows[place];
    const bool read_only = picker.inputs.read_only;
    const Mutator* mutator = detail::find_mutator(picker, row.id);
    const auto offset = static_cast<kit::ControlId>(place);
    const kit::ControlId grip_id = controls::first_grip + offset;
    const kit::ControlId switch_id = controls::first_switch + offset;
    const bool visuals = paint != RowPaint::controls;
    const bool named = paint != RowPaint::items;
    const std::string row_name =
        named ? unique_name(building, std::string(name_row_prefix) + name_word(row.id)) : "";
    const auto part_name = [&](std::string_view suffix) {
        const std::string name = row_name + std::string(suffix);
        return named ? keep_name(building, name) : name;
    };
    const auto middle = [&](int32_t height) { return rect.y + (rect.height - height) / 2; };

    int32_t left = rect.x + metrics.list_row_inset;
    if (visuals)
        add_row_ground(building, rect, clip, selected_look);
    if (visuals && row.on) {
        const int32_t width = building.number_width;
        add_text(
            building,
            kit::FontRole::small,
            cut(building, kit::FontRole::small, std::to_string(row.number), width),
            {left, rect.y, width, rect.height},
            kit::colour::quiet,
            clip,
            kit::Align::right
        );
    }
    left += building.number_width + metrics.list_row_gap;

    kit::GripLook grip;
    grip.disabled = read_only;
    grip.hovered = hovered(building, grip_id, !read_only);
    grip.held = held(building, grip_id, !read_only);
    kit::add_grip(
        building.list,
        {left, middle(kit::grip_height), kit::grip_width, kit::grip_height},
        grip,
        grip_id,
        part_name(name_grip_suffix)
    );
    take_row_part(building, clip, paint);
    if (named)
        building.rows.back().label = word(building, words::drag_to_reorder);
    left += kit::grip_width + metrics.list_row_gap;

    if (visuals && mutator != nullptr) {
        const kit::Rect badge{left, middle(row_badge_side), row_badge_side, row_badge_side};
        add_mutator_badge(building, *mutator, badge, clip);
    }
    left += row_badge_side + metrics.list_row_gap;

    const int32_t switch_w = building.row_switch_width;
    const int32_t switch_x = rect.x + rect.width - metrics.list_row_inset - switch_w;
    const std::string name = mutator != nullptr ? detail::display_name(*mutator) : row.id;
    if (visuals) {
        int32_t right = switch_x - metrics.list_row_gap;
        if (row.to_download) {
            const int32_t icon = metrics.state_icon_side;
            right -= icon;
            kit::ChipLook arrow;
            arrow.icon = kit::StateIcon::download_arrow;
            arrow.state = kit::ChipState::get;
            add_mark(building, {right, middle(icon), icon, icon}, arrow, clip);
            right -= metrics.list_row_gap;
        }
        add_row_words(building, rect, clip, left, right, name, row.line, tone_colour(row.tone));
    }

    kit::SwitchLook on;
    on.on = row.on;
    on.locked = row.locked || read_only;
    on.off_caption = word(building, words::switch_off);
    on.on_caption = word(building, words::switch_on);
    on.hovered = hovered(building, switch_id, !on.locked);
    // Settings' switch: its track as tall as the kit's switch, where the
    // row has the room.
    const int32_t switch_h = std::min(metrics.switch_height, rect.height);
    kit::add_switch(
        building.list,
        {switch_x, middle(switch_h), switch_w, switch_h},
        on,
        switch_id,
        part_name(name_switch_suffix)
    );
    take_row_part(building, clip, paint);

    if (visuals)
        add_row_edge(building, rect, clip, selected_look, row.locked);
    if (named)
        add_row_control(building, place, rect, clip, row_name, name, picker.selected == row.id);
}

/// Adds the hint over the rows.
///
/// @param[in,out] building the layout
/// @param rect its place
/// @param lines its lines
/// @param clip what the list is seen through
void add_hint(
    Building& building,
    const kit::Rect& rect,
    const std::vector<std::string>& lines,
    const kit::Rect& clip
) {
    add_lines(building, lines, rect, kit::colour::hint, clip);
    add_label(
        building,
        building.panes,
        controls::hint_label,
        rect,
        name_hint,
        joined(lines),
        clip,
        controls::list_group
    );
}

/// Adds the list when no row shows: the hint, and a sentence in the middle.
///
/// @param[in,out] building the layout
/// @param pane the list's pane
/// @param hint_text the hint; empty for none
void add_empty_list(Building& building, const kit::Rect& pane, std::string_view hint_text) {
    const kit::Metrics& metrics = *building.metrics;
    const bool compact = building.size_class == kit::SizeClass::compact;
    kit::Rect room = pane;
    if (!hint_text.empty()) {
        const std::vector<std::string> lines =
            wrap_lines(building, hint_text, pane.width, compact ? 1 : 2);
        const int32_t height =
            std::max(static_cast<int32_t>(lines.size()), int32_t{1}) * metrics.small_line;
        add_hint(building, {pane.x, pane.y, pane.width, height}, lines, pane);
        room.y += height + metrics.paragraph_gap;
        room.height = std::max(pane.y + pane.height - room.y, int32_t{0});
    }
    const bool none = building.picker->inputs.mutators.empty();
    const int32_t most = std::max(room.height / std::max(metrics.small_line, 1), int32_t{1});
    const std::vector<std::string> lines = wrap_lines(
        building,
        word(building, none ? words::empty_none : words::empty_filtered),
        pane.width,
        static_cast<std::size_t>(most)
    );
    const int32_t block = static_cast<int32_t>(lines.size()) * metrics.small_line;
    kit::Rect first = room;
    first.y += std::max((room.height - block) / 2, int32_t{0});
    add_lines(building, lines, first, kit::colour::hint, room, kit::Align::centre);
    add_list_control(building, pane, name_list, word(building, words::list_label));
}

/// Appends the list pane: the hint, the headings, the rows, and the scroll bar.
///
/// An empty list draws its sentence in the pane and does not scroll. A drag
/// leaves the row's controls on the well and draws the row, as items only,
/// whole inside the list's view. The accent line is drawn when the target
/// is set, under the moving row.
///
/// @param[in,out] building the layout
/// @param pane the pane
/// @param shown_rows the rows the model gives
/// @param hint_text the hint
void add_list(
    Building& building,
    const kit::Rect& pane,
    const std::vector<Row>& shown_rows,
    std::string_view hint_text
) {
    const Picker& picker = *building.picker;
    const std::optional<DragShown>& drag = building.screen->drag;
    add_item(building.list, kit::Role::fill, pane, {}).colour = kit::colour::list;
    if (shown_rows.empty()) {
        add_empty_list(building, pane, hint_text);
        return;
    }
    PaneView view;
    const ListPlan plan =
        fit_pane(building, pane, building.state->list_scroll, view, [&](int32_t width) {
            return plan_list(building, shown_rows, hint_text, width);
        });
    const kit::Rect& port = view.port;

    const ListPiece* dragged = nullptr;
    for (const ListPiece& piece : plan.pieces) {
        const kit::Rect rect = view.at(0, piece.y, port.width, piece.height);
        if (piece.kind == ListPiece::Kind::hint) {
            add_hint(building, rect, piece.lines, port);
        } else if (piece.kind == ListPiece::Kind::heading) {
            kit::HeadingLook look;
            look.text = piece.text;
            add_item(building.list, kit::Role::heading, rect, port).look = std::move(look);
        } else if (piece.kind == ListPiece::Kind::empty) {
            add_lines(building, piece.lines, rect, kit::colour::hint, port, kit::Align::centre);
        } else if (drag && dragged == nullptr && shown_rows[piece.row].id == drag->id) {
            dragged = &piece;
            add_item(building.list, kit::Role::fill, rect, port).colour = kit::colour::well;
            add_row(building, shown_rows, piece.row, rect, port, false, RowPaint::controls);
        } else {
            const bool selected = picker.selected == shown_rows[piece.row].id;
            add_row(building, shown_rows, piece.row, rect, port, selected, RowPaint::both);
        }
    }

    if (dragged != nullptr && drag->target) {
        const int32_t line = line_at(plan, shown_rows, *drag->target);
        add_item(building.list, kit::Role::fill, view.at(0, line, port.width, drag_line), port)
            .colour = kit::colour::accent;
    }
    if (dragged != nullptr) {
        const int32_t lowest = port.y + std::max(port.height - dragged->height, int32_t{0});
        const int32_t top = std::clamp(drag->y, port.y, lowest);
        const kit::Rect rect{port.x, top, port.width, dragged->height};
        add_row(building, shown_rows, dragged->row, rect, port, true, RowPaint::items);
    }
    add_list_control(building, port, name_list, word(building, words::list_label));
    add_scroll_bar(building, building.panes, view, ScreenState::Bar::list, name_list_bar);
}

/// The details, measured.
struct DetailsPlan {
    int32_t height{};                  ///< the content's height
    HeadPlan head{};                   ///< the name, the version and the description
    std::string summary{};             ///< an Off mutator's option line, as drawn
    int32_t summary_y{};               ///< that line's top
    std::vector<OptionPlan> options{}; ///< the options and the clash mode, when it is on
    std::optional<int32_t> order_y{};  ///< the order row's top, when it is on
    std::vector<FactPlan> facts{};     ///< Checked, Works with and Changes
};

/// Returns the version and the author under a mutator's name.
///
/// @param building the layout
/// @param mutator the mutator
/// @return the words; empty when it names neither
std::string version_words(const Building& building, const Mutator& mutator) {
    if (mutator.version.empty() || mutator.author.empty())
        return mutator.version.empty() ? mutator.author : mutator.version;
    return library::filled(
        *building.hooks,
        words::version_author,
        {{"version", mutator.version}, {"author", mutator.author}}
    );
}

/// Returns the mod's name, or the words for a game without one.
///
/// @param building the layout
/// @return the name
std::string mod_words(const Building& building) {
    const std::string& mod = building.picker->inputs.mod_name;
    return mod.empty() ? word(building, words::no_mod) : mod;
}

/// Returns the details' facts: Checked, Works with and Changes.
///
/// @param building the layout
/// @param mutator the mutator
/// @return the facts
std::vector<FactText> facts_of(const Building& building, const Mutator& mutator) {
    const library::TextHooks& hooks = *building.hooks;
    const library::CheckedWords checked =
        library::checked_text(mutator.verdict, mod_words(building), hooks);
    kit::Colour ink = kit::colour::text;
    if (checked.mark == library::Mark::good)
        ink = kit::colour::accent;
    else if (checked.mark == library::Mark::warn)
        ink = kit::colour::lock;
    else if (checked.mark == library::Mark::bad)
        ink = kit::colour::danger;
    std::vector<std::string> layers;
    for (const std::string& id : mutator.layers) {
        const std::string_view layer = library::layer_word(id);
        if (!layer.empty())
            layers.push_back(word(building, layer));
        else if (!id.empty())
            layers.push_back(id);
    }
    return {
        {word(building, library::words::fact_checked), checked.value, ink},
        {word(building, library::words::fact_works_with),
         mutator.works_with_text.empty() ? word(building, library::words::works_with_any)
                                         : mutator.works_with_text},
        {word(building, library::words::fact_changes), detail::join_names(hooks, layers)},
    };
}

/// Measures the details.
///
/// @param building the layout
/// @param mutator the mutator
/// @param chosen its On record; null when it is off
/// @param width the content's width
/// @return the plan
DetailsPlan plan_details(
    const Building& building, const Mutator& mutator, const Chosen* chosen, int32_t width
) {
    const kit::Metrics& metrics = *building.metrics;
    const Picker& picker = *building.picker;
    const bool locked = picker.inputs.read_only;
    DetailsPlan plan;
    int32_t pen = 0;
    plan.head = measure_head(
        building,
        detail::display_name(mutator),
        version_words(building, mutator),
        mutator.description,
        width,
        pen
    );
    if (chosen == nullptr) {
        const std::string summary = default_options_text(picker, mutator.id);
        if (!summary.empty()) {
            pen += metrics.paragraph_gap;
            plan.summary_y = pen;
            plan.summary = cut(building, kit::FontRole::regular, one_line(summary), width);
            pen += plan.summary.empty() ? 0 : metrics.regular_line;
        }
    } else {
        for (std::size_t place = 0; place < mutator.options.size(); ++place) {
            const OptionSpec& spec = mutator.options[place];
            std::string value = detail::chosen_value(*chosen, spec.id);
            if (value.empty())
                value = spec.fallback;
            plan.options.push_back(measure_option(
                building, spec, place, name_option_prefix, value, locked, option_rules, width, pen
            ));
        }
        if (mutator.brings) {
            const std::string label = word(building, words::clash_label);
            OptionPlan clash =
                measure_label(building, controls::clash, name_clash, label, width, pen);
            clash.locked = locked;
            clash.chosen = chosen->clash.value_or(Clash::replace) == Clash::add ? 0 : 1;
            clash.captions = {
                word(building, words::clash_mode_add), word(building, words::clash_mode_replace)
            };
            clash.parts = {"add", "replace"};
            measure_levels(building, clash, width, pen);
            plan.options.push_back(std::move(clash));
        }
        // Only the mutators that are on are applied in an order.
        pen += metrics.paragraph_gap;
        plan.order_y = pen;
        pen += metrics.control_height;
    }
    plan.facts = measure_facts(building, facts_of(building, mutator), width, 2, pen);
    plan.height = pen;
    return plan;
}

/// Adds the order row: its label, ▲ UP and ▼ DOWN.
///
/// @param[in,out] building the layout
/// @param view the details
/// @param top the row's top, in the content
/// @param id the mutator's id
/// @param on_at its place in the On list
void add_order(
    Building& building, const PaneView& view, int32_t top, std::string_view id, std::size_t on_at
) {
    const kit::Metrics& metrics = *building.metrics;
    const Band band = allowed_places(*building.picker, id);
    const bool may_move = !building.picker->inputs.read_only && band.first <= band.last;
    const std::string up = word(building, words::order_up);
    const std::string down = word(building, words::order_down);
    const int32_t gap = 2 * metrics.space;
    const int32_t up_w = picker_button_width(*building.fonts, metrics, up);
    const int32_t down_w = picker_button_width(*building.fonts, metrics, down);
    const int32_t down_x = std::max(view.port.width - down_w, int32_t{0});
    const int32_t up_x = std::max(down_x - gap - up_w, int32_t{0});
    const int32_t label_w = std::max(up_x - gap, int32_t{0});
    add_text(
        building,
        kit::FontRole::regular,
        cut(building, kit::FontRole::regular, word(building, words::order_label), label_w),
        view.at(0, top, label_w, metrics.control_height),
        kit::colour::text,
        view.port
    );
    const auto add = [&](kit::ControlId button,
                         std::string_view name,
                         const std::string& caption,
                         int32_t x,
                         int32_t width,
                         bool enabled) {
        kit::ButtonLook look;
        look.caption = caption;
        look.style = kit::ButtonStyle::plain;
        look.enabled = enabled;
        look.hovered = hovered(building, button, enabled);
        look.held = held(building, button, enabled);
        look.font = kit::FontRole::regular;
        const kit::Rect rect = view.at(x, top, width, metrics.control_height);
        kit::add_button(building.list, rect, look, button, keep_name(building, name));
        take_control(building, building.detail, view.port, controls::details_group);
    };
    add(controls::up, name_up, up, up_x, up_w, may_move && on_at > band.first);
    add(controls::down, name_down, down, down_x, down_w, may_move && on_at < band.last);
}

/// Appends the details pane, scrolled when it holds more than it shows.
///
/// Nothing is added when no mutator is selected. Read-only locks every option.
///
/// @param[in,out] building the layout
/// @param pane the pane
void add_details(Building& building, const kit::Rect& pane) {
    add_item(building.list, kit::Role::fill, pane, {}).colour = kit::colour::list;
    const Picker& picker = *building.picker;
    const Mutator* mutator =
        picker.selected ? detail::find_mutator(picker, *picker.selected) : nullptr;
    if (mutator == nullptr)
        return;
    const std::optional<std::size_t> on_at = detail::on_index(picker, mutator->id);
    const Chosen* chosen = on_at ? &picker.on[*on_at] : nullptr;
    PaneView view;
    const DetailsPlan plan =
        fit_pane(building, pane, building.state->details_scroll, view, [&](int32_t width) {
            return plan_details(building, *mutator, chosen, width);
        });
    const kit::Rect badge = view.at(0, 0, details_badge_side, details_badge_side);
    add_mutator_badge(building, *mutator, badge, view.port);
    add_head(building, view, plan.head);
    add_text(
        building,
        kit::FontRole::regular,
        plan.summary,
        view.at(0, plan.summary_y, view.port.width, building.metrics->regular_line),
        kit::colour::text,
        view.port
    );
    for (const OptionPlan& option : plan.options)
        add_option(building, view, option);
    if (plan.order_y)
        add_order(building, view, *plan.order_y, mutator->id, *on_at);
    add_facts(building, view, plan.facts);
    add_scroll_bar(building, building.detail, view, ScreenState::Bar::details, name_details_bar);
}

/// Adds the verdict chip at the footer's left.
///
/// @param[in,out] building the layout
/// @param foot the footer's words
/// @param[in,out] left its first column; moved past it
/// @param right the column after the room it has
void add_verdict(Building& building, const Footer& foot, int32_t& left, int32_t right) {
    const kit::Metrics& metrics = *building.metrics;
    const PickerWindow& window = building.window;
    const int32_t room = std::max(right - left, int32_t{0});
    kit::ChipLook look;
    if (foot.chip_mark == library::Mark::good)
        look.state = kit::ChipState::installed;
    else if (foot.chip_mark == library::Mark::warn)
        look.state = kit::ChipState::update;
    else if (foot.chip_mark == library::Mark::bad)
        look.state = kit::ChipState::problem;
    else
        look.state = kit::ChipState::get;
    look.text = cut(building, kit::FontRole::small, foot.chip, room - 2 * metrics.chip_padding);
    int32_t width = kit::chip_width(*building.fonts, look);
    if (width > room) {
        look.text.clear();
        width = std::min(kit::chip_width(*building.fonts, look), room);
    }
    if (width <= 0)
        return;
    const int32_t top = window.footer_top + (window.footer_height - metrics.chip_height) / 2;
    const kit::Rect rect{left, top, width, metrics.chip_height};
    add_mark(building, rect, look, {});
    add_label(building, building.footer, controls::verdict_label, rect, name_verdict, look.text);
    left += width + 2 * metrics.space;
}

/// Adds the footer: its buttons from the right, then the verdict and the summary.
///
/// @param[in,out] building the layout
/// @param page true on Compact's details page
void add_footer(Building& building, bool page) {
    const Picker& picker = *building.picker;
    const PickerWindow& window = building.window;
    const Footer foot = footer(picker);
    const bool compact = building.size_class == kit::SizeClass::compact;
    const bool read_only = picker.inputs.read_only;
    add_picker_footer(building.list, *building.metrics, window);
    int32_t cursor = window.right;
    if (read_only) {
        add_footer_button(building, cursor, controls::done, name_done, words::close_button, true);
    } else {
        const bool usable = use_these_enabled(picker);
        add_footer_button(
            building, cursor, controls::use, name_use, words::use_these, true, usable
        );
    }
    if (!read_only && page)
        add_footer_button(building, cursor, controls::back, name_back, words::back_button, false);
    if (!read_only && !page)
        add_footer_button(building, cursor, controls::cancel, name_cancel, words::cancel, false);
    if (!read_only && !page && compact) {
        const bool found =
            picker.selected && detail::find_mutator(picker, *picker.selected) != nullptr;
        add_footer_button(
            building, cursor, controls::details, name_details, words::details_button, false, found
        );
    }
    int32_t left = window.left;
    if (!read_only && !compact && !page && !foot.chip.empty())
        add_verdict(building, foot, left, cursor);
    const std::string& waiting = building.screen->waiting;
    add_summary(building, left, cursor, name_summary, waiting.empty() ? foot.summary : waiting);
}

/// Puts the controls in Tab's order. The three filter pills are one stop, and
/// the tag pills are another. TAGS, the overflow menu, stays its own stop.
/// Compact's drop-down is one control already.
///
/// @param[in,out] building the layout
void declare_tabs(Building& building) {
    add_stops(building, {controls::filter});
    add_group(
        building,
        controls::filters_group,
        kit::CompositeAxis::row,
        kit::CompositeRole::tab_list,
        std::string(name_filters),
        {controls::filter_all, controls::filter_installed, controls::filter_downloads}
    );
    add_group(
        building,
        controls::tags_group,
        kit::CompositeAxis::row,
        kit::CompositeRole::tab_list,
        std::string(name_tag_pills),
        building.tag_pills
    );
    add_stops(building, {controls::tags, controls::search, controls::list});
    add_stops(building, building.option_ids);
    add_stops(
        building,
        {controls::up,
         controls::down,
         controls::details,
         controls::back,
         controls::cancel,
         controls::use,
         controls::done,
         controls::close_mark}
    );
}

/// Lays the picker out. `page` is Compact's details page: no list and no filters.
///
/// @param picker the picker
/// @param state the screen's state
/// @param frame the frame
/// @param fonts the fonts
/// @param page the details page
/// @return the display list
kit::DisplayList
lay(const Picker& picker,
    const ScreenState& state,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    bool page) {
    const bool compact = frame.size_class == kit::SizeClass::compact;
    const bool large = frame.size_class == kit::SizeClass::large;
    const std::vector<Row> shown_rows = rows(picker);
    const std::string hint_text = hint(picker);
    Building building;
    building.picker = &picker;
    building.screen = &state;
    start(building, state, frame, fonts, picker.inputs.text);
    building.number_width = measured_number_column(building, shown_rows);
    building.row_switch_width = measured_switch_width(building);
    const PickerWindow& window = building.window;
    add_header(
        building,
        words::title_open_annihilation,
        words::title_mutators_header,
        library::filled(
            *building.hooks,
            words::context_setup,
            {{"setup", setup_word(*building.hooks, picker.inputs.setup)},
             {"mod", mod_words(building)}}
        )
    );
    add_close_mark(building, name_close, words::close_button);
    // The panes start a gap under the filter row, or under the header on
    // Compact's details page.
    int32_t top = window.body_top + window.gap;
    if (!page) {
        const std::vector<std::string> tags = tags_shown(picker);
        if (compact)
            add_compact_filters(building, tags);
        else
            add_filters(building, tags);
        top += window.control_height + window.gap;
    }
    const kit::Rect body = body_from(building, top);
    if (page) {
        add_details(building, body);
    } else if (compact) {
        add_list(building, body, shown_rows, hint_text);
    } else {
        const Panes panes =
            split_panes(building, body, large ? large_list_width : regular_list_width);
        add_list(building, panes.list, shown_rows, hint_text);
        add_details(building, panes.details);
    }
    add_footer(building, page);
    declare_tabs(building);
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

} // namespace oa::ui::mutator_picker
