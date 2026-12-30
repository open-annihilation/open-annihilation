// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panel loading: fonts, brushes and cursors, and the slider.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

/// Font operations the caller supplies. A null operation ends the program.
struct FontCalls {
    /// Loads one font from a stream and returns its id. The id is returned whole.
    int32_t (*load_stream)(FontCalls* fonts, const void* stream) = nullptr;
};

/// Brush operations the caller supplies. A null operation ends the program.
struct BrushCalls {
    /// Loads one brush from a stream and returns its id. The id is returned whole.
    int32_t (*load_stream)(BrushCalls* brushes, const void* stream) = nullptr;
};

/// Cursor operations the caller supplies. A null operation ends the program.
struct CursorCalls {
    /// Loads one cursor from its name and returns its id. The id is returned whole.
    int32_t (*load_name)(CursorCalls* cursors, const char* name) = nullptr;
    /// Loads one cursor from a stream and returns its id. The id is returned whole.
    int32_t (*load_stream)(CursorCalls* cursors, const void* stream) = nullptr;
};

/// Stream of integers a panel load reads. One integer is taken and discarded.
struct PanelLoadStream {
    const int32_t* values = nullptr;
    int32_t count = 0;
    int32_t index = 0;
};

/// Window load the panel load does not do itself. The window record owns it.
/// An unset operation ends the program. The stream pointer is the one the
/// caller passed, including null.
struct PanelLoadHooks {
    void* context = nullptr;
    void (*load_window)(
        void* context, ::oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream
    ) = nullptr;
};

/// Returns the font id for `stream`, or -1 when `fonts` is null.
///
/// A null operation on a present handler ends the program. A zero stream is
/// still passed when a handler is present.
///
/// @param fonts the font handler, or null when none is installed
/// @param stream the stream the font is read from
/// @return the font id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_font_stream(FontCalls* fonts, const void* stream);

/// Returns the brush id for `stream`, or -1 when `brushes` is null.
///
/// A null operation on a present handler ends the program. A zero stream is
/// still passed when a handler is present.
///
/// @param brushes the brush handler, or null when none is installed
/// @param stream the stream the brush is read from
/// @return the brush id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_color_stream(BrushCalls* brushes, const void* stream);

/// Returns the cursor id for `name`, or -1 when `cursors` is null.
///
/// A null operation on a present handler ends the program. A null name is
/// still passed when a handler is present.
///
/// @param cursors the cursor handler, or null when none is installed
/// @param name the cursor name
/// @return the cursor id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_cursor_by_name(CursorCalls* cursors, const char* name);

/// Returns the cursor id for `stream`, or -1 when `cursors` is null.
///
/// A null operation on a present handler ends the program. A zero stream is
/// still passed when a handler is present.
///
/// @param cursors the cursor handler, or null when none is installed
/// @param stream the stream the cursor is read from
/// @return the cursor id, or -1 when no handler is installed
[[nodiscard]] int32_t gui_load_cursor_stream(CursorCalls* cursors, const void* stream);

/// Reads one discarded integer, then loads the panel from the original stream.
///
/// Both steps run, including when `stream` is null. A null stream is not
/// read. The result of the window load is discarded.
///
/// @param panel the panel
/// @param stream the stream, or null
/// @param hooks the window load
/// @return `panel`
[[nodiscard]] ::oa::kingdoms::KingdomsPanel* panel_load_from_stream(
    ::oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream, const PanelLoadHooks& hooks
);

struct ToolkitHooks;

/// What a gadget's or a panel's paint and a slider's construction reach.
///
/// `records` resolves the references a window holds: its parent, its picture
/// row and its children, and issues the slider's state rows. `services` are
/// the screen's routines (`toolkit_access.hpp`): a paint calls `draw_image` or
/// `fill_color` and runs each child's `handle` with the draw code; a slider
/// calls `construct_window` for its gadget part. A null `services` or an unset
/// routine ends the program and names it.
struct GadgetPanelHooks {
    ToolkitStore records{};
    const ToolkitHooks* services{};
    /// The call table a constructed slider stores in its `calls` slot.
    oa_ref32 slider_calls{};
};

/// Builds a slider on its gadget part: range 100, thumb 50, step 1, repeat
/// delay 30, three states and state 2. The track ends and the repeat count
/// are stored as 0, and `hooks.slider_calls` becomes its call table.
///
/// @param self the slider
/// @param hooks the records and the screen's routines
/// @return `self`
[[nodiscard]] ::oa::kingdoms::KingdomsSlider*
slider_construct(::oa::kingdoms::KingdomsSlider* self, const GadgetPanelHooks& hooks);

} // namespace oa::kingdoms::ui::gui
