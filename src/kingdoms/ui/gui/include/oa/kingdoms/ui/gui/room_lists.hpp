// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Chat, battle and locator lists, and the slider a list adds for itself.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <array>
#include <cstdint>

namespace oa::kingdoms::ui::gui {

/// Bytes of one source control written with its children.
///
/// The chat, battle and locator loads each write one template: the chat-room
/// list, the battle list, or the finder window's list. That template already
/// holds its slider, and the slider holds its buttons, so the write includes
/// those children. The largest of those records is 1283 bytes. Rows are
/// attached to the copy after this write, so a filled list is not part of it.
/// A larger write ends the program and names the control text.
constexpr uint32_t control_text_limit = 1283;

/// Text written for one control and then read back. `position` is the next byte to read.
struct ControlText {
    std::array<char, control_text_limit> bytes{};
    uint32_t size{};
    uint32_t position{};
};

/// Appends one byte. A full store ends the program and names the control text.
void append_control_byte(ControlText& text, char byte);

/// Services for reading one control into another.
///
/// An unset operation ends the program and names the call. It is never skipped.
/// The screen that owns the two controls binds every operation.
struct RoomListHooks {
    void* context{};
    /// Type code of the source, called with the source alone.
    /// The whole return is written in decimal, and one space follows it. Required.
    int32_t (*type_code)(void* context, const KingdomsWindow& source){};
    /// Writes the source after the type code and the space. Required.
    void (*write_record)(void* context, const KingdomsWindow& source, ControlText& text){};
    /// Reads the destination from the text that follows the type code. The space
    /// that separated them is still the next byte. Required.
    void (*load_record)(void* context, KingdomsWindow& destination, ControlText& text){};
};

/// Writes `source` as text and loads `destination` from what follows the type code.
///
/// The chat, battle and locator lists, and the console static, all read a control
/// this way. The text starts empty. The type code is decimal with no padding, then
/// one space, then the source. One integer is read off the front and discarded.
/// The space stays for the load. There is no success test.
///
/// @param destination control that receives the text
/// @param source control that is written
/// @param hooks type code, write and load
void load_window_from_control(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
);

/// Loads a chat-room list from a control.
///
/// @param destination chat-room list
/// @param source control that supplies the rooms
/// @param hooks type code, write and load
void gui_load_chat_room_list(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
);

/// Loads a battle list from a control.
///
/// @param destination battle list
/// @param source control that supplies the battles
/// @param hooks type code, write and load
void gui_load_battle_list(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
);

/// Loads a locator list from a control.
///
/// @param destination locator list
/// @param source control that supplies the locators
/// @param hooks type code, write and load
void gui_load_locator_list(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
);

/// Services for adding one slider to a list.
///
/// An unset operation ends the program and names the call. The list's screen binds
/// storage, construction, placement, the label, the attach, the range and the clamp.
/// `construct` returns the control it finished. `attach` may store a new item count;
/// the range is read from that field afterwards.
struct SliderChildHooks {
    void* context{};
    /// Storage for a static control, or null when none is available. `bytes` is 0x79. Required.
    KingdomsStatic* (*allocate)(void* context, uint32_t bytes){};
    /// Finishes a new static control and returns it. Required when storage was returned.
    KingdomsStatic* (*construct)(void* context, KingdomsStatic& slider){};
    /// Sets left, top, width and height, then the parent and the enabled byte.
    /// Called even when `slider` is null. Required.
    void (*place)(
        void* context,
        KingdomsStatic* slider,
        int32_t left,
        int32_t top,
        int32_t width,
        int32_t height,
        int32_t parent,
        uint8_t enabled
    ){};
    /// Binds the label. `mode` is 1. Required when storage exists.
    void (*bind)(void* context, KingdomsStatic& slider, uint32_t label, int32_t mode){};
    /// Attaches the slider to the list. Required when storage exists.
    void (*attach)(void* context, KingdomsListBox& list, KingdomsStatic& slider){};
    /// Sets the list range from the item count after attach. Required when storage exists.
    void (*set_range)(void* context, KingdomsListBox& list, int32_t index){};
    /// Clamps the list's scroll offset. Required when storage exists.
    void (*clamp)(void* context, KingdomsListBox& list){};
};

/// Adds a slider child to a list.
///
/// Asks for 0x79 bytes. When that returns storage, the static control is constructed
/// and that return is the slider from then on. The slider is placed at the list's
/// left and top, with the list's width, a height of 20, no parent and the enabled
/// byte clear. The label is bound with mode 1, the slider is attached, the list range
/// becomes the item count after that attach minus one, and the offset is clamped.
///
/// @param label value passed through to the bind
/// @param list owner of the new slider
/// @param hooks storage and the list operations
/// @quirk When no storage is available the slider is still placed, and the program
/// ends, naming the slider, before the label is bound.
void gui_add_slider_child(uint32_t label, KingdomsListBox& list, const SliderChildHooks& hooks);

/// Tests whether a class name is "Dialog".
///
/// @param name class name to test; may be null
/// @return true when `name` is "Dialog"
/// @quirk For a name that sorts after "Dialog" the program's whole return is
/// 0xFFFFFF00. Its low byte is 0, as here.
bool dialog_class_name_is(const char* name);

} // namespace oa::kingdoms::ui::gui
