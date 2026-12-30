// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress bars, group boxes and the desktop's size.

#include "oa/kingdoms/ui/gui/progress_group.hpp"

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {
namespace ops = oa::ui::toolkit::ops;

namespace {

template <class T>
T required(T service, const char* name) {
    if (!service) {
        not_implemented(name);
    }
    return service;
}

} // namespace

void progress_set_value(KingdomsProgress& self, int32_t amount) noexcept {
    if (amount >= 0 && amount <= self.range) {
        self.value = amount;
    }
}

KingdomsProgress& progress_construct(
    KingdomsProgress& self, const ProgressGroupServices& services, const ToolkitHooks& hooks
) {
    required(services.gadget_construct, "gadget construct")(services.context, self);
    self.value = 0;
    self.block_after_value = 1;
    self.range = 100;
    self.reverse = 0;
    const ToolkitAccess access(services.store, hooks);
    ops::window_set_state_count(&self.window, 4, access);
    ops::window_set_state(&self.window, 1, access);
    self.window.hittable = 0;
    return self;
}

bool progress_class_name_is(const char* name) noexcept {
    return ops::is_class_named(name, "Progress");
}

void group_box_forward_message(
    KingdomsGroupBox& box, const WindowNotify* note, const ToolkitAccess& access
) {
    ops::forward_notify(&box, note, access);
}

void ToolkitAccess::gui_set_top_and_width(int32_t width, int32_t height) const {
    auto* desktop = required(resolve<KingdomsUiBlock>(desktop_), "desktop");
    set_desktop_word(toolkit_rules::desktop_width_word, width);
    set_desktop_word(toolkit_rules::desktop_height_word, height);
    ops::desktop_tick(desktop, *this);
}

} // namespace oa::kingdoms::ui::gui
