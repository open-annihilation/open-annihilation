// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop, picture and text requests. A missing handler does not make the call.

#include "oa/kingdoms/ui/gui.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

/// Ends the program when the handler's call is unset.
template <typename Call>
Call require_operation(Call call, const char* name) {
    if (call == nullptr) {
        not_implemented(name);
    }
    return call;
}

} // namespace

void gui_set_top_and_notify(KingdomsUiBlock* desktop, int32_t width, const GuiServiceHooks& hooks) {
    if (desktop == nullptr) {
        return;
    }
    require_operation(hooks.set_width, "desktop set width")(hooks.context, *desktop, width);
}

void gui_set_width_and_notify(
    KingdomsUiBlock* desktop, int32_t height, const GuiServiceHooks& hooks
) {
    if (desktop == nullptr) {
        return;
    }
    require_operation(hooks.set_height, "desktop set height")(hooks.context, *desktop, height);
}

int32_t gui_read_frame_id(
    KingdomsImageHandler* pictures, std::istream& stream, const GuiServiceHooks& hooks
) {
    if (pictures == nullptr) {
        return -1;
    }
    return require_operation(hooks.read_frame, "picture read frame")(
        hooks.context, *pictures, stream
    );
}

void gui_forward_frame_pair(
    KingdomsImageHandler* pictures,
    std::ostream& stream,
    int32_t frame,
    const GuiServiceHooks& hooks
) {
    if (pictures == nullptr) {
        return;
    }
    require_operation(hooks.write_frame, "picture write frame")(
        hooks.context, *pictures, stream, frame
    );
}

int32_t
gui_read_text_id(KingdomsTextHandler* texts, std::istream& stream, const GuiServiceHooks& hooks) {
    if (texts == nullptr) {
        return -1;
    }
    return require_operation(hooks.read_text, "text read id")(hooks.context, *texts, stream);
}

int32_t gui_forward_text_three(
    KingdomsTextHandler* texts,
    int32_t font,
    oa_ref32 text,
    int32_t last,
    const GuiServiceHooks& hooks
) {
    if (texts == nullptr) {
        return 0;
    }
    return require_operation(hooks.prefix_width, "text prefix width")(
        hooks.context, *texts, font, text, last
    );
}

std::span<const std::string_view> not_implemented_gui_services() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
