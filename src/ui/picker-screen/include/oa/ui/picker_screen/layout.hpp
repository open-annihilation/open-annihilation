// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What both pickers' layouts are built from: the texts cut to their room,
// the header, the two panes and their scroll bars, a row's ground and words,
// the option controls, the facts, the footer, Tab's order, the focus ring
// and the open drop-down. A picker says what its rows, its details and its
// footer hold, and in which order. Nothing here looks a model up.
#pragma once

#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/tag_icon.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/picker_screen/option.hpp"
#include "oa/ui/picker_screen/state.hpp"
#include "oa/ui/picker_screen/window.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::picker_screen {

/// One item of an open drop-down.
struct MenuEntry {
    std::string word{};    ///< the automation word
    std::string caption{}; ///< the words shown
};

/// The drop-down a layout drew open.
struct OpenMenu {
    kit::Rect field{};              ///< its field
    std::vector<MenuEntry> items{}; ///< its items, in order
    int32_t chosen{-1};             ///< the item shown as chosen
    std::string name{};             ///< the field's control's name
};

/// A layout while it is built. A picker's own adds its model. The controls
/// are kept in groups, because a press tries them in the groups' order.
struct Building {
    const ScreenState* state{};               ///< the screen's state
    const kit::Fonts* fonts{};                ///< the fonts texts are measured in
    const kit::Metrics* metrics{};            ///< the class's metrics
    const library::TextHooks* hooks{};        ///< how texts are looked up
    kit::SizeClass size_class{};              ///< the class
    PickerWindow window{};                    ///< the window's rows and columns
    kit::DisplayList list{};                  ///< the items; controls move to the groups
    std::vector<kit::Control> menu{};         ///< an open drop-down's items, tried first
    std::vector<kit::Control> top{};          ///< what is over the panes, and the close mark
    std::vector<kit::Control> rows{};         ///< the list's rows and their parts
    std::vector<kit::Control> panes{};        ///< the list and its scroll bar
    std::vector<kit::Control> detail{};       ///< the details' controls
    std::vector<kit::Control> footer{};       ///< the footer's buttons and labels
    std::vector<kit::ControlId> order{};      ///< Tab's order
    std::vector<kit::Composite> composites{}; ///< groups that are one stop of that order
    std::vector<std::string> names{};         ///< the names given so far
    std::vector<kit::ControlId> option_ids{}; ///< the option controls, in the order drawn
    std::optional<OpenMenu> menu_open{};      ///< the open drop-down
};

/// Begins a layout: the window's size and its panel.
///
/// @param[out] building the layout
/// @param state the screen's state
/// @param frame the frame the layer gives
/// @param fonts the fonts the texts are measured in
/// @param hooks how texts are looked up
void start(
    Building& building,
    const ScreenState& state,
    const kit::Frame& frame,
    const kit::Fonts& fonts,
    const library::TextHooks& hooks
);

/// Ends a layout: the focus ring, the open drop-down, and the controls in
/// the order a press tries them.
///
/// @param[in,out] building the layout
/// @return the display list
[[nodiscard]] kit::DisplayList finish(Building& building);

// ---- Names and texts ----

/// Looks a text up.
///
/// @param building the layout
/// @param english the catalogue's English
/// @return the text to show
[[nodiscard]] std::string word(const Building& building, std::string_view english);

/// Gives a control a name no other has, with a number after one that is taken.
///
/// @param[in,out] building the layout
/// @param name the name wanted
/// @return the name given
[[nodiscard]] std::string unique_name(Building& building, std::string name);

/// Keeps a name, so that unique_name does not give it again.
///
/// @param[in,out] building the layout
/// @param name the name
/// @return the name
std::string keep_name(Building& building, std::string_view name);

/// Returns a word the list does not hold yet, and adds it.
///
/// @param[in,out] used the words so far
/// @param word the word wanted
/// @return the word, with a number after it when it was taken
[[nodiscard]] std::string unique_word(std::vector<std::string>& used, std::string word);

/// Returns a text as one word of an automation name: letters a to z and
/// digits kept, capitals made small, every other run of characters one
/// hyphen, none at either end, at most 40 bytes. "x" when nothing is kept.
///
/// @param text the text, in UTF-8
/// @return the word
[[nodiscard]] std::string name_word(std::string_view text);

/// Cuts a text to a width with an ellipsis.
///
/// @param building the layout
/// @param role the font
/// @param piece the text
/// @param width the room, in points
/// @return the text; empty when not even the ellipsis fits
[[nodiscard]] std::string
cut(const Building& building, kit::FontRole role, std::string_view piece, int32_t width);

/// Cuts a text drawn with space between its letters.
///
/// @param building the layout
/// @param role the font
/// @param piece the text
/// @param width the room, in points
/// @param tracking the space between two letters, in points
/// @return the text; empty when nothing fits
[[nodiscard]] std::string cut_tracked(
    const Building& building,
    kit::FontRole role,
    std::string_view piece,
    int32_t width,
    int32_t tracking
);

/// Wraps a text in the small font.
///
/// @param building the layout
/// @param piece the text
/// @param width the room, in points
/// @param most_lines the most lines; the last ends in an ellipsis when more were cut
/// @return the lines
[[nodiscard]] std::vector<std::string>
wrap_lines(const Building& building, std::string_view piece, int32_t width, std::size_t most_lines);

/// Joins a text's lines with spaces.
///
/// @param text the text
/// @return one line
[[nodiscard]] std::string one_line(std::string_view text);

/// Joins lines that were wrapped apart, for a control that reads them.
///
/// @param lines the lines
/// @return the words
[[nodiscard]] std::string joined(const std::vector<std::string>& lines);

/// Returns the widest of some captions.
///
/// @param building the layout
/// @param role the font
/// @param captions the captions
/// @return the width, in points
[[nodiscard]] int32_t
widest_of(const Building& building, kit::FontRole role, const std::vector<std::string>& captions);

// ---- Items and controls ----

/// Adds an item.
///
/// @param[in,out] list the display list
/// @param role what it is
/// @param rect its place
/// @param clip what it is seen through; empty is the window
/// @return the item
kit::Item&
add_item(kit::DisplayList& list, kit::Role role, const kit::Rect& rect, const kit::Rect& clip);

/// Adds a text. Nothing when the text or its box is empty.
///
/// @param[in,out] building the layout
/// @param role the font
/// @param drawn the text, already cut
/// @param box its place
/// @param ink its colour
/// @param clip what it is seen through; empty is the window
/// @param align where it stands in the box
void add_text(
    Building& building,
    kit::FontRole role,
    std::string drawn,
    const kit::Rect& box,
    kit::Colour ink,
    const kit::Rect& clip,
    kit::Align align = kit::Align::left
);

/// Adds lines of small text, one under another.
///
/// @param[in,out] building the layout
/// @param lines the lines
/// @param first the first line's place; its height is not read
/// @param ink their colour
/// @param clip what they are seen through; empty is the window
/// @param align where they stand
void add_lines(
    Building& building,
    const std::vector<std::string>& lines,
    kit::Rect first,
    kit::Colour ink,
    const kit::Rect& clip,
    kit::Align align = kit::Align::left
);

/// Adds a control that only names words on the screen.
///
/// @param[in,out] building the layout
/// @param[in,out] group the group it joins
/// @param id the control
/// @param rect its place
/// @param name its name
/// @param read the words
/// @param clip what it is seen through; empty is the window
/// @param scroll_group the pane it is in; -1 is none
void add_label(
    Building& building,
    std::vector<kit::Control>& group,
    kit::ControlId id,
    const kit::Rect& rect,
    std::string_view name,
    std::string read,
    const kit::Rect& clip = {},
    int32_t scroll_group = -1
);

/// Moves the control the kit just added into a group.
///
/// @param[in,out] building the layout
/// @param[in,out] group the group
/// @return the control
kit::Control& take_control(Building& building, std::vector<kit::Control>& group);

/// Moves the control the kit just added into a pane's group, and clips it
/// and the last item to the pane.
///
/// @param[in,out] building the layout
/// @param[in,out] group the group
/// @param port what the pane is seen through
/// @param scroll_group the pane
/// @return the control
kit::Control& take_control(
    Building& building,
    std::vector<kit::Control>& group,
    const kit::Rect& port,
    int32_t scroll_group
);

/// Tells whether the pointer is over a control that can be pressed.
///
/// @param building the layout
/// @param id the control
/// @param enabled whether it can be pressed
/// @return true when it is drawn hovered
[[nodiscard]] bool hovered(const Building& building, kit::ControlId id, bool enabled = true);

/// Tells whether a control is drawn held down.
///
/// @param building the layout
/// @param id the control
/// @param enabled whether it can be pressed
/// @return true while the press is over it
[[nodiscard]] bool held(const Building& building, kit::ControlId id, bool enabled = true);

/// Finds a control the layout has placed.
///
/// @param[in,out] building the layout
/// @param id the control
/// @return the control; null when there is none
[[nodiscard]] kit::Control* find_control(Building& building, kit::ControlId id);

/// Tells whether a control's pane hides all of it.
///
/// @param control the control
/// @return true when no part of it shows
[[nodiscard]] bool out_of_sight(const kit::Control& control);

/// Adds stops to Tab's order. A control that is not placed or cannot take
/// the focus is passed over.
///
/// @param[in,out] building the layout
/// @param ids the controls, in order
void add_stops(Building& building, const std::vector<kit::ControlId>& ids);

// ---- The window ----

/// Adds the header: the mark, the title, and the setup and the mod after it.
///
/// @param[in,out] building the layout
/// @param title the title's English
/// @param second a second word's English; empty when the header has none
/// @param context the words after the title, already looked up
void add_header(
    Building& building, std::string_view title, std::string_view second, std::string_view context
);

/// Adds the header's close mark.
///
/// @param[in,out] building the layout
/// @param name its name
/// @param english the words it reads
void add_close_mark(Building& building, std::string_view name, std::string_view english);

/// Returns the panes' room, down to a space over the footer's rule.
///
/// @param building the layout
/// @param top its first row
/// @return the room
[[nodiscard]] kit::Rect body_from(const Building& building, int32_t top);

/// The list and the details, side by side.
struct Panes {
    kit::Rect list{};    ///< the list
    kit::Rect details{}; ///< the details
};

/// Splits the panes' room.
///
/// @param building the layout
/// @param body the room
/// @param list_width the list's width, in points
/// @return both panes
[[nodiscard]] Panes
split_panes(const Building& building, const kit::Rect& body, int32_t list_width);

/// Adds a footer button at the left of the last one.
///
/// @param[in,out] building the layout
/// @param[in,out] cursor the column after the button; moved past it
/// @param id the control
/// @param name its name
/// @param english its words
/// @param accent true for the button that uses the choice
/// @param enabled whether it can be pressed
void add_footer_button(
    Building& building,
    int32_t& cursor,
    kit::ControlId id,
    std::string_view name,
    std::string_view english,
    bool accent,
    bool enabled = true
);

/// Adds the footer's summary, when it has room.
///
/// @param[in,out] building the layout
/// @param left its first column
/// @param right the column after its last
/// @param name its name
/// @param source its words, already looked up
void add_summary(
    Building& building, int32_t left, int32_t right, std::string_view name, std::string_view source
);

// ---- The panes ----

/// A pane, its content and how far that is scrolled.
struct PaneView {
    kit::Rect pane{}; ///< the pane, its scroll bar included
    kit::Rect port{}; ///< what the content is seen through
    int32_t height{}; ///< the content's height, in points
    int32_t limit{};  ///< the greatest offset, in points
    int32_t offset{}; ///< how far it is scrolled, in points
    bool scrolling{}; ///< the content is taller than the pane

    /// Returns a place in the content as a place in the window.
    ///
    /// @param x its left column, in the content
    /// @param y its top row, in the content
    /// @param width its columns
    /// @param rows its height
    /// @return the place, in window points
    [[nodiscard]] kit::Rect at(int32_t x, int32_t y, int32_t width, int32_t rows) const;
};

/// Returns a pane's view of its content.
///
/// @param building the layout
/// @param pane the pane
/// @param height the content's height, in points
/// @param scrolling the content was taller than the pane at the pane's whole width
/// @param scrolled how far the state says it is scrolled
/// @return the view
[[nodiscard]] PaneView view_of(
    const Building& building,
    const kit::Rect& pane,
    int32_t height,
    bool scrolling,
    int32_t scrolled
);

/// Plans a pane's content: at the pane's whole width, and once more beside
/// the scroll bar when that is too tall.
///
/// @param building the layout
/// @param pane the pane
/// @param scrolled how far the state says it is scrolled
/// @param[out] view the pane's view of the plan
/// @param measure plans the content at a width; its plan has a height
/// @return the plan
template <typename Measure>
[[nodiscard]] auto fit_pane(
    const Building& building,
    const kit::Rect& pane,
    int32_t scrolled,
    PaneView& view,
    const Measure& measure
) {
    auto plan = measure(pane.width);
    const bool scrolling = plan.height > pane.height;
    if (scrolling)
        plan = measure(view_of(building, pane, plan.height, true, 0).port.width);
    view = view_of(building, pane, plan.height, scrolling, scrolled);
    return plan;
}

/// Adds a pane's scroll bar. Nothing when the pane does not scroll.
///
/// @param[in,out] building the layout
/// @param[in,out] group the group its control joins
/// @param view the pane
/// @param which the bar
/// @param name its name
void add_scroll_bar(
    Building& building,
    std::vector<kit::Control>& group,
    const PaneView& view,
    ScreenState::Bar which,
    std::string_view name
);

/// Adds the list's own control, the one that takes the focus.
///
/// @param[in,out] building the layout
/// @param port what the list is seen through
/// @param name its name
/// @param label the words it reads; empty for none
void add_list_control(
    Building& building, const kit::Rect& port, std::string_view name, std::string label
);

/// Returns a row's height at the size class.
///
/// @param building the layout
/// @return the height, in points
[[nodiscard]] int32_t row_height_of(const Building& building);

/// Adds a badge: its picture, else an icon, else letters.
///
/// @param[in,out] building the layout
/// @param badge the picture; null when there is none
/// @param tag the icon used without a picture; none for letters
/// @param letters_of the name the letters are taken from
/// @param rect its place
/// @param clip what it is seen through
void add_badge(
    Building& building,
    const library::Badge* badge,
    std::optional<kit::TagIcon> tag,
    std::string_view letters_of,
    const kit::Rect& rect,
    const kit::Rect& clip
);

/// Adds a chip or an icon that takes no press.
///
/// @param[in,out] building the layout
/// @param rect its place
/// @param look what it shows
/// @param clip what it is seen through
void add_mark(
    Building& building, const kit::Rect& rect, const kit::ChipLook& look, const kit::Rect& clip
);

/// Adds a row's background and the line under it.
///
/// @param[in,out] building the layout
/// @param rect the row
/// @param clip what it is seen through
/// @param selected whether it is drawn selected
void add_row_ground(
    Building& building, const kit::Rect& rect, const kit::Rect& clip, bool selected
);

/// Adds a row's name and the line under it.
///
/// @param[in,out] building the layout
/// @param rect the row
/// @param clip what it is seen through
/// @param left the words' first column
/// @param right the column after their last
/// @param name the name
/// @param line the line under it
/// @param ink the line's colour
void add_row_words(
    Building& building,
    const kit::Rect& rect,
    const kit::Rect& clip,
    int32_t left,
    int32_t right,
    std::string_view name,
    std::string_view line,
    kit::Colour ink
);

/// Adds what lies over a row: the selection's outline and a locked row's fade.
///
/// @param[in,out] building the layout
/// @param rect the row
/// @param clip what it is seen through
/// @param selected whether it is drawn selected
/// @param locked whether it cannot be chosen
void add_row_edge(
    Building& building, const kit::Rect& rect, const kit::Rect& clip, bool selected, bool locked
);

/// Adds a row's control.
///
/// @param[in,out] building the layout
/// @param place the row's place
/// @param rect the row
/// @param clip what it is seen through
/// @param name its control's name
/// @param text the words it reads
/// @param selected whether it is the selected row
void add_row_control(
    Building& building,
    std::size_t place,
    const kit::Rect& rect,
    const kit::Rect& clip,
    std::string name,
    std::string text,
    bool selected
);

// ---- The details ----

/// The top of the details, measured.
struct HeadPlan {
    std::string name{};                     ///< the name, as drawn
    std::string version{};                  ///< the version and author, as drawn
    int32_t name_x{};                       ///< the name's first column
    int32_t name_y{};                       ///< the name's top
    int32_t name_w{};                       ///< the name's columns
    std::vector<std::string> description{}; ///< the description, wrapped
    int32_t description_y{};                ///< the description's top
};

/// Measures the top of the details: a badge, the name, the version and the
/// description.
///
/// @param building the layout
/// @param name the name
/// @param version the version and author; empty for none
/// @param description the description
/// @param width the content's width
/// @param[out] pen the row under it
/// @return the plan
[[nodiscard]] HeadPlan measure_head(
    const Building& building,
    std::string_view name,
    std::string_view version,
    std::string_view description,
    int32_t width,
    int32_t& pen
);

/// Adds the top of the details, without the badge.
///
/// @param[in,out] building the layout
/// @param view the details
/// @param head the plan
void add_head(Building& building, const PaneView& view, const HeadPlan& head);

/// Where the pickers' option controls are not the same.
struct OptionRules {
    /// A switch is as wide as its captions need, which are cut when there is
    /// no room. Otherwise it is as wide as the kit's switch.
    bool switch_fits_captions{};
    /// The most columns of a slider without its value.
    int32_t most_slider_width{std::numeric_limits<int32_t>::max()};
};

/// Which control sets an option.
enum class OptionForm : uint8_t {
    levels, ///< a strip of levels
    choice, ///< a drop-down
    toggle, ///< an Off/On switch
    slider, ///< a slider
};

/// One control of the details under its label, measured.
struct OptionPlan {
    kit::ControlId id{kit::no_control};  ///< its control
    std::string name{};                  ///< its control's name
    std::string option{};                ///< the option's id, for a drop-down
    OptionForm form{OptionForm::choice}; ///< its control's form
    int32_t label_y{};                   ///< the label's top
    int32_t control_y{};                 ///< the control's top
    int32_t control_h{};                 ///< the control's height
    int32_t control_w{};                 ///< the control's width
    int32_t value_w{};                   ///< a slider's value's width
    int32_t level_width{};               ///< one level's columns
    std::size_t chosen{};                ///< the chosen level or choice
    bool on{};                           ///< a switch's state
    int32_t stop{};                      ///< a slider's stop
    int32_t stops{2};                    ///< a slider's stops
    bool locked{};                       ///< it cannot be changed
    std::string label{};                 ///< the label, as drawn
    std::string text{};                  ///< a drop-down's text or a slider's value, as drawn
    std::vector<std::string> captions{}; ///< a strip's, a menu's or a switch's captions
    std::vector<std::string> parts{};    ///< the automation words
};

/// Starts a control of the details: the space over it and its label.
///
/// @param building the layout
/// @param id the control
/// @param name its name
/// @param label its label, already looked up
/// @param width the content's width
/// @param[in,out] pen the row it starts at; moved to the control's top
/// @return the plan, its form still to be measured
[[nodiscard]] OptionPlan measure_label(
    const Building& building,
    kit::ControlId id,
    std::string_view name,
    std::string_view label,
    int32_t width,
    int32_t& pen
);

/// Measures a strip of levels from its captions, which are cut when the
/// strip is wider than the details.
///
/// @param building the layout
/// @param[in,out] plan the control
/// @param width the content's width
/// @param[in,out] pen the control's top; moved under it
void measure_levels(const Building& building, OptionPlan& plan, int32_t width, int32_t& pen);

/// Measures a switch from its two captions.
///
/// @param building the layout
/// @param[in,out] plan the control
/// @param rules how the picker sizes it
/// @param width the content's width
/// @param[in,out] pen the control's top; moved under it
void measure_switch(
    const Building& building,
    OptionPlan& plan,
    const OptionRules& rules,
    int32_t width,
    int32_t& pen
);

/// Measures an option. A toggle is a switch, a number a slider, up to four
/// choices a strip, and more a drop-down.
///
/// @param building the layout
/// @param spec the option
/// @param place its place in the details
/// @param name_prefix what its control's name starts with
/// @param value its value now
/// @param locked whether it cannot be changed
/// @param rules how the picker sizes it
/// @param width the content's width
/// @param[in,out] pen the row it starts at; moved under it
/// @return the plan
[[nodiscard]] OptionPlan measure_option(
    const Building& building,
    const OptionSpec& spec,
    std::size_t place,
    std::string_view name_prefix,
    std::string_view value,
    bool locked,
    const OptionRules& rules,
    int32_t width,
    int32_t& pen
);

/// Adds a control of the details and its label, and keeps its drop-down when
/// that is open.
///
/// @param[in,out] building the layout
/// @param view the details
/// @param plan the control
void add_option(Building& building, const PaneView& view, const OptionPlan& plan);

/// One fact of the details.
struct FactText {
    std::string label{};                 ///< its label; empty when the value stands alone
    std::string value{};                 ///< its value
    kit::Colour ink = kit::colour::text; ///< the value's colour
};

/// One fact, measured.
struct FactPlan {
    int32_t y{};                         ///< its top
    int32_t label_width{};               ///< the label's columns
    int32_t value_x{};                   ///< the value's first column
    int32_t value_w{};                   ///< the value's columns
    std::string label{};                 ///< the label, as drawn
    std::vector<std::string> lines{};    ///< the value, wrapped
    kit::Colour ink = kit::colour::text; ///< the value's colour
};

/// Measures the facts, their values in one column.
///
/// @param building the layout
/// @param facts the facts
/// @param width the content's width
/// @param most_lines the most lines of one value
/// @param[in,out] pen the row they start at; moved under them
/// @return the plans; none when there is no fact
[[nodiscard]] std::vector<FactPlan> measure_facts(
    const Building& building,
    const std::vector<FactText>& facts,
    int32_t width,
    std::size_t most_lines,
    int32_t& pen
);

/// Adds the facts.
///
/// @param[in,out] building the layout
/// @param view the details
/// @param facts the plans
void add_facts(Building& building, const PaneView& view, const std::vector<FactPlan>& facts);

} // namespace oa::ui::picker_screen
