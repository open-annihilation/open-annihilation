// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/widget_draw.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

/// Stops at the first missing service on the current path.
template <class Function>
Function required(Function function, std::string_view name) {
    if (!function) {
        not_implemented(name);
    }
    return function;
}

/// Both views measure the distance in pixels but move their slider in three-pixel steps.
template <class View>
void update_scroll(View& view, int32_t content_height, const ViewScrollHooks& hooks) {
    constexpr int32_t pixels_per_step = 3;
    const auto slider = [&]() -> KingdomsSlider& {
        return required(hooks.slider, "slider")(hooks.context, view.slider);
    };
    if (content_height > view.visible_height) {
        view.excess = static_cast<int32_t>(
            static_cast<uint32_t>(content_height) - static_cast<uint32_t>(view.visible_height)
        );
        required(hooks.set_range, "set_range")(
            hooks.context, slider(), view.excess / pixels_per_step
        );
        view.position = view.excess;
        required(hooks.set_index, "set_index")(
            hooks.context, slider(), view.excess / pixels_per_step
        );
        slider().window.enabled = 1;
        required(hooks.enable, "enable")(hooks.context, slider());
    } else {
        view.excess = 0;
        required(hooks.set_range, "set_range")(hooks.context, slider(), 0);
        view.position = 0;
        required(hooks.set_index, "set_index")(hooks.context, slider(), 0);
        required(hooks.disable, "disable")(hooks.context, slider());
        slider().window.enabled = 0;
    }
}

} // namespace

void destroy_message_box(MessageBox& box, const MessageBoxHooks& hooks) {
    auto* context = hooks.context;
    box.dialog.calls = hooks.box_calls;
    const auto get_lock = required(hooks.get_lock, "get_lock");
    const auto services = required(hooks.lock, "lock")(context, get_lock(context));
    if (box.draw_flag_on_close == 0) {
        required(hooks.clear_flag, "clear_flag")(context, services);
    } else {
        required(hooks.set_flag, "set_flag")(context, services);
    }
    required(hooks.unlock, "unlock")(context, get_lock(context));
    box.dialog.calls = hooks.dialog_calls;
    required(hooks.release_window, "release_window")(context, box.dialog);
}

void update_page_scroll(PageView& page, int32_t content_height, const ViewScrollHooks& hooks) {
    update_scroll(page, content_height, hooks);
}

void update_panel_scroll(PanelView& panel, int32_t content_height, const ViewScrollHooks& hooks) {
    update_scroll(panel, content_height, hooks);
}

uint8_t draw_house_console(HouseConsole& console, const WidgetDrawHooks& hooks) {
    auto* context = hooks.context;
    const uint8_t result = required(hooks.draw_dialog, "draw_dialog")(context, console.dialog);
    const ToolkitAccess access(hooks.records, ToolkitHooks{});
    if (console.overlay && oa::boneyards::ops::window_is_shown(&console.dialog, access)) {
        const int32_t brush = console.brush;
        const int32_t height = required(hooks.desktop_height, "desktop_height")(context);
        const int32_t width = required(hooks.desktop_width, "desktop_width")(context);
        required(hooks.fill, "fill")(context, 0, 0, width, height, brush);
    }
    return result;
}

} // namespace oa::kingdoms::ui::gui
