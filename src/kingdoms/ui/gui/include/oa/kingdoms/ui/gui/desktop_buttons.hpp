// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop routing, button events and button streams.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

class ToolkitAccess;

/// Supplies gadget persistence and the two stages of window destruction.
/// An unset operation ends the program when used.
struct DesktopButtonHooks {
    void* context{};
    /// Reads the gadget into the same button. Its return value is unused.
    void (*load_gadget)(void*, KingdomsGadget&, std::istream&){};
    /// Writes the same button's gadget and returns the full result word.
    uint32_t (*write_gadget)(void*, KingdomsGadget&, std::ostream&){};
    /// Tears down the window's children and detaches the window from its list.
    void (*detach_window)(void*, KingdomsWindow&){};
    /// Destroys the detached window. Flag 1 also frees it. The result is unused.
    void (*destroy_window)(void*, KingdomsWindow&, int32_t flag){};
};

/// Dispatches a draw message to each nonempty desktop slot in order.
///
/// @param[in,out] desktop the desktop to draw
/// @param access the owner's records and dispatch handler
void core_dispatch_all_entries(KingdomsUiBlock& desktop, const ToolkitAccess& access);

/// Detaches and destroys each window, starting afresh after each destruction.
///
/// @param[in,out] desktop the desktop whose list the windows leave
/// @param access the owner's records
/// @param hooks window teardown and destruction
void gui_delete_owned_objects(
    KingdomsUiBlock& desktop, const ToolkitAccess& access, const DesktopButtonHooks& hooks
);

/// Finds the last deep hit in desktop order.
///
/// @param desktop the desktop to search
/// @param x horizontal position in pixels
/// @param y vertical position in pixels
/// @param access the owner's records and hit test
/// @return the winning window reference or zero for a miss
/// @quirk Empty slots before the first window make the vertical position the result until a
/// later hit replaces it.
[[nodiscard]] oa_ref32
gui_last_window_hit(KingdomsUiBlock& desktop, int32_t x, int32_t y, const ToolkitAccess& access);

/// Asks each desktop window for the child at a point.
///
/// @param desktop the desktop to search
/// @param x horizontal position in pixels
/// @param y vertical position in pixels
/// @param access the owner's records and child lookup
/// @return the last child reported or zero for a miss
[[nodiscard]] oa_ref32 gui_last_child_at_point(
    KingdomsUiBlock& desktop, int32_t x, int32_t y, const ToolkitAccess& access
);

/// Tests for a pointer move.
///
/// @param message the queued event or null
/// @param access the owner's message access
/// @return true only for a move
[[nodiscard]] bool gui_is_mouse_move(const WindowMessage* message, const ToolkitAccess& access);

/// Tests for a pointer button event.
///
/// @param message the queued event or null
/// @param access the owner's message access
/// @return true for a press, release or double click
[[nodiscard]] bool gui_is_mouse_button(const WindowMessage* message, const ToolkitAccess& access);

/// Routes keys to focus and offers other events to capture before hit testing.
///
/// @param[in,out] desktop the current focus, capture and hover
/// @param message the queued event or null
/// @param access the owner's records and window handlers
/// @return true if a window took the event
/// @quirk When vacant slots come before the first window and no later window is hit, no window
///        takes the event; Kingdoms 4.0 hands the dispatcher the pointer height there.
[[nodiscard]] bool gui_dispatch_mouse(
    KingdomsUiBlock& desktop, const WindowMessage* message, const ToolkitAccess& access
);

/// Sends focus lost before the change and focus gained after it.
///
/// @param[in,out] desktop the desktop holding the focus
/// @param window the next focus owner or null
/// @param access the owner's records and dispatch handler
void gui_swap_focus_owner(
    KingdomsUiBlock& desktop, KingdomsWindow* window, const ToolkitAccess& access
);

/// Sets the first recipient of pointer events.
///
/// @param[in,out] desktop the desktop holding capture
/// @param window the new recipient or null
/// @param access the owner's records
void gui_desktop_set_capture(
    KingdomsUiBlock& desktop, KingdomsWindow* window, const ToolkitAccess& access
);

/// Plays the activation sound before notifying the parent.
///
/// @param button the activated button
/// @param access the owner's records, sound and notification handlers
void gui_notify_button_click(KingdomsButton& button, const ToolkitAccess& access);

/// Releases capture, restores a pressed button and activates it on a hit.
///
/// @param[in,out] button the button receiving the release
/// @param message the release event or null
/// @param access the owner's desktop, records and handlers
/// @return false for a missing event
[[nodiscard]] bool button_handle_release(
    KingdomsButton& button, const WindowMessage* message, const ToolkitAccess& access
);

/// Loads the ordinary and pressed pictures, then an optional disabled picture.
///
/// @param[in,out] button the radio button
/// @param ordinary the unpressed picture name or null
/// @param pressed the pressed picture name or null
/// @param disabled the disabled picture name, ignored when null or empty
/// @param hooks the owner's frame storage and image service
void gui_set_radio_frames(
    KingdomsRadioButton& button,
    const char* ordinary,
    const char* pressed,
    const char* disabled,
    const WindowHooks& hooks
);

/// Sets the unpressed caption first and the pressed caption second.
///
/// @param[in,out] button the radio button
/// @param text the caption, cleared when null or empty
/// @param style the text style id
/// @param access the owner's records and text service
void gui_set_radio_text(
    KingdomsRadioButton& button, const char* text, int32_t style, const ToolkitAccess& access
);

/// Tests the exact button class name.
///
/// @param name the class name or null
/// @return true for the matching class
[[nodiscard]] bool button_class_name_is(const char* name);

/// Looks up a named button state.
///
/// @param button the button whose state count limits the search
/// @param name the case-sensitive name or null
/// @param access the owner's records
/// @return the matching index or -1
[[nodiscard]] int32_t button_state_index_for_name(
    const KingdomsButton& button, const char* name, const ToolkitAccess& access
);

/// Names a button state.
///
/// @param button the button whose state count limits the lookup
/// @param index the zero-based state
/// @param access the owner's records
/// @return the state name or null outside the list
[[nodiscard]] const char*
button_state_name(const KingdomsButton& button, int32_t index, const ToolkitAccess& access);

/// Reads a version word before loading the button's gadget.
///
/// @param[in,out] button the button to fill
/// @param[in,out] input the saved widget stream
/// @param hooks the gadget reader
/// @return the same button
[[nodiscard]] KingdomsButton* button_load_from_stream(
    KingdomsButton& button, std::istream& input, const DesktopButtonHooks& hooks
);

/// Writes and flushes the version line before saving the button's gadget.
///
/// @param button the button to save
/// @param[in,out] output the widget stream
/// @param hooks the gadget writer, called even after a failed flush
/// @return the gadget writer's result
[[nodiscard]] uint32_t button_write_to_stream(
    KingdomsButton& button, std::ostream& output, const DesktopButtonHooks& hooks
);

/// Tests the exact radio button class name.
///
/// @param name the class name or null
/// @return true for the matching class
[[nodiscard]] bool radio_button_class_name_is(const char* name);

/// Looks up a named radio button state.
///
/// @param button the radio button whose state count limits the search
/// @param name the case-sensitive name or null
/// @param access the owner's records
/// @return the matching index or -1
[[nodiscard]] int32_t radio_button_state_index_for_name(
    const KingdomsRadioButton& button, const char* name, const ToolkitAccess& access
);

/// Names a radio button state.
///
/// @param button the radio button whose state count limits the lookup
/// @param index the zero-based state
/// @param access the owner's records
/// @return the state name or null outside the list
[[nodiscard]] const char* radio_button_state_name(
    const KingdomsRadioButton& button, int32_t index, const ToolkitAccess& access
);

/// Reads a version word before loading the radio button's gadget.
///
/// @param[in,out] button the radio button to fill
/// @param[in,out] input the saved widget stream
/// @param hooks the gadget reader
/// @return the same radio button
[[nodiscard]] KingdomsRadioButton* radio_button_load_from_stream(
    KingdomsRadioButton& button, std::istream& input, const DesktopButtonHooks& hooks
);

/// Writes and flushes the version line before saving the radio button's gadget.
///
/// @param button the radio button to save
/// @param[in,out] output the widget stream
/// @param hooks the gadget writer, called even after a failed flush
/// @return the gadget writer's result
[[nodiscard]] uint32_t radio_button_write_to_stream(
    KingdomsRadioButton& button, std::ostream& output, const DesktopButtonHooks& hooks
);

/// Forwards a right release to the left release handler.
///
/// @param[in,out] button the receiving button
/// @param message the event, passed on even when null
/// @param access the owner's records and button handlers
/// @return whether the handler took the event
[[nodiscard]] bool anim_button_right_up(
    KingdomsButton& button, const WindowMessage* message, const ToolkitAccess& access
);

/// Forwards a right press to the left press handler.
///
/// @param[in,out] button the receiving button
/// @param message the event, passed on even when null
/// @param access the owner's records and button handlers
/// @return whether the handler took the event
[[nodiscard]] bool active_radio_button_right_down(
    KingdomsRadioButton& button, const WindowMessage* message, const ToolkitAccess& access
);

/// Forwards a right release to the left release handler.
///
/// @param[in,out] button the receiving button
/// @param message the event, passed on even when null
/// @param access the owner's records and button handlers
/// @return whether the handler took the event
[[nodiscard]] bool active_radio_button_right_up(
    KingdomsRadioButton& button, const WindowMessage* message, const ToolkitAccess& access
);

/// Lists the desktop and button operations still awaiting full handling.
///
/// @return the outstanding names
[[nodiscard]] std::span<const std::string_view> not_implemented_desktop_buttons() noexcept;

} // namespace oa::kingdoms::ui::gui
