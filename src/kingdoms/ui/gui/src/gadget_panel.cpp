// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panel loading: fonts, brushes and cursors, and the slider.

#include "oa/kingdoms/ui/gui/gadget_panel.hpp"

#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/ui/toolkit/operations.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr int32_t k_missing_id = -1;

/// Ends the program when `function` is unset.
template <typename Fn>
Fn required(Fn function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

} // namespace

int32_t gui_load_font_stream(FontCalls* fonts, const void* stream) {
    if (fonts == nullptr) {
        return k_missing_id;
    }
    return required(fonts->load_stream, "load font from stream")(fonts, stream);
}

int32_t gui_load_color_stream(BrushCalls* brushes, const void* stream) {
    if (brushes == nullptr) {
        return k_missing_id;
    }
    return required(brushes->load_stream, "load color from stream")(brushes, stream);
}

int32_t gui_load_cursor_by_name(CursorCalls* cursors, const char* name) {
    if (cursors == nullptr) {
        return k_missing_id;
    }
    return required(cursors->load_name, "load cursor by name")(cursors, name);
}

int32_t gui_load_cursor_stream(CursorCalls* cursors, const void* stream) {
    if (cursors == nullptr) {
        return k_missing_id;
    }
    return required(cursors->load_stream, "load cursor from stream")(cursors, stream);
}

::oa::kingdoms::KingdomsPanel* panel_load_from_stream(
    ::oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream, const PanelLoadHooks& hooks
) {
    if (stream != nullptr && stream->values != nullptr && stream->index < stream->count) {
        stream->index += 1;
    }
    required(hooks.load_window, "load window from stream")(hooks.context, panel, stream);
    return panel;
}

namespace {

namespace ops = ::oa::ui::toolkit::ops;

/// The access over the owner's records and the screen's routines.
ToolkitAccess access_for(const GadgetPanelHooks& hooks) {
    return ToolkitAccess(hooks.records, *required(hooks.services, "gadget and panel services"));
}

} // namespace

::oa::kingdoms::KingdomsSlider*
slider_construct(::oa::kingdoms::KingdomsSlider* self, const GadgetPanelHooks& hooks) {
    const ToolkitAccess access = access_for(hooks);
    const CallTable table{hooks.slider_calls};
    ops::slider_init(
        self,
        &table,
        toolkit_rules::slider_initial_range,
        toolkit_rules::slider_initial_index,
        toolkit_rules::slider_initial_page_step,
        toolkit_rules::slider_repeat_delay,
        toolkit_rules::slider_state_count,
        toolkit_rules::slider_initial_state,
        access
    );
    return self;
}

} // namespace oa::kingdoms::ui::gui
