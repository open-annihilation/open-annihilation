// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panel construction and slider ranges.

#include "oa/kingdoms/ui/gui/slider_list.hpp"

#include "oa/kingdoms/ui/gui.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

/// Requires the operation only on a path that uses it.
template <typename Function>
Function required(Function function, std::string_view name) {
    if (!function) {
        not_implemented(name);
    }
    return function;
}

} // namespace

KingdomsPanel&
Panel::construct(KingdomsPanel& panel, oa_ref32 calls, const SliderListHooks& hooks) {
    required(hooks.construct_window, "Window::construct")(hooks.context, panel);
    panel.calls = calls;
    return panel;
}

void gui_set_slider_range(KingdomsSlider& slider, int32_t maximum, const SliderListHooks& hooks) {
    if (maximum <= 0) {
        return;
    }
    const int32_t old_maximum = slider.maximum;
    slider.maximum = maximum;
    const int32_t steps = slider.value / old_maximum;
    const auto index =
        static_cast<int32_t>(static_cast<uint32_t>(steps) * static_cast<uint32_t>(maximum));
    required(hooks.bind_slider_thumb, "gui_bind_slider_thumb")(hooks.context, slider, index);
}

} // namespace oa::kingdoms::ui::gui
