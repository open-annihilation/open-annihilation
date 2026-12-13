// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window and widget operations over a record the caller supplies.
//
// Geometry, flags, names, children and key codes are member pointers or a
// table the caller fills in. The toolkit's own windows pass their members
// and toolkit_keys(). Another record may be any size, and every field may
// sit at any offset. Nothing here names another game's numbers.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace oa::boneyards {

/// Pixels added to a rectangle's width and height when it is stored as a size.
///
/// The toolkit's windows pass toolkit_rect_span, so a rectangle from x1 to x2
/// is x2 - x1 + 1 wide. A caller that stores the raw edge difference passes 0.
inline constexpr int32_t toolkit_rect_span = 1;

/// Pixels of a top-level window that must stay on the desktop.
inline constexpr int32_t toolkit_desktop_margin = 5;

/// Pulses a toolkit slider waits before auto-repeat.
inline constexpr int32_t toolkit_slider_repeat_delay = 15;

/// Navigation and modifier key codes a caller supplies.
///
/// Printable keys stay character codes and are not in this table. The
/// navigation block and the modifiers are the caller's own numbers.
/// toolkit_keys() is the toolkit's table. When del through system are one
/// contiguous span, key_in_nav_span rejects that whole span.
struct KeyCodes {
    int32_t backspace{};
    int32_t tab{};
    int32_t enter{};
    int32_t escape{};
    int32_t del{};
    int32_t home{};
    int32_t end{};
    int32_t page_up{};
    int32_t page_down{};
    int32_t left{};
    int32_t up{};
    int32_t right{};
    int32_t down{};
    int32_t f6{};
    int32_t shift{};
    int32_t control{};
    int32_t alt{};
    int32_t system{};
};

/// The toolkit's key codes.
///
/// Navigation runs from del 0x18D through system 0x19A, with F6 in the gap
/// at 0x196. Printable keys are not listed.
[[nodiscard]] constexpr KeyCodes toolkit_keys() noexcept {
    return {
        8,
        9,
        13,
        27,
        0x18D,
        0x18E,
        0x18F,
        0x190,
        0x191,
        0x192,
        0x193,
        0x194,
        0x195,
        0x196,
        0x197,
        0x198,
        0x199,
        0x19A,
    };
}

static_assert(toolkit_keys().backspace == 8);
static_assert(toolkit_keys().tab == 9);
static_assert(toolkit_keys().enter == 13);
static_assert(toolkit_keys().escape == 27);
static_assert(toolkit_keys().del == 0x18D);
static_assert(toolkit_keys().system == 0x19A);
static_assert(toolkit_keys().f6 == toolkit_keys().down + 1);
static_assert(toolkit_keys().shift == toolkit_keys().f6 + 1);

/// Which navigation or modifier key a code is, or none.
enum class NavCommand : int32_t {
    none,
    backspace,
    tab,
    enter,
    escape,
    del,
    home,
    end,
    page_up,
    page_down,
    left,
    up,
    right,
    down,
    f6,
    shift,
    control,
    alt,
    system,
};

/// Arrow that moves the keyboard focus, or none when the key is not an arrow.
enum class FocusAxis : int32_t { none, left, right, up, down };

/// What a text field does with a key before it looks at the character.
enum class TextKeyGate : int32_t {
    handle, ///< The field handles the key.
    hold,   ///< A composition in progress keeps the key.
    pass,   ///< The field is disabled and the key goes to the default handler.
};

/// Choices that change how a text field treats a key.
struct TextKeyOptions {
    bool skip_when_disabled{}; ///< A disabled field passes the key on.
    bool hold_composition{};   ///< Every key but Escape stays in a composition.
    bool disabled{};           ///< The field's current state is disabled.
    bool composing{};          ///< The player is composing characters.
};

/// What a pointer release does when the control is in one of the pressed states.
struct PressRule {
    const int32_t* pressed{}; ///< State indexes that count as pressed.
    int32_t count{};
    int32_t release_state{}; ///< State stored on release.
};

/// A hit that finds no child.
enum class ChildMiss : int32_t {
    null, ///< Return null.
    self, ///< Return the window that was searched.
};

/// Which child wins when several contain the point.
enum class HitOrder : int32_t {
    first, ///< The earliest child in the list.
    last,  ///< The latest child in the list, drawn above the earlier ones.
};

/// Members that hold a window's rectangle, in pixels.
template <class Record>
struct WindowGeometry {
    int32_t Record::* x{};
    int32_t Record::* y{};
    int32_t Record::* width{};
    int32_t Record::* height{};
};

/// Members that hold a grid's cell size and its row and column counts.
template <class Record>
struct GridShape {
    int32_t Record::* cell_width{};
    int32_t Record::* cell_height{};
    int32_t Record::* rows{};
    int32_t Record::* columns{};
};

/// Where one grid cell is placed.
struct CellPlace {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// One key stored as its low eight bits.
struct EncodedKey {
    char bytes[4]{};
    int32_t count{};
};

/// Classifies a key against a caller's table.
///
/// The first matching member wins, so a table whose codes are unique returns
/// that one key.
///
/// @param key code from the message
/// @param keys the caller's codes
/// @return the matching command, or NavCommand::none
[[nodiscard]] constexpr NavCommand nav_command(int32_t key, const KeyCodes& keys) noexcept {
    if (key == keys.backspace) {
        return NavCommand::backspace;
    }
    if (key == keys.tab) {
        return NavCommand::tab;
    }
    if (key == keys.enter) {
        return NavCommand::enter;
    }
    if (key == keys.escape) {
        return NavCommand::escape;
    }
    if (key == keys.del) {
        return NavCommand::del;
    }
    if (key == keys.home) {
        return NavCommand::home;
    }
    if (key == keys.end) {
        return NavCommand::end;
    }
    if (key == keys.page_up) {
        return NavCommand::page_up;
    }
    if (key == keys.page_down) {
        return NavCommand::page_down;
    }
    if (key == keys.left) {
        return NavCommand::left;
    }
    if (key == keys.up) {
        return NavCommand::up;
    }
    if (key == keys.right) {
        return NavCommand::right;
    }
    if (key == keys.down) {
        return NavCommand::down;
    }
    if (key == keys.f6) {
        return NavCommand::f6;
    }
    if (key == keys.shift) {
        return NavCommand::shift;
    }
    if (key == keys.control) {
        return NavCommand::control;
    }
    if (key == keys.alt) {
        return NavCommand::alt;
    }
    if (key == keys.system) {
        return NavCommand::system;
    }
    return NavCommand::none;
}

/// The arrow a key moves the focus, or none.
///
/// @param key code from the message
/// @param keys the caller's codes
/// @return the axis, or FocusAxis::none
[[nodiscard]] constexpr FocusAxis focus_axis(int32_t key, const KeyCodes& keys) noexcept {
    switch (nav_command(key, keys)) {
    case NavCommand::left:
        return FocusAxis::left;
    case NavCommand::right:
        return FocusAxis::right;
    case NavCommand::up:
        return FocusAxis::up;
    case NavCommand::down:
        return FocusAxis::down;
    default:
        return FocusAxis::none;
    }
}

/// True when a key sits in the caller's del-through-system span.
///
/// A text field uses this so a navigation key is never inserted. The span is
/// inclusive. It matches a table whose navigation codes are contiguous from
/// del to system, including a code that sits in a gap inside that span.
///
/// @param key code from the message
/// @param keys the caller's codes
/// @return true when del <= key <= system in that table
[[nodiscard]] constexpr bool key_in_nav_span(int32_t key, const KeyCodes& keys) noexcept {
    return key >= keys.del && key <= keys.system;
}

/// Decides whether a text field handles a key, holds it, or passes it on.
///
/// A disabled field whose options say so passes the key on, before a
/// composition is considered. A composition then holds every key except Escape.
///
/// @param key code from the message
/// @param keys the caller's codes
/// @param options the field's disabled and composition choices
/// @return handle, hold or pass
[[nodiscard]] constexpr TextKeyGate
text_key_gate(int32_t key, const KeyCodes& keys, TextKeyOptions options) noexcept {
    if (options.skip_when_disabled && options.disabled) {
        return TextKeyGate::pass;
    }
    if (options.hold_composition && options.composing && key != keys.escape) {
        return TextKeyGate::hold;
    }
    return TextKeyGate::handle;
}

/// Stores a key as one byte, its low eight bits.
///
/// A field that keeps bytes uses this. A field that keeps UTF-8 encodes the
/// whole code instead and does not call this.
///
/// @param key code from the message
/// @return one byte and a count of 1
[[nodiscard]] constexpr EncodedKey encode_key_byte(int32_t key) noexcept {
    return EncodedKey{{static_cast<char>(static_cast<uint8_t>(key)), '\0', '\0', '\0'}, 1};
}

/// True when a state index is one of the pressed states in a release rule.
///
/// @param state current state index
/// @param rule pressed states and the state stored on release
/// @return true when state is listed
[[nodiscard]] inline bool state_is_pressed(int32_t state, const PressRule& rule) noexcept {
    if (rule.pressed == nullptr) {
        return false;
    }
    for (int32_t i = 0; i < rule.count; ++i) {
        if (rule.pressed[i] == state) {
            return true;
        }
    }
    return false;
}

/// Writes the release state when the record's state is a pressed one.
///
/// @param self record whose state member is read
/// @param state member that holds the current state index
/// @param rule pressed states and the state stored on release
/// @param[out] release receives the release state when this returns true
/// @return true when the current state is pressed
template <class Record>
[[nodiscard]] bool take_press_release(
    const Record& self, int32_t Record::* state, const PressRule& rule, int32_t& release
) noexcept {
    if (!state_is_pressed(self.*state, rule)) {
        return false;
    }
    release = rule.release_state;
    return true;
}

/// Stores a width.
///
/// @param[in,out] self record to resize
/// @param geometry members that hold the rectangle
/// @param width new width in pixels
template <class Record>
void store_width(Record& self, const WindowGeometry<Record>& geometry, int32_t width) noexcept {
    self.*geometry.width = width;
}

/// Stores a height.
///
/// @param[in,out] self record to resize
/// @param geometry members that hold the rectangle
/// @param height new height in pixels
template <class Record>
void store_height(Record& self, const WindowGeometry<Record>& geometry, int32_t height) noexcept {
    self.*geometry.height = height;
}

/// Stores a width and a height.
///
/// @param[in,out] self record to resize
/// @param geometry members that hold the rectangle
/// @param width new width in pixels
/// @param height new height in pixels
template <class Record>
void store_size(
    Record& self, const WindowGeometry<Record>& geometry, int32_t width, int32_t height
) noexcept {
    self.*geometry.width = width;
    self.*geometry.height = height;
}

/// Stores a rectangle as a position and a size.
///
/// The size is the edge difference plus span_extra on each axis. Children are
/// not moved.
///
/// @param[in,out] self record to place
/// @param geometry members that hold the rectangle
/// @param x1 left edge
/// @param y1 top edge
/// @param x2 right edge
/// @param y2 bottom edge
/// @param span_extra added to both width and height
template <class Record>
void store_rect(
    Record& self,
    const WindowGeometry<Record>& geometry,
    int32_t x1,
    int32_t y1,
    int32_t x2,
    int32_t y2,
    int32_t span_extra
) noexcept {
    self.*geometry.x = x1;
    self.*geometry.y = y1;
    self.*geometry.width = x2 - x1 + span_extra;
    self.*geometry.height = y2 - y1 + span_extra;
}

/// Stores a state index when it lies inside the record's count.
///
/// An index below 0 or at or past the count is left unchanged.
///
/// @param[in,out] self record whose state changes
/// @param index member that holds the current state
/// @param count member that holds how many states there are
/// @param state new state index
template <class Record>
void store_state_index(
    Record& self, int32_t Record::* index, int32_t Record::* count, int32_t state
) noexcept {
    if (state >= 0 && state < self.*count) {
        self.*index = state;
    }
}

/// Replaces a name with a copy of the text.
///
/// A null text leaves the current name. The previous name is freed first.
///
/// @param[in,out] self record to rename
/// @param name member that holds the name
/// @param text new name; null keeps the current one
template <class Record>
void replace_name(Record& self, char* Record::* name, const char* text) noexcept {
    if (text == nullptr) {
        return;
    }
    std::free(self.*name);
    const std::size_t length = std::strlen(text) + 1;
    self.*name = static_cast<char*>(std::malloc(length));
    if (self.*name != nullptr) {
        std::memcpy(self.*name, text, length);
    }
}

/// True when the point lies in the rectangle, including the far edges.
///
/// @param self record to test
/// @param geometry members that hold the rectangle
/// @param x point x in pixels
/// @param y point y in pixels
/// @return true when x is in [left, left + width] and y is in [top, top + height]
template <class Record>
[[nodiscard]] bool contains_rect(
    const Record& self, const WindowGeometry<Record>& geometry, int32_t x, int32_t y
) noexcept {
    const int32_t left = self.*geometry.x;
    const int32_t top = self.*geometry.y;
    return x >= left && x <= left + self.*geometry.width && y >= top &&
           y <= top + self.*geometry.height;
}

/// True when the record's shown flag is set and every ancestor is shown.
///
/// A record with no parent is shown when its own flag is set.
///
/// @param self record to test
/// @param shown member that holds the flag; nonzero is shown
/// @param parent member that holds the parent, or null at the root
/// @return true when the record would be drawn
template <class Record>
[[nodiscard]] bool shown_with_ancestors(
    const Record* self, uint8_t Record::* shown, Record* Record::* parent
) noexcept {
    if ((self->*parent) == nullptr) {
        return (self->*shown) != 0;
    }
    return shown_with_ancestors(self->*parent, shown, parent) && (self->*shown) != 0;
}

/// Rectangle a top-level window may occupy so a margin stays on the desktop.
///
/// @param self window being moved
/// @param geometry members that hold the rectangle
/// @param desktop_width desktop width in pixels
/// @param desktop_height desktop height in pixels
/// @param margin pixels that must stay on the desktop
/// @param[out] x1 left limit
/// @param[out] y1 top limit
/// @param[out] x2 right limit
/// @param[out] y2 bottom limit
template <class Record>
void top_level_limits(
    const Record& self,
    const WindowGeometry<Record>& geometry,
    int32_t desktop_width,
    int32_t desktop_height,
    int32_t margin,
    int32_t* x1,
    int32_t* y1,
    int32_t* x2,
    int32_t* y2
) noexcept {
    const int32_t width = self.*geometry.width;
    const int32_t height = self.*geometry.height;
    *x1 = margin - width;
    *y1 = margin - height;
    *x2 = desktop_width - margin + width;
    *y2 = desktop_height - margin + height;
}

/// Rectangle a child may occupy: its parent's rectangle.
///
/// @param parent_x parent left edge
/// @param parent_y parent top edge
/// @param parent_width parent width
/// @param parent_height parent height
/// @param[out] x1 left limit
/// @param[out] y1 top limit
/// @param[out] x2 right limit
/// @param[out] y2 bottom limit
inline void parent_limits(
    int32_t parent_x,
    int32_t parent_y,
    int32_t parent_width,
    int32_t parent_height,
    int32_t* x1,
    int32_t* y1,
    int32_t* x2,
    int32_t* y2
) noexcept {
    *x1 = parent_x;
    *y1 = parent_y;
    *x2 = parent_x + parent_width;
    *y2 = parent_y + parent_height;
}

/// Clamps a move so the record stays inside the limits.
///
/// The comparisons match a window dragged by a delta: the horizontal clamp
/// runs first, then the vertical one.
///
/// @param self record being moved
/// @param geometry members that hold the rectangle
/// @param[in,out] dx horizontal delta, replaced with the applied delta
/// @param[in,out] dy vertical delta, replaced with the applied delta
/// @param x1 left limit
/// @param y1 top limit
/// @param x2 right limit
/// @param y2 bottom limit
template <class Record>
void clamp_move_delta(
    const Record& self,
    const WindowGeometry<Record>& geometry,
    int32_t& dx,
    int32_t& dy,
    int32_t x1,
    int32_t y1,
    int32_t x2,
    int32_t y2
) noexcept {
    const int32_t x = self.*geometry.x;
    const int32_t y = self.*geometry.y;
    const int32_t width = self.*geometry.width;
    const int32_t height = self.*geometry.height;
    if (dx + x < x1) {
        dx = x1 - x;
    } else if (x2 < x + width + dx) {
        dx = (x2 - x) - width;
    }
    if (y + dy < y1) {
        dy = y1 - y;
    } else if (y2 < y + height + dy) {
        dy = (y2 - y) - height;
    }
}

/// Moves a record to an absolute position clamped to the limits.
///
/// @param[in,out] self record to move
/// @param geometry members that hold the rectangle
/// @param x requested left edge
/// @param y requested top edge
/// @param x1 left limit
/// @param y1 top limit
/// @param x2 right limit
/// @param y2 bottom limit
template <class Record>
void place_clamped(
    Record& self,
    const WindowGeometry<Record>& geometry,
    int32_t x,
    int32_t y,
    int32_t x1,
    int32_t y1,
    int32_t x2,
    int32_t y2
) noexcept {
    const int32_t width = self.*geometry.width;
    const int32_t height = self.*geometry.height;
    if (x < x1) {
        self.*geometry.x = x1;
    } else if (x2 < x + width) {
        self.*geometry.x = x2 - width;
    } else {
        self.*geometry.x = x;
    }
    if (y < y1) {
        self.*geometry.y = y1;
    } else if (y2 < height + y) {
        self.*geometry.y = y2 - height;
    } else {
        self.*geometry.y = y;
    }
}

/// The deepest shown record under a point.
///
/// Later children lie above earlier ones, so the last child hit wins. A
/// hidden record, or one that does not contain the point, is a miss.
///
/// @param self root of the subtree
/// @param x point x
/// @param y point y
/// @param shown true when the record would be drawn
/// @param contains true when the record contains the point
/// @param count how many children the record has
/// @param nth child at an index, or null
/// @return the deepest hit, the root when no child hits, or null on a miss
template <class Record, class Shown, class Contains, class Count, class Nth>
[[nodiscard]] Record* deepest_hit(
    Record* self,
    int32_t x,
    int32_t y,
    const Shown& shown,
    const Contains& contains,
    const Count& count,
    const Nth& nth
) {
    if (!shown(self) || !contains(self, x, y)) {
        return nullptr;
    }
    Record* hit = self;
    const int32_t children = count(self);
    for (int32_t i = 0; i < children; ++i) {
        Record* child = nth(self, i);
        if (child == nullptr) {
            continue;
        }
        Record* found = deepest_hit(child, x, y, shown, contains, count, nth);
        if (found != nullptr) {
            hit = found;
        }
    }
    return hit;
}

/// The window under a point, asking each child through the caller's function.
///
/// The gate rejects a hidden or missed record before any child is asked.
/// `order` says whether the earliest or the latest child hit wins. When no
/// child hits, the result is the record or null, as `miss` says.
///
/// @param self record to search
/// @param x point x
/// @param y point y
/// @param gate true when this record can be hit
/// @param miss what to return when no child hits
/// @param order which child hit wins
/// @param count how many children the record has
/// @param nth child at an index, or null
/// @param ask the child's own hit, or null
/// @return the hit, or null when the gate rejects the record
template <class Record, class Gate, class Count, class Nth, class Ask>
[[nodiscard]] Record* child_at_over(
    Record* self,
    int32_t x,
    int32_t y,
    const Gate& gate,
    ChildMiss miss,
    HitOrder order,
    const Count& count,
    const Nth& nth,
    const Ask& ask
) {
    if (!gate(self, x, y)) {
        return nullptr;
    }
    Record* hit = miss == ChildMiss::self ? self : nullptr;
    const int32_t children = count(self);
    for (int32_t i = 0; i < children; ++i) {
        Record* child = nth(self, i);
        if (child == nullptr) {
            continue;
        }
        Record* found = ask(child, x, y);
        if (found == nullptr) {
            continue;
        }
        if (order == HitOrder::first) {
            return found;
        }
        hit = found;
    }
    return hit;
}

/// Places a grid's cells, column by column and top to bottom in each column.
///
/// Nothing is placed when the row count, the column count or either cell
/// edge is 0. The caller builds each cell; this only reports its rectangle.
///
/// @param grid record that holds the shape
/// @param shape members for the cell size and the counts
/// @param origin_x left edge of the first column
/// @param origin_y top edge of the first row
/// @param emit called once per cell, with that cell's place
template <class Record, class Emit>
void place_grid_cells(
    const Record& grid,
    const GridShape<Record>& shape,
    int32_t origin_x,
    int32_t origin_y,
    Emit&& emit
) {
    const int32_t rows = grid.*shape.rows;
    const int32_t columns = grid.*shape.columns;
    const int32_t cell_width = grid.*shape.cell_width;
    const int32_t cell_height = grid.*shape.cell_height;
    if (rows == 0 || columns == 0 || cell_width == 0 || cell_height == 0) {
        return;
    }
    for (int32_t column = 0; column < columns; ++column) {
        for (int32_t row = 0; row < rows; ++row) {
            emit(
                CellPlace{
                    cell_width * column + origin_x,
                    cell_height * row + origin_y,
                    cell_width,
                    cell_height,
                }
            );
        }
    }
}

/// Stores the pulses a slider waits before auto-repeat.
///
/// @param[in,out] self slider record
/// @param delay member that holds the delay
/// @param pulses pulses to wait
template <class Record>
void store_repeat_delay(Record& self, int32_t Record::* delay, int32_t pulses) noexcept {
    self.*delay = pulses;
}

/// Calls shrink while the caller's test says the text still does not fit.
///
/// The caller decides whether an empty field stops the loop. This function
/// does not cap a length.
///
/// @param still true while another shrink is needed
/// @param shrink shortens the text by one step
template <class Still, class Shrink>
void trim_while(Still&& still, Shrink&& shrink) {
    while (still()) {
        shrink();
    }
}

} // namespace oa::boneyards
