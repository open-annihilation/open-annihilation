// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Widget calls go to the installed desktop, font handler and sound handler.
#include "oa/kingdoms/ui/gui.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr int32_t no_slot = -1;

/// Requires the named operation once a handler is installed.
template <typename Function>
Function require_operation(Function operation, const char* name) {
    if (operation == nullptr) {
        not_implemented(name);
    }
    return operation;
}

} // namespace

oa_ref32 gui_desktop_window_at(
    KingdomsUiBlock* desktop, int32_t x, int32_t y, const DesktopServiceHooks& hooks
) {
    if (desktop == nullptr) {
        return 0;
    }
    return require_operation(hooks.window_at, "window_at")(hooks.context, *desktop, x, y);
}

int32_t gui_load_font_with_color(
    KingdomsFontHandler* fonts, oa_ref32 file, uint32_t color, const DesktopServiceHooks& hooks
) {
    if (fonts == nullptr) {
        return no_slot;
    }
    return require_operation(hooks.load_font, "load_font")(hooks.context, *fonts, file, color);
}

void gui_add_sound_ref(
    KingdomsSoundHandler* sounds, int32_t sound, const DesktopServiceHooks& hooks
) {
    if (sounds != nullptr) {
        require_operation(hooks.add_sound_ref, "add_sound_ref")(hooks.context, *sounds, sound);
    }
}

void gui_notify_sound(
    KingdomsSoundHandler* sounds, int32_t sound, const DesktopServiceHooks& hooks
) {
    if (sounds != nullptr) {
        require_operation(hooks.notify_sound, "notify_sound")(hooks.context, *sounds, sound);
    }
}

int32_t
gui_read_sound_id(KingdomsSoundHandler* sounds, oa_ref32 stream, const DesktopServiceHooks& hooks) {
    if (sounds == nullptr) {
        return no_slot;
    }
    return require_operation(hooks.read_sound, "read_sound")(hooks.context, *sounds, stream);
}

void gui_write_sound_id(
    KingdomsSoundHandler* sounds, oa_ref32 stream, int32_t sound, const DesktopServiceHooks& hooks
) {
    if (sounds != nullptr) {
        require_operation(hooks.write_sound, "write_sound")(hooks.context, *sounds, stream, sound);
    }
}

} // namespace oa::kingdoms::ui::gui
