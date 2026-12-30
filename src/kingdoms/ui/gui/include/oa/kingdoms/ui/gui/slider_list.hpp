// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panels and slider ranges.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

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
    /// Replaces selected_brush with a new brush. Null ends the program for older lists.
    void (*set_highlight)(void*, KingdomsListBox&, ListColour){};
    /// Replaces row_brush with the focused selection brush. Null ends the program.
    void (*set_focused_highlight)(void*, KingdomsListBox&, ListColour){};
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

} // namespace oa::kingdoms::ui::gui
