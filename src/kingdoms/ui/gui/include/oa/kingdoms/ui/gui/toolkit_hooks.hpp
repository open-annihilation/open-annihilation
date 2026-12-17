// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The routines the toolkit access asks its caller for, and the notice a
// control sends its parent. Kept apart from the access, as the store is, so
// a caller can bind them without the toolkit's headers.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

#pragma pack(push, 1)

/// What a control reports to its parent's notify handler: the event code,
/// the control that sent it and a value.
struct WindowNotify {
    int32_t code{};
    oa_ref32 source{}; ///< the control that sent the event
    int32_t value{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(WindowNotify, 12);
OA_ASSERT_OFFSET(WindowNotify, code, 0);
OA_ASSERT_OFFSET(WindowNotify, source, 4);
OA_ASSERT_OFFSET(WindowNotify, value, 8);

/// The call table a constructor stores in a record's `calls` slot.
///
/// The shared constructors take their table by address, so the reference
/// travels in this one-word record.
struct CallTable {
    oa_ref32 table{};
};

/// The handler table a control installs as each layer is built or released.
enum class ControlTable { gadget, label, button, radio, check_box, single_edit, window, object };

/// The routines the shared bodies ask the Kingdoms caller for. Each takes the
/// windows as references. An unset hook ends the program and names it.
struct ToolkitHooks {
    void* context{};

    // A window's own handlers: the slots of its call table.

    /// Sends a message to a window's dispatch slot; true when it was handled.
    bool (*dispatch)(void* context, oa_ref32 window, const WindowMessage* message){};
    /// Runs a window's handler for one message code: draw, focus gained and
    /// lost, keys, pointer buttons, the wheel. True when it was handled.
    bool (*handle)(void* context, oa_ref32 window, int32_t code, const WindowMessage* message){};
    /// Asks a window's focus slot for the window that takes the focus, or 0.
    oa_ref32 (*focus_target)(void* context, oa_ref32 window, oa_ref32 from, bool backwards){};
    /// Asks a window's hit slot whether a point lies in it.
    bool (*contains)(void* context, oa_ref32 window, int32_t x, int32_t y){};
    /// Asks a window's deepest-hit slot for the window under a point, or 0.
    oa_ref32 (*hit_test)(void* context, oa_ref32 window, int32_t x, int32_t y){};
    /// Asks a window's child-at slot for the window under a point, or 0.
    oa_ref32 (*child_hit)(void* context, oa_ref32 window, int32_t x, int32_t y){};
    /// Delivers an event to a window's notify slot.
    void (*notify)(void* context, oa_ref32 window, const WindowNotify* note){};
    /// Tells a window the pointer entered it.
    void (*mouse_enter)(void* context, oa_ref32 window){};
    /// Tells a window the pointer left it.
    void (*mouse_leave)(void* context, oa_ref32 window){};
    /// Runs the pulse slot for this window alone.
    void (*pulse)(void* context, oa_ref32 window){};
    /// Runs a window's pulse slot, then its children's, as the window does.
    void (*pulse_tree)(void* context, oa_ref32 window){};
    /// Runs a window's tick slot.
    void (*tick)(void* context, oa_ref32 window){};
    /// Tears a window down and frees it: it leaves its parent or the desktop.
    void (*destroy_window)(void* context, oa_ref32 window){};
    /// Asks a window's refresh slot to lay itself out again after a resize.
    void (*refresh)(void* context, oa_ref32 window){};
    /// Asks a window's class test whether it is of the named class.
    bool (*is_class)(void* context, oa_ref32 window, const char* name){};
    /// Builds the plain window or gadget part of a control in place.
    void (*construct_window)(void* context, oa_ref32 window){};
    /// Runs a window's own default key handler (a frame passes other keys on).
    bool (*default_key_down)(void* context, oa_ref32 window, const WindowMessage* message){};

    // Services.

    /// Releases an image handle.
    void (*release_image)(void* context, int32_t image){};
    /// Adds a reference to an image handle.
    void (*add_image)(void* context, int32_t image){};
    /// Draws an image into a rectangle.
    void (*draw_image)(
        void* context, int32_t x, int32_t y, int32_t width, int32_t height, int32_t image
    ){};
    /// Fills a rectangle with a brush.
    void (*fill_color)(
        void* context, int32_t x, int32_t y, int32_t width, int32_t height, int32_t brush
    ){};
    /// Makes a text handle from bytes in a style; returns the handle.
    int32_t (*create_text)(void* context, const char* text, int32_t style){};
    /// Releases a text handle.
    void (*release_text)(void* context, int32_t text){};
    /// Measures text in a font, in pixels.
    int32_t (*text_width)(void* context, int32_t font, const char* text){};
    /// Plays a sound handle; a negative handle plays nothing.
    void (*play_sound)(void* context, int32_t sound){};
    /// Releases a sound handle.
    void (*release_sound)(void* context, int32_t sound){};
    /// Sounds the refusal beep.
    void (*beep)(void* context){};
    /// Shows a cursor.
    void (*apply_cursor)(void* context, int32_t cursor){};
    /// True while a key is held down.
    bool (*key_is_down)(void* context, int32_t key){};

    /// Removes a window from the desktop before changing parents.
    void (*desktop_remove)(void* context, oa_ref32 window){};
    /// Adds an unparented window to the desktop.
    void (*desktop_add)(void* context, oa_ref32 window){};
    /// Brings a top-level window to the front.
    void (*desktop_raise)(void* context, oa_ref32 window){};
    /// Invokes a parent's raise slot.
    void (*raise)(void* context, oa_ref32 window){};
    /// Acquires a brush for four channels and returns its handle.
    int32_t (*create_color)(void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a){};
    /// Drops a live brush handle.
    void (*release_color)(void* context, int32_t color){};
    /// Retains a font when a window inherits or shares it.
    void (*add_font)(void* context, int32_t font){};
    /// Drops a live font handle.
    void (*release_font)(void* context, int32_t font){};

    // A slider's own routine.

    /// Moves a slider to a value through the slider's set-value routine.
    void (*slider_set_value)(void* context, oa_ref32 slider, int32_t value){};

    // A single-line edit's own routines.

    /// Keeps the new caret inside the visible span of a scrolling edit.
    void (*edit_adjust_view)(void* context, oa_ref32 edit){};
    /// Erases the selected characters.
    void (*edit_erase_selection)(void* context, oa_ref32 edit){};
    /// Inserts a typed key at the caret.
    void (*edit_insert_character)(void* context, oa_ref32 edit, int32_t key){};
    /// Runs the edit's change slot after a typed character.
    void (*edit_changed)(void* context, oa_ref32 edit){};
    /// Erases the character after the caret (forward) or before it.
    void (*edit_erase_character)(void* context, oa_ref32 edit, bool forward){};
    /// Moves the caret to the end; `extend` keeps the selection's anchor.
    void (*edit_move_end)(void* context, oa_ref32 edit, bool extend){};
    /// Moves the caret to the start.
    void (*edit_move_home)(void* context, oa_ref32 edit, bool extend){};
    /// Moves the caret one character left.
    void (*edit_move_left)(void* context, oa_ref32 edit, bool extend){};
    /// Moves the caret one character right.
    void (*edit_move_right)(void* context, oa_ref32 edit, bool extend){};
    /// Moves the caret one word left.
    void (*edit_move_word_left)(void* context, oa_ref32 edit, bool extend){};
    /// Moves the caret one word right.
    void (*edit_move_word_right)(void* context, oa_ref32 edit, bool extend){};

    // An edit box's own routines.

    /// Returns the width of the full key code before the box stores its byte.
    int32_t (*box_key_width)(void* context, int32_t font, int32_t key){};
    /// Measures the height in pixels of the given string in the box's font.
    int32_t (*box_text_height)(void* context, int32_t font, const char* text){};
    /// Inserts a typed key into an edit box at its caret.
    void (*box_insert_key)(void* context, oa_ref32 box, int32_t key){};
    /// Deletes the character after the caret (forward) or before it.
    void (*box_delete_character)(void* context, oa_ref32 box, bool forward){};

    /// Returns the owner's table for this window and control class.
    CallTable (*control_table)(void* context, oa_ref32 window, ControlTable kind){};

    /// Installed frame service. Zero leaves focus rectangles undrawn.
    oa_ref32 draw_service{};
    /// Draws the outer focus rectangle on the installed service.
    void (*focus_frame)(
        void*, oa_ref32 service, int32_t x, int32_t y, int32_t width, int32_t height
    ){};
    /// Draws the proposed dock rectangle after the children.
    void (*draw_frame)(void*, int32_t x, int32_t y, int32_t width, int32_t height){};
    /// Measures the icon into two pixel counts.
    void (*image_size)(void*, int32_t image, int32_t* width, int32_t* height){};
    /// Draws the caption handle in the given font.
    void (*draw_label)(
        void*, int32_t font, int32_t x, int32_t y, int32_t width, int32_t height, int32_t text
    ){};
    /// Paints a byte string valid for the duration of the call.
    void (*draw_string)(
        void*,
        int32_t font,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        const char* text,
        int32_t style
    ){};
    /// Measures through the inclusive last byte. A last index of -1 precedes the text.
    int32_t (*prefix_width)(void*, int32_t font, const char* text, int32_t last){};
    /// Returns the height of one font line in pixels.
    int32_t (*line_height)(void*, int32_t font){};
    /// Paints the edit box's caret at the measured position.
    void (*draw_caret)(void*, int32_t x, int32_t y, int32_t visible, int32_t height){};
    /// Calls the single-line edit's caret handler.
    void (*draw_edit_caret)(void*, oa_ref32 edit){};

    /// Returns the slider's pressed flag. Required on a press or pulse.
    bool (*track_pressed)(void*, oa_ref32 slider){};
    /// Selects the visible item by its zero-based index. Required on an item click.
    void (*list_select)(void*, oa_ref32 list, int32_t index){};
    /// Returns the list handlers to restore before teardown. Required on destruction.
    CallTable (*list_table)(void*, oa_ref32 list){};
    /// Releases the base gadget without freeing it. Required on list destruction.
    void (*release_gadget)(void*, oa_ref32 list){};

    /// Runs the window's closing handler before its children leave. Required on detach.
    void (*on_destroy)(void* context, oa_ref32 window){};
    /// Deletes a detached child, freeing its storage when requested. Required for live children.
    void (*delete_window)(void* context, oa_ref32 window, int32_t release_storage){};
};

} // namespace oa::kingdoms::ui::gui
