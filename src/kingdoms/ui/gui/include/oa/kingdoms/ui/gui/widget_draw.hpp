// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

namespace oa::kingdoms::ui::gui {

#pragma pack(push, 1)

/// A message box remembers which drawing mode to restore as it closes.
struct MessageBox {
    KingdomsDialog dialog{};
    uint8_t block_after_dialog{};
    uint8_t draw_flag_on_close{};
    oa_ref32 accepted{};
    oa_ref32 declined{};
    oa_ref32 focus_return{};
};

/// A page with a list and two picture panels. Scroll distances are in pixels from the bottom.
struct PageView {
    uint8_t controls_before_slider[12]{};
    oa_ref32 slider{};
    uint8_t page_data[0x50c14]{};
    int32_t visible_height{};
    uint8_t block_after_height[14]{};
    int32_t position{};
    int32_t excess{};
    uint8_t block_after_excess[0x35]{};
};

/// A pair of picture panels with a common slider.
struct PanelView {
    uint8_t controls_before_slider[8]{};
    oa_ref32 slider{};
    uint8_t panel_data[0x50410]{};
    int32_t visible_height{};
    uint8_t block_after_height[13]{};
    int32_t position{};
    int32_t excess{};
    uint8_t block_after_excess[4]{};
};

/// The house screen shades its contents with a translucent brush.
struct HouseConsole {
    KingdomsDialog dialog{};
    uint8_t controls_before_overlay[0x8a]{};
    uint8_t overlay{};
    uint8_t block_after_overlay{};
    int32_t brush{};
    uint8_t block_after_brush[0x12d]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(MessageBox, 0x87);
OA_ASSERT_OFFSET(MessageBox, dialog, 0);
OA_ASSERT_OFFSET(MessageBox, block_after_dialog, 0x79);
OA_ASSERT_OFFSET(MessageBox, draw_flag_on_close, 0x7a);
OA_ASSERT_OFFSET(MessageBox, accepted, 0x7b);
OA_ASSERT_OFFSET(MessageBox, declined, 0x7f);
OA_ASSERT_OFFSET(MessageBox, focus_return, 0x83);

OA_ASSERT_SIZE(PageView, 0x50c73);
OA_ASSERT_OFFSET(PageView, controls_before_slider, 0);
OA_ASSERT_OFFSET(PageView, slider, 0xc);
OA_ASSERT_OFFSET(PageView, page_data, 0x10);
OA_ASSERT_OFFSET(PageView, visible_height, 0x50c24);
OA_ASSERT_OFFSET(PageView, block_after_height, 0x50c28);
OA_ASSERT_OFFSET(PageView, position, 0x50c36);
OA_ASSERT_OFFSET(PageView, excess, 0x50c3a);
OA_ASSERT_OFFSET(PageView, block_after_excess, 0x50c3e);

OA_ASSERT_SIZE(PanelView, 0x50439);
OA_ASSERT_OFFSET(PanelView, controls_before_slider, 0);
OA_ASSERT_OFFSET(PanelView, slider, 0x8);
OA_ASSERT_OFFSET(PanelView, panel_data, 0xc);
OA_ASSERT_OFFSET(PanelView, visible_height, 0x5041c);
OA_ASSERT_OFFSET(PanelView, block_after_height, 0x50420);
OA_ASSERT_OFFSET(PanelView, position, 0x5042d);
OA_ASSERT_OFFSET(PanelView, excess, 0x50431);
OA_ASSERT_OFFSET(PanelView, block_after_excess, 0x50435);

OA_ASSERT_SIZE(HouseConsole, 0x236);
OA_ASSERT_OFFSET(HouseConsole, dialog, 0);
OA_ASSERT_OFFSET(HouseConsole, controls_before_overlay, 0x79);
OA_ASSERT_OFFSET(HouseConsole, overlay, 0x103);
OA_ASSERT_OFFSET(HouseConsole, block_after_overlay, 0x104);
OA_ASSERT_OFFSET(HouseConsole, brush, 0x105);
OA_ASSERT_OFFSET(HouseConsole, block_after_brush, 0x109);

/// Window and drawing services. A missing operation stops the program when requested.
struct WidgetDrawHooks {
    void* context{};
    /// Resolves the dialog's parent references when the overlay asks whether
    /// the dialog and its ancestors are shown (the toolkit's shared test).
    ToolkitStore records{};
    /// Draws the base dialog and returns its handled byte.
    uint8_t (*draw_dialog)(void*, KingdomsDialog&){};
    /// Returns the desktop height in pixels.
    int32_t (*desktop_height)(void*){};
    /// Returns the desktop width in pixels.
    int32_t (*desktop_width)(void*){};
    /// Fills a pixel rectangle with the given brush.
    void (*fill)(void*, int32_t, int32_t, int32_t, int32_t, int32_t){};
};

/// Message box lifetime services. Every operation is required on the path that uses it.
struct MessageBoxHooks {
    void* context{};
    oa_ref32 box_calls{};    ///< message box dispatch table
    oa_ref32 dialog_calls{}; ///< base dialog dispatch table
    /// Returns the interface lock's record reference.
    oa_ref32 (*get_lock)(void*){};
    /// Enters the lock and returns the drawing services reference it protects.
    oa_ref32 (*lock)(void*, oa_ref32){};
    /// Clears the drawing flag in the locked services.
    void (*clear_flag)(void*, oa_ref32){};
    /// Sets the drawing flag in the locked services.
    void (*set_flag)(void*, oa_ref32){};
    /// Releases one level of the interface lock.
    void (*unlock)(void*, oa_ref32){};
    /// Releases the window's children and resources without freeing the box.
    void (*release_window)(void*, KingdomsWindow&){};
};

/// Slider operations for both kinds of view. A missing operation stops the program.
struct ViewScrollHooks {
    void* context{};
    /// Resolves the view's child reference to its live slider.
    KingdomsSlider& (*slider)(void*, oa_ref32){};
    /// Rescales the index for a positive new maximum and otherwise leaves the slider alone.
    void (*set_range)(void*, KingdomsSlider&, int32_t){};
    /// Clamps the index and centres the thumb on it.
    void (*set_index)(void*, KingdomsSlider&, int32_t){};
    /// Shows the unpressed state on the slider and its children.
    void (*enable)(void*, KingdomsSlider&){};
    /// Shows the disabled state on the slider and its children.
    void (*disable)(void*, KingdomsSlider&){};
};

/// Restores drawing under the interface lock before releasing the message box's window.
///
/// @param[in,out] box message box being closed
/// @param hooks dispatch tables, lock and window services
void destroy_message_box(MessageBox& box, const MessageBoxHooks& hooks);

/// Scrolls a page to the top and shows its slider only for overflowing content.
///
/// @param[in,out] page page and its slider reference
/// @param content_height laid out page height in pixels
/// @param hooks slider access and state changes
void update_page_scroll(PageView& page, int32_t content_height, const ViewScrollHooks& hooks);

/// Scrolls a pair of panels to the top and updates their common slider.
///
/// @param[in,out] panel panel pair and its slider reference
/// @param content_height laid out content height in pixels
/// @param hooks slider access and state changes
void update_panel_scroll(PanelView& panel, int32_t content_height, const ViewScrollHooks& hooks);

/// Draws the house dialog and shades the whole desktop when its overlay is visible.
///
/// @param[in,out] console house dialog with its overlay and brush
/// @param hooks dialog and drawing services
/// @return the base dialog's handled byte
[[nodiscard]] uint8_t draw_house_console(HouseConsole& console, const WidgetDrawHooks& hooks);

} // namespace oa::kingdoms::ui::gui
