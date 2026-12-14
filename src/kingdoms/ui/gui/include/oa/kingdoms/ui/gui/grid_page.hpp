// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Grid, dock, page and window records: loading, saving, the page list, and the
// pointer, key and focus handlers the toolkit's shared bodies give them.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/ui/gui/item_page_state.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

class ToolkitAccess;
class ToolkitFrameAccess;
struct WidgetConstructionHooks;
struct WindowNotify;

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_grid_page() noexcept;

/// Allocates a grid and marks its cell list.
///
/// @param carried the high byte is stored as the cell list's leading byte
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
/// @return the grid, or null when allocation returns null
/// @quirk the leading byte is the high byte of the value left in the entry register
[[nodiscard]] KingdomsGridBox*
grid_box_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks);

#pragma pack(push, 1)

/// A blank main window: nine cleared words, an untouched gap, a block, and a tail.
struct BlankMainFrame {
    int32_t head[9]{};
    uint8_t held[0x2c]{};
    KingdomsUiBlock block{};
    int32_t tail[7]{};
};

OA_ASSERT_SIZE(BlankMainFrame, 0x9c);
OA_ASSERT_OFFSET(BlankMainFrame, head, 0x0);
OA_ASSERT_OFFSET(BlankMainFrame, held, 0x24);
OA_ASSERT_OFFSET(BlankMainFrame, block, 0x50);
OA_ASSERT_OFFSET(BlankMainFrame, tail, 0x80);

#pragma pack(pop)

/// Calls the grid, page and window routines make. An unset call ends the program
/// and names the call. `context` is passed back on every call.
///
/// The lists are the records' own vectors, held in the screen owner's store
/// (`records`): a cursor such as `cells_begin` is a reference to the entry's
/// four bytes. A cell is a `GridCell` block, a page entry a `PagePair` block, and
/// a cell name a block holding the text and its terminator; the routines take
/// each new block from `records.allocate` and give a page's blocks back through
/// `records.release`. The program sets no bound on a vector: a full one moves to a
/// new block from the owner, one entry larger while it holds fewer than two
/// entries and twice as large after that, and the old block goes back. The bound
/// is the owner's: a block it will not give ends the program naming the list.
struct GridPageHooks {
    void* context{};

    /// Resolves and issues the references of the lists, cells, names and pairs.
    ToolkitStore records{};

    /// Drops a picture id. A negative id is not passed here.
    void (*release_frame)(void* context, int32_t id){};

    /// Loads one picture. `kind` is the picture kind. Returns the new id.
    int32_t (*load_one_frame)(void* context, const char* path, int32_t kind){};

    /// Loads one picture from a pair of paths. `index` selects the frame.
    int32_t (*load_indexed_frame)(
        void* context, const char* first, const char* second, int32_t index, int32_t kind
    ){};

    /// How many frames the two paths hold. The third argument is the probe index.
    int32_t (*frame_count)(void* context, const char* first, const char* second, int32_t index){};

    /// Notes that the grid's cells changed.
    void (*note_grid)(void* context, KingdomsGridBox& grid){};

    /// Drops a sound id. A negative id is not passed here.
    void (*release_sound)(void* context, int32_t id){};

    /// Loads a sound from `name`. A null name is not passed here.
    int32_t (*load_sound)(void* context, const char* name){};

    /// Gives one child the same sound slot the grid just stored.
    void (*set_child_sample)(void* context, oa_ref32 child, int32_t index, const char* name){};

    /// Low byte: the child is in this page's tree.
    uint8_t (*in_child_tree)(void* context, KingdomsPageControl& page, oa_ref32 child){};

    /// Builds the panel fields of a page.
    void (*construct_panel)(void* context, KingdomsWindow& window){};

    /// Drops the panel fields of a page. Whole register.
    uint32_t (*destroy_panel)(void* context, KingdomsWindow& window){};

    /// Reference of the page control's call table, stored in its calls slot.
    oa_ref32 (*page_calls)(void* context){};

    /// Asks a child or the parent where focus goes. Whole register. A nonzero result wins.
    int32_t (*focus)(void* context, oa_ref32 window, KingdomsPageControl& page, uint32_t flag){};

    /// Reads one picture id from `stream`.
    int32_t (*read_frame)(void* context, std::istream& stream){};

    /// Reads one sound id from `stream`.
    int32_t (*read_sound)(void* context, std::istream& stream){};

    /// Loads the gadget fields.
    void (*load_gadget)(void* context, KingdomsWindow& window, std::istream& stream){};

    /// Loads the panel fields.
    void (*load_panel)(void* context, KingdomsWindow& window, std::istream& stream){};

    /// Loads the window fields.
    void (*load_window)(void* context, KingdomsWindow& window, std::istream& stream){};

    /// Writes one picture id.
    void (*write_frame)(void* context, std::ostream& stream, int32_t id){};

    /// Writes one sound id.
    void (*write_sound)(void* context, std::ostream& stream, int32_t id){};

    /// Writes the gadget fields. Whole register. The window is not changed.
    uint32_t (*write_gadget)(void* context, const KingdomsWindow& window, std::ostream& stream){};

    /// Writes the panel fields. Whole register. The window is not changed.
    uint32_t (*write_panel)(void* context, const KingdomsWindow& window, std::ostream& stream){};

    /// Writes the window fields under an IWnd. Whole register. The window is not changed.
    uint32_t (*write_window_base)(
        void* context, const KingdomsWindow& window, std::ostream& stream
    ){};
};

/// Writes a dock bar and returns the panel write's result.
///
/// The text is 1, the three words after the window, the frame byte as a number,
/// and the words from the rectangle through the child gap, each followed by a
/// space, then a line end. The stream is flushed (a failed flush marks it bad),
/// then the panel is written.
///
/// @param bar the dock bar
/// @param stream the text stream
/// @param hooks the panel write
/// @return the panel write's result
[[nodiscard]] uint32_t
dock_bar_write_to_stream(KingdomsDockBar& bar, std::ostream& stream, const GridPageHooks& hooks);

/// A right press goes to the dock bar's own left-press handler.
///
/// @param bar the dock bar
/// @param message the press, passed on as it is
/// @param access the toolkit access over the screen's records
/// @return the left-press handler's answer
[[nodiscard]] bool dock_bar_right_down(
    KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access
);

/// A right release goes to the dock bar's own left-release handler.
///
/// @param bar the dock bar
/// @param message the release, passed on as it is
/// @param access the toolkit access over the screen's records
/// @return the left-release handler's answer
[[nodiscard]] bool
dock_bar_right_up(KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access);

/// A middle press goes to the dock bar's own left-press handler.
///
/// @param bar the dock bar
/// @param message the press, passed on as it is
/// @param access the toolkit access over the screen's records
/// @return the left-press handler's answer
[[nodiscard]] bool dock_bar_middle_down(
    KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access
);

/// A middle release goes to the dock bar's own left-release handler.
///
/// @param bar the dock bar
/// @param message the release, passed on as it is
/// @param access the toolkit access over the screen's records
/// @return the left-release handler's answer
[[nodiscard]] bool
dock_bar_middle_up(KingdomsDockBar& bar, const WindowMessage* message, const ToolkitAccess& access);

/// True when `name` is "GridBox"; a null name is not.
///
/// @param name the class name asked about
/// @return whether it names a grid box
[[nodiscard]] bool grid_box_class_name_is(const char* name);

/// Replaces the grid's picture.
///
/// A live id is released first. An empty first path stores -1. A second empty
/// path loads the first path alone. Two paths load index 0. The grid is noted.
///
/// @param grid the grid
/// @param first first path; null or empty clears the picture
/// @param second second path; null or empty loads `first` alone
/// @param hooks picture and note calls
void gui_replace_frame_id(
    KingdomsGridBox& grid, const char* first, const char* second, const GridPageHooks& hooks
);

/// Replaces one of the three cell sounds and tells each child.
///
/// An index outside 0, 1 and 2 returns. A live sound is released. A null name
/// stores -1. Each live child receives the same index and name.
///
/// @param grid the grid
/// @param index 0, 1 or 2
/// @param name replacement, or null
/// @param hooks sound and child calls, and the child list
void gui_replace_page_child_id(
    KingdomsGridBox& grid, int32_t index, const char* name, const GridPageHooks& hooks
);

/// Appends one cell named by three paths. A missing path leaves the new cell unlinked.
///
/// The cell's state is 2 and its later picture -1. The two paths are loaded as
/// kind 9. The cell and a copy of its name are blocks from the owner.
///
/// @param grid the grid
/// @param name cell name; required
/// @param first first picture path; required
/// @param second second picture path; required
/// @param hooks picture, note and store calls
void gui_append_grid_node(
    KingdomsGridBox& grid,
    const char* name,
    const char* first,
    const char* second,
    const GridPageHooks& hooks
);

/// Appends one cell whose later picture exists only when the paths hold at least three frames.
///
/// @param grid the grid
/// @param name cell name; required
/// @param first first picture path; required
/// @param second second picture path; required
/// @param extra passed through to each indexed load; not required
/// @param hooks picture, note and store calls
void gui_append_named_frames(
    KingdomsGridBox& grid,
    const char* name,
    const char* first,
    const char* second,
    int32_t extra,
    const GridPageHooks& hooks
);

/// Releases the later picture of the cell whose name matches, and does not return from a match.
///
/// @param grid the grid
/// @param name name to find; a null name ends the program
/// @param hooks the picture release and the store
/// @quirk A matching name releases the later picture, then the walk reads past
/// its own frame and does not come back; the engine ends the program there.
void gui_release_named_frame(
    const KingdomsGridBox& grid, const char* name, const GridPageHooks& hooks
);

/// Loads a grid from a text stream and returns the same grid.
///
/// The text is a discarded number, the cell width and height, a count, then per
/// cell its name's length, a space and the name (none for length 0), its state,
/// and its three pictures; then the rows, the columns, the spare word, the
/// picture and the three sounds, then the gadget.
///
/// @param grid the grid
/// @param stream the text stream
/// @param hooks the picture and sound reads, the gadget load and the store
/// @return `grid`
[[nodiscard]] KingdomsGridBox*
grid_box_load_from_stream(KingdomsGridBox& grid, std::istream& stream, const GridPageHooks& hooks);

/// Writes a grid and returns the gadget write's result.
///
/// @param grid the grid
/// @param stream the text stream
/// @param hooks the picture, sound and gadget writes and the store
/// @return the gadget write's result
[[nodiscard]] uint32_t grid_box_write_to_stream(
    const KingdomsGridBox& grid, std::ostream& stream, const GridPageHooks& hooks
);

/// Builds a page control and returns it.
///
/// The panel is built first. The page list is empty and the current page is none.
///
/// @param page the page
/// @param hooks the panel build and the call table
/// @return `page`
/// @quirk The page list's leading byte takes a value the program never sets; it is 0 here.
[[nodiscard]] KingdomsPageControl*
page_control_construct(KingdomsPageControl& page, const GridPageHooks& hooks);

/// Drops a page control's pairs, its list and its panel. Returns the panel drop's result.
///
/// @param page the page
/// @param hooks the call table, the panel drop and the store
/// @return the panel drop's result
[[nodiscard]] uint32_t page_control_destroy(KingdomsPageControl& page, const GridPageHooks& hooks);

/// True when `name` is "PageControl"; a null name is not.
///
/// @param name the class name asked about
/// @return whether it names a page control
[[nodiscard]] bool page_control_class_name_is(const char* name);

/// Low byte 1 when `object` is the page word of a stored pair.
///
/// @param page the page
/// @param object page to find; 0 returns 0 without reading the list
/// @param hooks the store
/// @return 0 or 1
[[nodiscard]] uint32_t
gui_contains_object(const KingdomsPageControl& page, oa_ref32 object, const GridPageHooks& hooks);

/// Appends a page pair when both children are in the tree and the page is new.
///
/// @param page the page
/// @param first page child; 0 returns
/// @param second its tab; 0 returns
/// @param hooks the tree test and the store
void gui_append_page_pair(
    KingdomsPageControl& page, oa_ref32 first, oa_ref32 second, const GridPageHooks& hooks
);

/// Finds the pair whose page word is `object`. A match does not return.
///
/// @param page the page
/// @param object page to find; 0 returns
/// @param hooks the store
/// @quirk A match copies from the word after the argument, not from the following
/// entry, and that copy does not end; the engine ends the program there.
void gui_remove_page(KingdomsPageControl& page, oa_ref32 object, const GridPageHooks& hooks);

/// An activated tab shows its page; any other event goes to the parent's notify handler.
///
/// @param page the page control
/// @param notify the event; null does nothing
/// @param access the toolkit access over the screen's records
void page_control_select_notified_page(
    KingdomsPageControl& page, const WindowNotify* notify, const ToolkitAccess& access
);

/// Moves focus to the next or previous child that accepts it.
///
/// A zero low byte of `flag` walks forward and asks each child with flag 0.
/// Any other low byte walks backward and passes `flag` through. No accepting
/// child asks the parent with `flag`. No parent returns 0.
///
/// @param page the page
/// @param child the child focus is leaving
/// @param flag direction in the low byte; the whole word is passed backward and to the parent
/// @param hooks the focus question and the store
/// @return the first nonzero answer, or 0
[[nodiscard]] int32_t page_control_cycle_focus(
    KingdomsPageControl& page, oa_ref32 child, uint32_t flag, const GridPageHooks& hooks
);

/// Loads pages from a text stream and returns the same page.
///
/// The text is a discarded number, the current page's child index (-1 for
/// none), a count, then a pair of child indexes per page; then the panel.
///
/// @param page the page
/// @param stream the text stream
/// @param hooks the panel load and the store
/// @return `page`
[[nodiscard]] KingdomsPageControl* page_control_load_from_stream(
    KingdomsPageControl& page, std::istream& stream, const GridPageHooks& hooks
);

/// Writes pages and returns 0.
///
/// @param page the page
/// @param stream the text stream
/// @param hooks the panel write and the store
/// @return 0
[[nodiscard]] uint32_t page_control_write_to_stream(
    const KingdomsPageControl& page, std::ostream& stream, const GridPageHooks& hooks
);

/// Loads an IWindow from a text stream and returns it.
///
/// @param window the window
/// @param stream the text stream
/// @param hooks the window load
/// @return `window`
[[nodiscard]] KingdomsIWindow*
iwindow_load_from_stream(KingdomsIWindow& window, std::istream& stream, const GridPageHooks& hooks);

/// True when `name` is "IWnd"; a null name is not.
///
/// @param name the class name asked about
/// @return whether it names a frame
[[nodiscard]] bool iwnd_class_name_is(const char* name);

/// Chooses the frame's next focus target.
///
/// An open frame asks its children in turn, from the one after `from` (before
/// it when `backwards`), wrapping round. A minimised frame, or one whose
/// children all decline, takes the plain window's choice: itself when shown and
/// focusable, else its parent asked forwards.
///
/// @param frame the frame
/// @param from the window focus is leaving; null starts at the end the direction names
/// @param backwards the direction
/// @param access the toolkit access over the screen's records
/// @return the window to focus, or null
[[nodiscard]] KingdomsIWnd* iwnd_cycle_focus(
    KingdomsIWnd& frame, KingdomsIWnd* from, bool backwards, const ToolkitAccess& access
);

/// Minimises an open frame when its "MINIMIZE_BUTTON" child reports the activated code.
///
/// @param frame the frame
/// @param notify the event; null does nothing
/// @param access the frame's toolkit access over the screen's records
void iwnd_minimize(
    KingdomsIWnd& frame, const WindowNotify* notify, const ToolkitFrameAccess& access
);

/// Starts a drag when the press is inside the frame.
///
/// @param frame the frame
/// @param message the press; null is not handled
/// @param access the toolkit access over the screen's records and the desktop
/// @return true, or false for a null message
[[nodiscard]] bool
iwnd_begin_drag(KingdomsIWnd& frame, const WindowMessage* message, const ToolkitAccess& access);

/// Drags the frame by the pointer's movement since the last move.
///
/// An open frame moves with its children and keeps five pixels on the desktop
/// (or stays inside its parent). A minimised icon moves only itself and stays
/// wholly on the desktop.
///
/// @param frame the frame
/// @param message the move; null is not handled
/// @param access the toolkit access over the screen's records and the desktop
/// @return true, or false for a null message
[[nodiscard]] bool
iwnd_drag(KingdomsIWnd& frame, const WindowMessage* message, const ToolkitAccess& access);

/// Enter restores a minimised frame; Enter on an open frame is not handled; any
/// other key goes to the frame's default key handling.
///
/// @param frame the frame
/// @param message the key; null is not handled
/// @param access the toolkit access over the screen's records
/// @return true when Enter restored the frame, else the default handling's answer
[[nodiscard]] bool
iwnd_handle_enter(KingdomsIWnd& frame, const WindowMessage* message, const ToolkitAccess& access);

/// Loads an IWnd from a text stream and returns it.
///
/// @param window the window
/// @param stream the text stream
/// @param hooks the window load
/// @return `window`
[[nodiscard]] KingdomsIWnd*
iwnd_load_from_stream(KingdomsIWnd& window, std::istream& stream, const GridPageHooks& hooks);

/// Writes an IWnd and returns the base write's result.
///
/// @param window the window
/// @param stream the text stream
/// @param hooks the window write
/// @return the base write's result
[[nodiscard]] uint32_t
iwnd_write_to_stream(const KingdomsIWnd& window, std::ostream& stream, const GridPageHooks& hooks);

/// Clears a blank main frame and returns it. Bytes from 0x24 through 0x4f stay as they were.
///
/// @param frame the frame
/// @return `frame`
[[nodiscard]] BlankMainFrame* gui_init_blank_mainframe(BlankMainFrame& frame);

} // namespace oa::kingdoms::ui::gui
