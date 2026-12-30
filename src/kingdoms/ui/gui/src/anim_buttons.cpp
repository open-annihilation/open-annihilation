// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/anim_buttons.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

namespace oa::kingdoms::ui::gui {
namespace ops = oa::ui::toolkit::ops;

namespace {

constexpr int32_t k_colour_alpha = 255;
constexpr int32_t k_code_ok = 1;
constexpr int32_t k_code_cancel = 2;
constexpr int32_t k_code_yes = 4;
constexpr int32_t k_code_no = 8;

/// Requires an operation only on the path that calls it.
template <class T>
T required(T service, const char* name) {
    if (!service) {
        not_implemented(name);
    }
    return service;
}

/// Opens the shared window operations on the screen's records.
ToolkitAccess access_for(const WidgetHooks& hooks) {
    return {hooks.store, hooks.toolkit ? *hooks.toolkit : ToolkitHooks{}, hooks.desktop};
}

} // namespace

void message_box_on_notify(
    KingdomsWindow& self, oa_ref32 answer, const WindowNotify* notice, WidgetHooks& hooks
) noexcept {
    if (notice == nullptr) {
        not_implemented("message source");
    }
    KingdomsWindow* source =
        required(hooks.window_at, "message source")(hooks.context, notice->source);
    if (source == nullptr) {
        not_implemented("message source");
    }
    int32_t code;
    const auto named = [&](const char* name) {
        return ops::window_is_named(source, name, access_for(hooks));
    };
    if (named("Ok")) {
        code = k_code_ok;
    } else if (named("Cancel")) {
        code = k_code_cancel;
    } else if (named("Yes")) {
        code = k_code_yes;
    } else if (named("No")) {
        code = k_code_no;
    } else {
        return;
    }
    if (answer != 0) {
        required(hooks.message_result, "message result")(hooks.context, answer, code);
    }
    self.close = 1;
}

AnimStatic* anim_progress_bar_construct(
    AnimStatic& self,
    KingdomsWindow& source,
    AnimStore store,
    const AnimHooks& animation,
    WidgetHooks& hooks
) {
    auto& window = gui_load_progress_widget(self, source, store, animation).animation.window;
    window.calls = hooks.progress_method;
    KingdomsProgress* storage =
        required(hooks.make_progress, "progress child")(hooks.context, sizeof(KingdomsProgress));
    KingdomsProgress* child = nullptr;
    if (storage != nullptr) {
        child = required(hooks.create_progress, "progress construct")(hooks.context, *storage);
    }
    required(hooks.place_child, "place child")(
        hooks.context,
        child,
        "ProgressBar",
        window.left,
        window.top,
        window.width,
        window.height,
        &window,
        0
    );
    required(hooks.set_colour, "set colour")(hooks.context, child, 0, 0, 0, k_colour_alpha);
    if (child == nullptr) {
        not_implemented("progress child");
    }
    child->window.enabled = 1;
    child->reverse = static_cast<uint8_t>(child->reverse == 0 ? 1 : 0);
    return &self;
}

bool anim_progress_bar_class_name_is(const char* name) noexcept {
    return ops::names_equal("AnimProgressBar", name);
}

} // namespace oa::kingdoms::ui::gui
