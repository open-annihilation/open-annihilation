// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window records: names, brushes, focus, and the stream loader.
#pragma once

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/ui/gui/desktop_services.hpp"
#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/kingdoms/ui/gui/gui_services.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <cstdint>
#include <istream>

namespace oa::kingdoms::ui::gui {

struct DesktopRecords;

/// The order owner reads a live piece, copies its marks, parameter and signed
/// amount, and returns its next reference. Zero terminates each list.
struct UnitLinkReader {
    void* context{};
    oa_ref32 (*read)(
        void*, oa_ref32 piece, uint32_t& marks, uint32_t& parameter, int32_t& amount
    ){};
};

/// Sums marked amounts on the plain list and then the flagged list.
///
/// @param unit unit whose two chains are read
/// @param links the order owner's reader
/// @param id parameter to match
/// @return the sum, zero when nothing matches
/// @quirk The signed sum wraps at 32 bits.
[[nodiscard]] int32_t
gui_sum_flagged_links(const KingdomsUnit& unit, const UnitLinkReader& links, uint32_t id);

/// Moves a child to another parent or the desktop, inheriting a missing font.
///
/// @param records window store and desktop calls
/// @param window child to detach and append
/// @param parent new parent, null for the desktop
void util_set_active_child(
    const DesktopRecords& records, KingdomsWindow& window, KingdomsWindow* parent
);

/// Releases the current brush and acquires a replacement.
///
/// @param records brush services
/// @param window owner of the brush
/// @param r red
/// @param g green
/// @param b blue
/// @param a opacity
void gui_set_brush(
    const DesktopRecords& records,
    KingdomsWindow& window,
    uint8_t r,
    uint8_t g,
    uint8_t b,
    uint8_t a
);

/// Clears the brush, releasing a nonnegative handle first.
///
/// @param window owner of the brush
/// @param records brush services
void gui_clear_brush(KingdomsWindow& window, const DesktopRecords& records);

/// Loads a cursor by name or by a pair of names.
///
/// @param window owner of the cursor
/// @param first primary name, null or empty to clear
/// @param second optional secondary name
/// @param cursors installed cursor handler
/// @param hooks two-name loader
/// @quirk Replacing a cursor does not release the old handle.
void gui_set_widget_cursor(
    KingdomsWindow& window,
    const char* first,
    const char* second,
    CursorCalls* cursors,
    const WindowHooks& hooks
);

/// Releases a live font and loads the requested font and colour.
///
/// @param window owner of the font
/// @param file font name reference
/// @param color colour word
/// @param records font release
/// @param fonts installed handler
/// @param hooks font loader
void gui_set_widget_font(
    KingdomsWindow& window,
    oa_ref32 file,
    uint32_t color,
    const DesktopRecords& records,
    KingdomsFontHandler* fonts,
    const DesktopServiceHooks& hooks
);

/// Moves the window inside its parent or the desktop and shifts its children.
///
/// @param records window and desktop store
/// @param window window to position
/// @param x requested left edge
/// @param y requested top edge
void gui_clamp_widget_in_parent(
    const DesktopRecords& records, KingdomsWindow& window, int32_t x, int32_t y
);

/// Handles Tab and forwards other keys to the parent.
///
/// @param records desktop and key handlers
/// @param window recipient
/// @param message key press, or null
/// @return whether the key was handled
/// @quirk Only the low byte of the key test determines direction, and only
/// the low byte of the reply is meaningful.
[[nodiscard]] bool window_key_down(
    const DesktopRecords& records, KingdomsWindow& window, const WindowMessage* message
);

/// Replaces one state's text, ignoring indices outside the state count.
///
/// @param records text services
/// @param window owner of the state
/// @param index zero-based state number
/// @param text caption, empty or null to clear
/// @param style caption style
void gui_set_state_text(
    const DesktopRecords& records,
    KingdomsWindow& window,
    int32_t index,
    const char* text,
    int32_t style
);

/// Replaces the help text, using the default style.
///
/// @param window owner of the text
/// @param text new text or null to clear
/// @param records text services
/// @quirk Only -1 suppresses release, even for other negative handles.
void gui_set_widget_text(KingdomsWindow& window, const char* text, const DesktopRecords& records);

/// Installed resource handlers and the stream's reference for the sound service.
struct WindowLoadSource {
    BrushCalls* brushes{};
    CursorCalls* cursors{};
    FontCalls* fonts{};
    KingdomsImageHandler* pictures{};
    KingdomsTextHandler* texts{};
    KingdomsSoundHandler* sounds{};
    oa_ref32 stream_ref{};
    GuiServiceHooks resources{};
    DesktopServiceHooks desktop{};
    /// Reads one complete child through the screen's builder and returns it.
    KingdomsWindow* (*read_child)(void*, std::istream&){};
    void* context{};
};

/// Restores a window, its resource rows and its children, then restores focus.
///
/// @param window window to load
/// @param stream saved layout
/// @param source resource handlers and child builder
/// @param records desktop and record store, including ownership of the name
/// @return the same window
/// @quirk The saved close request is discarded. Versions below two have no help text.
[[nodiscard]] KingdomsWindow& window_load_from_stream(
    KingdomsWindow& window,
    std::istream& stream,
    const WindowLoadSource& source,
    const DesktopRecords& records
);
} // namespace oa::kingdoms::ui::gui
