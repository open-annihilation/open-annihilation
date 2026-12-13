// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check box picture names, pointer presses, and loading and saving.

#include "oa/kingdoms/ui/gui/check_box.hpp"

#include "oa/boneyards/routing.hpp"
#include "oa/kingdoms/ui/gui.hpp"

#include <istream>
#include <ostream>

namespace oa::kingdoms::ui::gui {
namespace {

/// Ends the program when `function` is unset.
template <typename Function>
Function require_call(Function function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

} // namespace

bool CheckBoxPressAccess::left_down(KingdomsCheckBox* box, const WindowMessage* message) const {
    if (press == nullptr) {
        not_implemented("check box left press");
    }
    return press(box, message);
}

bool CheckBoxPressAccess::left_up(KingdomsCheckBox* box, const WindowMessage* message) const {
    if (release == nullptr) {
        not_implemented("check box left release");
    }
    return release(box, message);
}

void check_box_set_four_frames(
    KingdomsCheckBox& box,
    const char* down,
    const char* checked,
    const char* clear,
    const char* up,
    const CheckBoxHooks& hooks
) {
    const auto store = require_call(hooks.set_frame, "load state frame");
    store(hooks.context, &box, 1, down, 9);
    store(hooks.context, &box, 2, checked, 9);
    store(hooks.context, &box, 3, clear, 9);
    store(hooks.context, &box, 4, up, 9);
}

void check_box_right_double(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxHooks& hooks
) {
    require_call(hooks.forward_right_down, "check box right press")(hooks.context, &box, message);
}

bool check_box_left_double(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxPressAccess& access
) {
    return oa::boneyards::ops::forward_left_down(&box, message, access);
}

bool check_box_right_down(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxPressAccess& access
) {
    return oa::boneyards::ops::forward_left_down(&box, message, access);
}

bool check_box_right_up(
    KingdomsCheckBox& box, const WindowMessage* message, const CheckBoxPressAccess& access
) {
    return oa::boneyards::ops::forward_left_up(&box, message, access);
}

KingdomsCheckBox*
check_box_load_from_stream(KingdomsCheckBox& box, std::istream& input, const CheckBoxHooks& hooks) {
    int32_t discarded{};
    input >> discarded;
    // The record is packed: read into a local, then store the field.
    auto caption_inset = box.caption_inset;
    input >> caption_inset;
    box.caption_inset = caption_inset;
    static_cast<void>(discarded);
    require_call(hooks.load_gadget, "load gadget")(hooks.context, box, input);
    return &box;
}

uint32_t
check_box_write_to_stream(KingdomsCheckBox& box, std::ostream& output, const CheckBoxHooks& hooks) {
    output << 1 << ' ' << box.caption_inset << ' ' << '\n';
    output << std::flush;
    return require_call(hooks.write_gadget, "write gadget")(hooks.context, box, output);
}

} // namespace oa::kingdoms::ui::gui
