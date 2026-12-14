// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window, single-line edit, page control, scroll button, stage button, and edit box.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_button_edit() noexcept;

class ToolkitAccess;

/// The screen supplies the record store and the base routines for its controls.
/// Each base routine works in place. A missing operation ends the program when used.
struct WidgetConstructionHooks {
    void* context{};
    ToolkitStore records{};
    /// Initialize the window part before the control sets its lists and call table.
    void (*window_base)(void* context, KingdomsWindow* self){};
    void (*gadget_base)(void* context, KingdomsWindow* self){};
    void (*panel_base)(void* context, KingdomsWindow* self){};
    void (*focus_free_base)(void* context, KingdomsSButton* self){};
    /// Size the state rows, then select the current state.
    void (*set_count)(void* context, KingdomsWindow* self, int32_t count){};
    void (*set_state)(void* context, KingdomsWindow* self, int32_t state){};
    /// Tear down the gadget after the edit releases its text.
    void (*gadget_teardown)(void* context, KingdomsWindow* self){};
    /// Read or write the base record at the stream's current position.
    void (*focus_free_load)(void* context, KingdomsSButton* self, std::istream& stream){};
    void (*focus_free_write)(void* context, KingdomsSButton* self, std::ostream& stream){};
    void (*gadget_load)(void* context, KingdomsWindow* self, std::istream& stream){};
    void (*gadget_check)(void* context, KingdomsWindow* self, std::ostream& stream){};
};

/// Allocates a window and marks its four lists.
///
/// @param carried the high byte is stored as each list's leading byte
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
/// @return the window, or null when allocation returns null
/// @quirk the leading byte is the high byte of the value left in the entry register
[[nodiscard]] KingdomsWindow*
window_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks);

/// Allocates a single-line edit and marks its text list.
///
/// @param carried the high byte is stored as the text list's leading byte
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
/// @return the edit, or null when allocation returns null
/// @quirk the leading byte is the high byte of the value left in the entry register
[[nodiscard]] KingdomsSingleEdit*
single_edit_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks);

/// Allocates a page control and marks its page list.
///
/// @param carried the high byte is stored as the page list's leading byte
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
/// @return the control, or null when allocation returns null
/// @quirk the leading byte is the high byte of the value left in the entry register
[[nodiscard]] KingdomsPageControl*
page_control_create(uint32_t carried, oa_ref32 calls, const WidgetConstructionHooks& hooks);

/// Finishes a scroll button after the focus-free button is constructed.
///
/// @param self the button
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
/// @return the same button
[[nodiscard]] KingdomsSButton*
sbutton_construct(KingdomsSButton* self, oa_ref32 calls, const WidgetConstructionHooks& hooks);

/// Reads a discarded integer, then the focus-free button record.
///
/// @param self the button
/// @param stream the source
/// @param hooks the screen's record store and base operations
/// @return the same button
[[nodiscard]] KingdomsSButton* sbutton_load_from_stream(
    KingdomsSButton* self, std::istream& stream, const WidgetConstructionHooks& hooks
);

/// Writes version 1 and a newline, then the focus-free button record.
///
/// @param self the button
/// @param stream the destination
/// @param hooks the screen's record store and base operations
void sbutton_write_to_stream(
    KingdomsSButton* self, std::ostream& stream, const WidgetConstructionHooks& hooks
);

/// Releases capture, tells the parent the scroll was released, and lifts a pressed button.
///
/// @param self the button
/// @param message the pointer message; null returns false
/// @param access the screen's toolkit access
/// @return false when the message is null, otherwise true
[[nodiscard]] bool sbutton_handle_release(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Forwards a pointer press to the button's own press handler.
///
/// @param self the button
/// @param message the pointer message
/// @param access the screen's toolkit access
/// @return what the press handler returns
[[nodiscard]] bool sbutton_left_double(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Tracks a captured pointer and sends the message reference to the parent on each drag.
/// A disabled button drops capture and calls the window handler even on a miss.
///
/// @param self the button
/// @param message the pointer message; null returns false
/// @param access the screen's toolkit access
/// @return false when the message is null, otherwise true
[[nodiscard]] bool sbutton_track_pointer(
    KingdomsSButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Finishes a stage button with two saved fields and three states.
///
/// @param self the button
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
/// @return the same button
[[nodiscard]] KingdomsStageButton* stage_button_construct(
    KingdomsStageButton* self, oa_ref32 calls, const WidgetConstructionHooks& hooks
);

/// Reads a discarded integer, the saved state, the saved text, then the gadget record.
///
/// @param self the button
/// @param stream the source
/// @param hooks the screen's record store and base operations
/// @return the same button
[[nodiscard]] KingdomsStageButton* stage_button_load_state(
    KingdomsStageButton* self, std::istream& stream, const WidgetConstructionHooks& hooks
);

/// Writes version 1, the saved state, the saved text, and a newline, then the gadget record.
///
/// @param self the button
/// @param stream the destination
/// @param hooks the screen's record store and base operations
void stage_button_save_state(
    KingdomsStageButton* self, std::ostream& stream, const WidgetConstructionHooks& hooks
);

/// Forwards a pointer press to the stage button's own press handler.
///
/// @param self the button
/// @param message the pointer message
/// @param access the screen's toolkit access
/// @return what the press handler returns
[[nodiscard]] bool stage_button_left_double(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Forwards a pointer press to the stage button's own press handler.
///
/// @param self the button
/// @param message the pointer message
/// @param access the screen's toolkit access
/// @return what the press handler returns
[[nodiscard]] bool stage_button_right_down(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Forwards a pointer release to the stage button's own release handler.
///
/// @param self the button
/// @param message the pointer message
/// @param access the screen's toolkit access
/// @return what the release handler returns
[[nodiscard]] bool stage_button_right_up(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Forwards a pointer press to the stage button's own press handler.
///
/// @param self the button
/// @param message the pointer message
/// @param access the screen's toolkit access
/// @return what the press handler returns
[[nodiscard]] bool stage_button_right_double(
    KingdomsStageButton* self, const WindowMessage* message, const ToolkitAccess& access
);

/// Finishes an edit box with an empty text buffer, two states, and an inset of 6.
///
/// @param self the edit box
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
/// @return the same edit box
[[nodiscard]] KingdomsEditBox*
edit_box_construct(KingdomsEditBox* self, oa_ref32 calls, const WidgetConstructionHooks& hooks);

/// Releases the text buffer when it is set, then tears the gadget down.
///
/// @param self the edit box
/// @param calls value stored in the record
/// @param hooks the screen's record store and base operations
void edit_box_destroy(KingdomsEditBox* self, oa_ref32 calls, const WidgetConstructionHooks& hooks);

/// Returns the state whose name matches, or -1.
///
/// @param self the edit box
/// @param label the name to find; null returns -1
/// @return the index, or -1 when the name is absent or the count does not reach it
/// @quirk stops at the two names; a count past two is not read, where the table walk would continue
[[nodiscard]] int32_t edit_box_state_index_for_name(const KingdomsEditBox* self, const char* label);

/// Returns the state name at an index inside the count.
///
/// @param self the edit box
/// @param index the state index
/// @return the name, or null when the index is outside the count
/// @quirk stops at the two names; a count past two is not read, where the table walk would continue
[[nodiscard]] const char* edit_box_state_name(const KingdomsEditBox* self, int32_t index);

/// Replaces the edit text, keeps 127 bytes, stores the full length, and trims to the width.
///
/// @param self the edit box
/// @param text the replacement; null leaves the edit unchanged
/// @param access the screen's toolkit access
void edit_box_set_text(KingdomsEditBox* self, const char* text, const ToolkitAccess& access);

/// Handles a key in the edit: one stored byte, deletion, or a caret move.
///
/// @param self the edit box
/// @param message the key message; null returns false
/// @param access the screen's toolkit access
/// @return false when the message is null, otherwise true when the edit handled the key
[[nodiscard]] bool
edit_box_on_key(KingdomsEditBox* self, const WindowMessage* message, const ToolkitAccess& access);

/// Reads the text and the four edit fields, then the gadget record.
///
/// @param self the edit box
/// @param stream the source
/// @param hooks the screen's record store and base operations
/// @return the same edit box
/// @quirk a length outside the buffer or missing storage fails the stream
[[nodiscard]] KingdomsEditBox* edit_box_load_from_stream(
    KingdomsEditBox* self, std::istream& stream, const WidgetConstructionHooks& hooks
);

/// Writes version 1, the text, the four edit fields, and a newline, then the gadget record.
///
/// @param self the edit box
/// @param stream the destination
/// @param hooks the screen's record store and base operations
void edit_box_write_to_stream(
    KingdomsEditBox* self, std::ostream& stream, const WidgetConstructionHooks& hooks
);

/// True when the asked name is the dock bar's own name.
///
/// @param name the name to compare, or null
/// @param access the screen's toolkit access (the class comparison needs no records)
/// @return true when the name is DockBar
[[nodiscard]] bool dock_bar_class_name_is(const char* name, const ToolkitAccess& access);

} // namespace oa::kingdoms::ui::gui
