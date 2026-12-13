// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop routing, button events and button streams.
#include "oa/kingdoms/ui/gui/desktop_buttons.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <istream>
#include <ostream>

namespace oa::kingdoms::ui::gui {
namespace {

namespace ops = boneyards::ops;
namespace state = boneyards::button_state;

constexpr const char* state_names[] = {"Disabled", "Pressed", "Unpressed"};
constexpr int32_t release_storage = 1;
constexpr int32_t radio_picture_kind = 0x12;
constexpr int32_t button_version = 1;

/// Requires the screen owner to supply the operation being used.
template <typename Function>
Function require_call(Function function, const char* name) {
    if (!function) {
        not_implemented(name);
    }
    return function;
}

} // namespace

void core_dispatch_all_entries(KingdomsUiBlock& desktop, const ToolkitAccess& access) {
    ops::desktop_draw(&desktop, ToolkitAccess::codes(), access);
}

void gui_delete_owned_objects(
    KingdomsUiBlock& desktop, const ToolkitAccess& access, const DesktopButtonHooks& hooks
) {
    for (;;) {
        const int32_t count = access.window_count(&desktop);
        KingdomsWindow* window = nullptr;
        for (int32_t index = 0; index < count; ++index) {
            window = access.window_at(&desktop, index);
            if (window) {
                break;
            }
        }
        if (!window) {
            return;
        }
        require_call(hooks.detach_window, "detach window")(hooks.context, *window);
        require_call(hooks.destroy_window, "destroy window")(
            hooks.context, *window, release_storage
        );
    }
}

oa_ref32
gui_last_window_hit(KingdomsUiBlock& desktop, int32_t x, int32_t y, const ToolkitAccess& access) {
    if (access.window_count(&desktop) <= 0) {
        return 0;
    }
    // A vacant slot repeats the answer before it; before the first window that is the height.
    auto answer = static_cast<oa_ref32>(y);
    oa_ref32 hit = 0;
    for (int32_t index = 0; index < access.window_count(&desktop); ++index) {
        KingdomsWindow* window = access.window_at(&desktop, index);
        if (window) {
            answer = access.reference(access.hit_test(window, x, y));
        }
        if (answer != 0) {
            hit = answer;
        }
    }
    return hit;
}

oa_ref32 gui_last_child_at_point(
    KingdomsUiBlock& desktop, int32_t x, int32_t y, const ToolkitAccess& access
) {
    return access.reference(ops::desktop_window_at(&desktop, x, y, access));
}

bool gui_is_mouse_move(const WindowMessage* message, const ToolkitAccess& access) {
    return ops::is_mouse_move(message, ToolkitAccess::codes(), access);
}

bool gui_is_mouse_button(const WindowMessage* message, const ToolkitAccess& access) {
    return ops::is_pointer_button(message, ToolkitAccess::codes(), access);
}

bool gui_dispatch_mouse(
    KingdomsUiBlock& desktop, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::desktop_route(&desktop, message, ToolkitAccess::codes(), access);
}

void gui_swap_focus_owner(
    KingdomsUiBlock& desktop, KingdomsWindow* window, const ToolkitAccess& access
) {
    ops::desktop_set_focus(&desktop, window, ToolkitAccess::codes(), access);
}

void gui_desktop_set_capture(
    KingdomsUiBlock& desktop, KingdomsWindow* window, const ToolkitAccess& access
) {
    ops::desktop_set_capture(&desktop, window, access);
}

bool button_class_name_is(const char* name) {
    return ops::is_class_named(name, boneyards::class_name::button);
}

bool radio_button_class_name_is(const char* name) {
    return ops::is_class_named(name, boneyards::class_name::radio_button);
}

int32_t button_state_index_for_name(
    const KingdomsButton& button, const char* name, const ToolkitAccess& access
) {
    return ops::window_plain_state_index(&button, name, state_names, state::count, access);
}

const char*
button_state_name(const KingdomsButton& button, int32_t index, const ToolkitAccess& access) {
    return ops::window_plain_state_name(&button, index, state_names, state::count, access);
}

int32_t radio_button_state_index_for_name(
    const KingdomsRadioButton& button, const char* name, const ToolkitAccess& access
) {
    return button_state_index_for_name(button, name, access);
}

const char* radio_button_state_name(
    const KingdomsRadioButton& button, int32_t index, const ToolkitAccess& access
) {
    return button_state_name(button, index, access);
}

void gui_notify_button_click(KingdomsButton& button, const ToolkitAccess& access) {
    ops::button_activate(
        &button,
        toolkit_rules::activate_sound_state,
        toolkit_rules::activated_code,
        toolkit_rules::button_activate_order,
        access
    );
}

bool button_handle_release(
    KingdomsButton& button, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::button_left_up(&button, message, toolkit_rules::button_press_rule, access);
}

bool anim_button_right_up(
    KingdomsButton& button, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_up(&button, message, access);
}

bool active_radio_button_right_down(
    KingdomsRadioButton& button, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_down(&button, message, access);
}

bool active_radio_button_right_up(
    KingdomsRadioButton& button, const WindowMessage* message, const ToolkitAccess& access
) {
    return ops::forward_left_up(&button, message, access);
}

void gui_set_radio_frames(
    KingdomsRadioButton& button,
    const char* ordinary,
    const char* pressed,
    const char* disabled,
    const WindowHooks& hooks
) {
    gui_set_slot_string(button, state::unpressed, ordinary, radio_picture_kind, hooks);
    gui_set_slot_string(button, state::pressed, pressed, radio_picture_kind, hooks);
    if (disabled && *disabled) {
        gui_set_slot_string(button, state::disabled, disabled, radio_picture_kind, hooks);
    }
}

void gui_set_radio_text(
    KingdomsRadioButton& button, const char* text, int32_t style, const ToolkitAccess& access
) {
    ops::window_set_state_text(&button, state::unpressed, text, style, access);
    ops::window_set_state_text(&button, state::pressed, text, style, access);
}

KingdomsButton* button_load_from_stream(
    KingdomsButton& button, std::istream& input, const DesktopButtonHooks& hooks
) {
    int32_t discarded{};
    input >> discarded;
    require_call(hooks.load_gadget, "load gadget")(hooks.context, button, input);
    return &button;
}

KingdomsRadioButton* radio_button_load_from_stream(
    KingdomsRadioButton& button, std::istream& input, const DesktopButtonHooks& hooks
) {
    return button_load_from_stream(button, input, hooks);
}

uint32_t button_write_to_stream(
    KingdomsButton& button, std::ostream& output, const DesktopButtonHooks& hooks
) {
    output << button_version << ' ' << '\n' << std::flush;
    return require_call(hooks.write_gadget, "write gadget")(hooks.context, button, output);
}

uint32_t radio_button_write_to_stream(
    KingdomsRadioButton& button, std::ostream& output, const DesktopButtonHooks& hooks
) {
    return button_write_to_stream(button, output, hooks);
}

std::span<const std::string_view> not_implemented_desktop_buttons() noexcept {
    static constexpr std::string_view pending[] = {
        "Button::track_pointer",
        "gui_activate_on_enter_or_space",
        "RadioButton::construct",
        "gui_select_radio",
        "RadioButton::uncheck_on_sibling",
        "RadioButton::press",
        "RadioButton::finish_click",
        "ActiveRadioButton::track_pointer",
        "ActiveRadioButton::activate_on_key",
    };
    return pending;
}

} // namespace oa::kingdoms::ui::gui
