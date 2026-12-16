// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog focus, button presses, window counts, event delivery and
// child hit testing.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Open windows, and how many of them cover the view.
///
/// The caller owns the pair so every open and close can share it. Either count
/// may pass below zero.
struct OpenWindowCounts {
    int32_t shown{};
    int32_t covering{};
};

/// Drops a shown window from the open count, checks filled windows again for
/// the covering count and then clears the enabled byte.
///
/// @param[in,out] window window being closed
/// @param[in,out] counts open and covering counts
/// @param store resolves the window's ancestors
/// @quirk Both counters can pass zero and wrap as 32-bit words.
void gui_close_window(KingdomsIWindow& window, OpenWindowCounts& counts, const ToolkitStore& store);

struct TextHooks;

/// Peeks at each waiting message, sends it to the desktop and pops only
/// accepted messages. Each operation uses the current handler or desktop.
///
/// @param ui interface containing the live handler and desktop references
/// @param records owner of the input handler, desktop and window dispatch
/// @param input input sampling and queue operations
void gui_pump_mouse_messages(KingdomsUi& ui, const DesktopRecords& records, TextHooks& input);

/// The owner advances the active cursor for the current handler once per pulse.
struct FrameCursor {
    void* context{};
    void (*step)(void* context, oa_ref32 cursor_handler){};
};

/// Runs at most five pulses, visiting all window trees before the cursor on
/// each pulse. Always removes closed windows, including on a stationary clock.
/// The owner may dispatch device events separately before this step.
void gui_pulse_desktop(
    const KingdomsUi& ui, uint32_t elapsed, const DesktopRecords& records, const FrameCursor& cursor
);

/// Samples the scaled display clock, then drains input before pulsing the desktop.
/// Seed ui.closing_object with the initial clock when opening the desktop.
void gui_pump_frame(
    KingdomsUi& ui,
    uint32_t clock,
    const DesktopRecords& records,
    TextHooks& input,
    const FrameCursor& cursor
);

/// Finding a named window and its press and release calls.
/// A missing operation ends the program when called.
struct LeftClickHooks {
    void* context{};
    /// Whole register. Null means no window has that name. `kind` is the
    /// finder argument; this routine always passes 0.
    KingdomsWindow* (*find_named)(void* context, const char* name, int32_t kind){};
    /// Press. The release slot is taken again afterwards, not reused from this call.
    void (*left_down)(void* context, KingdomsWindow& window, WindowMessage& message){};
    /// Release, with the same message after its code changes.
    void (*left_up)(void* context, KingdomsWindow& window, WindowMessage& message){};
};

/// Presses and releases the named window at its own origin.
///
/// @param name window name passed to the finder
/// @param hooks finder, press and release
void gui_send_left_click(const char* name, const LeftClickHooks& hooks);

/// Cycles focus through a dialog's children, wrapping in either direction.
///
/// @param dialog dialog whose children are considered
/// @param from previous control, or null
/// @param backwards whether to scan towards earlier children
/// @param records window store and focus handlers
/// @return the first target, the shown dialog if none, or a hidden dialog's default target
/// @quirk A hidden dialog always asks its parent forwards and never asks the caller back.
[[nodiscard]] KingdomsWindow* gui_cycle_child_control(
    KingdomsWindow& dialog, KingdomsWindow* from, bool backwards, const DesktopRecords& records
);

/// Child-vector reads and the contains and child hit slots.
/// A missing operation ends the program when called.
struct HitTestHooks {
    void* context{};
    /// Resolves parent windows for the shown test.
    ToolkitStore records{};
    /// Low byte of the contains slot. Zero returns this window and does not walk.
    uint32_t (*contains)(void* context, const KingdomsWindow& window, int32_t x, int32_t y){};
    /// Child identity stored at a child-vector address. The vector's owner binds this.
    uint32_t (*load_child)(void* context, uint32_t address){};
    /// Whole register of the child's hit slot. Null does not replace the current hit.
    /// A dialog child binds this routine; another control binds its own.
    KingdomsWindow* (*child_at)(void* context, uint32_t child, int32_t x, int32_t y){};
};

/// Returns the control under a point: null when this window is hidden, this
/// window when the point misses it or it has no child there, otherwise the
/// last child that contains the point.
///
/// @param window window being tested
/// @param x point, in the same units the contains slot uses
/// @param y point, in the same units the contains slot uses
/// @param hooks parent store, contains, child load and child hit
/// @return the hit control, or null when this window is hidden
/// @quirk The contains result uses its low byte. The end of the child list is
/// read again after every child.
[[nodiscard]] KingdomsWindow*
gui_hit_test_children(KingdomsWindow& window, int32_t x, int32_t y, const HitTestHooks& hooks);

/// Lists dialog routines that have no body yet.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_dialog() noexcept;

} // namespace oa::kingdoms::ui::gui
