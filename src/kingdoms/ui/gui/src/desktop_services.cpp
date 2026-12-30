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

int32_t gui_load_font_with_color(
    KingdomsFontHandler* fonts, oa_ref32 file, uint32_t color, const DesktopServiceHooks& hooks
) {
    if (fonts == nullptr) {
        return no_slot;
    }
    return require_operation(hooks.load_font, "load_font")(hooks.context, *fonts, file, color);
}

int32_t
gui_read_sound_id(KingdomsSoundHandler* sounds, oa_ref32 stream, const DesktopServiceHooks& hooks) {
    if (sounds == nullptr) {
        return no_slot;
    }
    return require_operation(hooks.read_sound, "read_sound")(hooks.context, *sounds, stream);
}

} // namespace oa::kingdoms::ui::gui
