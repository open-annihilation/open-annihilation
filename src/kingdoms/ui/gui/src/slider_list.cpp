// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panel construction, slider ranges and list box loading.

#include "oa/kingdoms/ui/gui/slider_list.hpp"

#include "oa/kingdoms/ui/gui.hpp"

#include <istream>

namespace oa::kingdoms::ui::gui {
namespace {

constexpr int32_t first_version_with_brush = 2;
constexpr int32_t no_brush = -1;
constexpr int32_t loaded_item_limit = 0xffff;
constexpr ListColour selection_colour{158, 110, 45, 75};
constexpr ListColour focused_colour{111, 0, 206, 100};

/// Requires the operation only on a path that uses it.
template <typename Function>
Function required(Function function, std::string_view name) {
    if (!function) {
        not_implemented(name);
    }
    return function;
}

/// Reads through aligned storage because the list's row fields are packed.
int32_t read_row(std::istream& input, int32_t value) {
    input >> value;
    return value;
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

KingdomsListBox&
gui_list_box_stream_read(KingdomsListBox& list, std::istream& input, const SliderListHooks& hooks) {
    int32_t version{};
    input >> version;
    if (version < first_version_with_brush) {
        list.selected_brush = no_brush;
        list.row_brush = no_brush;
        required(hooks.set_highlight, "list_box_set_highlight")(
            hooks.context, list, selection_colour
        );
    } else {
        list.selected_brush =
            required(hooks.load_color_stream, "gui_load_color_stream")(hooks.context, input);
        list.row_brush = no_brush;
    }
    required(hooks.set_focused_highlight, "list_box_set_focused_highlight")(
        hooks.context, list, focused_colour
    );
    list.item_count = read_row(input, list.item_count);
    list.first_visible = read_row(input, list.first_visible);
    list.selection = read_row(input, list.selection);
    list.last_visible = read_row(input, list.last_visible);
    list.rows_at_bottom = 0;
    list.item_limit = loaded_item_limit;
    list.hide_selection = 0;
    list.hide_slider_only = 0;
    required(hooks.load_gadget, "Gadget::load_from_stream")(hooks.context, list.window, input);
    return list;
}

std::span<const std::string_view> not_implemented_slider_list() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
