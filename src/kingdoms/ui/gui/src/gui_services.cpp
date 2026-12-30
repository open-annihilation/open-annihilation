// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture and text requests. A missing handler does not make the call.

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

int32_t
gui_read_text_id(KingdomsTextHandler* texts, std::istream& stream, const GuiServiceHooks& hooks) {
    if (texts == nullptr) {
        return -1;
    }
    return require_operation(hooks.read_text, "text read id")(hooks.context, *texts, stream);
}

} // namespace oa::kingdoms::ui::gui
