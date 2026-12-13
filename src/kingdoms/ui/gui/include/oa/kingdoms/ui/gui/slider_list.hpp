// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panels, slider ranges and saved list boxes.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Selection colour, with each channel in the range 0 to 255.
struct ListColour {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
};

/// Window and brush operations required by the controls.
struct SliderListHooks {
    void* context{};
    /// Initialises the window in place and returns it. Null ends the program.
    KingdomsWindow& (*construct_window)(void*, KingdomsWindow&){};
    /// Clamps the signed index to the inclusive range and moves the thumb, if present.
    /// Null ends the program when a positive maximum is set.
    void (*bind_slider_thumb)(void*, KingdomsSlider&, int32_t){};
    /// Reads the selection brush and returns its signed handle or -1.
    /// Null ends the program for a list that stores a brush.
    int32_t (*load_color_stream)(void*, std::istream&){};
    /// Replaces selected_brush with a new brush. Null ends the program for older lists.
    void (*set_highlight)(void*, KingdomsListBox&, ListColour){};
    /// Replaces row_brush with the focused selection brush. Null ends the program.
    void (*set_focused_highlight)(void*, KingdomsListBox&, ListColour){};
    /// Reads the gadget version and window fields and returns the window.
    /// Null ends the program.
    KingdomsGadget& (*load_gadget)(void*, KingdomsGadget&, std::istream&){};
};

namespace Panel {

/// Initialises a window in place and installs the panel's controls.
///
/// @param[out] panel storage for the new panel
/// @param calls panel dispatch slot supplied by the window owner
/// @param hooks window initialisation
/// @return the same panel
KingdomsPanel& construct(KingdomsPanel& panel, oa_ref32 calls, const SliderListHooks& hooks);

} // namespace Panel

/// Changes a slider's inclusive maximum and repositions its thumb.
///
/// @param[in,out] slider slider with a positive current maximum
/// @param maximum new maximum, ignored when nonpositive
/// @param hooks thumb positioning
/// @quirk Division precedes scaling, so an interior position returns to zero.
void gui_set_slider_range(KingdomsSlider& slider, int32_t maximum, const SliderListHooks& hooks);

/// Restores the brushes and visible rows of a list box, then reads its gadget.
///
/// @param[in,out] list list box to restore
/// @param[in,out] input formatted control stream at the list version
/// @param hooks brush and gadget operations
/// @return the same list box
KingdomsListBox&
gui_list_box_stream_read(KingdomsListBox& list, std::istream& input, const SliderListHooks& hooks);

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_slider_list() noexcept;

} // namespace oa::kingdoms::ui::gui
