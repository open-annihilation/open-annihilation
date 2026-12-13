// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/ui.h"

#include <span>

namespace oa::kingdoms::ui::gui {

#pragma pack(push, 1)

/// One text line with a lifetime, a motion delay and a step in pixels.
struct MovingLine {
    KingdomsStringObject text{};
    int32_t mode{};
    float remaining{};
    float delay{};
    float x{};
    float y{};
    float step_x{};
    float step_y{};
};

OA_ASSERT_SIZE(MovingLine, 0x2c);
OA_ASSERT_OFFSET(MovingLine, text, 0x0);
OA_ASSERT_OFFSET(MovingLine, mode, 0x10);
OA_ASSERT_OFFSET(MovingLine, remaining, 0x14);
OA_ASSERT_OFFSET(MovingLine, delay, 0x18);
OA_ASSERT_OFFSET(MovingLine, x, 0x1c);
OA_ASSERT_OFFSET(MovingLine, y, 0x20);
OA_ASSERT_OFFSET(MovingLine, step_x, 0x24);
OA_ASSERT_OFFSET(MovingLine, step_y, 0x28);

/// One link in the circular text list. The head has no line.
struct LineNode {
    oa_ref32 next{};
    oa_ref32 previous{};
    oa_ref32 line{};
};

OA_ASSERT_SIZE(LineNode, 0xc);
OA_ASSERT_OFFSET(LineNode, next, 0x0);
OA_ASSERT_OFFSET(LineNode, previous, 0x4);
OA_ASSERT_OFFSET(LineNode, line, 0x8);

/// Three text controls and the head and size of their common list.
struct LineDisplay {
    uint8_t enabled{};
    oa_ref32 first{};
    oa_ref32 second{};
    oa_ref32 third{};
    uint8_t block_before_head[4]{};
    oa_ref32 head{};
    uint32_t count{};
};

OA_ASSERT_SIZE(LineDisplay, 0x19);
OA_ASSERT_OFFSET(LineDisplay, enabled, 0x0);
OA_ASSERT_OFFSET(LineDisplay, first, 0x1);
OA_ASSERT_OFFSET(LineDisplay, second, 0x5);
OA_ASSERT_OFFSET(LineDisplay, third, 0x9);
OA_ASSERT_OFFSET(LineDisplay, block_before_head, 0xd);
OA_ASSERT_OFFSET(LineDisplay, head, 0x11);
OA_ASSERT_OFFSET(LineDisplay, count, 0x15);

/// A corner of the textured rectangle. The highlight colour survives setup.
struct PopupVertex {
    float x{};
    float y{};
    float z{};
    float reciprocal_w{};
    uint32_t colour{};
    uint32_t highlight{};
    float u{};
    float v{};
};

OA_ASSERT_SIZE(PopupVertex, 0x20);
OA_ASSERT_OFFSET(PopupVertex, x, 0x0);
OA_ASSERT_OFFSET(PopupVertex, y, 0x4);
OA_ASSERT_OFFSET(PopupVertex, z, 0x8);
OA_ASSERT_OFFSET(PopupVertex, reciprocal_w, 0xc);
OA_ASSERT_OFFSET(PopupVertex, colour, 0x10);
OA_ASSERT_OFFSET(PopupVertex, highlight, 0x14);
OA_ASSERT_OFFSET(PopupVertex, u, 0x18);
OA_ASSERT_OFFSET(PopupVertex, v, 0x1c);

/// The dialog, list, background and border of a help popup.
struct HelpPopup {
    KingdomsDialog window{};
    uint8_t dialog_fields[40]{};
    uint8_t visible{};
    oa_ref32 list{};
    oa_ref32 background{};
    oa_ref32 border{};
    PopupVertex vertices[4]{};
    uint8_t forward_click{};
    uint8_t dismissible{};
    uint32_t ticks{};
    uint32_t corner{};
    int32_t origin_x{};
    int32_t origin_y{};
    int32_t target_x{};
    int32_t target_y{};
    float scale{};
    float fade{};
};

OA_ASSERT_SIZE(HelpPopup, 0x150);
OA_ASSERT_OFFSET(HelpPopup, window, 0x0);
OA_ASSERT_OFFSET(HelpPopup, dialog_fields, 0x79);
OA_ASSERT_OFFSET(HelpPopup, visible, 0xa1);
OA_ASSERT_OFFSET(HelpPopup, list, 0xa2);
OA_ASSERT_OFFSET(HelpPopup, background, 0xa6);
OA_ASSERT_OFFSET(HelpPopup, border, 0xaa);
OA_ASSERT_OFFSET(HelpPopup, vertices, 0xae);
OA_ASSERT_OFFSET(HelpPopup, forward_click, 0x12e);
OA_ASSERT_OFFSET(HelpPopup, dismissible, 0x12f);
OA_ASSERT_OFFSET(HelpPopup, ticks, 0x130);
OA_ASSERT_OFFSET(HelpPopup, corner, 0x134);
OA_ASSERT_OFFSET(HelpPopup, origin_x, 0x138);
OA_ASSERT_OFFSET(HelpPopup, origin_y, 0x13c);
OA_ASSERT_OFFSET(HelpPopup, target_x, 0x140);
OA_ASSERT_OFFSET(HelpPopup, target_y, 0x144);
OA_ASSERT_OFFSET(HelpPopup, scale, 0x148);
OA_ASSERT_OFFSET(HelpPopup, fade, 0x14c);

/// Registration dialog through its backdrop brush.
struct RegistrationConsole {
    KingdomsDialog window{};
    uint8_t block_before_child[68]{};
    oa_ref32 child{};
    int32_t brush{};
};

OA_ASSERT_SIZE(RegistrationConsole, 0xc5);
OA_ASSERT_OFFSET(RegistrationConsole, window, 0x0);
OA_ASSERT_OFFSET(RegistrationConsole, block_before_child, 0x79);
OA_ASSERT_OFFSET(RegistrationConsole, child, 0xbd);
OA_ASSERT_OFFSET(RegistrationConsole, brush, 0xc1);

/// Update dialog through its backdrop brush.
struct UpdateConsole {
    KingdomsDialog window{};
    uint8_t block_before_child[56]{};
    oa_ref32 child{};
    int32_t brush{};
};

OA_ASSERT_SIZE(UpdateConsole, 0xb9);
OA_ASSERT_OFFSET(UpdateConsole, window, 0x0);
OA_ASSERT_OFFSET(UpdateConsole, block_before_child, 0x79);
OA_ASSERT_OFFSET(UpdateConsole, child, 0xb1);
OA_ASSERT_OFFSET(UpdateConsole, brush, 0xb5);

/// The pane through the control that is asked for a state.
struct PaneControls {
    KingdomsDialog window{};
    uint8_t block_before_control[44]{};
    oa_ref32 control{};
};

OA_ASSERT_SIZE(PaneControls, 0xa9);
OA_ASSERT_OFFSET(PaneControls, window, 0x0);
OA_ASSERT_OFFSET(PaneControls, block_before_control, 0x79);
OA_ASSERT_OFFSET(PaneControls, control, 0xa5);

#pragma pack(pop)

/// Supplies persistent child storage from the widget owner. A null slot means allocation failed.
struct PopupChildren {
    oa_ref32 list_id{};
    KingdomsListBox* list{};
    KingdomsSlider* slider{};
};

/// Resolves record slots and supplies the desktop, dialog and drawing operations.
/// Calling a missing operation prints its name and ends the program. All slot results are full references.
struct PopupHooks {
    void* context{};
    /// Resolves a list link, including the sentinel. Required for enabled displays.
    const LineNode& (*node)(void*, oa_ref32){};
    /// Resolves a live text line. Required for nonempty displays.
    MovingLine& (*line)(void*, oa_ref32){};
    /// Resolves a control slot. Required for child operations.
    KingdomsWindow& (*window)(void*, oa_ref32){};

    /// Gets the recursive desktop lock. Required on entry and exit.
    oa_ref32 (*desktop_lock)(void*){};
    /// Acquires this lock and returns its service slot. Required before drawing.
    oa_ref32 (*enter)(void*, oa_ref32){};
    /// Releases one acquisition of this lock. Required after drawing.
    void (*leave)(void*, oa_ref32){};
    /// Returns the signed pixel width, zero without a desktop. Required for placement and painting.
    int32_t (*width)(void*){};
    /// Returns the signed pixel height, zero without a desktop. Required for popups and consoles.
    int32_t (*height)(void*){};
    /// Sets this control's width in pixels and refreshes it. Required for resizing.
    void (*set_width)(void*, KingdomsWindow&, int32_t){};
    /// Sets this control's height in pixels and refreshes it. Required for popups.
    void (*set_height)(void*, KingdomsWindow&, int32_t){};
    /// Moves this control and its children within the parent bounds. Required for placement.
    void (*move)(void*, KingdomsWindow&, int32_t, int32_t){};
    /// Paints this child using its own draw method. Required for visible lines and consoles.
    void (*draw)(void*, KingdomsWindow&){};
    /// Fills a pixel rectangle with the given brush. Required for consoles.
    void (*fill)(void*, int32_t, int32_t, int32_t, int32_t, int32_t){};
    /// Paints this dialog's backdrop and children. Required for consoles.
    void (*draw_dialog)(void*, KingdomsDialog&){};
    /// Writes this control's state index only in range. Required for the pane.
    void (*set_value)(void*, KingdomsWindow&, int32_t){};

    /// Initializes this base dialog and returns it. Required for popups.
    KingdomsDialog* (*dialog)(void*, KingdomsDialog&, uint32_t, uint8_t, uint8_t){};
    /// Gets the graphics lock. Required for popup surface creation and release.
    oa_ref32 (*graphics_lock)(void*){};
    /// Acquires this lock and returns the renderer. Required for popups.
    oa_ref32 (*acquire)(void*, oa_ref32){};
    /// Releases this graphics lock. Required for popups.
    void (*release)(void*, oa_ref32){};
    /// Reads a full integer property of this renderer. Required for popups.
    uint32_t (*property)(void*, oa_ref32, uint32_t){};
    /// Copies the pixels into a surface and returns its slot. Required for both popup surfaces.
    oa_ref32 (*surface)(
        void*, oa_ref32, uint32_t, uint32_t, uint32_t, std::span<const uint16_t>, uint32_t, uint32_t
    ){};
    /// Constructs this list and returns it. Required with list storage.
    KingdomsListBox* (*init_list)(void*, KingdomsListBox&){};
    /// Attaches this list to the dialog with pixel bounds and an enabled byte. Required for popups.
    void (*place_list)(
        void*, KingdomsListBox*, int32_t, int32_t, int32_t, int32_t, KingdomsDialog&, uint8_t
    ){};
    /// Constructs this slider and returns it. Required with slider storage.
    KingdomsSlider* (*init_slider)(void*, KingdomsSlider&){};
    /// Names and attaches this slider to the list with pixel bounds and an enabled byte. Required for popups.
    void (*place_slider)(
        void*,
        KingdomsSlider*,
        const char*,
        int32_t,
        int32_t,
        int32_t,
        int32_t,
        KingdomsListBox*,
        uint8_t
    ){};
    /// Loads this dialog's controls from the named file. Required for popups.
    void (*load_dialog)(void*, KingdomsDialog&, const char*){};
    /// Wraps text to a pixel width, adding rows and updating the list count. Required for popups.
    void (*wrap)(void*, const char*, uint32_t, KingdomsListBox&, uint8_t, const char*, int32_t){};
    /// Positions this list's visible rows and slider. Required for popups.
    void (*layout)(void*, KingdomsListBox&){};
    /// Returns the captured control slot or zero. Required for popups.
    oa_ref32 (*captured)(void*){};
    /// Transfers mouse capture to the supplied dialog. Required when capture changes.
    void (*capture)(void*, KingdomsDialog&){};
};

/// Advances the timers and steps moving lines in list order.
///
/// @param display text controls and circular list
/// @param elapsed time to subtract from both timers, in ticks
/// @param hooks record lookup for the mutable lines
/// @quirk A change in whole ticks moves a line just once, even when its lifetime expires.
void advance_moving_lines(const LineDisplay& display, float elapsed, const PopupHooks& hooks);

/// Advances and paints the live lines using the control for each line's mode.
///
/// @param display text controls and circular list
/// @param elapsed time since the previous update, in ticks
/// @param hooks mutable records and desktop services
/// @quirk Only the first control keeps its width when its right edge fits.
void draw_moving_lines(const LineDisplay& display, float elapsed, const PopupHooks& hooks);

/// Creates a help popup and places its list beside the pointer or around the given centre.
///
/// @param[in,out] popup dialog storage, retaining the vertex highlights
/// @param text message to wrap
/// @param x horizontal anchor in pixels
/// @param y vertical anchor in pixels
/// @param width popup width in pixels
/// @param forward_click whether to repeat the dismissing click on the next window
/// @param timed nonzero for a centred popup lasting 100 ticks
/// @param calls popup method table slot
/// @param children storage for the two child controls
/// @param hooks graphics, widget and desktop services
/// @return the initialized popup
/// @quirk Only a timed popup leaves an existing capture in place.
HelpPopup* gui_load_chat_line(
    HelpPopup& popup,
    const char* text,
    int32_t x,
    int32_t y,
    uint32_t width,
    uint8_t forward_click,
    uint8_t timed,
    oa_ref32 calls,
    PopupChildren children,
    const PopupHooks& hooks
);

/// Paints a console dialog: its one child, then the backdrop brush over the whole desktop, then
/// the dialog with that child disabled so the dialog's own draw leaves it out.
///
/// @param[in,out] dialog the console dialog, painted last
/// @param child slot of the child that is painted first and then disabled
/// @param brush brush that fills the whole desktop
/// @param hooks child lookup and painting services
void draw_console_backdrop(
    KingdomsDialog& dialog, oa_ref32 child, int32_t brush, const PopupHooks& hooks
);

/// Paints the registration child and backdrop, then the dialog with the child disabled.
///
/// @param[in,out] console registration dialog
/// @param hooks child lookup and painting services
void draw_registration_console(RegistrationConsole& console, const PopupHooks& hooks);

/// Paints the update child and backdrop, then the dialog with the child disabled.
///
/// @param[in,out] console update dialog
/// @param hooks child lookup and painting services
void draw_update_console(UpdateConsole& console, const PopupHooks& hooks);

/// Asks the pane's control for state 2. The control ignores it when it has two states or fewer.
///
/// @param pane owner of the control
/// @param hooks control lookup and state setter
void gui_disable_pane_whisper_icon(const PaneControls& pane, const PopupHooks& hooks);

} // namespace oa::kingdoms::ui::gui
