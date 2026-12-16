// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress bars, group boxes, and the desktop list that holds their windows.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

class ToolkitAccess;
struct ToolkitHooks;
struct WindowNotify;

/// Operations the progress bar, the group box, and the desktop list ask for.
/// An operation that is missing ends the program and names the call.
struct ProgressGroupServices {
    void* context{};

    /// Writes the progress bar's gadget fields. Required at the end of its write.
    void (*write_gadget)(void*, KingdomsProgress&, std::ostream&){};
    /// Writes the group box's panel. Required at the end of its write.
    void (*write_panel)(void*, KingdomsGroupBox&, std::ostream&){};
    /// Loads the progress bar's gadget fields. Required at the end of its load.
    void (*load_gadget)(void*, KingdomsProgress&, std::istream&){};
    /// Loads the group box's panel. Required while loading a group box.
    void (*load_panel)(void*, KingdomsGroupBox&, std::istream&){};
    /// Clears the group box brush after the panel load.
    void (*clear_brush)(void*, KingdomsGroupBox&){};
    /// Builds the gadget under the progress bar. Required first while constructing.
    /// Returns the same progress bar and writes none of its bytes.
    KingdomsProgress& (*gadget_construct)(void*, KingdomsProgress&){};
    /// Resolves ancestors and owns the state rows.
    ToolkitStore store{};
    /// Whether the point lies in the group box. Only the low byte is used.
    int32_t (*contains)(void*, KingdomsGroupBox&, int32_t x, int32_t y){};
    /// Hit test of one child. Any nonzero value is kept. Required while searching.
    oa_ref32 (*child_hit)(void*, oa_ref32 child, int32_t x, int32_t y){};
    /// The child's own point query. Any nonzero value is kept. A null child is
    /// still passed through.
    oa_ref32 (*child_at)(void*, oa_ref32 child, int32_t x, int32_t y){};
    /// Paints the frame image. Required when the state's frame is present.
    void (*draw_image)(
        void*, int32_t left, int32_t top, int32_t width, int32_t height, int32_t frame
    ){};
    /// Fills the rectangle with a brush. Required when the frame is absent and a brush is set.
    void (*fill_rect)(
        void*, int32_t left, int32_t top, int32_t width, int32_t height, int32_t brush
    ){};
    /// Paints the state's caption. Required when the state's text is present.
    void (*draw_text)(
        void*, int32_t font, int32_t left, int32_t top, int32_t width, int32_t height, int32_t text
    ){};
    /// Draws the group box's children. Required whenever the box is shown.
    void (*draw_children)(void*, KingdomsGroupBox&){};
    /// Detaches one window from the desktop. Required before that window is destroyed.
    /// The list's end meets its begin once the window is gone.
    void (*detach)(void*, oa_ref32 window){};
    /// Destroys one window. The flag is 1. Required after detach.
    void (*destroy_window)(void*, oa_ref32 window, int32_t flag){};
    /// The desktop owner frees the list storage after the last window is gone.
    /// Called even for an empty list. A zero reference has no storage to free.
    void (*release_list)(void*, oa_ref32 begin){};
    /// Whether the window carries the title. Only the low byte is used.
    int32_t (*is_named)(void*, oa_ref32 window, oa_ref32 title){};
    /// Whether the window is the asked class. Only the low byte is used.
    int32_t (*is_class)(void*, oa_ref32 window, oa_ref32 group){};
    /// Searches one window's children. Any nonzero value is the result.
    oa_ref32 (*find_child)(void*, oa_ref32 window, oa_ref32 title, oa_ref32 group){};
    /// Reads the 32-bit word at `address`. Required while a list or a state entry is read.
    oa_ref32 (*read_word)(void*, oa_ref32 address){};
    /// Writes the 32-bit word at `address`. Required while a window is raised.
    void (*write_word)(void*, oa_ref32 address, oa_ref32 value){};
};

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_progress_group() noexcept;

/// Progress::construct. Builds a progress bar: value 0, the stored block 1,
/// range 100, direction clear, four states, state 1, and not hittable.
/// The call-table slot is left as the caller filled it.
///
/// @param self progress bar to build
/// @param services gadget construction and record storage
/// @param hooks services for state handles
/// @return `self`
KingdomsProgress& progress_construct(
    KingdomsProgress& self, const ProgressGroupServices& services, const ToolkitHooks& hooks
);

/// Changes the amount shown by a bar only within its current range.
///
/// @param[in,out] self bar whose range is already set
/// @param amount requested value, from zero through the upper limit
void progress_set_value(KingdomsProgress& self, int32_t amount) noexcept;

/// Progress::load_from_stream. Reads the version, the value, the stored block
/// and the range. A version of 1 or less clears the direction; a higher version
/// reads a Boolean, keeping the old direction on failure. Then the gadget fields are loaded.
///
/// @param self progress bar to fill
/// @param file stream positioned at the version
/// @param services the gadget load
/// @return `self`
KingdomsProgress&
progress_load(KingdomsProgress& self, std::istream& file, const ProgressGroupServices& services);

/// Progress::write_to_stream. Writes 2, the value, the stored block, the range,
/// the direction as a Boolean and a newline, notes a failed flush, then writes the gadget.
///
/// @param self progress bar to write
/// @param out stream that receives it
/// @param services the gadget writer
void progress_write(
    KingdomsProgress& self, std::ostream& out, const ProgressGroupServices& services
);

/// Progress::class_name_is. True for the exact class name.
[[nodiscard]] bool progress_class_name_is(const char* name) noexcept;

/// Progress::state_index_for_name. Finds a state by exact name, or returns -1.
[[nodiscard]] int32_t progress_state_index_for_name(
    const KingdomsProgress& bar, const char* name, const ToolkitAccess& access
);

/// Progress::state_name. Returns null outside the bar's states.
[[nodiscard]] const char*
progress_state_name(const KingdomsProgress& bar, int32_t index, const ToolkitAccess& access);

/// GroupBox::class_name_is. Compares a class name with GroupBox, respecting case.
///
/// @param name class name to test, or null
/// @return true for an exact match
[[nodiscard]] bool group_box_class_name_is(const char* name) noexcept;

/// GroupBox::forward_message. Sends a child event to the parent when both exist.
///
/// @param box group box receiving the event
/// @param note event to forward unchanged, or null
/// @param access the screen's records and notification handler
void group_box_forward_message(
    KingdomsGroupBox& box, const WindowNotify* note, const ToolkitAccess& access
);

/// GroupBox::cycle_focus. Asks the children beyond the current one in order,
/// without wrapping, then the parent unless the parent started the search.
///
/// @param box group box whose children are searched
/// @param from window requesting the next target, or null
/// @param backwards search toward the first child
/// @param access the screen's records and focus handlers
/// @return first target offered, or null
[[nodiscard]] KingdomsWindow* group_box_cycle_focus(
    KingdomsGroupBox& box, KingdomsWindow* from, bool backwards, const ToolkitAccess& access
);

/// GroupBox::find_enabled_child. The last shown child that contains the point
/// and reports a hit, or 0 when the box is hidden, the point misses, or no
/// child hits. A null child is skipped.
///
/// @param box group box to search
/// @param x pointer x in screen pixels
/// @param y pointer y in screen pixels
/// @param services shown, contains, the child hit, and the child words
/// @return the hit, or 0
/// @quirk A child span of at least 4 bytes that is not a multiple of 4 ends the
///     program ("group children") instead of walking without end.
oa_ref32 group_box_hit_test_children(
    KingdomsGroupBox& box, int32_t x, int32_t y, const ProgressGroupServices& services
);

/// GroupBox::child_at_point. The last child whose own point query hits, or 0
/// when the box does not contain the point or no child hits. Shown is not
/// tested. A null child is passed to the child query.
///
/// @param box group box to search
/// @param x pointer x in screen pixels
/// @param y pointer y in screen pixels
/// @param services contains, the child query, and the child words
/// @return the hit, or 0
/// @quirk A child span of at least 4 bytes that is not a multiple of 4 ends the
///     program ("group children") instead of walking without end.
oa_ref32 group_box_child_at_point(
    KingdomsGroupBox& box, int32_t x, int32_t y, const ProgressGroupServices& services
);

/// GroupBox::draw. A shown box paints the state's frame, or the brush when the
/// frame is absent, then the state's caption, then the children. The plain
/// draw runs afterwards, and also when the box is hidden.
///
/// @param box group box to paint
/// @param services shown, the paints, the children, the plain draw, and the state words
void group_box_draw(KingdomsGroupBox& box, const ProgressGroupServices& services);

/// GroupBox::load_from_stream. Discards one integer, loads the panel, and clears
/// the brush.
///
/// @param box group box to load
/// @param file stream positioned at that integer
/// @param services the panel load, and the brush clear
/// @return `box`
KingdomsGroupBox&
group_box_load(KingdomsGroupBox& box, std::istream& file, const ProgressGroupServices& services);

/// GroupBox::write_to_stream. Writes 1 and a newline, notes a failed flush, then
/// writes the panel.
///
/// @param box group box to write
/// @param out stream that receives it
/// @param services the panel writer
void group_box_write(
    KingdomsGroupBox& box, std::ostream& out, const ProgressGroupServices& services
);

/// gui_property_name. The name of one editable property, in the order x, y,
/// width, height, visible, accepts focus, name, parent, cursor, image, string,
/// sound, value, step, range, accepts children.
///
/// @param index which property, from 0 through 15
/// @return that property's name
const char* property_name(int32_t index);

/// gui_destroy_child_vector. Detaches and destroys each window, then releases the
/// list storage before clearing its three slots.
///
/// @param desktop list whose windows are destroyed
/// @param services detach, destroy, list release and the window words
/// @quirk A null window at the front of the list is not advanced, so the walk
///     does not finish.
void destroy_child_windows(KingdomsUiBlock& desktop, const ProgressGroupServices& services);

/// gui_erase_vector_pointer. Moves `window` to the end of the desktop list.
/// The list's end does not change. A null window, a missing window, and an
/// empty list leave the slots as they are.
///
/// @param desktop list to reorder
/// @param window window to raise; 0 does nothing
/// @param services the list words
/// @quirk A list with no spare slot after the move ends the program
///     ("desktop windows"). A list whose end stays within its capacity has room.
void raise_window(KingdomsUiBlock& desktop, oa_ref32 window, const ProgressGroupServices& services);

/// gui_find_window_by_name. The first window whose title matches, and whose
/// class matches when a class is given, or a child that matches. A null title,
/// a null list, and an empty list return 0. A null window is skipped.
///
/// @param desktop list to search
/// @param title window title; 0 misses
/// @param group class to require; 0 accepts any class
/// @param services the title test, the class test, the child search, and the words
/// @return the window, or 0
oa_ref32 find_window_by_name(
    KingdomsUiBlock& desktop, oa_ref32 title, oa_ref32 group, const ProgressGroupServices& services
);

} // namespace oa::kingdoms::ui::gui
