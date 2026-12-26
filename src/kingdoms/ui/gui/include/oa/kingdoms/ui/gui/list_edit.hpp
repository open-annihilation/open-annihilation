// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// List rows, control streams and single-line edits.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <functional>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::gui {

struct BrushCalls;
struct DesktopRecords;

/// Lists the named routines still missing from this part of the screen widgets.
///
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> not_implemented_list_edit() noexcept;

/// Tests the class name of a single-line edit.
///
/// @param name requested class, or null
/// @return true for the exact name SingleEdit
[[nodiscard]] bool single_edit_class_name_is(const char* name);

/// Finds one of the two named edit states.
///
/// @param edit owner of the states
/// @param name state to find, or null
/// @param records the screen's window store and hooks
/// @return the state index, or -1 when absent
[[nodiscard]] int32_t single_edit_state_index_for_name(
    const KingdomsSingleEdit& edit, const char* name, const DesktopRecords& records
);

/// Looks up the name of an edit state.
///
/// @param edit owner of the states
/// @param index zero-based state index
/// @param records the screen's window store and hooks
/// @return the state name, or null outside the edit's named states
[[nodiscard]] const char* single_edit_state_name(
    const KingdomsSingleEdit& edit, int32_t index, const DesktopRecords& records
);

/// Supplies the list's own operations. Each missing operation ends the program when needed.
struct ListSelectHooks {
    void* context{};
    /// Lays out the slider after the selection and first visible row change.
    void (*layout_slider)(void*, KingdomsListBox&){};
    /// Sends the selection notice to the parent if there is one.
    void (*notice_selection)(void*, KingdomsListBox&){};
    /// Asks the list to choose a row for Home, End, Up or Down.
    void (*choose)(void*, KingdomsListBox&, int32_t index){};
};

/// Measures and paints the caret. A missing operation ends the program when needed.
struct EditDrawHooks {
    void* context{};
    /// Measures the run before the caret in pixels, resolving text through the owner.
    int32_t (*text_width)(void*, const KingdomsSingleEdit&){};
    /// Measures one line of the given font in pixels.
    int32_t (*font_line)(void*, int32_t font){};
    /// Fills a rectangle in screen pixels with the caret brush.
    void (*draw_run)(void*, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t colour){};
};

/// Supplies the common part of a control's save.
struct StreamHooks {
    void* context{};
    /// Writes the gadget fields to the same stream. Null ends the program.
    void (*write_fields)(void*, KingdomsWindow&, std::ostream&){};
    /// Writes the selection brush for a list. Null means there is no brush handler.
    BrushCalls* brushes{};
};

/// Returns the edit's active byte.
///
/// @param edit the single-line edit
/// @return the active byte without reducing it to a boolean
[[nodiscard]] uint8_t single_edit_focus_byte(const KingdomsSingleEdit& edit) noexcept;

/// Returns the caret colour.
///
/// @param edit the single-line edit
/// @return the full colour handle
[[nodiscard]] uint32_t single_edit_caret_colour(const KingdomsSingleEdit& edit) noexcept;

/// Selects a list row and makes it the first visible row.
///
/// @param[in,out] list the list whose selection and viewport may move
/// @param index the requested row, clamped to the available rows
/// @param hooks slider layout and parent notice
/// @quirk An empty list selects row -1. An unchanged selection leaves the viewport alone.
/// A changed selection pulls the viewport back only if it would pass the last row.
void gui_select_list_index(KingdomsListBox& list, int32_t index, const ListSelectHooks& hooks);

/// Finds the first child that accepts a point in an enabled list.
///
/// @param list the list to search in child order
/// @param x horizontal screen position in pixels
/// @param y vertical screen position in pixels
/// @param records the owner's slot and window store and hit handlers
/// @return zero on a miss, the first nonzero child answer, or the list's own reference
[[nodiscard]] oa_ref32 gui_first_child_hit(
    const KingdomsListBox& list, int32_t x, int32_t y, const DesktopRecords& records
);

/// Handles a list key and passes other messages to the window.
///
/// @param[in,out] list the list whose selected row may change
/// @param message a key message or null
/// @param hooks row choice, slider layout and parent notice
/// @param records the desktop for default window key handling
/// @return true when the list or window handled the key
/// @quirk Page keys select directly. Up and Down are handled even at the ends of the list.
[[nodiscard]] bool list_box_on_key(
    KingdomsListBox& list,
    const WindowMessage* message,
    const ListSelectHooks& hooks,
    const DesktopRecords& records
);

/// Writes the slider version and five slider values before the gadget fields.
///
/// @param slider the slider to save
/// @param[in,out] stream the destination
/// @param hooks the common field writer
void gui_write_widget_fields(
    KingdomsSlider& slider, std::ostream& stream, const StreamHooks& hooks
);

/// Writes the list version and selection brush, then the four row numbers and gadget fields.
///
/// @param list the list to save
/// @param[in,out] stream the destination
/// @param hooks the brush handler and common field writer
/// @quirk Each line checks the stream position separately.
void gui_write_widget_type_and_fields(
    KingdomsListBox& list, std::ostream& stream, const StreamHooks& hooks
);

/// Writes the label version on its own line before the gadget fields.
///
/// @param label the label to save
/// @param[in,out] stream the destination
/// @param hooks the common field writer
void gui_write_stream_type_tag(
    KingdomsWindow& label, std::ostream& stream, const StreamHooks& hooks
);

/// Handles typing, deletion and caret movement in a single-line edit.
///
/// @param[in,out] edit the control receiving the key
/// @param message a key message or null
/// @param records the owner's store, edit handlers and desktop
/// @return true if the edit or its window handled the key
/// @quirk A disabled edit still accepts typing.
[[nodiscard]] bool gui_dispatch_edit_key(
    KingdomsSingleEdit& edit, const WindowMessage* message, const DesktopRecords& records
);

/// Fills a single-line control's fixed byte buffer and places the caret at the end.
///
/// @param[in,out] edit control with room for its length limit and a terminator
/// @param text initial text, clipped to the control's limit
/// @param store owner of the control and its character bytes
void set_edit_line(KingdomsSingleEdit& edit, std::string_view text, const ToolkitStore& store);

/// Gives the keys that type a text, one for each of its characters.
///
/// A printable ASCII character is its own key. Any other letter has a key of its own, which
/// `edits_line` and `edit_line_key` take and which no key of a keyboard has.
///
/// @param text UTF-8 text, as a window gives it; its control characters are left out
/// @return the keys in the order of the characters
[[nodiscard]] std::vector<int32_t> letter_keys(std::string_view text);

/// Tells whether a key is one `letter_keys` gives for a letter outside ASCII.
///
/// @param key a key in the toolkit's codes
/// @return true for such a letter
[[nodiscard]] bool is_letter_key(int32_t key) noexcept;

/// Tells whether a single-line edit takes a key: a character, Backspace, Delete or a key
/// that moves the caret along the line.
///
/// @param key a key in the toolkit's codes
/// @return false for the keys that are the screen's, such as Tab, Enter and the vertical arrows
[[nodiscard]] bool edits_line(int32_t key) noexcept;

/// The modifier keys held with a key press in a line.
struct LineModifiers {
    bool shift{};   ///< a caret key marks the text it passes
    bool control{}; ///< Left and Right move by a word, and no letter is typed
};

/// Handles a character, Backspace, Delete or a caret key in a fixed edit buffer.
///
/// A UTF-8 character of several bytes is typed, erased and passed as one.
///
/// @param[in,out] edit control whose screen chooses the part in view
/// @param message key press in the toolkit's codes
/// @param store owner of the control and its character bytes
/// @param held the modifier keys held with it
/// @param fits tells whether the control has room for a longer text; without it only the
/// length limit counts
/// @return true if the text was edited; false for movement, a key at the limit, a letter
/// pressed with Control or a key `edits_line` refuses
/// @quirk A character with no room is refused by itself: a narrower one after it may still fit.
[[nodiscard]] bool edit_line_key(
    KingdomsSingleEdit& edit,
    const WindowMessage& message,
    const ToolkitStore& store,
    LineModifiers held = {},
    const std::function<bool(const std::string& text)>& fits = {}
);

/// Draws a two-pixel caret centred in the edit when the text fits.
///
/// @param edit the single-line edit
/// @param hooks text measurement and painting
/// @quirk A height of -1 uses the font line minus two pixels, measured even if the text
/// does not fit. An exact fit still draws. The vertical centre divides toward zero.
void gui_draw_inset_centered(const KingdomsSingleEdit& edit, const EditDrawHooks& hooks);

} // namespace oa::kingdoms::ui::gui
